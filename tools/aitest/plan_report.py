#!/usr/bin/env python3
"""Summary report of a test plan: per experiment and arm the relative assets at the checkpoints, wins, victory points,
point leads and the main economy and combat counts, with standard errors and the difference to the base arm.

usage: plan_report.py PLAN_FOLDER [FILTER] [--out FILE]   (default: results/<plan>-report.md)

Only results of the current AI version (src/ai_version.hpp) count. Measures:
- rel: a team's asset value divided by the mean of its game (1.00 = average), at the checkpoints and at the end;
- win: share of games in which the team has the highest asset value; pts lead: the most victory points;
- versus_first experiments: "vs base" is the arm's final rel minus that of the base teams in the same games; rotate
  experiments compare every arm with the mean (1.00);
- SE: standard error clustered by map and seed (the slots and variants of one map and seed are not independent games);
- "Paired with <arm>" (versus_first): what an arm does better than the reference: "reference" of the spec, else Auto when
  it is one of the arms, else the first arm that is not the base. With the reference as the base: the arm's team minus the mean of the reference
  teams of the same game. Against another base (Turtle, Rush ...): the arm's game minus the reference's game with the
  same map, seed, slot and variant; "same" counts the pairs that ended exactly alike (the arm changed nothing there);
- alive: share of games in which the team is not eliminated at the end;
- z = difference / SE. About 1 in 20 values passes 2 by chance alone, so a single split that passes it proves little;
- "Where it helps": the paired rel per opponent, map kind (the kind the game itself measures, from the logs), resources
  and starting gold; "z to rest" tests that group against the other groups of its line;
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
import screening  # noqa: E402
import same_result  # noqa: E402
import saves_report  # noqa: E402

COUNTS = [("asset_value", "assets", 0), ("team_points", "points", 0), ("research_levels", "research", 1), ("mines", "mines", 1),
          ("factories", "factories", 1), ("ecospheres", "eco-spheres", 1), ("kills_value", "kills value", 0),
          ("losses_value", "losses value", 0), ("offer_limit_units", "offer lim", 2), ("round_limit_turns", "round lim", 2)]


def arm_of(label):
    """the arm name: the last part of the label that is not a value (make_experiment.py puts the tag last)"""
    parts = [p for p in label.split("+") if "=" not in p and not p.startswith("research_")]
    return parts[-1] if parts else label


def mean(values):
    return st.mean(values) if values else float("nan")


def clustered(items):
    """mean and standard error of (cluster, value) pairs, the values of one cluster (map and seed) taken as dependent"""
    n = len(items)
    if not n:
        return float("nan"), float("nan")
    m = mean([v for _, v in items])
    sums = defaultdict(float)
    for cluster, value in items:
        sums[cluster] += value - m
    k = len(sums)
    return m, (math.sqrt(sum(s * s for s in sums.values()) * k / (k - 1)) / n if k > 1 else float("nan"))


def z_to_rest(group, rest):
    """z of the difference of two groups of (cluster, value) pairs that may share clusters"""
    if not group or not rest:
        return float("nan")
    mg, mr = mean([v for _, v in group]), mean([v for _, v in rest])
    sums = defaultdict(float)
    for cluster, value in group:
        sums[cluster] += (value - mg) / len(group)
    for cluster, value in rest:
        sums[cluster] -= (value - mr) / len(rest)
    k = len(sums)
    error = math.sqrt(sum(s * s for s in sums.values()) * k / (k - 1)) if k > 1 else 0
    return (mg - mr) / error if error else float("nan")


def z_text(m, error):
    return "%+.1f" % (m / error) if error == error and error > 0 else ""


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
                    turn = re.search(r'"turn": ?(\d+)', line)
                    if not turn or ('"final"' not in line and int(turn.group(1)) - 1 not in checkpoints):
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
            game = {"teams": arms, "at": at, "id": os.path.basename(path)[:-len(".jsonl")]}
            game.update(read_settings(path[:-len(".jsonl")]))
            game["cluster"] = (game["world"], game["seed"]) if game["world"] else game["id"]
            games.append(game)
    kinds = {g["world"]: g["kind"] for g in games if g["kind"]}
    for game in games:  # teams with a fixed strategy do not log the kind: take it from another game on the map
        game["kind"] = game["kind"] or kinds.get(game["world"])
    return games


def read_settings(stem):
    """the map, seed, resources and gold of a game (its .json) and the map kind that the game measured (its .log)"""
    out = {"world": None, "seed": None, "resources": None, "gold": None, "kind": None}
    try:
        with open(stem + ".json") as f:
            config = json.load(f)
        out["world"], out["seed"], out["gold"] = config.get("world"), config.get("seed"), config.get("start_gold")
        levels = {config.get(k) for k in ("raw_resource", "fuel_resource", "gold_resource")}
        out["resources"] = {0: "poor", 1: "standard", 2: "rich"}.get(levels.pop()) if len(levels) == 1 else "mixed"
    except (OSError, ValueError):
        pass
    try:
        with open(stem + ".log", errors="replace") as f:
            for line in f:
                match = re.search(r"map kind (\w+)", line)
                if match:
                    out["kind"] = match.group(1)
                    break
    except OSError:
        pass
    return out


def split_tag(tag, spec):
    """(arm, variant) of a tag of make_experiment.py"""
    for variant in spec.get("variants") or {}:
        suffix = "_" + variant.replace(" ", "_")
        if tag.endswith(suffix):
            return tag[:-len(suffix)], variant
    return tag, None


MEASURES = [("rel", "rel", "%+.3f", "%.3f"), ("assets", "assets", "%+.0f", "%.0f"), ("win", "win %", "%+.1f", "%.1f"),
            ("lead", "pts lead %", "%+.1f", "%.1f"), ("points", "points", "%+.1f", "%.1f"),
            ("alive", "alive %", "%+.1f", "%.1f")]


def measure(final, team):
    total = mean([r["asset_value"] for r in final.values()]) or 1
    points = lambda t: final[t].get("team_points", 0)
    return {"rel": final[team]["asset_value"] / total, "assets": final[team]["asset_value"],
            "win": 100.0 * (team == max(final, key=lambda t: final[t]["asset_value"])),
            "lead": 100.0 * (team == max(final, key=points)), "points": points(team),
            "alive": 100.0 * (not final[team].get("eliminated", 0))}


def reference_arm(spec):
    arms = [a.replace(" ", "_") for a in spec.get("arms", {})]
    if spec.get("layout") != "versus_first" or len(arms) < 2:
        return None
    if spec.get("reference"):
        return spec["reference"].replace(" ", "_")
    return "Auto" if "Auto" in arms else arms[1] if len(arms) > 2 else arms[0]


def paired_rows(spec, games):
    """one row per arm game: its differences to the reference arm (see the text at the top of the file)"""
    reference = reference_arm(spec)
    if not reference:
        return []
    base = next(iter(spec["arms"])).replace(" ", "_")
    rows, played = [], {}
    for game in games:
        final = game["at"]["final"]
        tags = {t: split_tag(game["teams"].get(t, "?"), spec) for t in final}
        special = [t for t in tags if tags[t][0] != base]
        if len(special) != 1:
            continue
        team = special[0]
        arm, variant = tags[team]
        row = {"arm": arm, "opponent": base, "cluster": game["cluster"], "kind": game["kind"],
               "resources": game["resources"], "gold": game["gold"], "same": None}
        own = measure(final, team)
        if base == reference:
            others = [measure(final, t) for t in tags if t != team]
            rows.append(dict(row, delta={k: own[k] - mean([o[k] for o in others]) for k in own}))
        else:
            played[arm, game["cluster"], variant, team] = (row, own, final)
    ignored = same_result.IGNORED | {"label", "switch_uses"}  # these name the arm, not what happened
    strip = lambda final: {t: {k: v for k, v in r.items() if k not in ignored} for t, r in final.items()}
    for (arm, cluster, variant, team), (row, own, final) in played.items():
        twin = played.get((reference, cluster, variant, team))
        if arm != reference and twin:
            rows.append(dict(row, same=strip(final) == strip(twin[2]), delta={k: own[k] - twin[1][k] for k in own}))
    return rows


def report_paired(rows, reference, out):
    arms = list(dict.fromkeys(r["arm"] for r in rows))
    out.append("Paired with %s (difference, SE, z):\n" % reference)
    head = ["arm", "games", "maps x seeds", "same"]
    for _, title, _, _ in MEASURES:
        head += [title, "SE", "z"]
    out.append("| " + " | ".join(head) + " |")
    out.append("|" + "---|" * len(head))
    for arm in arms:
        mine = [r for r in rows if r["arm"] == arm]
        pairs = [r["same"] for r in mine if r["same"] is not None]
        line = [arm, str(len(mine)), str(len({r["cluster"] for r in mine})),
                "%d of %d" % (sum(pairs), len(pairs)) if pairs else ""]
        for key, _, form, error_form in MEASURES:
            m, error = clustered([(r["cluster"], r["delta"][key]) for r in mine])
            line += [form % m, fmt(error, error_form), z_text(m, error)]
        out.append("| " + " | ".join(line) + " |")
    out.append("")

    lines = []
    for arm in arms:
        mine = [r for r in rows if r["arm"] == arm]
        for key in ("opponent", "kind", "resources", "gold"):
            title = "map kind" if key == "kind" else key
            groups = {r[key] for r in mine if r[key] is not None}
            if len(groups) < 2:
                continue
            order = ["poor", "standard", "rich", "continent", "mixed", "islands"]
            for group in sorted(groups, key=lambda g: (order.index(g) if g in order else -1, g)):
                inside = [(r["cluster"], r["delta"]["rel"]) for r in mine if r[key] == group]
                rest = [(r["cluster"], r["delta"]["rel"]) for r in mine if r[key] != group]
                m, error = clustered(inside)
                win, win_error = clustered([(r["cluster"], r["delta"]["win"]) for r in mine if r[key] == group])
                lines.append("| %s | %s | %s | %d | %+.3f | %s | %s | %s | %+.1f | %s |" % (
                    arm, title, group, len(inside), m, fmt(error, "%.3f"), z_text(m, error),
                    fmt(z_to_rest(inside, rest), "%+.1f"), win, fmt(win_error, "%.1f")))
    if lines:
        out.append("Where it helps:\n")
        out.append("| arm | variable | group | games | rel | SE | z | z to rest | win % | SE |")
        out.append("|" + "---|" * 10)
        out += lines
        out.append("")


def report_experiment(name, spec, games, out):
    turns = int(spec.get("turns", 100))
    step = 50 if turns <= 200 else 100
    checkpoints = [t for t in range(step, turns, step)]
    base = next(iter(spec.get("arms", {})), None) if spec.get("layout") == "versus_first" else None

    if base:
        base = base.replace(" ", "_")
    rel = defaultdict(lambda: defaultdict(list))
    clusters = defaultdict(list)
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
            clusters[arm].append(game["cluster"])
            wins[arm].append(1 if team == richest else 0)
            point_leads[arm].append(1 if team == most_points else 0)
            for field, _, _ in COUNTS:
                counts[arm][field].append(record.get(field, 0))
        if base:
            arms_here = {game["teams"].get(t, "?") for t in final}
            is_base = lambda a: split_tag(a, spec)[0] == base
            others = [a for a in arms_here if not is_base(a)]
            base_rel = [final[t]["asset_value"] / total for t in final if is_base(game["teams"].get(t, "?"))]
            for arm in others:
                arm_rel = [final[t]["asset_value"] / total for t in final if game["teams"].get(t) == arm]
                if arm_rel and base_rel:
                    vs_base[arm].append((game["cluster"], mean(arm_rel) - mean(base_rel)))

    out.append("## %s\n" % name)
    out.append("%d games, %d turns, layout %s%s.\n" % (len(games), turns, spec.get("layout", "rotate"),
                                                       ", base " + base if base else ""))
    if not games:
        out.append("No results of this AI version yet.\n")
        return []

    head = ["arm", "teams"] + ["rel t%d" % c for c in checkpoints] + ["rel end", "SE"]
    head += ["vs base", "SE"] if base else []
    head += ["win", "pts lead"] + [title for _, title, _ in COUNTS]
    out.append("| " + " | ".join(head) + " |")
    out.append("|" + "---|" * len(head))
    order = sorted(rel, key=lambda a: -mean(rel[a]["final"]))
    for arm in order:
        row = [arm, str(len(rel[arm]["final"]))]
        row += ["%.2f" % mean(rel[arm][c]) if rel[arm][c] else "" for c in checkpoints]
        m, error = clustered(list(zip(clusters[arm], rel[arm]["final"])))
        row += ["**%.3f**" % m, fmt(error, "%.3f")]
        if base:
            difference, error = clustered(vs_base[arm])
            row += ["%+.3f" % difference, fmt(error, "%.3f")] if vs_base[arm] else ["", ""]
        row += ["%.0f%%" % (100 * mean(wins[arm])), "%.0f%%" % (100 * mean(point_leads[arm]))]
        row += [("%%.%df" % digits) % mean(counts[arm][field]) for field, _, digits in COUNTS]
        out.append("| " + " | ".join(row) + " |")
    out.append("")
    nets = sum(sum(counts[a]["offer_limit_units"]) for a in counts), sum(sum(counts[a]["round_limit_turns"]) for a in counts)
    out.append("Safety nets in these games: %d units offered too often, %d turns ended by the round limit.\n" % nets)

    rows = paired_rows(spec, games)
    if rows:
        report_paired(rows, reference_arm(spec), out)

    variants = list(spec.get("variants") or {})
    if len(variants) > 1 and not any("seeds" in v for v in spec["variants"].values()):
        report_variants(spec, variants, games, out)
    return rows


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
            d_assets.append((game["cluster"], va - ba))
            d_points.append((game["cluster"], vp - bp))
            b_assets.append(ba)
            b_points.append(bp)
        if not d_assets:
            out.append("| %s | 0 | | | | | | |" % variant)
            continue
        (assets, assets_error), (points, points_error) = clustered(d_assets), clustered(d_points)
        out.append("| %s | %d | %+.0f | %s | %+.1f | %s | %.0f | %.1f |" % (
            variant, len(d_assets), assets, fmt(assets_error, "%.0f"), points, fmt(points_error, "%.1f"),
            mean(b_assets), mean(b_points)))
    out.append("")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("plan")
    parser.add_argument("filter", nargs="?", default="")
    parser.add_argument("--out", default=None)
    parser.add_argument("--ai-version", type=int, default=None, help="results of this version (default: the current)")
    args = parser.parse_args()

    pattern = "" if args.filter == "all" else args.filter
    version = args.ai_version or run.read_ai_version()
    plan_name = os.path.basename(os.path.normpath(args.plan))
    out = ["# %s report (AI version %d)\n" % (plan_name, version), __doc__.split("\n\n", 2)[2].strip(), ""]

    screened = []  # the results folders of the screening experiments
    paired = []  # (reference, rows) per versus_first experiment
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
        if "saves" in spec:
            # saved games: how the arms do against one team of the save
            out += saves_report.report(spec, name, version, clustered, z_text, fmt)
            continue
        if "settings" in spec.get("random_ai", {}):
            screened.append(os.path.join(HERE, "results", name))  # the halves are read together, below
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
        rows = report_experiment(name, spec, games, out)
        if rows:
            paired.append((reference_arm(spec), rows))
        if int(spec.get("repeat", 1)) > 1:
            same, differ, lines = same_result.compare(os.path.join(HERE, "results", name))
            out.append("Same game, same result: %d copies the same, %d differ.\n" % (same, differ))
            out += ["    " + line for line in lines if line.startswith("DIFFERS")][:20] + [""]

    for reference in dict.fromkeys(name for name, _ in paired):  # arms are pooled only over the same reference
        same_reference = [rows for name, rows in paired if name == reference]
        if len(same_reference) > 1:
            out.append("## All experiments together\n")
            report_paired([row for rows in same_reference for row in rows], reference, out)

    if screened:
        out += screening.report(screened, version, "Screening of settings")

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
