#!/usr/bin/env python3
"""Writes the experiment files b1 to b5 of docs/plans/8b-results.md into experiments/.

usage: gen_experiments.py [--b1-seeds 4] [--b2-seeds 2] [--b3-seeds 3] [--b4-seeds 1] [--b5-seeds 2]
"""
import argparse
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "experiments")
MAPS = ["GREEN_3", "DESERT_6"]
LARGE = "LARGE_GREEN.WRL"
PRESETS = ["Balanced", "Expansion", "Industry", "Turtle", "Large Map"]


def game(gid, world, seed, teams, **kw):
    g = {"id": gid, "world": world, "seed": seed, "turns": 100, "play_mode": "simultaneous", "opponent": "expert",
         "start_gold": 150, "raw_resource": 1, "fuel_resource": 1, "gold_resource": 1, "alien_derelicts": 0,
         "teams": [{"economy": t} for t in teams]}
    g.update(kw)
    return g


def short(world):
    return world.split(".")[0].replace("_", "").lower()


def write(name, games):
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, name + ".json"), "w") as f:
        json.dump(games, f, indent=1)
    print(name, len(games), "games")


def b1(seeds):
    games = []
    for s in range(seeds):
        for world in MAPS:
            games.append(game("b1_%s_s%d" % (short(world), 100 + s), world, 100 + s, ["Balanced"] * 4))
    write("b1", games)


def b2(seeds):
    games = []
    for s in range(seeds):
        for world in MAPS:
            for omit in PRESETS[1:]:
                combo = [p for p in PRESETS if p == "Balanced" or p != omit]
                for rot in range(4):
                    order = combo[rot:] + combo[:rot]
                    gid = "b2_%s_s%d_no%s_r%d" % (short(world), 200 + s, omit.replace(" ", "").lower()[:3], rot)
                    games.append(game(gid, world, 200 + s, order))
    write("b2", games)


def b3(seeds):
    games = []
    base = ["Balanced", "Expansion", "Industry", "Turtle", "Large Map", "Balanced", "Balanced", "Balanced"]
    for s in range(seeds):
        rot = (3 * s) % 8
        order = base[rot:] + base[:rot]
        for world in ["GREEN_3", LARGE]:
            games.append(game("b3_%s_s%d" % (short(world), 300 + s), world, 300 + s, order))
    write("b3", games)


def b4_variants():
    """(name, preset, overrides, worlds)"""
    v = []
    for m in (2, 4, 6):
        v.append(("exp_min%d" % m, "Expansion", {"min_mines": m}, MAPS))
    for n in (2, 3):
        v.append(("exp_surv%d" % n, "Expansion", {"surveyors": n}, MAPS))
    for d in (2, 3):
        for t in (30, 40, 60):
            v.append(("ind_div%d_t%d" % (d, t), "Industry", {"factory_divisor": d, "factory_turns": t}, MAPS))
    for st in (120, 150, 180):
        v.append(("tur_stock%d" % st, "Turtle", {"stockpile": st}, MAPS))
    for mm in (10, 12, 16):
        v.append(("tur_max%d" % mm, "Turtle", {"max_mines": mm}, MAPS))
    for m in (4, 6, 8):
        v.append(("lm_min%d" % m, "Large Map", {"min_mines": m}, [LARGE]))
    for n in (2, 3, 4):
        v.append(("lm_surv%d" % n, "Large Map", {"surveyors": n}, [LARGE]))
    for raw, fuel in ((0, 0), (2, 1), (4, 2)):
        v.append(("sur_%d_%d" % (raw, fuel), "Balanced", {"surplus_raw": raw, "surplus_fuel": fuel}, MAPS))
    return v


def b4(seeds, first_seed=400, name="b4"):
    games = []
    for s in range(seeds):
        for vname, preset, over, worlds in b4_variants():
            for world in worlds:
                seed = first_seed + s
                variant = dict(over)
                variant["preset"] = preset
                for swap in (0, 1):
                    teams = [variant, "Balanced"] if not swap else ["Balanced", variant]
                    g = game("%s_%s_%s_s%d_%s" % (name, vname, short(world), seed, "a" if not swap else "b"),
                             world, seed, [])
                    g["teams"] = [{"economy": t} for t in teams]
                    games.append(g)
    write(name, games)


def b5(seeds):
    games = []
    for s in range(seeds):
        for world in MAPS:
            for level, tag in ((0, "poor"), (2, "rich")):
                games.append(game("b5_%s_%s_s%d" % (tag, short(world), 500 + s), world, 500 + s,
                                  ["Balanced", "Expansion", "Industry", "Balanced"],
                                  raw_resource=level, fuel_resource=level, gold_resource=level))
    write("b5", games)


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--b1-seeds", type=int, default=4)
    p.add_argument("--b2-seeds", type=int, default=2)
    p.add_argument("--b3-seeds", type=int, default=3)
    p.add_argument("--b4-seeds", type=int, default=1)
    p.add_argument("--b5-seeds", type=int, default=2)
    a = p.parse_args()
    b1(a.b1_seeds)
    b2(a.b2_seeds)
    b3(a.b3_seeds)
    b4(a.b4_seeds)
    b5(a.b5_seeds)
