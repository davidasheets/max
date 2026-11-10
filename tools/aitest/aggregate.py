#!/usr/bin/env python3
"""Aggregates the metrics of the games of one or more experiment folders written by run.py.

usage: aggregate.py DIR [DIR ...] [--csv OUT.csv] [--md OUT.md] [--group label|slot]

CSV: one row per game, team and checkpoint turn (25, 50, 75, 100 and final).
Markdown: per label the mean and standard deviation of asset_value, capacity (raw+fuel+gold), mines, factories and
units_built at the checkpoints, the relative asset value (asset value divided by the mean of the game, 1.0 is an even
game), survival rate, mean rank by asset_value at the end, and a head-to-head table (share of the games in which the
row label ended with more assets than the column label).
"""
import argparse
import csv
import glob
import json
import math
import os
import statistics
import sys
from collections import defaultdict

CHECKPOINTS = [25, 50, 75, 100, "final"]
FIELDS = ["asset_value", "capacity", "mines", "factories", "units_built", "buildings", "units_combat", "surveyors",
          "stored_raw", "stored_fuel", "stored_gold", "casualties", "team_points", "research_levels", "eliminated"]


def load_game(jsonl_path):
    config_path = jsonl_path[:-len(".jsonl")] + ".json"
    config = {}
    if os.path.exists(config_path):
        with open(config_path) as f:
            config = json.load(f)
    rows = []
    with open(jsonl_path) as f:
        for line in f:
            line = line.strip()
            if line:
                try:
                    rows.append(json.loads(line))
                except ValueError:
                    pass
    if not any(r.get("final") for r in rows):
        return None
    return config, rows


def checkpoint_rows(rows):
    """{checkpoint: {team: row}}"""
    by_turn = defaultdict(dict)
    final = {}
    last_turn = {}
    for r in rows:
        r = dict(r)
        r["capacity"] = r["capacity_raw"] + r["capacity_fuel"] + r["capacity_gold"]
        if r.get("final"):
            final[r["team"]] = r
        else:
            by_turn[r["turn"]][r["team"]] = r
            last_turn[r["team"]] = r
    result = {}
    for cp in CHECKPOINTS:
        if cp == "final":
            result[cp] = final
        elif cp in by_turn:
            result[cp] = by_turn[cp]
    return result


def mean_sd(values):
    if not values:
        return None, None
    m = statistics.mean(values)
    sd = statistics.stdev(values) if len(values) > 1 else 0.0
    return m, sd


def fmt(m, sd, digits=0):
    if m is None:
        return "-"
    return ("%%.%df ± %%.%df" % (digits, digits)) % (m, sd)


def ranks(values):
    """rank 1 = highest value, ties share the mean rank"""
    order = sorted(values.items(), key=lambda kv: -kv[1])
    result = {}
    i = 0
    while i < len(order):
        j = i
        while j + 1 < len(order) and order[j + 1][1] == order[i][1]:
            j += 1
        for k in range(i, j + 1):
            result[order[k][0]] = (i + j) / 2 + 1
        i = j + 1
    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("dirs", nargs="+")
    parser.add_argument("--csv")
    parser.add_argument("--md")
    parser.add_argument("--group", default="label", choices=["label", "slot"])
    args = parser.parse_args()

    games = []
    for d in args.dirs:
        for path in sorted(glob.glob(os.path.join(d, "*.jsonl"))):
            if os.path.basename(path) == "failures.jsonl":
                continue
            loaded = load_game(path)
            if loaded:
                games.append((os.path.basename(path)[:-len(".jsonl")], loaded[0], checkpoint_rows(loaded[1])))

    if not games:
        print("no finished games", file=sys.stderr)
        return 1

    if args.csv:
        with open(args.csv, "w", newline="") as f:
            w = csv.writer(f)
            w.writerow(["game", "world", "seed", "teams", "slot", "label", "checkpoint", "rel_asset"] + FIELDS)
            for gid, config, cps in games:
                for cp, teams in cps.items():
                    total = sum(r["asset_value"] for r in teams.values()) or 1
                    for team, r in sorted(teams.items()):
                        rel = r["asset_value"] * len(teams) / total
                        w.writerow([gid, config.get("world", ""), config.get("seed", ""), len(config.get("teams", [])),
                                    team + 1, r["label"], cp, "%.3f" % rel] + [r[k] for k in FIELDS])

    # per label statistics
    stats = defaultdict(lambda: defaultdict(list))  # label -> (field, cp) -> values
    rel_assets = defaultdict(lambda: defaultdict(list))
    rank_list = defaultdict(list)
    survival = defaultdict(list)
    versus = defaultdict(lambda: defaultdict(list))  # a -> b -> list of 1/0.5/0
    for gid, config, cps in games:
        for cp, teams in cps.items():
            total = sum(r["asset_value"] for r in teams.values()) or 1
            for team, r in teams.items():
                key = r["label"] if args.group == "label" else "slot %d" % (team + 1)
                for field in FIELDS:
                    stats[key][(field, cp)].append(r[field])
                rel_assets[key][cp].append(r["asset_value"] * len(teams) / total)
        final = cps.get("final", {})
        if final:
            rk = ranks({t: r["asset_value"] for t, r in final.items()})
            for t, r in final.items():
                key = r["label"] if args.group == "label" else "slot %d" % (t + 1)
                rank_list[key].append((rk[t], len(final)))
                survival[key].append(1 - r["eliminated"])
            for a, ra in final.items():
                for b, rb in final.items():
                    if a != b and ra["label"] != rb["label"]:
                        win = 1.0 if ra["asset_value"] > rb["asset_value"] else (0.5 if ra["asset_value"] == rb["asset_value"] else 0.0)
                        versus[ra["label"]][rb["label"]].append(win)

    labels = sorted(stats)
    out = []
    out.append("%d finished games, grouped by %s.\n" % (len(games), args.group))
    out.append("### Relative asset value (1.00 = the mean of the game)\n")
    out.append("| %s | n | " % args.group + " | ".join("turn %s" % cp if cp != "final" else "final" for cp in CHECKPOINTS) + " |")
    out.append("|---|---|" + "---|" * len(CHECKPOINTS))
    for label in labels:
        n = len(rel_assets[label].get("final", []))
        cells = [fmt(*mean_sd(rel_assets[label].get(cp, [])), digits=2) for cp in CHECKPOINTS]
        out.append("| %s | %d | %s |" % (label, n, " | ".join(cells)))
    for field in ["asset_value", "capacity", "mines", "factories", "units_built"]:
        out.append("\n### %s (mean ± sd)\n" % field)
        out.append("| %s | " % args.group + " | ".join("turn %s" % cp if cp != "final" else "final" for cp in CHECKPOINTS) + " |")
        out.append("|---|" + "---|" * len(CHECKPOINTS))
        for label in labels:
            cells = [fmt(*mean_sd(stats[label].get((field, cp), [])), digits=1 if field in ("mines", "factories") else 0)
                     for cp in CHECKPOINTS]
            out.append("| %s | %s |" % (label, " | ".join(cells)))
    out.append("\n### Survival and rank at the end\n")
    out.append("| %s | team-games | survival | mean rank by asset_value | mean rank / teams |" % args.group)
    out.append("|---|---|---|---|---|")
    for label in labels:
        rk = rank_list[label]
        if not rk:
            continue
        mean_rank = statistics.mean(r for r, n in rk)
        mean_norm = statistics.mean((r - 1) / (n - 1) if n > 1 else 0 for r, n in rk)
        out.append("| %s | %d | %.0f%% | %.2f | %.2f |" % (label, len(rk), 100 * statistics.mean(survival[label]), mean_rank, mean_norm))
    if args.group == "label":
        vs_labels = sorted(versus)
        if len(vs_labels) > 1:
            out.append("\n### Head-to-head: share of games in which the row ended with more assets than the column (n)\n")
            out.append("| | " + " | ".join(vs_labels) + " |")
            out.append("|---|" + "---|" * len(vs_labels))
            for a in vs_labels:
                cells = []
                for b in vs_labels:
                    v = versus[a].get(b, [])
                    cells.append("%.0f%% (%d)" % (100 * statistics.mean(v), len(v)) if v else "-")
                out.append("| %s | %s |" % (a, " | ".join(cells)))
    text = "\n".join(out) + "\n"
    if args.md:
        with open(args.md, "w") as f:
            f.write(text)
    else:
        print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
