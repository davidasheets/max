#!/usr/bin/env python3
"""Writes the experiment files of docs/plans/ai-builder-start.md (builder start loadouts) into experiments/.

usage: gen_builder_start.py

bs1: 4 arms in every game (Balanced, Balanced + builder loadout, Early Economy, Early Economy + builder loadout), the
     slots rotated so that every arm plays every slot once per (map, seed); 2 maps x 2 seeds x 4 rotations = 16 games
     of 80 turns.
bs2: the follow-up over 150 turns (see the plan): Early Economy, Early Economy + 3C 6E, Early Economy + 5C 4E (more
     constructors, fewer engineers, 230 credits) and Early Economy as Axis Inc. (its own free extra builders, clan 8);
     2 maps x 1 seed x 4 rotations.
bs3: David's matchup over 250 turns, 4 games: 2 x Axis Inc. with Early Economy and loadouts/axis_builders_turrets.json
     (its free 3 constructors and 3 engineers filled, 3 engineers bought, the rest on gun and missile turret upgrades)
     against 2 teams of other clans with Balanced and loadouts/builders_3c6e.json; strategies random as in a normal
     game; 2 maps x 2 seeds, the Axis teams in slots 1 and 3 or 2 and 4.
The builder loadout is loadouts/builders_3c6e.json: 3 constructors with 60 material and 6 engineers with 40, for
210 of the 250 credits; the clan is fixed to 3 (Von Griffin, no economy advantage, no loadout rules) so that the
loadout's free units are the ones the team gets and their extra cargo is bought.
"""
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "experiments")
MAPS = ["NORMAL_GREEN.WRL", "GREEN_3"]
CLAN = 3

def load(name):
    with open(os.path.join(HERE, "loadouts", name + ".json")) as f:
        return json.load(f)


BUILDERS = load("builders_3c6e")
CONSTRUCTORS = load("builders_5c4e")
AXIS = load("axis_builders_turrets")
AXIS_CLAN = 8
# the other clans of bs3, a different pair in every game (1-7, all without loadout rules)
OTHER_CLANS = [(1, 5), (2, 6), (4, 7), (3, 1)]


def arm(economy, loadout=None, clan=CLAN, tag=None):
    team = {"economy": economy, "clan": clan}
    if tag:
        team["tag"] = tag  # added to the label, the results are grouped by label
    if loadout:
        team["loadout"] = loadout
    return team


def game(gid, world, seed, teams, turns):
    # David's game settings: Rich resources, 250 credits, Expert, victory limit 1000 (see sg-results.md E1)
    return {"id": gid, "world": world, "seed": seed, "turns": turns, "play_mode": "simultaneous",
            "opponent": "expert", "start_gold": 250, "raw_resource": 2, "fuel_resource": 2, "gold_resource": 2,
            "alien_derelicts": 0, "victory_limit": 1000, "teams": teams}


def short(world):
    return world.split(".")[0].replace("_", "").lower()


def rotations(arms):
    return [arms[i:] + arms[:i] for i in range(len(arms))]


def write(name, games):
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, name + ".json"), "w") as f:
        json.dump(games, f, indent=1)
    print("%s: %d games" % (name, len(games)))


def main():
    arms1 = [arm("Balanced"), arm("Balanced", BUILDERS), arm("Early Economy"), arm("Early Economy", BUILDERS)]
    bs1 = []
    for world in MAPS:
        for seed in (2101, 2102):
            for r, teams in enumerate(rotations(arms1)):
                bs1.append(game("bs1_%s_s%d_r%d" % (short(world), seed, r), world, seed, teams, 80))
    write("bs1", bs1)

    arms2 = [arm("Early Economy"), arm("Early Economy", BUILDERS), arm("Early Economy", CONSTRUCTORS),
             arm("Early Economy", clan=8, tag="axis")]
    bs2 = []
    for world in MAPS:
        for r, teams in enumerate(rotations(arms2)):
            bs2.append(game("bs2_%s_s2201_r%d" % (short(world), r), world, 2201, teams, 150))
    write("bs2", bs2)

    bs3 = []
    index = 0
    for world in MAPS:
        for seed in (2301, 2302):
            first, second = OTHER_CLANS[index]
            axis = arm("Early Economy", AXIS, clan=AXIS_CLAN)
            others = [arm("Balanced", BUILDERS, clan=first), arm("Balanced", BUILDERS, clan=second)]
            # Axis Inc. in slots 1 and 3 in the first game of a map, in slots 2 and 4 in the second
            teams = [axis, others[0], axis, others[1]] if seed == 2301 else [others[0], axis, others[1], axis]
            bs3.append(game("bs3_%s_s%d" % (short(world), seed), world, seed, teams, 250))
            index += 1
    write("bs3", bs3)


if __name__ == "__main__":
    main()
