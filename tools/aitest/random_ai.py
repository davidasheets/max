#!/usr/bin/env python3
"""Random AI search: many games of computer players with random AI economy and research values, to find values that
do better than the defaults.

A spec with "random_ai" instead of "arms":

  "random_ai": {"games": 1000, "seed": 71, "share": 0.3, "research": true}

makes that many games (make_experiment.py calls generate()): the maps and seeds cycle through the spec's "maps", the
game settings are the spec's "game", and every team starts from Balanced and draws each AI economy value (and, with
"research", each AI research weight) with the chance "share": a level of that value other than its default, from at
most five levels spread over its range (every level when it has nine or fewer; the values that take only some levels,
such as Attack margin, from those). The strategy and clan stay random
(fixed by the game's seed). Because every value is drawn on its own, the other values even out over many games, and the
mean result of the teams with one level of a value, against those with its default, shows what that level does.

usage: random_ai.py RESULTS_DIR [--out REPORT.md]   (plan_report.py calls report() for such a spec)

The report, per value and level: the teams that had it, their mean relative assets at the end (asset value / the mean
of their game, 1.00 = average) and victory points against their game's mean, the difference to the teams with the
default level, its standard error and t (difference / SE), and at the top the levels with t of 2.5 or more on assets
or points (candidates for a new preset or new defaults, to confirm with a versus_first experiment).
"""
import argparse
import glob
import json
import math
import os
import random
import re
import sys
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))


def value_ranges(source, prefix):
    """(key, default, minimum, maximum, step) of every value of a src/ai*.cpp table"""
    text = open(os.path.join(ROOT, "src", source)).read()
    out = []
    for key, default, low, high, step in re.findall(
            r'\{"(%s[a-z_]+)",\s*([^,]+),\s*(-?\d+),\s*([^,]+),\s*(\d+)\}' % prefix, text):
        high = high.strip()
        if not high.lstrip("-").isdigit():
            high = "8" if "BUILD_SPEED" in high else "1"  # AI_BUILD_SPEED_COUNT - 1
        default = default.strip()
        if not default.lstrip("-").isdigit():
            default = "1"  # AI_BUILD_SPEED_ORIGINAL
        out.append((key, int(default), int(low), int(high), int(step)))
    return out


def choices(source, key):
    """the levels of a value that only takes some levels of its range (AiEconomy_AttackMarginChoices ...), or None"""
    camel = "".join(part.capitalize() for part in key.split("_")[2:])
    found = re.search(r"%sChoices\{([^}]*)\}" % camel, open(os.path.join(ROOT, "src", source)).read())
    return [int(v) for v in found.group(1).split(",")] if found else None


def levels(default, low, high, step):
    """the levels a value is drawn from: every level when there are few, else five spread over the range"""
    count = (high - low) // step + 1
    if count <= 9:
        return [low + step * i for i in range(count)]
    picks = {low + step * round(i * (count - 1) / 4) for i in range(5)}
    picks.add(default)
    return sorted(picks)


def generate(spec, name):
    options = spec["random_ai"]
    rng = random.Random(int(options.get("seed", 1)))
    share = float(options.get("share", 0.3))
    ranges = [("economy", r, choices("aieconomy.cpp", r[0])) for r in value_ranges("aieconomy.cpp", "ai_economy_")]
    if options.get("research", True):
        ranges += [("research", r, None) for r in value_ranges("airesearch.cpp", "ai_research_")]
    maps = spec.get("maps", ["GREEN_3"])
    seeds = spec.get("seeds", [1])
    team_count = int(spec.get("teams", 4))
    base_game = dict(spec.get("game", {}))
    turns = int(spec.get("turns", 150))

    games = []
    for i in range(int(options.get("games", 1000))):
        teams = []
        for _ in range(team_count):
            economy = {"preset": "Balanced"}
            research = {}
            for kind, (key, default, low, high, step), allowed in ranges:
                if rng.random() < share:
                    others = [v for v in (allowed or levels(default, low, high, step)) if v != default]
                    (economy if kind == "economy" else research)[key] = rng.choice(others)
            team = {"economy": economy, "tag": "random"}
            if research:
                team["research"] = research
            teams.append(team)
        world = maps[i % len(maps)]
        seed = seeds[(i // len(maps)) % len(seeds)] * 10000 + i
        games.append(dict(base_game, id="%s_%04d" % (name, i), seed=seed, world=world, turns=turns, teams=teams))
    return games


def mean(values):
    return sum(values) / len(values) if values else 0.0


def var(values):
    m = mean(values)
    return sum((v - m) ** 2 for v in values) / (len(values) - 1) if len(values) > 1 else 0.0


def load_teams(results_dir, version):
    """one row per team of every finished game: its values and its relative result"""
    rows = []
    for path in sorted(glob.glob(os.path.join(results_dir, "*.jsonl"))):
        if path.endswith("failures.jsonl"):
            continue
        config, final = {}, {}
        try:
            with open(path) as f:
                for line in f:
                    if '"config"' in line:
                        record = json.loads(line)
                        values = {"economy_" + k: v for k, v in record.get("economy", {}).items()}
                        values.update({"research_" + k: v for k, v in record.get("research", {}).items()})
                        values["strategy"] = record.get("strategy")
                        config[record["team"]] = values
                    elif '"final"' in line:
                        record = json.loads(line)
                        if record.get("final") and record.get("ai_version") == version and "asset_value" in record:
                            final[record["team"]] = record
        except (OSError, ValueError, KeyError):
            continue
        if not final or set(final) - set(config):
            continue
        assets = mean([r["asset_value"] for r in final.values()]) or 1
        points = mean([r.get("team_points", 0) for r in final.values()])
        for team, record in final.items():
            rows.append({"values": config[team], "rel": record["asset_value"] / assets,
                         "points": record.get("team_points", 0) - points})
    return rows


def report(results_dir, version, title):
    """(summary lines with the candidates, the tables of every value)"""
    rows = load_teams(results_dir, version)
    out = ["## %s\n" % title]
    if not rows:
        return out + ["No finished games yet.\n"], []
    defaults = {"economy_" + k[len("ai_economy_"):]: d for k, d, *_ in value_ranges("aieconomy.cpp", "ai_economy_")}
    defaults.update({"research_" + k[len("ai_research_"):]: d
                     for k, d, *_ in value_ranges("airesearch.cpp", "ai_research_")})
    games = len(rows) // 4 if rows else 0
    out.append("%d teams in about %d games. rel = asset value / mean of the game at the end; pts = victory points "
               "minus the game's mean. d = difference to the teams with the default level, t = d / SE.\n" % (
                   len(rows), games))

    tables, candidates = [], []
    for key in sorted({k for r in rows for k in r["values"]}):
        default = defaults.get(key)
        groups = defaultdict(list)
        for r in rows:
            groups[r["values"].get(key)].append(r)
        if len(groups) < 2:
            continue
        base = groups.get(default, [])
        lines = ["### %s (default %s)\n" % (key, default), "| level | teams | rel | d rel | SE | t | pts | d pts | SE | t |",
                 "|---|---|---|---|---|---|---|---|---|---|"]
        for level in sorted(groups, key=lambda v: (v is None, v)):
            group = groups[level]
            rel = [r["rel"] for r in group]
            pts = [r["points"] for r in group]
            cells = [str(level), str(len(group)), "%.3f" % mean(rel)]
            if level == default or not base or key == "strategy":
                cells += ["", "", "", "%.1f" % mean(pts), "", "", ""]
            else:
                b_rel = [r["rel"] for r in base]
                b_pts = [r["points"] for r in base]
                d_rel = mean(rel) - mean(b_rel)
                se_rel = math.sqrt(var(rel) / len(rel) + var(b_rel) / len(b_rel)) or 1e-9
                d_pts = mean(pts) - mean(b_pts)
                se_pts = math.sqrt(var(pts) / len(pts) + var(b_pts) / len(b_pts)) or 1e-9
                cells += ["%+.3f" % d_rel, "%.3f" % se_rel, "%+.1f" % (d_rel / se_rel), "%.1f" % mean(pts),
                          "%+.1f" % d_pts, "%.1f" % se_pts, "%+.1f" % (d_pts / se_pts)]
                if len(group) >= 30 and (d_rel / se_rel >= 2.5 or d_pts / se_pts >= 2.5):
                    candidates.append((max(d_rel / se_rel, d_pts / se_pts), key, level, len(group), d_rel,
                                       d_rel / se_rel, d_pts, d_pts / se_pts))
            lines.append("| " + " | ".join(cells) + " |")
        tables += lines + [""]

    out.append("### Candidates (t 2.5 or more on assets or points, 30 teams or more)\n")
    if candidates:
        out += ["| value | level | teams | d rel | t | d pts | t |", "|---|---|---|---|---|---|---|"]
        for _, key, level, n, d_rel, t_rel, d_pts, t_pts in sorted(candidates, reverse=True):
            out.append("| %s | %s | %d | %+.3f | %+.1f | %+.1f | %+.1f |" % (key, level, n, d_rel, t_rel, d_pts, t_pts))
        out.append("\nWith about 70 values and levels tested, a t of 2 or so turns up by chance a few times; confirm a "
                   "candidate with a versus_first experiment before it becomes a default.\n")
    else:
        out.append("None yet.\n")
    return out, tables


def main():
    sys.path.insert(0, HERE)
    import run

    parser = argparse.ArgumentParser()
    parser.add_argument("results_dir")
    parser.add_argument("--out", default=None)
    args = parser.parse_args()
    name = os.path.basename(os.path.normpath(args.results_dir))
    summary, tables = report(args.results_dir, run.read_ai_version(), name)
    lines = summary + tables
    path = args.out or os.path.join(args.results_dir, "random-ai-report.md")
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")
    print("report: %s" % path)


if __name__ == "__main__":
    main()
