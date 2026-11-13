#!/usr/bin/env python3
"""Writes the experiment files of docs/plans/ai-economy-drivers.md into experiments/.

usage: gen_economy_drivers.py

ec1: one change at a time against Early Economy, 4 teams in every game, slots rotated (every arm plays every slot once
     per map and seed): Early Economy; + 4 surveyors; + stock not counted (stockpile 0 and the test switch
     builder_stock 0: neither the stored material nor the material in the builders holds back mines); + the 5C 4E
     start (loadouts/builders_5c4e.json). 2 maps x 2 seeds x 4 rotations = 16 games of 100 turns.
ec2: the changes together over 150 turns, with the outcome of the games: Early Economy; combined (4 surveyors, stock not
     counted, the 5C 4E start with 3 surveyors, loadouts/builders_5c4e3s.json); combined + constructor_cap 12 (the best switch of sg-results E3); Balanced with the computer's own
     purchase (the original game). 2 maps x 1 seed x 4 rotations = 8 games.
All teams are clan 3 (Von Griffin: no economy advantage, no loadout rules) so the loadout's free units match.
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


START_5C4E = load("builders_5c4e")
# the same with 2 more surveyors (248 credits): the combined arms start with the surveyors they want
START_5C4E3S = load("builders_5c4e3s")



def arm(economy="Early Economy", values=None, switches=None, loadout=None):
    team = {"clan": CLAN}
    team["economy"] = dict({"preset": economy}, **values) if values else economy
    if switches:
        team["switches"] = switches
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
    base = arm()
    surveyors = arm(values={"surveyors": 4})
    no_stock = arm(values={"stockpile": 0}, switches={"builder_stock": 0})
    start = arm(loadout=START_5C4E)
    combined = arm(values={"surveyors": 4, "stockpile": 0}, switches={"builder_stock": 0}, loadout=START_5C4E3S)
    combined_cap = arm(values={"surveyors": 4, "stockpile": 0}, switches={"builder_stock": 0, "constructor_cap": 12},
                       loadout=START_5C4E3S)
    balanced = arm("Balanced")

    ec1 = []
    for world in MAPS:
        for seed in (2401, 2402):
            for r, teams in enumerate(rotations([base, surveyors, no_stock, start])):
                ec1.append(game("ec1_%s_s%d_r%d" % (short(world), seed, r), world, seed, teams, 100))
    write("ec1", ec1)

    ec2 = []
    for world in MAPS:
        for r, teams in enumerate(rotations([base, combined, combined_cap, balanced])):
            ec2.append(game("ec2_%s_s2501_r%d" % (short(world), r), world, 2501, teams, 150))
    write("ec2", ec2)


if __name__ == "__main__":
    main()
