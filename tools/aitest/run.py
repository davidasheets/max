#!/usr/bin/env python3
"""Runs the computer-only test games of an experiment (see docs/plans/8b-results.md).

usage: run.py EXPERIMENT.json [--out DIR] [--binary PATH] [--jobs 2] [--sec-per-turn S] [--only ID,ID]

EXPERIMENT.json is a JSON list of game configs, the autoplay files of the game (world, seed, turns, teams, ...) plus an
"id" that names the game. The metrics of each game go to DIR/ID.jsonl, the config to DIR/ID.json. The game log
(stdout.txt of its home) is kept as DIR/ID.log, that of a failed game also in DIR/crashes/. A game whose
output already has a final record is skipped, so an interrupted experiment can be started again. Failures (exit code,
timeout, no final record) are logged to DIR/failures.jsonl with the last lines of the game log, and the run goes on.

A config with "load": "/path/to/saveN.dta" plays on from that saved game instead of starting a new one: "turns" is then
the number of turns to play after the turn of the save, every human team of the save is switched to a computer player,
"seed" seeds the random numbers after the load, and "teams" (optional) lists entries for the teams of the save in order
(red first; "economy" and "strategy" apply, the other keys and "world", "play_mode", "opponent", ... are ignored, the
save decides). See docs/plans/settings-layout-and-fast-ai.md (runner section).
"""
import argparse
import json
import os
import shutil
import signal
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
DEFAULT_BINARY = os.path.join(REPO, "build", "linux-x64-release", "max-port")
# holds max-port/ (assets) and data/ (original game files); AITEST_RUN_ROOT points elsewhere (localtest/run on David's PC)
RUN_ROOT = os.environ.get("AITEST_RUN_ROOT", "/home/claude/run")


def has_final(path):
    try:
        with open(path) as f:
            for line in f:
                if '"final":1' in line.replace(" ", ""):
                    return True
    except OSError:
        pass
    return False


def last_lines(path, count=15):
    try:
        with open(path, errors="replace") as f:
            return f.read().splitlines()[-count:]
    except OSError:
        return []


def count_game_processes():
    """number of running game processes on the machine (any run.py instance)"""
    try:
        out = subprocess.run(["pgrep", "-c", "-x", "max-port"], capture_output=True, text=True).stdout.strip()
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


def stop_running(running):
    for game in running:
        try:
            os.killpg(game["proc"].pid, signal.SIGKILL)
            game["proc"].wait()
        except (OSError, ProcessLookupError):
            pass


def start_game(config, out_dir, binary, homes_dir):
    gid = config["id"]
    home = os.path.join(homes_dir, gid)
    shutil.rmtree(home, ignore_errors=True)
    os.makedirs(os.path.join(home, "max-port"))
    with open(os.path.join(home, "max-port", "settings.json"), "w") as f:
        json.dump({"$schema": "http://json-schema.org/draft-07/schema#",
                   "settings": {"SETUP": {"game_data": os.path.join(RUN_ROOT, "data")}}}, f)
    game_config = dict(config)
    game_config["output"] = os.path.abspath(os.path.join(out_dir, gid + ".jsonl"))
    config_path = os.path.join(out_dir, gid + ".json")
    with open(config_path, "w") as f:
        json.dump(game_config, f, indent=1)
    env = dict(os.environ)
    env.update({
        "MAX_AUTOPLAY": os.path.abspath(config_path),
        "XDG_DATA_DIRS": RUN_ROOT,
        "XDG_DATA_HOME": home,
        "SDL_AUDIODRIVER": "dummy",
        "SDL_VIDEODRIVER": os.environ.get("AITEST_VIDEODRIVER", "offscreen"),
        "ASAN_OPTIONS": "detect_leaks=0",
    })
    log = open(os.path.join(home, "console.txt"), "w")
    proc = subprocess.Popen([binary], cwd=RUN_ROOT, env=env, stdout=log, stderr=subprocess.STDOUT,
                            start_new_session=True)
    return {"id": gid, "proc": proc, "home": home, "start": time.time(), "log": log,
            "timeout": config.get("timeout"), "turns": config.get("turns", 100), "out": game_config["output"]}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("experiment")
    parser.add_argument("--out", default=None)
    parser.add_argument("--binary", default=DEFAULT_BINARY)
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--sec-per-turn", type=float, default=3.0,
                        help="measured seconds per turn of the slowest kind of game, the timeout is 3x turns x this")
    parser.add_argument("--min-timeout", type=float, default=120.0)
    parser.add_argument("--only", default="")
    parser.add_argument("--force", action="store_true",
                        help="play the games again even when they have finished (with --only: just those games)")
    args = parser.parse_args()

    with open(args.experiment) as f:
        configs = json.load(f)
    name = os.path.splitext(os.path.basename(args.experiment))[0]
    out_dir = os.path.abspath(args.out or os.path.join(HERE, "results", name))
    os.makedirs(out_dir, exist_ok=True)
    homes_dir = os.path.join(out_dir, "homes")
    only = set(filter(None, args.only.split(",")))

    kill_left_over(out_dir)

    todo = [c for c in configs if (not only or c["id"] in only)
            and (args.force or not has_final(os.path.join(out_dir, c["id"] + ".jsonl")))]
    unknown = only - {c["id"] for c in configs}
    if unknown:
        print("unknown game id: %s (the ids are the file names in results/%s without .jsonl, or the \"id\" entries of "
              "the experiment file)" % (", ".join(sorted(unknown)), name), flush=True)
        return 2
    print("%s: %d games, %d to run" % (name, len(configs), len(todo)), flush=True)

    running = []
    failures = 0
    done = 0

    # Ctrl+C, a closed window (SIGHUP) or SIGTERM stop the games of this run too: they run in sessions of their own
    # and would go on otherwise; a game that did not finish is played again from its start by the next run
    def stop(signum, frame):
        raise KeyboardInterrupt

    for sig in (signal.SIGTERM, signal.SIGHUP):
        signal.signal(sig, stop)

    try:
        failures, done = run_games(args, todo, running, out_dir, homes_dir)
    except KeyboardInterrupt:
        stop_running(running)
        try:
            os.remove(pid_file(out_dir))
        except OSError:
            pass
        print("%s stopped, %d games did not finish and are played again by the next run" % (name, len(running)),
              flush=True)
        return 130
    try:
        os.remove(pid_file(out_dir))
    except OSError:
        pass
    print("%s finished, %d failures" % (name, failures), flush=True)
    return 1 if failures else 0


def run_games(args, todo, running, out_dir, homes_dir):
    failures = 0
    done = 0
    while todo or running:
        # games of other run.py instances (or left over) count too: a game grows to 2-5 GB, three at once were killed
        # by the memory limit (OOM) of the machine
        while todo and len(running) < args.jobs and count_game_processes() < args.jobs:
            config = todo.pop(0)
            running.append(start_game(config, out_dir, args.binary, homes_dir))
            write_pids(out_dir, running)
        time.sleep(2)
        for game in list(running):
            code = game["proc"].poll()
            elapsed = time.time() - game["start"]
            timeout = game["timeout"] or max(args.min_timeout, 3.0 * game["turns"] * args.sec_per_turn)
            reason = None
            if code is None and elapsed > timeout:
                os.killpg(game["proc"].pid, signal.SIGKILL)
                game["proc"].wait()
                reason = "timeout after %d s" % elapsed
            elif code is not None:
                if code != 0:
                    reason = "exit code %s" % code
                elif not has_final(game["out"]):
                    reason = "no final record"
            else:
                continue
            running.remove(game)
            write_pids(out_dir, running)
            game["log"].close()
            done += 1
            # keep the game log (the "AI economy:" lines are the input of stalls.py), failed games too
            stdout = os.path.join(game["home"], "max-port", "stdout.txt")
            try:
                shutil.copyfile(stdout, os.path.join(out_dir, game["id"] + ".log"))
            except OSError:
                pass
            if reason:
                failures += 1
                console = os.path.join(game["home"], "console.txt")
                crash_dir = os.path.join(out_dir, "crashes")
                os.makedirs(crash_dir, exist_ok=True)
                for src, suffix in ((console, ".console.txt"), (stdout, ".stdout.txt")):
                    try:
                        shutil.copyfile(src, os.path.join(crash_dir, game["id"] + suffix))
                    except OSError:
                        pass
                entry = {"id": game["id"], "reason": reason, "seconds": int(elapsed),
                         "console": last_lines(console), "stdout": last_lines(stdout)}
                with open(os.path.join(out_dir, "failures.jsonl"), "a") as f:
                    f.write(json.dumps(entry) + "\n")
                print("FAILED %s: %s" % (game["id"], reason), flush=True)
            else:
                print("done %s in %d s (%d/%d)" % (game["id"], elapsed, done, done + len(todo) + len(running)),
                      flush=True)
                if not os.environ.get("AITEST_KEEP_HOMES"):
                    shutil.rmtree(game["home"], ignore_errors=True)
    return failures, done


if __name__ == "__main__":
    sys.exit(main())
