#!/usr/bin/env python3
"""Prints how far a test plan is: per experiment the games with a result of the current AI version, the games that
failed (in failures.jsonl and still without a result) and the games not played yet, and the totals.

usage: plan_status.py PLAN_FOLDER [FILTER]
"""
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import run  # noqa: E402  (result_version, read_ai_version)


def game_ids(spec_path):
    """the game ids of a spec, from the experiment file make_experiment.py writes (made again here, it is cheap)"""
    name = os.path.splitext(os.path.basename(spec_path))[0]
    out = os.path.join(HERE, "experiments", name + ".json")
    subprocess.run([sys.executable, os.path.join(HERE, "make_experiment.py"), spec_path, "--out", out],
                   check=True, stdout=subprocess.DEVNULL)
    with open(out) as f:
        return name, [game["id"] for game in json.load(f)]


def failed_ids(results_dir, version):
    """games that failed with this AI version (entries of older versions, or without one, do not count)"""
    ids = set()
    try:
        with open(os.path.join(results_dir, "failures.jsonl")) as f:
            for line in f:
                try:
                    entry = json.loads(line)
                    if entry.get("ai_version") == version:
                        ids.add(entry["id"])
                except (ValueError, KeyError, AttributeError):
                    pass
    except OSError:
        pass
    return ids


def main():
    plan = sys.argv[1]
    pattern = sys.argv[2] if len(sys.argv) > 2 else ""
    version = run.read_ai_version()
    totals = [0, 0, 0, 0]

    print("%-32s %7s %9s %7s %12s" % ("experiment", "games", "finished", "failed", "not played"))
    for spec in sorted(os.listdir(plan)):
        if not spec.endswith(".json") or pattern not in spec:
            continue
        name, ids = game_ids(os.path.join(plan, spec))
        results = os.path.join(HERE, "results", name)
        failed_before = failed_ids(results, version)
        finished = failed = 0
        for gid in ids:
            if run.result_version(os.path.join(results, gid + ".jsonl")) == version:
                finished += 1
            elif gid in failed_before:
                failed += 1
        missing = len(ids) - finished - failed
        print("%-32s %7d %9d %7d %12d" % (name, len(ids), finished, failed, missing))
        for i, value in enumerate((len(ids), finished, failed, missing)):
            totals[i] += value

    print("%-32s %7d %9d %7d %12d" % ("total", *totals))
    if totals[2]:
        print("%d games failed (crash or timeout, see results/<experiment>/failures.jsonl); the next run plays them "
              "again" % totals[2])


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("(counting stopped)")
        sys.exit(130)
