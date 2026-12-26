#!/usr/bin/env python3
"""Report of an experiment that plays saved games ("saves" in the spec, see make_experiment.py): how the computer
players do against the team that is the target ("target", the first team of the save by default).

usage: saves_report.py SPEC.json [--ai-version N]     (plan_report.py calls it for such specs)

Every arm is compared with the reference arm game by game (same save, mode and seed). Measures, summed over the computer
teams that play the arm:
- damage: the value they destroyed of the target team; lost: the value the target team destroyed of them;
- K/L: damage / lost over all games of the arm;
- all damage / lost: the same against every enemy (they fight each other too);
- towers, buildings: those the target team lost (to anyone);
- assets: the asset value of the computer teams at the end, in percent of the reference;
- idle: the share of the turns with an attack in which the team did no damage; changes: target changes per attack;
- SE: standard error of the paired difference, clustered by save and seed; z = difference / SE.
"""
import argparse
import glob
import json
import os
import sys
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

EVENTS = ["raids", "raid shots", "raids won", "strikes", "strike shots", "strikes won", "held", "group go", "group wait",
          "risk turns", "fortress turns", "target changes", "batteries", "battery shots", "battery towers",
          "battery launchers lost"]


def read_game(path, target, version):
    """the measures of one game, or None when it did not finish with this AI version"""
    final = {}
    with open(path) as f:
        for line in f:
            if '"final"' in line:
                row = json.loads(line)
                if row.get("final") and row.get("ai_version") == version:
                    final[row["team"]] = row
    if target not in final or len(final) < 2:
        return None
    enemy = final[target]
    own = [row for team, row in final.items() if team != target]
    events = [sum((row["fortress"] + [0] * 4)[i] for row in own) for i in range(len(EVENTS))]
    return {"damage": sum(row["kills_value_by_team"][target] for row in own),
            "lost": sum(enemy["kills_value_by_team"][row["team"]] for row in own),
            "damage_all": sum(row["kills_value"] for row in own), "lost_all": sum(row["losses_value"] for row in own),
            "towers": enemy["turrets_lost"], "buildings": enemy["buildings_lost"],
            "assets": sum(row["asset_value"] for row in own),
            "attack_turns": sum(row["attack_turns"] for row in own),
            "idle_turns": sum(row["attack_idle_turns"] for row in own),
            "attacks": sum(row["attacks"][0] for row in own), "events": events}


def load(spec, name, version):
    """{(save, mode, seed): {arm: measures}} from the results of the experiment"""
    games = defaultdict(dict)
    target = int(spec.get("target", 0))
    for path in glob.glob(os.path.join(HERE, "results", name, "*.json")):
        try:
            with open(path) as f:
                key = json.load(f).get("save_key")
            game = read_game(path + "l", target, version) if key and os.path.exists(path + "l") else None
        except (OSError, ValueError, KeyError):
            continue
        if game:
            games[key["save"], key["mode"], key["seed"]][key["arm"]] = game
    return games


def compare(pairs, clustered, z_text, fmt):
    """the row of an arm: pairs is a list of (cluster, arm's game, reference's game)"""
    total = lambda field, side: sum(p[side][field] for p in pairs)
    cells = [str(len(pairs))]
    for field in ("damage", "lost", "towers", "buildings"):
        m, error = clustered([(c, a[field] - b[field]) for c, a, b in pairs])
        form = "%.0f" if field in ("damage", "lost") else "%.1f"
        cells.append((form + " (%s, z %s)") % (total(field, 1) / len(pairs), ("%+" + form[1:]) % m,
                                               z_text(m, error) or "-"))
    ratio = lambda side: total("damage", side) / max(1, total("lost", side))
    cells.append("%.2f (%.2f)" % (ratio(1), ratio(2)))
    cells.append("%.0f / %.0f" % (total("damage_all", 1) / len(pairs), total("lost_all", 1) / len(pairs)))
    cells.append("%.0f%%" % (100.0 * total("assets", 1) / max(1, total("assets", 2))))
    cells.append("%.0f%%" % (100.0 * total("idle_turns", 1) / max(1, total("attack_turns", 1))))
    cells.append("%.1f" % (sum(p[1]["events"][-1] for p in pairs) / max(1, total("attacks", 1))))
    return cells


HEAD = ["games", "damage", "lost", "towers", "buildings", "K/L (reference)", "all damage / lost", "assets", "idle", "changes"]


def table(title, rows):
    out = ["| " + " | ".join(title + HEAD) + " |", "|" + "---|" * (len(title) + len(HEAD))]
    return out + ["| " + " | ".join(row) + " |" for row in rows] + [""]


def report(spec, name, version, clustered, z_text, fmt):
    """the lines of the report of one experiment"""
    games = load(spec, name, version)
    reference = spec.get("reference") or next(iter(spec["arms"]))
    arms = [a for a in spec["arms"] if a != reference]
    saves = [s["name"] for s in spec["saves"]]
    modes = list(spec.get("modes") or {"played": None})
    played = sum(len(g) for g in games.values())
    out = ["## %s\n" % name, "%d games from %d saves. In brackets the difference to %s and its z.\n" % (
        played, len({k[0] for k in games}), reference)]
    if not played:
        return out + ["No results of this AI version yet.\n"]

    def pairs(arm, save=None, mode=None):
        return [((s, seed), g[arm], g[reference]) for (s, m, seed), g in sorted(games.items())
                if arm in g and reference in g and save in (None, s) and mode in (None, m)]

    row = lambda arm, *key: compare(pairs(arm, *key), clustered, z_text, fmt)
    for mode in modes:
        rows = [[arm] + row(arm, None, mode) for arm in [reference] + arms if pairs(arm, None, mode)]
        out += ["### %s: %s\n" % (name, mode)] + table(["arm"], rows)
    if len(modes) > 1:
        out += ["### %s: all saves and modes\n" % name] + table(["arm"], [
            [arm] + row(arm) for arm in [reference] + arms if pairs(arm)])
    out += ["### By save\n"] + table(["arm", "save"], [
        [arm, save] + row(arm, save) for arm in arms for save in saves if pairs(arm, save)])
    out += ["### What the options did (per game)\n", "| arm | " + " | ".join(EVENTS) + " |",
            "|---|" + "---|" * len(EVENTS)]
    for arm in [reference] + arms:
        mine = [g[arm] for g in games.values() if arm in g]
        if mine:
            out.append("| %s | " % arm + " | ".join(
                "%.1f" % (sum(g["events"][i] for g in mine) / len(mine)) for i in range(len(EVENTS))) + " |")
    return out + [""]


def main():
    import plan_report
    import run

    parser = argparse.ArgumentParser()
    parser.add_argument("spec")
    parser.add_argument("--ai-version", type=int, default=None)
    args = parser.parse_args()
    with open(args.spec) as f:
        spec = json.load(f)
    name = spec.get("name") or os.path.splitext(os.path.basename(args.spec))[0]
    print("\n".join(report(spec, name, args.ai_version or run.read_ai_version(), plan_report.clustered,
                           plan_report.z_text, plan_report.fmt)))


if __name__ == "__main__":
    main()
