#!/usr/bin/env python3
"""Writes an experiment file (a list of autoplay games for run.py) from a short spec.

usage: make_experiment.py SPEC.json [--out experiments/NAME.json]

A spec names the arms to compare (computer player configurations) and the games to play them in. Example
(tools/aitest/specs/example.json):

{
  "name": "speed1",                     results go to tools/aitest/results/speed1/
  "turns": 100,                         turns per game (with "load": turns played after the saved turn)
  "maps": ["GREEN_3", "DESERT_6"],      planet names (GREEN_3 style) or custom map files (LARGE_GREEN.WRL)
  "seeds": [1, 2, 3],                   one set of games per seed; a seed fixes the map resources and start sites
  "teams": 4,                           teams per game (2-8)
  "layout": "rotate",                   how arms fill the team slots, see below
  "game": {"opponent": "expert", "start_gold": 150, "raw_resource": 1, "fuel_resource": 1, "gold_resource": 1,
           "alien_derelicts": 0, "play_mode": "simultaneous", "victory_limit": 100,
           "early_stop_lead": 0, "early_stop_turns": 20, "victory_type": "duration",
           "eliminate_units": 0, "eliminate_turns": 2, "timeout": 3600},
  "arms": {
    "Original":  {"economy": {"preset": "Balanced", "ai_economy_build_speed": 1}},
    "Prefer x4": {"economy": {"preset": "Balanced", "ai_economy_build_speed": 4}}
  }
}

"victory_type" is duration (default; victory_limit = turns, must be above "turns" or the computer players stop building
at the limit), score (victory_limit = points) or elimination (the game ends when one team is left). "eliminate_units"
and "eliminate_turns" switch on the rule Eliminate nearly dead teams (a team with no buildings and no builders and at
most that many units for that many turns in a row is removed). "timeout" is the seconds a game may take before run.py
stops it (default 3 x turns x AITEST_SEC_PER_TURN x teams / 4).

An arm is a team entry of the autoplay file: "economy" (a preset name, or an object with "preset" and any
ai_economy_* values, see src/aieconomy.cpp), "strategy" (0 random, 1 defensive ... 10 fortress), "clan" (0-7),
"research" (an object of ai_research_* values, the AI research weights of that team only, see src/airesearch.cpp:
attack, shots, range, armor, hits, speed, scan, cost; 100 is the original preference, 0 never picks the topic),
"switches" (the test switches of src/autoplay.hpp), "loadout". The arm's name is put in its "tag", so the results group
by it.

Layouts:
- "rotate" (default): every game has the arms in the team slots in turn (arm i in slot i, cycling when there are more
  slots than arms), and each map and seed is played once per rotation, so every arm starts from every slot. Best for
  comparing arms against each other in the same games (paired comparison).
- "versus_first": the first arm is the base; every other arm plays one game per map, seed and slot against base teams
  in all other slots. Best for "is this change better than the base" questions.

With "load": "<save file>" in the spec, the games start from that saved game instead of a new map ("maps" and the world
settings are then ignored); the arms apply to the teams of the save in order.
"""
import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("spec")
    parser.add_argument("--out", default=None)
    args = parser.parse_args()

    with open(args.spec) as f:
        spec = json.load(f)

    name = spec.get("name") or os.path.splitext(os.path.basename(args.spec))[0]
    arms = spec["arms"]
    if not isinstance(arms, dict) or not arms:
        sys.exit("arms must be a non-empty object of name: team entry")
    arm_names = list(arms)
    teams = int(spec.get("teams", 4))
    turns = int(spec.get("turns", 100))
    seeds = spec.get("seeds", [1])
    load = spec.get("load")
    maps = [None] if load else spec.get("maps", ["GREEN_3"])
    layout = spec.get("layout", "rotate")
    base_game = dict(spec.get("game", {}))
    # "timeout" belongs in "game"; one at the top of the spec was ignored (plan 3 and 4 had it there), so take it too
    if "timeout" in spec and "timeout" not in base_game:
        base_game["timeout"] = spec["timeout"]

    # a duration game ends at its victory limit: from that turn on the computer players stop building (they treat the
    # game as over), so a limit at or below the turns played spoils the rest of the game (plan 1 ended at turn 100)
    if not load and str(base_game.get("victory_type", "duration")).lower() == "duration":
        limit = int(base_game.get("victory_limit", 100))
        if limit <= turns and not spec.get("allow_turn_limit"):
            sys.exit("%s: victory_limit %d is not above turns %d; the computer players stop building at the limit. Raise "
                     "it (e.g. %d) or set \"allow_turn_limit\": true in the spec" % (name, limit, turns, turns + 100))

    def team(arm):
        entry = dict(arms[arm])
        entry["tag"] = arm.replace(" ", "_")
        return entry

    def game_id(*parts):
        return "_".join(str(p).replace(".", "").replace(" ", "").lower() for p in parts if p is not None)

    games = []
    for world in maps:
        for seed in seeds:
            if layout == "rotate":
                rotations = len(arm_names) if len(arm_names) <= teams else teams
                for r in range(max(rotations, 1)):
                    slots = [team(arm_names[(i + r) % len(arm_names)]) for i in range(teams)]
                    games.append((game_id(name, world, "s%s" % seed, "r%d" % r), world, seed, slots))
            elif layout == "versus_first":
                base = arm_names[0]
                for arm in arm_names[1:]:
                    for slot in range(teams):
                        slots = [team(arm if i == slot else base) for i in range(teams)]
                        games.append((game_id(name, world, "s%s" % seed, arm, "p%d" % slot), world, seed, slots))
            else:
                sys.exit("unknown layout %s" % layout)

    out = []
    for gid, world, seed, slots in games:
        g = {"id": gid, "seed": seed, "turns": turns, "teams": slots}
        g.update(base_game)
        if load:
            g["load"] = load
        else:
            g["world"] = world
        out.append(g)

    path = args.out or os.path.join(HERE, "experiments", name + ".json")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        json.dump(out, f, indent=1)
    print("%s: %d games -> %s" % (name, len(out), path))


if __name__ == "__main__":
    main()
