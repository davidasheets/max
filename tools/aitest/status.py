"""Status display and status log of the test-game runs (roadmap item 211), used by run.py.

Console:
- in a terminal (stdout is a TTY, or AITEST_TTY=1 when a parent script copies the output of run.py to a terminal, as
  evolve.py does) a block at the bottom of the screen is redrawn in place every REFRESH seconds (AITEST_REFRESH, 30):
  games expected / done / running / failed / waiting, then a line for each running game with its last turn, the
  seconds of that turn and in all; the "done" and "FAILED" lines of games that end are written above the block;
- otherwise (a pipe or a file) only the lines of games that end, and every PROGRESS seconds (AITEST_PROGRESS, 300) the
  same block as plain lines.
The escape sequences are the ANSI ones (cursor up, erase to the end of the screen) that the Windows Terminal and the
WSL consoles understand; AITEST_TTY=0 switches the block off.

Log: every line of the console (without escape sequences) and the block every PROGRESS seconds go with the time to a
plain log file that `tail -f` can follow: AITEST_STATUS_LOG, else DIR/status.log of the run. train_commander.py and
evolve.py point AITEST_STATUS_LOG to one file for the whole training.
"""
import os
import shutil
import sys
import time

ERASE = "\x1b[J"


def format_duration(seconds):
    """1h23m, 12m, 45s"""
    seconds = max(0, int(seconds))
    if seconds >= 3600:
        return "%dh%02dm" % (seconds // 3600, seconds % 3600 // 60)
    if seconds >= 60:
        return "%dm" % (seconds // 60)
    return "%ds" % seconds


def format_finish(seconds):
    """the clock time a span from now ends: 14:05, or Wed 14:05 when it is not today"""
    end = time.time() + max(0, seconds)
    if time.strftime("%Y%m%d", time.localtime(end)) == time.strftime("%Y%m%d"):
        return time.strftime("%H:%M", time.localtime(end))
    return time.strftime("%a %H:%M", time.localtime(end))


def format_eta(seconds):
    """time left and finish time, e.g. 1h23m left, done ~14:05"""
    return "%s left, done ~%s" % (format_duration(seconds), format_finish(seconds))


def after_seconds(run_total, sec_per_turn=None, jobs=1):
    """the time a parent script (train_commander.py, evolve.py, run_plan.sh) expects after this run, from its
    environment: AITEST_AFTER_SECONDS (known seconds) plus AITEST_AFTER_RUNS runs as long as this one (run_total
    seconds) plus AITEST_AFTER_TURNS weighted game turns at sec_per_turn across jobs; None when none is set"""
    known = env_float("AITEST_AFTER_SECONDS", -1.0)
    runs = env_float("AITEST_AFTER_RUNS", -1.0)
    turns = env_float("AITEST_AFTER_TURNS", -1.0)
    if known < 0 and runs < 0 and turns < 0:
        return None
    total = max(0.0, known) + max(0.0, runs) * max(0.0, run_total or 0.0)
    if turns >= 0 and sec_per_turn is not None:
        total += max(0.0, turns) * sec_per_turn / max(1, jobs)
    return total


def cursor_up(lines):
    return "\x1b[%dA" % lines if lines > 0 else ""


def env_float(name, default):
    try:
        return float(os.environ.get(name) or default)
    except ValueError:
        return default


class Status:
    def __init__(self, name, log_path, progress=300.0, refresh=30.0, stuck=300.0, out=None):
        self.name = name
        self.out = out or sys.stdout
        tty = os.environ.get("AITEST_TTY")
        self.live = (tty == "1") or (tty is None and hasattr(self.out, "isatty") and self.out.isatty())
        self.progress = progress
        self.refresh = refresh
        self.stuck = stuck
        self.block_lines = 0
        self.last_refresh = 0.0
        self.last_progress = time.time()
        self.log = None
        if log_path:
            try:
                os.makedirs(os.path.dirname(os.path.abspath(log_path)), exist_ok=True)
                self.log = open(log_path, "a", buffering=1)
            except OSError as error:
                print("aitest: cannot open the status log %s: %s" % (log_path, error), file=sys.stderr, flush=True)

    # -- plain lines -------------------------------------------------------------------------------------------------

    def write_log(self, text):
        if self.log:
            stamp = time.strftime("%Y-%m-%d %H:%M:%S")
            for line in text.splitlines():
                self.log.write("%s %s\n" % (stamp, line))

    def line(self, text):
        """a line of an event (a game ended or failed, the run started or stopped): above the block, and in the log"""
        if self.live and self.block_lines:
            self.out.write(cursor_up(self.block_lines) + ERASE)
            self.block_lines = 0
        self.out.write(text + "\n")
        self.out.flush()
        self.write_log(text)
        if self.live:
            self.last_refresh = 0.0  # the block is drawn again at the next tick

    # -- the block ---------------------------------------------------------------------------------------------------

    def block(self, games, expected, done, failed, waiting, eta=""):
        """the lines of the block; games are dicts with id, turn (or None), turns, seconds (in the turn), total; eta
        is the estimate line of the run (run.py) or empty"""
        short = lambda gid: gid[len(self.name) + 1:] if gid.startswith(self.name + "_") else gid
        lines = ["[%s] %s: %d expected, %d done, %d running, %d failed, %d waiting" % (
            time.strftime("%H:%M:%S"), self.name, expected, done, len(games), failed, waiting)]
        if eta:
            lines.append("    " + eta)
        for game in sorted(games, key=lambda g: -g["seconds"]):
            where = "turn %3d of %d" % (game["turn"], game["turns"]) if game["turn"] is not None else "starting"
            mark = "  STUCK?" if game["seconds"] >= self.stuck else ""
            lines.append("    %-34s %-16s %5d s in this turn, %5d s in all%s" % (
                short(game["id"]), where, game["seconds"], game["total"], mark))
        return lines

    def tick(self, games_fn, expected, done, failed, waiting, force=False, eta_fn=None):
        """called often; draws the block when it is due. games_fn() gives the running games (it reads their files,
        so it is called only when something is drawn), eta_fn() the estimate line"""
        now = time.time()
        progress_due = self.progress > 0 and now - self.last_progress >= self.progress
        refresh_due = self.live and (force or now - self.last_refresh >= self.refresh)
        if not progress_due and not refresh_due:
            return
        lines = self.block(games_fn(), expected, done, failed, waiting, eta_fn() if eta_fn else "")
        if progress_due:
            self.last_progress = now
            self.write_log("\n".join(lines))
        if self.live:
            try:
                width = os.get_terminal_size(self.out.fileno()).columns
            except (OSError, ValueError, AttributeError):
                # a pipe to a parent script: its terminal width comes in COLUMNS (evolve.py sets it)
                width = shutil.get_terminal_size((120, 24)).columns
            shown = [line[:width - 1] if width > 1 else line for line in lines]
            self.out.write(cursor_up(self.block_lines) + ERASE + "\n".join(shown) + "\n")
            self.out.flush()
            self.block_lines = len(shown)
            self.last_refresh = now
        elif progress_due:
            self.out.write("\n".join(lines) + "\n")
            self.out.flush()

    def close(self):
        """the block stays on the screen as the last state; the log is closed"""
        if self.log:
            self.log.close()
            self.log = None
