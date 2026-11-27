#!/usr/bin/env python3
"""Summary report of a test plan: per experiment and arm the relative assets at the checkpoints, wins, victory points,
point leads and the main economy and combat counts, with standard errors and the difference to the base arm.

usage: plan_report.py PLAN_FOLDER [FILTER] [--out FILE]   (default: results/<plan>-report.md)

Only results of the current AI version (src/ai_version.hpp) count. Measures:
- rel: a team's asset value divided by the mean of its game (1.00 = average), at the checkpoints and at the end;
- win: share of games in which the team has the highest asset value; pts lead: the most victory points;
- versus_first experiments: "vs base" is the arm's final rel minus that of the base teams in the same games, with its
  standard error (paired by game); rotate experiments compare every arm with the mean (1.00);
- offer lim / round lim: the safety nets of the computer players per team and game (units offered to the tasks more
  than 200 times in a turn; turns ended by the 40-round end-of-turn limit);
- experiments with "variants" (game settings such as the rules, which hold for the whole game): "assets" is the mean
  asset value of a team at the end, and each variant is compared with the first one game by game (same map, seed and
  slot order): the difference of the teams' mean assets and victory points, with standard errors;
- experiments with "repeat": only the first copy of a game counts; the copies are compared by same_result.py.
"""
import argparse
import glob
import json
import math
import os
import re
import statistics as st
import sys
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import run  # noqa: E402  (read_ai_version)
import random_ai  # noqa: E402
import same_result  # noqa: E402

COUNTS = [("asset_value", "assets", 0), ("team_points", "points", 0), ("research_levels", "research", 1), ("mines", "mines", 1),
          ("factories", "factories", 1), ("ecospheres", "eco-spheres", 1), ("kills_value", "kills value", 0),
          ("losses_value", "losses value", 0), ("offer_limit_units", "offer lim", 2), ("round_limit_turns", "round lim", 2)]


def arm_of(label):
    """the arm name: the last part of the label that is not a value (make_experiment.py puts the tag last)"""
    parts = [p for p in label.split("+") if "=" not in p and not p.startswith("research_")]
    return parts[-1] if parts else label


def mean(values):
    return st.mean(values) if values else float("nan")


def se(values):
    return st.pstdev(values) / math.sqrt(len(values)) if len(values) > 1 else float("nan")


def fmt(value, form):
    return "" if value != value else form % value  # NaN (one team only) stays empty


def load(results_dir, version, checkpoints):
    """games: list of {"teams": {team: arm}, "at": {checkpoint or "final": {team: record}}}"""
    games = []
    for path in sorted(glob.glob(os.path.join(results_dir, "*.jsonl"))):
        if path.endswith("failures.jsonl") or re.search(r"_rep\d+\.jsonl$", path):
            continue
        arms = {}
        at = defaultdict(dict)
        try:
            with open(path) as f:
                for line in f:
                    if '"config"' in line:
                        record = json.loads(line)
                        arms[record["team"]] = arm_of(record.get("label", "?"))
                        continue
                    if '"turn"' not in line:
                        continue
                    record = json.loads(line)
                    if record.get("ai_version") != version or "asset_value" not in record:
                        continue
                    if record.get("final"):
                        at["final"][record["team"]] = record
                    elif record["turn"] - 1 in checkpoints:
                        at[record["turn"] - 1][record["team"]] = record
        except (OSError, ValueError, KeyError):
            continue
        if at.get("final") and arms:
            games.append({"teams": arms, "at": at, "id": os.path.basename(path)[:-len(".jsonl")]})
    return games


def report_experiment(name, spec, games, out):
    turns = int(spec.get("turns", 100))
    step = 50 if turns <= 200 else 100
    checkpoints = [t for t in range(step, turns, step)]
    base = next(iter(spec.get("arms", {})), None) if spec.get("layout") == "versus_first" else None

    rel = defaultdict(lambda: defaultdict(list))
    wins = defaultdict(list)
    point_leads = defaultdict(list)
    counts = defaultdict(lambda: defaultdict(list))
    vs_base = defaultdict(list)

    for game in games:
        for key, teams in game["at"].items():
            total = mean([r["asset_value"] for r in teams.values()]) or 1
            for team, record in teams.items():
                rel[game["teams"].get(team, "?")][key].append(record["asset_value"] / total)
        final = game["at"]["final"]
        richest = max(final, key=lambda t: final[t]["asset_value"])
        most_points = max(final, key=lambda t: final[t].get("team_points", 0))
        total = mean([r["asset_value"] for r in final.values()]) or 1
        for team, record in final.items():
            arm = game["teams"].get(team, "?")
            wins[arm].append(1 if team == richest else 0)
            point_leads[arm].append(1 if team == most_points else 0)
            for field, _, _ in COUNTS:
                counts[arm][field].append(record.get(field, 0))
        if base:
            arms_here = {game["teams"].get(t, "?") for t in final}
            others = [a for a in arms_here if a != base]
            base_rel = [final[t]["asset_value"] / total for t in final if game["teams"].get(t) == base]
            for arm in others:
                arm_rel = [final[t]["asset_value"] / total for t in final if game["teams"].get(t) == arm]
                if arm_rel and base_rel:
                    vs_base[arm].append(mean(arm_rel) - mean(base_rel))

    out.append("## %s\n" % name)
    out.append("%d games, %d turns, layout %s%s.\n" % (len(games), turns, spec.get("layout", "rotate"),
                                                       ", base " + base if base else ""))
    if not games:
        out.append("No results of this AI version yet.\n")
        return

    head = ["arm", "teams"] + ["rel t%d" % c for c in checkpoints] + ["rel end", "SE"]
    head += ["vs base", "SE"] if base else []
    head += ["win", "pts lead"] + [title for _, title, _ in COUNTS]
    out.append("| " + " | ".join(head) + " |")
    out.append("|" + "---|" * len(head))
    order = sorted(rel, key=lambda a: -mean(rel[a]["final"]))
    for arm in order:
        row = [arm, str(len(rel[arm]["final"]))]
        row += ["%.2f" % mean(rel[arm][c]) if rel[arm][c] else "" for c in checkpoints]
        row += ["**%.3f**" % mean(rel[arm]["final"]), fmt(se(rel[arm]["final"]), "%.3f")]
        if base:
            row += (["%+.3f" % mean(vs_base[arm]), fmt(se(vs_base[arm]), "%.3f")] if vs_base[arm] else ["", ""])
        row += ["%.0f%%" % (100 * mean(wins[arm])), "%.0f%%" % (100 * mean(point_leads[arm]))]
        row += [("%%.%df" % digits) % mean(counts[arm][field]) for field, _, digits in COUNTS]
        out.append("| " + " | ".join(row) + " |")
    out.append("")
    nets = sum(sum(counts[a]["offer_limit_units"]) for a in counts), sum(sum(counts[a]["round_limit_turns"]) for a in counts)
    out.append("Safety nets in these games: %d units offered too often, %d turns ended by the round limit.\n" % nets)

    variants = list(spec.get("variants") or {})
    if len(variants) > 1:
        report_variants(spec, variants, games, out)


def report_variants(spec, variants, games, out):
    """each variant against the first, game by game: the same game id with the other variant's name"""
    token = lambda v: "_" + str(v).replace(".", "").replace(" ", "").lower() + "_"
    by_id = {g["id"]: g for g in games}
    totals = lambda g: (mean([r["asset_value"] for r in g["at"]["final"].values()]),
                        mean([r.get("team_points", 0) for r in g["at"]["final"].values()]))
    base = variants[0]
    out.append("Variants against %s, game by game:\n" % base)
    out.append("| variant | games | assets | SE | points | SE | assets of %s | points of %s |" % (base, base))
    out.append("|---|---|---|---|---|---|---|---|")
    for variant in variants[1:]:
        d_assets, d_points, b_assets, b_points = [], [], [], []
        for gid, game in by_id.items():
            # make_experiment.py puts the variant right after the seed: <name>_<map>_s<seed>_<variant>_...
            match = re.search(r"_s[^_]+" + re.escape(token(variant)), gid + "_")
            if not match:
                continue
            twin_id = (gid + "_")[:match.start()] + match.group(0)[:-len(token(variant))] + token(base) + \
                (gid + "_")[match.end():]
            twin = by_id.get(twin_id[:-1])
            if not twin:
                continue
            (va, vp), (ba, bp) = totals(game), totals(twin)
            d_assets.append(va - ba)
            d_points.append(vp - bp)
            b_assets.append(ba)
            b_points.append(bp)
        if not d_assets:
            out.append("| %s | 0 | | | | | | |" % variant)
            continue
        out.append("| %s | %d | %+.0f | %s | %+.1f | %s | %.0f | %.1f |" % (
            variant, len(d_assets), mean(d_assets), fmt(se(d_assets), "%.0f"), mean(d_points),
            fmt(se(d_points), "%.1f"), mean(b_assets), mean(b_points)))
    out.append("")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("plan")
    parser.add_argument("filter", nargs="?", default="")
    parser.add_argument("--out", default=None)
    args = parser.parse_args()

    pattern = "" if args.filter == "all" else args.filter
    version = run.read_ai_version()
    plan_name = os.path.basename(os.path.normpath(args.plan))
    out = ["# %s report (AI version %d)\n" % (plan_name, version), __doc__.split("\n\n", 2)[2].strip(), ""]

    for spec_file in sorted(os.listdir(args.plan)):
        if not spec_file.endswith(".json") or pattern not in spec_file:
            continue
        with open(os.path.join(args.plan, spec_file)) as f:
            spec = json.load(f)
        name = spec.get("name") or spec_file[:-len(".json")]
        if "roundtrip" in spec:
            # round trips are played and summed up by roundtrip_plan.py
            summary = os.path.join(HERE, "results", name, "roundtrip-report.md")
            out.append("## %s\n" % name)
            if os.path.exists(summary):
                out += [line for line in open(summary).read().splitlines()[2:5] if line] + [""]
                out.append("Details: results/%s/roundtrip-report.md\n" % name)
            else:
                out.append("Not played yet.\n")
            continue
        if "random_ai" in spec:
            # random AI values per team: compared value by value (random_ai.py)
            summary, tables = random_ai.report(os.path.join(HERE, "results", name), version, name)
            if tables:
                with open(os.path.join(HERE, "results", name, "random-ai-report.md"), "w") as f:
                    f.write("\n".join(summary + tables) + "\n")
            out += summary + ["Every value and level: results/%s/random-ai-report.md\n" % name]
            continue
        if "sweep" in spec:
            # random settings: no arms to compare, the failures (plan_status.py) and the safety nets are what count
            games = load(os.path.join(HERE, "results", name), version, set())
            nets = [0, 0]
            for game in games:
                for record in game["at"]["final"].values():
                    nets[0] += record.get("offer_limit_units", 0)
                    nets[1] += record.get("round_limit_turns", 0)
            out.append("## %s\n" % name)
            out.append("%d games with random settings finished; safety nets: %d units offered too often, %d turns ended "
                       "by the round limit. Failed games: see the plan status (timeouts, crashes).\n" % (
                           len(games), nets[0], nets[1]))
            continue
        turns = int(spec.get("turns", 100))
        step = 50 if turns <= 200 else 100
        games = load(os.path.join(HERE, "results", name), version, set(range(step, turns, step)))
        report_experiment(name, spec, games, out)
        if int(spec.get("repeat", 1)) > 1:
            same, differ, lines = same_result.compare(os.path.join(HERE, "results", name))
            out.append("Same game, same result: %d copies the same, %d differ.\n" % (same, differ))
            out += ["    " + line for line in lines if line.startswith("DIFFERS")][:20] + [""]

    path = args.out or os.path.join(HERE, "results", plan_name + "-report.md")
    with open(path, "w") as f:
        f.write("\n".join(out) + "\n")
    print("plan report: %s" % path)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("(report stopped)")
        sys.exit(130)
