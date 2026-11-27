#!/usr/bin/env python3
"""Save and load round trips of many games, for a test plan (run_plan.sh calls it for a spec with "roundtrip").

usage: roundtrip_plan.py SPEC.json [JOBS] [--binary BIN]

The spec is an ordinary spec (maps, seeds, arms, game) plus "roundtrip": {"games": 40, "save_turn": 50}. Of the games of
its experiment, "games" of them (spread evenly) are each played twice by roundtrip.py: A saves at save_turn and plays
on, B loads that save and plays the rest. Pairs that have a result are skipped, so a stopped run goes on where it
stopped. Results: tools/aitest/results/NAME/<game>/ (both games, their state dumps) and the summary
tools/aitest/results/NAME/roundtrip-report.md: games whose state after the load differs (something the save does not
keep), and how close the loaded games end (the final asset values of A and B).
"""
import argparse
import concurrent.futures
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("spec")
    parser.add_argument("jobs", nargs="?", default="")
    parser.add_argument("--binary", default=os.path.join(ROOT, "build", "linux-x64-release", "max-port"))
    args = parser.parse_args()

    spec = json.load(open(args.spec))
    name = spec.get("name") or os.path.splitext(os.path.basename(args.spec))[0]
    options = spec.get("roundtrip", {})
    out_dir = os.path.join(HERE, "results", name)
    os.makedirs(out_dir, exist_ok=True)

    experiment = os.path.join(HERE, "experiments", name + ".json")
    subprocess.run([sys.executable, os.path.join(HERE, "make_experiment.py"), args.spec, "--out", experiment],
                   check=True, stdout=subprocess.DEVNULL)
    games = json.load(open(experiment))
    count = min(int(options.get("games", 40)), len(games))
    step = len(games) / count
    chosen = [games[int(i * step)]["id"] for i in range(count)]
    jobs = int(args.jobs) if args.jobs and args.jobs != "0" else max(1, (os.cpu_count() or 4) - 2)

    env = dict(os.environ)
    env.setdefault("AITEST_RUN_ROOT", os.path.join(ROOT, "localtest", "run"))

    def play(game_id):
        game_out = os.path.join(out_dir, game_id)
        if os.path.exists(os.path.join(game_out, "result.json")):
            return game_id, "skipped"
        command = [sys.executable, os.path.join(HERE, "roundtrip.py"), "--experiment", experiment, game_id,
                   "--binary", args.binary, "--out", game_out]
        if options.get("save_turn"):
            command += ["--save-turn", str(options["save_turn"])]
        result = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        with open(os.path.join(out_dir, game_id + ".log"), "w") as f:
            f.write(result.stdout)
        return game_id, "done" if os.path.exists(os.path.join(game_out, "result.json")) else "failed"

    print("%s: %d round trips, %d at once" % (name, count, jobs), flush=True)
    failed = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        for game_id, status in pool.map(play, chosen):
            print("  %s %s" % (status, game_id), flush=True)
            if status == "failed":
                failed.append(game_id)

    write_report(name, out_dir, chosen, failed)
    sys.exit(1 if failed else 0)


def write_report(name, out_dir, chosen, failed):
    lines = ["# %s: save and load round trips" % name, ""]
    same = differ = 0
    gaps = []
    rows = []
    for game_id in chosen:
        path = os.path.join(out_dir, game_id, "result.json")
        if not os.path.exists(path):
            continue
        r = json.load(open(path))
        if r["state_differences"]:
            differ += 1
        else:
            same += 1
        a, b = r.get("assets_a", {}), r.get("assets_b", {})
        total_a = sum(v or 0 for v in a.values()) or 1
        gap = sum(abs((a.get(t) or 0) - (b.get(t) or 0)) for t in a) / total_a
        gaps.append(gap)
        rows.append("| %s | %s | %s | %.1f%% |" % (game_id, "same" if not r["state_differences"] else
                                                   "%d differences" % len(r["state_differences"]),
                                                   r["first_play_difference"][0] if r["first_play_difference"] else "-",
                                                   100 * gap))
    lines.append("%d round trips: state after the load the same in %d, different in %d; %d failed to run%s." % (
        same + differ + len(failed), same, differ, len(failed), (" (" + ", ".join(failed) + ")") if failed else ""))
    if gaps:
        lines.append("Final assets of the loaded game against the game that was not loaded: mean difference %.1f%%, "
                     "largest %.1f%%." % (100 * sum(gaps) / len(gaps), 100 * max(gaps)))
    lines += ["", "| game | state after the load | first turn that differs | final assets differ by |", "|---|---|---|---|"]
    lines += rows
    with open(os.path.join(out_dir, "roundtrip-report.md"), "w") as f:
        f.write("\n".join(lines) + "\n")
    print("report: %s" % os.path.join(out_dir, "roundtrip-report.md"))


if __name__ == "__main__":
    main()
