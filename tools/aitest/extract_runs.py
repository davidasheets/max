#!/usr/bin/env python3
"""Extract of finished test runs: the records that the reports and the searches read, in one compressed file per run,
so that the run folder (1-1.2 MB a game, mostly a metrics line per team and turn, and the game log) can be deleted.

usage: extract_runs.py RUN_DIR [RUN_DIR ...] [--out-dir DIR] [--checkpoints 25,50,...] [--verify N] [--max-seconds S]

For each run folder it writes DIR/NAME.jsonl.gz (DIR is results/extracts by default) with, per game:
  {"game": ID, "settings": {...}}      the game's settings (ID.json), when present
  {"game": ID, ...config record}       the config lines of every team
  {"game": ID, ...metrics record}      the metrics lines at the checkpoint turns (default 25, 50, 75, 100, 150, 200,
                                       250, 300) and the final lines
and once per run {"run": NAME, "files": {name: text}} with the small files of the folder (the spec, reports).

The games are written in parts of 1000 (DIR/NAME.partNNN.gz) that are joined into the extract when all are there, so
with --max-seconds S a long extraction stops after about S seconds and the next call goes on from the parts it has.

--verify N re-reads N games of every run (spread over the run) from the original files and checks that their config,
checkpoint and final records equal those of the extract; the exit status is 1 when one differs. A run whose extract
exists and is newer than every game file is skipped (use --force to write it again). With --delete-verified a run folder
whose extract passed --verify is deleted.

iter_games(path) gives (game id, settings, {team: config}, [rows], {team: final}) of an extract, for the readers
(evolve.py, random_ai.py).
"""
import argparse
import glob
import gzip
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RESULTS = os.path.join(HERE, "results")
CHECKPOINTS = [25, 50, 75, 100, 150, 200, 250, 300]
SMALL_FILES = (".md", ".csv", ".txt")


def game_files(run_dir):
    return [p for p in sorted(glob.glob(os.path.join(run_dir, "*.jsonl"))) if not p.endswith("failures.jsonl")]


def read_game(path, checkpoints):
    """(settings, [records]) of one game: config lines, checkpoint lines and final lines, in file order"""
    records = []
    with open(path, "rb") as f:
        for raw in f:
            line = raw.decode("utf-8", errors="replace").strip()
            if not line:
                continue
            try:
                record = json.loads(line)
            except ValueError:
                continue
            if not isinstance(record, dict):
                continue
            if record.get("config") or record.get("final") or (
                    "turn" in record and "commander" not in record and record.get("turn") in checkpoints):
                records.append(record)
    settings = None
    config_path = path[:-len(".jsonl")] + ".json"
    if os.path.isfile(config_path):
        try:
            with open(config_path) as f:
                settings = json.load(f)
        except (OSError, ValueError):
            settings = None
    return settings, records


PART = 1000


def extract(run_dir, out_dir, checkpoints, force, deadline=None):
    """(extract path, games); the path is None when the time ran out before every part was written"""
    import time
    name = os.path.basename(os.path.normpath(run_dir))
    out = os.path.join(out_dir, name + ".jsonl.gz")
    games = game_files(run_dir)
    if not force and os.path.isfile(out) and games and os.path.getmtime(out) > max(os.path.getmtime(g) for g in games):
        print("%s: extract exists, skipped" % name, flush=True)
        return out, len(games)
    os.makedirs(out_dir, exist_ok=True)
    parts = [os.path.join(out_dir, "%s.part%03d.gz" % (name, k)) for k in range((len(games) + PART - 1) // PART)]
    if force:
        for part in parts:
            if os.path.isfile(part):
                os.remove(part)
    small = {}
    for path in sorted(glob.glob(os.path.join(run_dir, "*"))):
        base = os.path.basename(path)
        if os.path.isfile(path) and (base.endswith(SMALL_FILES) or base.endswith("_spec.json") or
                                     base == "failures.jsonl") and os.path.getsize(path) < 4 * 1024 * 1024:
            with open(path, encoding="utf-8", errors="replace") as f:
                small[base] = f.read()
    for k, part in enumerate(parts):
        if os.path.isfile(part):
            continue
        if deadline is not None and time.time() > deadline:
            print("%s: %d of %d parts written, run again to go on" % (name, k, len(parts)), flush=True)
            return None, len(games)
        tmp = part + ".tmp"
        with gzip.open(tmp, "wt", encoding="utf-8") as f:
            for path in games[k * PART:(k + 1) * PART]:
                gid = os.path.basename(path)[:-len(".jsonl")]
                settings, records = read_game(path, checkpoints)
                if settings is not None:
                    f.write(json.dumps({"game": gid, "settings": settings}) + "\n")
                for record in records:
                    f.write(json.dumps(dict(record, game=gid)) + "\n")
        os.replace(tmp, part)
        print("%s: %d of %d games" % (name, min(len(games), (k + 1) * PART), len(games)), flush=True)
    # a gzip file may hold several members one after the other: the header and the parts are joined as they are
    tmp = out + ".tmp"
    with open(tmp, "wb") as f:
        f.write(gzip.compress((json.dumps({"run": name, "checkpoints": checkpoints, "games": len(games),
                                           "files": small}) + "\n").encode("utf-8")))
        for part in parts:
            with open(part, "rb") as g:
                f.write(g.read())
    os.replace(tmp, out)
    for part in parts:
        os.remove(part)
    print("%s: %d games -> %s (%.1f MB)" % (name, len(games), out, os.path.getsize(out) / 1e6), flush=True)
    return out, len(games)


def iter_games(path):
    """(game id, settings, {team: config}, [rows], {team: final}) of every game of an extract, in file order"""
    current = None
    with gzip.open(path, "rt", encoding="utf-8") as f:
        for line in f:
            record = json.loads(line)
            gid = record.get("game")
            if gid is None:
                continue
            if current is None or current[0] != gid:
                if current is not None:
                    yield current
                current = (gid, None, {}, [], {})
            if "settings" in record and len(record) == 2:
                current = (gid, record["settings"], current[2], current[3], current[4])
                continue
            record = {k: v for k, v in record.items() if k != "game"}
            if record.get("config"):
                current[2][record["team"]] = record
            elif record.get("final"):
                current[4][record["team"]] = record
            else:
                current[3].append(record)
    if current is not None:
        yield current


def run_info(path):
    """the first line of an extract: run name, checkpoints, games and the small files"""
    with gzip.open(path, "rt", encoding="utf-8") as f:
        return json.loads(f.readline())


def verify(run_dir, out, count, checkpoints):
    games = game_files(run_dir)
    if not games:
        return True
    step = max(1, len(games) // max(1, count))
    picked = {os.path.basename(p)[:-len(".jsonl")]: p for p in games[::step][:count]}
    found = {}
    for gid, settings, config, rows, final in iter_games(out):
        if gid in picked:
            found[gid] = (settings, config, rows, final)
    ok = len(found) == len(picked) and len(list(iter_games(out))) <= len(games)
    for gid, path in picked.items():
        settings, records = read_game(path, checkpoints)
        config = {r["team"]: r for r in records if r.get("config")}
        final = {r["team"]: r for r in records if r.get("final")}
        rows = [r for r in records if not r.get("config") and not r.get("final")]
        if gid not in found or found[gid] != (settings, config, rows, final):
            print("  %s differs from its extract" % gid)
            ok = False
    print("%s: verified %d games: %s" % (os.path.basename(os.path.normpath(run_dir)), len(picked),
                                          "same" if ok else "DIFFERENT"), flush=True)
    return ok


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("runs", nargs="+")
    parser.add_argument("--out-dir", default=os.path.join(RESULTS, "extracts"))
    parser.add_argument("--checkpoints", default=",".join(str(c) for c in CHECKPOINTS))
    parser.add_argument("--verify", type=int, default=0, help="games per run to check against the originals")
    parser.add_argument("--force", action="store_true")
    parser.add_argument("--max-seconds", type=float, default=0, help="stop after about this long, go on next time")
    parser.add_argument("--delete-verified", action="store_true",
                        help="delete a run folder once its extract passed --verify")
    args = parser.parse_args()
    checkpoints = [int(c) for c in args.checkpoints.split(",") if c]
    import time
    deadline = time.time() + args.max_seconds if args.max_seconds > 0 else None
    ok = True
    for run_dir in args.runs:
        if not os.path.isdir(run_dir):
            print("%s: not a folder, skipped" % run_dir)
            continue
        out, _ = extract(run_dir, args.out_dir, checkpoints, args.force, deadline)
        if out is None:
            return 2
        if args.verify:
            same = verify(run_dir, out, args.verify, checkpoints)
            ok = same and ok
            if same and args.delete_verified:
                import shutil
                shutil.rmtree(run_dir)
                print("%s: deleted, its extract is %s" % (run_dir, out), flush=True)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
