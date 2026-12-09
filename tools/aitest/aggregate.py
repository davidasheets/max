#!/usr/bin/env python3
"""Aggregates the metrics of the games of one or more experiment folders written by run.py.

usage: aggregate.py DIR [DIR ...] [--csv OUT.csv] [--md OUT.md] [--group label|slot]
                    [--checkpoints 21,42,78,100,150,200,250] [--base LABEL] [--world TEXT] [--reference] [--games REGEX] [--exclude REGEX]

CSV: one row per game, team and checkpoint turn (25, 50, 75, 100 and final).
Markdown: per label the mean and standard deviation of asset_value, capacity (raw+fuel+gold), mines, factories and
units_built at the checkpoints, the relative asset value (asset value divided by the mean of the game, 1.0 is an even
game), survival rate, mean rank by asset_value at the end, and a head-to-head table (share of the games in which the
row label ended with more assets than the column label).

Combat section: kills, kills_value, losses_value, damage_dealt and territory at the checkpoints, the mean first attack
and first hit turn, and the value exchange ratio per label. Result files of older builds lack these keys (read as 0).

Attacks and sieges (item 217): per label the sums at the end of attacks started, the shares that reached their zone,
won (targets gone), merged into another attack and were dropped, the attack turns and the share of them without damage
dealt (a front that stands still), enemy turrets destroyed by artillery / missile / air / direct fire, other enemy
buildings destroyed and the mean damage dealt to buildings.

Vision (item 232): per label and checkpoint the share of the map seen (ever and in the last 10 turns), the share of the
enemy buildings and mobile units that the team's records hold, the stale records, and the damage taken from unseen
attackers (sum to the checkpoint). Result files of builds before item 232 lack these keys and are left out.

Growth tables (batch SG-T): per label the mean and spread of mines, mined_raw, capacity, factories, units_combat,
turrets and the relative asset value at each checkpoint (--checkpoints, "final" is always added). With --base LABEL the
paired difference to the team of that label in the same (map, seed, team slot) cell is given for every other label
(games of all folders given are searched for the base). --reference prints David's mine counts (112 map: 7 at turn 21,
14 at turn 42; LARGE_GREEN: 28 at turn 78, 84 at 122, 171 at 172) as rows of the mines table. --world keeps only
games whose world contains the text.
"""
import argparse
import csv
import glob
import json
import math
import os
import re
import statistics
import sys

import resultversion
from collections import defaultdict

CHECKPOINTS = [25, 50, 75, 100, "final"]
FIELDS = ["asset_value", "capacity", "mines", "factories", "units_built", "buildings", "units_combat", "surveyors",
          "stored_raw", "stored_fuel", "stored_gold", "casualties", "team_points", "research_levels", "eliminated",
          "turrets", "mined_raw", "mined_fuel", "mined_gold", "storage_raw", "mines_waiting", "mines_building",
          "constructors", "engineers", "builders_idle", "ecospheres", "turns_left", "power_short", "turn_ms",
          "kills", "kills_value", "losses_value", "damage_dealt", "first_attack_turn", "first_hit_turn", "territory",
          "mines_lost", "builders_lost", "builders_lost_far", "builders_lost_working", "builders_lost_seen", "builders_lost_to_turrets",
          "builders_lost_to_air", "builders_lost_constructors", "builders_lost_distance_sum",
          "turrets_destroyed", "turrets_by_artillery", "turrets_by_missile", "turrets_by_air", "turrets_by_direct",
          "buildings_destroyed", "building_damage", "attacks_started", "attacks_reached", "attacks_won",
          "attacks_merged", "attacks_dropped", "attack_turns", "attack_idle_turns",
          "map_seen_pct", "map_seen_recent_pct", "enemy_true_buildings", "enemy_true_mobile", "enemy_known_buildings",
          "enemy_known_mobile", "enemy_visible", "enemy_stale", "enemy_areas", "records_forgotten", "records_disproved",
          "damage_from_unseen", "hits_from_unseen", "scouts", "awacs", "watchers",
          "watch_searches", "watch_no_base", "watch_all_covered", "watch_no_post_unsafe", "watch_no_post_access",
          "watch_found", "watch_moves", "watch_blocked", "watch_retreats", "watch_stayed", "watch_left_post", "watch_risky", "watch_skipped_unreachable", "watch_cancelled",
          "scout_losses", "scouts_explore", "scouts_attack", "scouts_repair", "scouts_escort", "scouts_other", "scouts_none",
          "explore_requests", "explore_added", "explore_taken", "explore_released"]
# the arrays of the metrics lines, written as one field per entry
ARRAYS = {"turrets_destroyed_by": ["turrets_by_artillery", "turrets_by_missile", "turrets_by_air", "turrets_by_direct"],
          "watch_counts": ["watch_searches", "watch_no_base", "watch_all_covered", "watch_no_post_unsafe",
                           "watch_no_post_access", "watch_found", "watch_moves", "watch_blocked", "watch_retreats",
                           "watch_stayed", "watch_left_post", "watch_risky", "watch_skipped_unreachable", "watch_cancelled"],
          "scout_tasks": ["scouts_explore", "scouts_attack", "scouts_repair", "scouts_escort", "scouts_other", "scouts_none"],
          "explore_counts": ["explore_requests", "explore_added", "explore_taken", "explore_released"],
          "attacks": ["attacks_started", "attacks_reached", "attacks_won", "attacks_merged", "attacks_dropped"]}
COMBAT = ["kills", "kills_value", "losses_value", "damage_dealt", "territory", "mines_lost", "builders_lost",
          "builders_lost_far", "builders_lost_seen", "builders_lost_to_turrets"]
# David's mine counts on Rich resources: (map kind, turn) -> mines
REFERENCE = {"112 map (NORMAL_GREEN)": {21: 7, 42: 14}, "LARGE_GREEN": {78: 28, 122: 84, 172: 171}}
GROWTH = ["mines", "mined_raw", "capacity", "factories", "units_combat", "turrets"]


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
                    row = json.loads(line)
                except ValueError:
                    continue
                # the config lines of Part A1 and the commander trace lines hold no metrics
                if not row.get("config") and not row.get("commander"):
                    rows.append(row)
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
        r["turrets"] = r["turrets_gun"] + r["turrets_aa"] + r["turrets_missile"] + r["turrets_artillery"]
        for key, names in ARRAYS.items():
            for name, value in zip(names, r.get(key) or []):
                r[name] = value
        for key in FIELDS:  # games of older builds lack the new fields
            r.setdefault(key, 0)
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



def vision_table(stats, labels, out, group):
    """item 232: how much of the map a team sees and how many of its enemies its records hold"""
    if not any(stats[label].get(("map_seen_pct", "final")) for label in labels):
        return
    out.append("\n### Vision (item 232; known = share of the existing enemy units the records hold)\n")
    out.append("| %s | checkpoint | map seen | seen last 10 turns | known buildings | known mobile | stale records | "
               "damage from unseen | watchers |" % group)
    out.append("|---|---|---|---|---|---|---|---|---|")

    def mean(label, field, cp):
        values = stats[label].get((field, cp), [])
        return statistics.mean(values) if values else 0.0

    def share(label, known, true, cp):
        t = sum(stats[label].get((true, cp), []))
        return "%.0f%%" % (100.0 * sum(stats[label].get((known, cp), [])) / t) if t else "-"

    for label in labels:
        if not stats[label].get(("map_seen_pct", "final")):
            continue
        for cp in CHECKPOINTS:
            if not stats[label].get(("map_seen_pct", cp)):
                continue
            out.append("| %s | %s | %.0f%% | %.0f%% | %s | %s | %.1f | %.0f | %.1f |" % (
                label, cp, mean(label, "map_seen_pct", cp), mean(label, "map_seen_recent_pct", cp),
                share(label, "enemy_known_buildings", "enemy_true_buildings", cp),
                share(label, "enemy_known_mobile", "enemy_true_mobile", cp), mean(label, "enemy_stale", cp),
                mean(label, "damage_from_unseen", cp), mean(label, "watchers", cp)))

    # step 4: where the scouts and AWACs went (means per team-game)
    out.append("\n### Scouts and AWACs (item 232; explore task counts and losses at the end, task shares at the checkpoints)\n")
    out.append("| %s | requests | added | taken | released | lost | checkpoint | scouts+AWACs | explore | attack | "
               "repair/home | escort | other | none |" % group)
    out.append("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    kinds = ["scouts_explore", "scouts_attack", "scouts_repair", "scouts_escort", "scouts_other", "scouts_none"]
    for label in labels:
        if not stats[label].get(("explore_requests", "final")) and not stats[label].get(("scouts_explore", "final")):
            continue
        for cp in [c for c in CHECKPOINTS if c in (50, 100, "final")]:
            if not stats[label].get(("scouts", cp)):
                continue
            total = sum(mean(label, k, cp) for k in kinds)
            out.append("| %s | %.1f | %.1f | %.1f | %.1f | %.1f | %s | %.1f | %s |" % (
                label, mean(label, "explore_requests", "final"), mean(label, "explore_added", "final"),
                mean(label, "explore_taken", "final"), mean(label, "explore_released", "final"),
                mean(label, "scout_losses", "final"), cp, total,
                " | ".join(("%.0f%%" % (100.0 * mean(label, k, cp) / total)) if total else "-" for k in kinds)))

    # step 4: what the watchers did (sums at the end over the team-games of the label)
    watching = [label for label in labels if stats[label].get(("watch_searches", "final"))]
    if watching:
        names = ARRAYS["watch_counts"]
        out.append("\n### Watching enemy bases (item 232; sums at the end over the team-games)\n")
        out.append("| %s | " % group + " | ".join(n[len("watch_"):].replace("_", " ") for n in names) + " |")
        out.append("|---|" + "---|" * len(names))
        for label in watching:
            out.append("| %s | " % label + " | ".join("%d" % sum(stats[label].get((n, "final"), [])) for n in names) + " |")

def paired_table(games, label_base, labels_checked, out, cps):
    """paired difference to the base label in the same (world, seed, slot) cell"""
    cells = defaultdict(lambda: defaultdict(list))  # (world, seed, slot) -> label -> [checkpoint rows]
    for gid, config, cp_rows in games:
        for team, r in cp_rows.get("final", {}).items():
            cells[(config.get("world"), config.get("seed"), team)][r["label"]].append(cp_rows)
    for field in GROWTH + ["rel_asset"]:
        out.append("\n### Paired difference to %s: %s (mean ± sd over cells, n cells)\n" % (label_base, field))
        out.append("| label | " + " | ".join("turn %s" % cp for cp in cps) + " |")
        out.append("|---|" + "---|" * len(cps))
        for label in labels_checked:
            if label == label_base:
                continue
            cells_out = []
            for cp in cps:
                diffs = []
                for key, by_label in cells.items():
                    if label not in by_label or label_base not in by_label:
                        continue
                    def value(games_rows):
                        v = []
                        for cp_rows in games_rows:
                            teams = cp_rows.get(cp, {})
                            t = key[2]
                            if t in teams:
                                if field == "rel_asset":
                                    total = sum(x["asset_value"] for x in teams.values()) or 1
                                    v.append(teams[t]["asset_value"] * len(teams) / total)
                                else:
                                    v.append(teams[t][field])
                        return statistics.mean(v) if v else None
                    a, b = value(by_label[label]), value(by_label[label_base])
                    if a is not None and b is not None:
                        diffs.append(a - b)
                m, sd = mean_sd(diffs)
                cells_out.append("-" if m is None else "%+.2f ± %.2f (%d)" % (m, sd, len(diffs)))
            out.append("| %s | %s |" % (label, " | ".join(cells_out)))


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
    parser.add_argument("--checkpoints", default="25,50,75,100",
                        help="comma separated turns, \"final\" is always added (default 25,50,75,100)")
    parser.add_argument("--base", default=None, help="label of the base team for the paired differences")
    parser.add_argument("--world", default="", help="only games whose world contains this text")
    parser.add_argument("--games", default="", help="only games whose id matches this regular expression")
    parser.add_argument("--exclude", default="", help="skip games whose id matches this regular expression")
    parser.add_argument("--reference", action="store_true", help="print David's mine counts in the mines table")
    args = parser.parse_args()

    global CHECKPOINTS
    CHECKPOINTS = [int(x) for x in args.checkpoints.split(",") if x] + ["final"]

    games = []
    all_paths = [path for d in args.dirs for path in sorted(glob.glob(os.path.join(d, "*.jsonl")))
                 if os.path.basename(path) != "failures.jsonl"]
    all_paths, newest_version, left_out = resultversion.keep_newest(all_paths)
    version_note = resultversion.note(newest_version, left_out)
    resultversion.report_left_out(newest_version, left_out)
    for path in all_paths:
        gid = os.path.basename(path)[:-len(".jsonl")]
        if (args.games and not re.search(args.games, gid)) or (args.exclude and re.search(args.exclude, gid)):
            continue
        loaded = load_game(path)
        if loaded and args.world.lower() in str(loaded[0].get("world", "")).lower():
            games.append((gid, loaded[0], checkpoint_rows(loaded[1])))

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
    for field in ["asset_value", "capacity", "mines", "factories", "units_built"] + [
            f for f in GROWTH + ["mines_waiting", "builders_idle", "constructors"]
            if f not in ("mines", "capacity", "factories")]:
        out.append("\n### %s (mean ± sd)\n" % field)
        out.append("| %s | " % args.group + " | ".join("turn %s" % cp if cp != "final" else "final" for cp in CHECKPOINTS) + " |")
        out.append("|---|" + "---|" * len(CHECKPOINTS))
        for label in labels:
            cells = [fmt(*mean_sd(stats[label].get((field, cp), [])), digits=1 if field in ("mines", "factories") else 0)
                     for cp in CHECKPOINTS]
            out.append("| %s | %s |" % (label, " | ".join(cells)))
        if field == "mines" and args.reference:
            for name, ref in REFERENCE.items():
                cells = [str(ref[cp]) if cp in ref else "-" for cp in CHECKPOINTS]
                out.append("| David, %s | %s |" % (name, " | ".join(cells)))
    out.append("\n## Combat\n")
    for field in COMBAT:
        out.append("\n### Combat: %s (mean ± sd)\n" % field)
        out.append("| %s | " % args.group + " | ".join("turn %s" % cp if cp != "final" else "final" for cp in CHECKPOINTS) + " |")
        out.append("|---|" + "---|" * len(CHECKPOINTS))
        for label in labels:
            cells = [fmt(*mean_sd(stats[label].get((field, cp), [])), digits=0) for cp in CHECKPOINTS]
            out.append("| %s | %s |" % (label, " | ".join(cells)))
    out.append("\n### Combat: first attack and first hit (mean turn of the team-games in which it happened)\n")
    out.append("| %s | team-games | first_attack_turn | share | first_hit_turn | share |" % args.group)
    out.append("|---|---|---|---|---|---|")
    for label in labels:
        finals = {f: stats[label].get((f, "final"), []) for f in ("first_attack_turn", "first_hit_turn")}
        cells = []
        for f in ("first_attack_turn", "first_hit_turn"):
            happened = [v for v in finals[f] if v > 0]
            cells.append("%.1f" % statistics.mean(happened) if happened else "-")
            cells.append("%.0f%%" % (100.0 * len(happened) / len(finals[f])) if finals[f] else "-")
        out.append("| %s | %d | %s |" % (label, len(finals["first_attack_turn"]), " | ".join(cells)))
    out.append("\n### Combat: value exchange ratio at the end (sum of kills_value / sum of losses_value)\n")
    out.append("| %s | kills_value | losses_value | ratio |" % args.group)
    out.append("|---|---|---|---|")
    for label in labels:
        kv = sum(stats[label].get(("kills_value", "final"), []))
        lv = sum(stats[label].get(("losses_value", "final"), []))
        out.append("| %s | %d | %d | %s |" % (label, kv, lv, "%.2f" % (kv / lv) if lv else "-"))
    out.append("\n### Attacks and sieges (sums at the end over the team-games)\n")
    out.append("| %s | team-games | attacks | reached | won | merged | dropped | attack turns | idle | turrets destroyed "
               "(art/msl/air/direct) | buildings destroyed | building damage (mean) |" % args.group)
    out.append("|---|---|---|---|---|---|---|---|---|---|---|---|")
    for label in labels:
        total = {f: sum(stats[label].get((f, "final"), [])) for f in FIELDS}
        n = len(stats[label].get(("attacks_started", "final"), []))
        started = total["attacks_started"]

        def share(v, of):
            return "%.0f%%" % (100.0 * v / of) if of else "-"

        out.append("| %s | %d | %d | %s | %s | %s | %s | %d | %s | %d (%d/%d/%d/%d) | %d | %.0f |" % (
            label, n, started, share(total["attacks_reached"], started), share(total["attacks_won"], started),
            share(total["attacks_merged"], started), share(total["attacks_dropped"], started), total["attack_turns"],
            share(total["attack_idle_turns"], total["attack_turns"]), total["turrets_destroyed"],
            total["turrets_by_artillery"], total["turrets_by_missile"], total["turrets_by_air"],
            total["turrets_by_direct"], total["buildings_destroyed"], total["building_damage"] / n if n else 0))
    vision_table(stats, labels, out, args.group)
    if args.base:
        paired_table(games, args.base, labels, out, [cp for cp in CHECKPOINTS if cp != "final"] + ["final"])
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
    if version_note:
        out.append("\n" + version_note)
    text = "\n".join(out) + "\n"
    if args.md:
        with open(args.md, "w") as f:
            f.write(text)
    else:
        print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
