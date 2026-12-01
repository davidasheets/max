#!/usr/bin/env python3
"""Checks, before any result is read, that every team of every game has what the experiment meant (the B4 mistake).

usage: check_config.py EXPERIMENT.json DIR

For every game of the experiment file that has a JSONL in DIR: the "config":1 lines must give, per team, the preset's
values (the base values of the preset, overridden by the "values" of the team spec), the switches of the spec and a label
that starts with the preset name and names every override and switch. Prints one line per problem; exit code 1 if any.
"""
import json
import os
import sys

PRESETS = {  # values of the presets as the game reports them (taken from the config lines of the E0/E1 games)
    "Early Economy": {"builders": 3, "first": 1, "min_mines": 3, "mine_turns": 8, "mines_per_factory": 2,
                      "stockpile": 80, "surveyors": 2},
    "Balanced": {"min_mines": 0, "mine_turns": 0, "builders": 0, "mines_per_factory": 0, "surveyors": 1,
                 "stockpile": 100},
}


LEVELS = ["clueless", "apprentice", "average", "expert", "master", "god"]
CHEATING = ["none", "tolerable", "shameless", "insufferable", "by_level"]


def main():
    games = json.load(open(sys.argv[1]))
    folder = sys.argv[2]
    bad = 0
    checked = 0
    for g in games:
        path = os.path.join(folder, g["id"] + ".jsonl")
        if not os.path.exists(path):
            continue
        cfg = {}
        for line in open(path):
            if '"config":1' in line.replace(" ", ""):
                row = json.loads(line)
                cfg[row["team"]] = row
        checked += 1
        if len(cfg) != len(g["teams"]):
            print("%s: %d config lines for %d teams" % (g["id"], len(cfg), len(g["teams"])))
            bad += 1
            continue
        for i, spec in enumerate(g["teams"]):
            row = cfg[i]
            eco = spec["economy"]
            preset = eco if isinstance(eco, str) else eco["preset"]
            overrides = {} if isinstance(eco, str) else {k: v for k, v in eco.items() if k != "preset"}
            switches = spec.get("switches", {})
            problems = []
            if not row["label"].startswith(preset):
                problems.append("label %r does not start with %r" % (row["label"], preset))
            for name, value in switches.items():
                if row["switches"].get(name) != value:
                    problems.append("switch %s=%s, game has %s" % (name, value, row["switches"].get(name)))
                if "%s=%s" % (name, value) not in row["label"]:
                    problems.append("label lacks %s=%s" % (name, value))
            for name in row["switches"]:
                if name not in switches:
                    problems.append("unexpected switch %s" % name)
            for name, value in overrides.items():
                if row["economy"].get(name) != value:
                    problems.append("value %s=%s, game has %s" % (name, value, row["economy"].get(name)))
                if "%s=%s" % (name, value) not in row["label"]:
                    problems.append("label lacks %s=%s" % (name, value))
            for name, value in PRESETS.get(preset, {}).items():
                if name not in overrides and row["economy"].get(name) != value:
                    problems.append("preset value %s is %s, expected %s" % (name, row["economy"].get(name), value))
            loadout = spec.get("loadout")
            if loadout is not None:
                if row.get("loadout") != loadout:
                    problems.append("the game has another loadout than the spec")
                if "+loadout=%s" % loadout.get("name", "unnamed") not in row["label"]:
                    problems.append("label lacks the loadout")
            elif "loadout" in row:
                problems.append("unexpected loadout")
            if spec.get("tag") and "+" + spec["tag"] not in row["label"]:
                problems.append("label lacks the tag %s" % spec["tag"])
            if "clan" in spec and row.get("clan") != spec["clan"]:
                problems.append("clan %s, expected %s" % (row.get("clan"), spec["clan"]))
            if spec.get("strategy") and row["strategy"] != spec["strategy"]:
                problems.append("strategy %s, expected %s" % (row["strategy"], spec["strategy"]))
            for key, field, names in (("opponent", "level", LEVELS), ("cheating", "cheating_level", CHEATING)):
                if key in spec and str(spec[key]).lower() != "game":
                    want = names.index(str(spec[key]).lower()) if str(spec[key]).lower() in names else spec[key]
                    if row.get(field) != want:
                        problems.append("%s %s, expected %s" % (field, row.get(field), want))
            for p in problems:
                print("%s team %d: %s" % (g["id"], i + 1, p))
            bad += bool(problems)
    print("%d games checked, %d teams with problems" % (checked, bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
