#!/usr/bin/env python3
"""Prints how far a test plan is: per experiment the games with a result of the current AI version, the games that
failed (in failures.jsonl and still without a result) and the games not played yet, and the totals.

usage: plan_status.py PLAN_FOLDER [FILTER]
"""
import glob
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import run  # noqa: E402  (result_version, read_ai_version, game_work_turns)


def game_configs(spec_path):
    """the game configs of a spec, from the experiment file make_experiment.py writes (made again here, it is cheap)"""
    name = os.path.splitext(os.path.basename(spec_path))[0]
    out = os.path.join(HERE, "experiments", name + ".json")
    subprocess.run([sys.executable, os.path.join(HERE, "make_experiment.py"), spec_path, "--out", out],
                   check=True, stdout=subprocess.DEVNULL)
    with open(out) as f:
        return name, json.load(f)


def game_ids(spec_path):
    """the game ids of a spec, from the experiment file make_experiment.py writes"""
    name, configs = game_configs(spec_path)
    return name, [game["id"] for game in configs]


def remaining_turns_after(plan, pattern, current_name):
    """total unplayed weighted game turns across all matching specs strictly after current_name"""
    version = run.read_ai_version()
    total_turns = 0.0
    seen_current = False
    for spec in sorted(os.listdir(plan)):
        if not spec.endswith(".json"):
            continue
        spec_name = os.path.splitext(spec)[0]
        if pattern not in spec_name:
            continue
        if not seen_current:
            if spec_name == current_name:
                seen_current = True
            continue
        spec_path = os.path.join(plan, spec)
        with open(spec_path) as f:
            spec_data = json.load(f)
        if "roundtrip" in spec_data:
            total = int(spec_data["roundtrip"].get("games", 0))
            done = sum(1 for _ in glob.glob(os.path.join(HERE, "results", spec_name, "*", "result.json")))
            total_turns += max(0, total - done) * 2.0 * run.game_work_turns(
                spec_data.get("turns", 100), spec_data.get("teams", 4))
            continue
        name, configs = game_configs(spec_path)
        results = os.path.join(HERE, "results", name)
        for cfg in configs:
            if run.result_version(os.path.join(results, cfg["id"] + ".jsonl")) != version:
                total_turns += run.game_work_turns(cfg.get("turns", 100), len(cfg.get("teams") or []) or 4)
    return total_turns


def failed_ids(results_dir, version):
    """games that failed with this AI version (entries of older versions, or without one, do not count): id -> the
    last failure entry of the game"""
    ids = {}
    try:
        with open(os.path.join(results_dir, "failures.jsonl")) as f:
            for line in f:
                try:
                    entry = json.loads(line)
                    if entry.get("ai_version") == version:
                        ids[entry["id"]] = entry
                except (ValueError, KeyError, AttributeError):
                    pass
    except OSError:
        pass
    return ids


SIGNALS = {-4: "SIGILL", -6: "SIGABRT", -7: "SIGBUS", -8: "SIGFPE", -9: "SIGKILL", -11: "SIGSEGV"}


def failure_kind(reason):
    """timeout, crash or other, and the detail, from the reason run.py wrote"""
    if reason.startswith("timeout"):
        return "timeout", reason
    if reason.startswith("exit code"):
        try:
            code = int(reason.split()[-1])
        except ValueError:
            return "other", reason
        if code < 0:
            return "crash", "%s (%s)" % (reason, SIGNALS.get(code, "signal %d" % -code))
        return "crash", reason
    return "other", reason


def main():
    if len(sys.argv) >= 5 and sys.argv[1] == "--after-turns":
        print("%.1f" % remaining_turns_after(sys.argv[2], sys.argv[3], sys.argv[4]))
        return
    plan = sys.argv[1]
    pattern = sys.argv[2] if len(sys.argv) > 2 else ""
    version = run.read_ai_version()
    totals = [0, 0, 0, 0]
    failed_games = []

    print("%-32s %7s %9s %7s %12s" % ("experiment", "games", "finished", "failed", "not played"))
    for spec in sorted(os.listdir(plan)):
        if not spec.endswith(".json") or pattern not in spec:
            continue
        with open(os.path.join(plan, spec)) as f:
            if "roundtrip" in json.load(f):
                # round trips: one result.json per pair (roundtrip_plan.py)
                name = os.path.splitext(spec)[0]
                done = sum(1 for _ in __import__("glob").glob(os.path.join(HERE, "results", name, "*", "result.json")))
                print("%-32s %7s %9d %7s %12s   (round trip pairs)" % (name, "", done, "", ""))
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
                failed_games.append(failed_before[gid])
        missing = len(ids) - finished - failed
        print("%-32s %7d %9d %7d %12d" % (name, len(ids), finished, failed, missing))
        for i, value in enumerate((len(ids), finished, failed, missing)):
            totals[i] += value

    print("%-32s %7d %9d %7d %12d" % ("total", *totals))
    if totals[2]:
        print()
        print("failed games (%d; details and the last log lines in results/<experiment>/failures.jsonl and "
              "results/<experiment>/crashes/; the next run plays them again):" % totals[2])
        width = max(len(entry["id"]) for entry in failed_games)
        for entry in failed_games:
            kind, detail = failure_kind(str(entry.get("reason", "")))
            print("  %-*s  %-7s  %s" % (width, entry["id"], kind, detail))


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("(counting stopped)")
        sys.exit(130)
