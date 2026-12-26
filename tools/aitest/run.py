#!/usr/bin/env python3
"""Runs the computer-only test games of an experiment (see docs/plans/8b-results.md).

usage: run.py EXPERIMENT.json [EXPERIMENT.json ...] [--out DIR] [--binary PATH] [--jobs 2] [--sec-per-turn S]
              [--only ID,ID]

Several experiments (the parts of a test plan) are played as one pool, in their order: the first games of the next one
start while the last ones of the one before still run. Each keeps its own results folder.

EXPERIMENT.json is a JSON list of game configs, the autoplay files of the game (world, seed, turns, teams, ...) plus an
"id" that names the game. The config goes to DIR/ID.json. Each game runs in a home folder on the Linux disk
($AITEST_HOMES/NAME, else ~/.cache/max-aitest/NAME) and writes its metrics there (out.jsonl); when it ends they are
copied to DIR/ID.jsonl and its log (stdout.txt) to DIR/ID.log. A failed game (exit code, timeout, no final record,
wrong AI version) copies its partial metrics and logs to DIR/crashes/ only, never to ID.jsonl.
A game whose result has a final record and the current AI version (AI_VERSION in src/ai_version.hpp) is skipped, so an
interrupted experiment can be started again; a result of another AI version (or none) is old and is played again.
Failures are logged to DIR/failures.jsonl with the last lines of the game log, and the run goes on.

A config with "load": "/path/to/saveN.dta" plays on from that saved game instead of starting a new one: "turns" is then
the number of turns to play after the turn of the save, every human team of the save is switched to a computer player,
"seed" seeds the random numbers after the load, and "teams" (optional) lists entries for the teams of the save in order
(red first; "economy" and "strategy" apply, the other keys and "world", "play_mode", "opponent", ... are ignored, the
save decides). See docs/plans/settings-layout-and-fast-ai.md (runner section).
"""
import argparse
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

from status import Status, after_seconds, env_float, format_eta

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
DEFAULT_BINARY = os.path.join(REPO, "build", "linux-x64-release", "max-port")
# holds max-port/ (assets) and data/ (original game files); AITEST_RUN_ROOT points elsewhere (localtest/run on David's PC)
_LOCAL_RUN_ROOT = os.path.join(REPO, "localtest", "run")
RUN_ROOT = os.environ.get("AITEST_RUN_ROOT") or (
    _LOCAL_RUN_ROOT if os.path.isdir(_LOCAL_RUN_ROOT) else "/home/claude/run"
)


def read_ai_version():
    """the AI version of this source tree (src/ai_version.hpp); exits with code 2 when it cannot be read"""
    path = os.path.join(REPO, "src", "ai_version.hpp")
    match = None
    try:
        with open(path) as f:
            match = re.search(r"AI_VERSION\s*=\s*(\d+)\s*;", f.read())
    except OSError as error:
        print("aitest: cannot read the AI version from %s: %s" % (path, error), file=sys.stderr)
    if not match:
        print("aitest: no \"AI_VERSION = N;\" found in %s, the AI version of the results cannot be checked" % path,
              file=sys.stderr)
        sys.exit(2)
    return int(match.group(1))


def copy_result(src, result, attempts=5):
    """copies a finished game's metrics into the results folder in one step (a half copied ID.jsonl must not look
    finished); a few tries, because writes to the Windows drive from WSL now and then fail with an I/O error (a file
    held by the indexer, a virus scanner or a sync tool); returns the last error, or None"""
    error = None
    for attempt in range(attempts):
        tmp = "%s.tmp%d" % (result, attempt)
        try:
            shutil.copyfile(src, tmp)
            os.replace(tmp, result)
            return None
        except OSError as e:
            error = e
            try:
                os.remove(tmp)
            except OSError:
                pass
            time.sleep(2 * (attempt + 1))
    return error


def final_turn(path):
    """the turn of the final records of a metrics file (the turn the game ended in), or None"""
    try:
        with open(path, "rb") as f:
            f.seek(0, os.SEEK_END)
            size = f.tell()
            f.seek(max(0, size - 64 * 1024))
            lines = f.read().decode("utf-8", errors="replace").splitlines()
    except OSError:
        return None
    for line in reversed(lines):
        if '"final":1' in line.replace(" ", ""):
            try:
                return int(json.loads(line)["turn"])
            except (ValueError, KeyError, TypeError):
                return None
    return None


def result_version(path):
    """AI version of the final record of a metrics file: None when it has no final record, -1 when the record has no
    ai_version (a result of before the AI version existed)"""
    # the final records are the last lines of the file: read only its end (a whole plan has thousands of results, and
    # reading every line of each from the Windows drive takes minutes)
    tail = 64 * 1024
    try:
        with open(path, "rb") as f:
            f.seek(0, os.SEEK_END)
            size = f.tell()
            f.seek(max(0, size - tail))
            data = f.read().decode("utf-8", errors="replace")
    except OSError:
        return None
    lines = data.splitlines()
    if size > tail and lines:
        lines = lines[1:]  # the first line of the chunk may be cut
    for line in lines:
        if '"final":1' in line.replace(" ", ""):
            try:
                return int(json.loads(line).get("ai_version", -1))
            except (ValueError, TypeError):
                return -1
    return None


def last_lines(path, count=15):
    try:
        with open(path, errors="replace") as f:
            return f.read().splitlines()[-count:]
    except OSError:
        return []


def count_game_processes():
    """number of running game processes on the machine (any run.py instance); a run plays a copy of the binary that is
    named max-port.PID"""
    try:
        out = subprocess.run(["pgrep", "-c", "^max-port"], capture_output=True, text=True).stdout.strip()
        return int(out or 0)
    except (OSError, ValueError):
        return 0


def pid_file(out_dir):
    return os.path.join(out_dir, "running.pids")


def write_pids(out_dir, running):
    with open(pid_file(out_dir), "w") as f:
        f.write("".join("%d\n" % game["proc"].pid for game in running))


def kill_left_over(out_dir):
    """games of an earlier run of this experiment that was stopped while they were running (their output is incomplete
    and is written again by this run, so they must not go on writing)"""
    try:
        with open(pid_file(out_dir)) as f:
            pids = [int(line) for line in f if line.strip()]
    except (OSError, ValueError):
        return
    for pid in pids:
        try:
            with open("/proc/%d/cmdline" % pid, "rb") as f:
                if b"max-port" not in f.read():
                    continue
            os.killpg(pid, signal.SIGKILL)
            print("stopped game process %d left from an earlier run" % pid, flush=True)
        except (OSError, ProcessLookupError):
            pass
    try:
        os.remove(pid_file(out_dir))
    except OSError:
        pass


def remove_pid_files(experiments):
    for experiment in experiments:
        try:
            os.remove(pid_file(experiment.out_dir))
        except OSError:
            pass


def stop_running(running):
    for game in running:
        try:
            os.killpg(game["proc"].pid, signal.SIGKILL)
            game["proc"].wait()
        except (OSError, ProcessLookupError):
            pass


class Experiment:
    """one experiment of a run: its results folder, the homes of its games and how many of them are left"""

    def __init__(self, path, out):
        with open(path) as f:
            self.configs = json.load(f)
        self.name = os.path.splitext(os.path.basename(path))[0]
        self.out_dir = os.path.abspath(out or os.path.join(HERE, "results", self.name))
        # the games write many small files: their homes are on the Linux disk, not in the repository (slow /mnt/d in WSL)
        homes_base = os.environ.get("AITEST_HOMES") or os.path.join(os.path.expanduser("~"), ".cache", "max-aitest")
        self.homes_dir = os.path.join(homes_base, self.name)
        self.left = 0
        self.done = 0
        self.failed = 0
        os.makedirs(self.out_dir, exist_ok=True)
        os.makedirs(self.homes_dir, exist_ok=True)


def start_game(config, out_dir, binary, homes_dir):
    gid = config["id"]
    home = os.path.join(homes_dir, gid)
    shutil.rmtree(home, ignore_errors=True)
    os.makedirs(os.path.join(home, "max-port"))
    with open(os.path.join(home, "max-port", "settings.json"), "w") as f:
        json.dump({"$schema": "http://json-schema.org/draft-07/schema#",
                   "settings": {"SETUP": {"game_data": os.path.join(RUN_ROOT, "data")}}}, f)
    # the map of a saved game that is not one of the original planets
    for path in config.get("map_files", []):
        os.makedirs(os.path.join(home, "max-port", "maps"), exist_ok=True)
        shutil.copy(path, os.path.join(home, "max-port", "maps"))
    game_config = dict(config)
    game_config["output"] = os.path.join(home, "out.jsonl")
    # the game takes the path of the file, not true or false
    for key in ("record", "ai_log"):
        game_config.pop(key, None)
    if config.get("record"):
        # the record of every turn, see tools/gamerecord
        game_config["record"] = os.path.join(home, "record.maxrec")
    if config.get("ai_log"):
        # the decisions of the computer players, large: some hundred MB in a long game
        game_config["ai_log"] = os.path.join(home, "record.ailog.txt")
    config_path = os.path.join(out_dir, gid + ".json")
    with open(config_path, "w") as f:
        json.dump(game_config, f, indent=1)
    env = dict(os.environ)
    env.update({
        "MAX_AUTOPLAY": os.path.abspath(config_path),
        "XDG_DATA_DIRS": RUN_ROOT,
        "XDG_DATA_HOME": home,
        "SDL_VIDEODRIVER": os.environ.get("AITEST_VIDEODRIVER", "offscreen"),
        "ASAN_OPTIONS": "detect_leaks=0",
    })
    log = open(os.path.join(home, "console.txt"), "w")
    proc = subprocess.Popen([binary], cwd=RUN_ROOT, env=env, stdout=log, stderr=subprocess.STDOUT,
                            start_new_session=True)
    return {"id": gid, "proc": proc, "home": home, "start": time.time(), "log": log,
            "timeout": config.get("timeout"), "turns": config.get("turns", 100),
            "teams": len(config.get("teams") or []) or 4, "out": game_config["output"]}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("experiment", nargs="+")
    parser.add_argument("--out", default=None, help="the results folder (one experiment only)")
    parser.add_argument("--name", default="", help="the name of a run of several experiments, e.g. the plan")
    parser.add_argument("--done-file", default="", help="a line goes to this file when an experiment is finished")
    parser.add_argument("--binary", default=DEFAULT_BINARY)
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--sec-per-turn", type=float, default=1.0,
                        help="seconds per turn allowed for a 4-team game (scaled by teams / 4): the timeout is 3 x turns"
                             " x this x teams / 4")
    parser.add_argument("--min-timeout", type=float, default=120.0)
    parser.add_argument("--progress", type=float, default=env_float("AITEST_PROGRESS", 300),
                        help="seconds between the status reports of the running games in the log and, when the output "
                             "is not a terminal, on it (turn, time in the turn); 0 = off; default AITEST_PROGRESS or 300")
    parser.add_argument("--refresh", type=float, default=env_float("AITEST_REFRESH", 30),
                        help="seconds between two redraws of the status block in a terminal; default AITEST_REFRESH or "
                             "30 (see status.py)")
    parser.add_argument("--stuck", type=float, default=float(os.environ.get("AITEST_STUCK") or 300),
                        help="a turn that has run this many seconds is marked STUCK? in the progress report")
    parser.add_argument("--timeout", type=float, default=float(os.environ.get("AITEST_TIMEOUT") or 0),
                        help="seconds a game may take, for every game (over the spec's timeout and the formula); "
                             "default AITEST_TIMEOUT, 0 = as the spec says")
    parser.add_argument("--only", default="")
    parser.add_argument("--force", action="store_true",
                        help="play the games again even when they have finished (with --only: just those games)")
    args = parser.parse_intermixed_args()
    args.binary = os.path.abspath(args.binary)

    if args.out and len(args.experiment) > 1:
        parser.error("--out goes with one experiment only")

    experiments = [Experiment(path, args.out) for path in args.experiment]
    name = experiments[0].name if len(experiments) == 1 else args.name or "%d experiments" % len(experiments)
    version = read_ai_version()
    only = set(filter(None, args.only.split(",")))
    # item 211: the status block in a terminal and the status log (tail -f) of the run
    log_path = status_log_path(experiments[0].out_dir) if len(experiments) == 1 or os.environ.get(
        "AITEST_STATUS_LOG") else os.path.join(os.path.dirname(experiments[0].out_dir), name + "-status.log")
    status = Status(name, log_path, progress=args.progress, refresh=args.refresh, stuck=args.stuck)

    unknown = only - {c["id"] for e in experiments for c in e.configs}
    if unknown:
        print("unknown game id: %s (the ids are the file names in results/%s without .jsonl, or the \"id\" entries of "
              "the experiment file)" % (", ".join(sorted(unknown)), name), flush=True)
        return 2

    todo = []
    for experiment in experiments:
        kill_left_over(experiment.out_dir)
        old_version = 0
        for config in experiment.configs:
            if only and config["id"] not in only:
                continue
            state = result_version(os.path.join(experiment.out_dir, config["id"] + ".jsonl"))
            if args.force or state != version:
                todo.append((experiment, config))
                experiment.left += 1
                if state is not None and state != version:
                    old_version += 1
        status.line("%s: %d games, %d to run (AI version %d)" % (experiment.name, len(experiment.configs), experiment.left,
                                                                  version))
        if old_version:
            status.line("%s: %d of them are played again because their result has an old AI version" % (experiment.name,
                                                                                                       old_version))
        if not experiment.left:
            experiment_finished(args, experiment)

    running = []
    # games of this run that finished and that failed, kept up to date by run_games (also when the run is stopped)
    counts = {"done": 0, "failed": 0}

    # Ctrl+C, a closed window (SIGHUP) or SIGTERM stop the games of this run too: they run in sessions of their own
    # and would go on otherwise; a game that did not finish is played again from its start by the next run
    def stop(signum, frame):
        raise KeyboardInterrupt

    for sig in (getattr(signal, s) for s in ("SIGTERM", "SIGHUP") if hasattr(signal, s)):
        signal.signal(sig, stop)

    # Copy the binary onto the Linux cache disk for this run so rebuilding in the repo cannot collide with execve
    # (which raises Errno 61 ENODATA on WSL2 DrvFs /mnt/d during a relink).
    staged_binary = None
    if todo and os.path.isfile(args.binary):
        staged_binary = os.path.join(experiments[0].homes_dir, "%s.%d" % (os.path.basename(args.binary), os.getpid()))
        shutil.copy2(args.binary, staged_binary)
        args.binary = staged_binary

    try:
        run_games(args, todo, running, version, counts, status)
    except KeyboardInterrupt:
        stop_running(running)
        remove_pid_files(experiments)
        status.line("%s stopped: %d games finished, %d failed, %d stopped while running; the failed and stopped games "
                    "are played again by the next run" % (name, counts["done"] - counts["failed"], counts["failed"],
                                                           len(running)))
        status.close()
        return 130
    finally:
        if staged_binary:
            try:
                os.remove(staged_binary)
            except OSError:
                pass
    remove_pid_files(experiments)
    failures = counts["failed"]
    status.line("%s finished: %d games finished, %d failed%s" % (
        name, counts["done"] - failures, failures, " (see failures.jsonl; the next run plays them again)" if failures else ""))
    status.close()
    return 1 if failures else 0


def game_progress(game):
    """(turn, seconds in that turn) of a running game from the end of its metrics file (written at each turn start);
    (None, seconds since it started) before its first turn"""
    try:
        with open(game["out"], "rb") as f:
            f.seek(0, os.SEEK_END)
            size = f.tell()
            f.seek(max(0, size - 4096))
            lines = f.read().decode("utf-8", errors="replace").splitlines()
        since = time.time() - os.path.getmtime(game["out"])
        for line in reversed(lines):
            try:
                return int(json.loads(line)["turn"]), since
            except (ValueError, KeyError, TypeError):
                continue
    except OSError:
        pass
    return None, time.time() - game["start"]


def status_log_path(out_dir):
    """AITEST_STATUS_LOG; else the status.log of the training when DIR is a round of one (evolve.py and
    train_commander.py keep state.json in the folder above their gen_NNN folders), so one file follows the whole
    training; else DIR/status.log"""
    if os.environ.get("AITEST_STATUS_LOG"):
        return os.environ["AITEST_STATUS_LOG"]
    parent = os.path.dirname(out_dir)
    if os.path.isfile(os.path.join(parent, "state.json")):
        return os.path.join(parent, "status.log")
    return os.path.join(out_dir, "status.log")


def running_games(running):
    """the running games for the status block: id, last turn, seconds of that turn and in all"""
    games = []
    for game in running:
        turn, seconds = game_progress(game)
        games.append({"id": game["id"], "turn": turn, "turns": game["turns"], "seconds": seconds,
                      "total": time.time() - game["start"]})
    return games


def game_work_turns(turns, teams):
    """weighted turns for a game, matching the timeout scaling for 4+ team games"""
    return max(1, turns) * max(teams or 4, 4) / 4.0


class Estimate:
    """the time left of a run from the games that finished: seconds per weighted game turn (finished games' seconds
    over their weighted turns), so games of different lengths and team counts count right; a parent script's time after
    the run (status.after_seconds); an optional rate_file carries the measured rate across consecutive runs"""

    def __init__(self, jobs, rate_file=None):
        self.jobs = max(1, jobs)
        self.seconds = 0.0
        self.turns = 0.0
        self.started = time.time()
        self.rate_file = rate_file
        self.prior_rate = None
        if rate_file:
            try:
                with open(rate_file) as f:
                    data = json.load(f)
                val = float(data.get("sec_per_turn", 0.0))
                if val > 0:
                    self.prior_rate = val
            except (OSError, ValueError, TypeError, AttributeError):
                pass

    def rate(self):
        return (self.seconds / self.turns) if self.turns else self.prior_rate

    def save_rate(self):
        if not self.rate_file or self.turns <= 0:
            return
        try:
            with open(self.rate_file, "w") as f:
                json.dump({"sec_per_turn": self.seconds / self.turns}, f)
        except OSError:
            pass

    def add(self, seconds, turns, teams=4):
        self.seconds += seconds
        self.turns += game_work_turns(turns, teams)

    def left(self, todo, running):
        """seconds until the run ends, or None before the first game finished (and no prior rate)"""
        rate = self.rate()
        if rate is None:
            return None
        running_left = [max(0.0, game_work_turns(g["turns"], g["teams"]) * rate - (time.time() - g["start"]))
                        for g in running]
        work = sum(game_work_turns(c.get("turns", 100), len(c.get("teams") or []) or 4) * rate for _, c in todo) + sum(
            running_left)
        if not todo:
            return max(running_left) if running_left else 0.0
        return max(work / self.jobs, max(running_left) if running_left else 0.0)

    def text(self, todo, running):
        left = self.left(todo, running)
        if left is None:
            return "estimate after the first game"
        line = "this run: " + format_eta(left)
        after = after_seconds(time.time() - self.started + left, sec_per_turn=self.rate(), jobs=self.jobs)
        if after is not None:
            line += "; %s: %s" % (os.environ.get("AITEST_AFTER_LABEL") or "all", format_eta(left + after))
        return line


def experiment_finished(args, experiment):
    """the line of an experiment whose last game ended in the file of --done-file"""
    if not args.done_file:
        return
    now = time.strftime("%Y-%m-%d %H:%M")
    if experiment.failed:
        line = "%s finished with failed games %s, see results/%s/failures.jsonl; the next run plays them again" % (
            experiment.name, now, experiment.name)
    else:
        line = "%s finished %s" % (experiment.name, now)
    try:
        with open(args.done_file, "a") as f:
            f.write(line + "\n")
    except OSError as error:
        print("aitest: cannot write %s: %s" % (args.done_file, error), file=sys.stderr, flush=True)


def game_failure(game, code, elapsed, version):
    """why a game that ended (or was stopped after its time, code None) failed, or None"""
    if code is None:
        return "timeout after %d s" % elapsed
    if code != 0:
        return "exit code %s" % code
    found = result_version(game["out"])
    if found is None:
        return "no final record"
    if found != version:
        return "the game has AI version %d, src/ai_version.hpp has %d (old binary?)" % (found, version)
    return None


def store_game(game, reason, elapsed, version):
    """copies the results of a game that ended into the results folder; runs in a thread of its own, the next game does
    not wait for the slow Windows drive. Returns (failure reason or None, turn of the final records)"""
    out_dir = game["experiment"].out_dir
    game["log"].close()
    # keep the game log (the "AI economy:" lines are the input of stalls.py), failed games too
    stdout = os.path.join(game["home"], "max-port", "stdout.txt")
    try:
        shutil.copyfile(stdout, os.path.join(out_dir, game["id"] + ".log"))
    except OSError:
        pass
    entry = {"id": game["id"], "seconds": int(elapsed), "ai_version": version}
    turn = None
    if reason:
        console = os.path.join(game["home"], "console.txt")
        crash_dir = os.path.join(out_dir, "crashes")
        os.makedirs(crash_dir, exist_ok=True)
        # the partial metrics stay out of ID.jsonl, so that they are never taken for a result
        for src, suffix in ((console, ".console.txt"), (stdout, ".stdout.txt"), (game["out"], ".partial.jsonl")):
            try:
                shutil.copyfile(src, os.path.join(crash_dir, game["id"] + suffix))
            except OSError:
                pass
        entry.update({"console": last_lines(console), "stdout": last_lines(stdout)})
    else:
        turn = final_turn(game["out"])
        for ending in (".maxrec", ".maxsaves", ".ailog.txt"):
            record = os.path.join(game["home"], "record" + ending)
            if os.path.exists(record):
                copy_result(record, os.path.join(out_dir, game["id"] + ending))
        error = copy_result(game["out"], os.path.join(out_dir, game["id"] + ".jsonl"))
        if error is not None:
            # the game is played again by the next run; its home is kept for a look
            reason = "could not write the result: %s" % error
        elif not os.environ.get("AITEST_KEEP_HOMES"):
            shutil.rmtree(game["home"], ignore_errors=True)
    if reason:
        entry["reason"] = reason
        try:
            with open(os.path.join(out_dir, "failures.jsonl"), "a") as f:
                f.write(json.dumps(entry) + "\n")
        except OSError:
            pass
    return reason, turn


def run_games(args, todo, running, version, counts, status):
    expected = len(todo)
    estimate = Estimate(args.jobs, rate_file=os.environ.get("AITEST_RATE_FILE"))
    storing = []
    next_count = 0.0
    is_blocked = False

    def report_stored(wait=False):
        """counts and reports the games whose results are stored"""
        for item in list(storing):
            game, elapsed, future = item
            if not wait and not future.done():
                continue
            storing.remove(item)
            try:
                reason, turn = future.result()
            except Exception as error:  # a game must never be lost silently, whatever went wrong with its files
                reason, turn = "could not store the result: %s" % error, None
            experiment = game["experiment"]
            counts["done"] += 1
            experiment.done += 1
            experiment.left -= 1
            if reason:
                counts["failed"] += 1
                experiment.failed += 1
                status.line("FAILED %s: %s" % (game["id"], reason))
            else:
                estimate.add(elapsed, game["turns"], game["teams"])
                estimate.save_rate()
                # the final records carry the turn after the last one played
                played = ("%d of %d turns" % (max(0, turn - 1), game["turns"])) if turn is not None else (
                    "%d turns" % game["turns"])
                status.line("done %s in %d s, %s (%d/%d), %s" % (game["id"], elapsed, played, counts["done"], expected,
                                                                estimate.text(todo, running)))
            if not experiment.left:
                experiment_finished(args, experiment)

    with ThreadPoolExecutor(2) as store:
        try:
            while todo or running or storing:
                if running:
                    status.tick(lambda: running_games(running), expected, counts["done"] - counts["failed"],
                                counts["failed"], len(todo), eta_fn=lambda: estimate.text(todo, running))
                for game in list(running):
                    code = game["proc"].poll()
                    elapsed = time.time() - game["start"]
                    # 3 x turns x sec-per-turn x teams / 4: with the default 1 s, 450 s for 4 teams and 900 s for 8 teams of
                    # 150 turns (plan 1 on David's PC: 4-team games at most 2 min, 8-team games at most 5 min)
                    timeout = args.timeout or game["timeout"] or max(
                        args.min_timeout, 3.0 * game["turns"] * args.sec_per_turn * max(game["teams"], 4) / 4.0)
                    if code is None:
                        if elapsed <= timeout:
                            continue
                        os.killpg(game["proc"].pid, signal.SIGKILL)
                        game["proc"].wait()
                    reason = game_failure(game, code, elapsed, version)
                    running.remove(game)
                    write_pids(game["experiment"].out_dir, [g for g in running if g["experiment"] is game["experiment"]])
                    storing.append((game, elapsed, store.submit(store_game, game, reason, elapsed, version)))
                # games of other run.py instances (or left over) count too: a game can grow to 2-5 GB, three at once were
                # killed by the memory limit (OOM) of the machine
                while todo and len(running) < args.jobs and time.time() >= next_count:
                    if count_game_processes() >= args.jobs:
                        next_count = time.time() + 2.0
                        if not running and not is_blocked:
                            is_blocked = True
                            status.line("waiting: %d or more games of another run are playing (pgrep -a ^max-port)" % args.jobs)
                        break
                    experiment, config = todo.pop(0)
                    running.append(dict(start_game(config, experiment.out_dir, args.binary, experiment.homes_dir),
                                        experiment=experiment))
                    write_pids(experiment.out_dir, [g for g in running if g["experiment"] is experiment])
                report_stored()
                time.sleep(0.1)
        except KeyboardInterrupt:
            # the games that ended before the stop keep their results
            report_stored(wait=True)
            raise


if __name__ == "__main__":
    sys.exit(main())
