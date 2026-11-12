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


# ---------------------------------------------------------------------------------------------------------------
# Batch SG-T (docs/plans/batch-sg-tests.md): experiments sg0 (E0) ... sg5 (E5)
# ---------------------------------------------------------------------------------------------------------------
SG_MAPS = ["NORMAL_GREEN.WRL", "GREEN_3", "DESERT_6"]
SG_TURNS = 250  # --turns changes it for sg3 and sg4 (the length of the base games stays 250 in sg1)
FORTRESS_STRATEGY = 10  # AI_STRATEGY_FORTRESS
EE = {"preset": "Early Economy"}
SWITCH_TESTS = [("reserve", 3), ("constructor_cap", 12), ("idle_ok", 1), ("storage_cap", 2000), ("survey_ring", 1),
                ("mine_reach", 20), ("factory_per_mines", 4)]


def sgame(gid, world, seed, teams, **kw):
    """David's settings: Rich, 250 gold, expert, 250 turns, victory_limit 1000 (duration)."""
    g = {"id": gid, "world": world, "seed": seed, "turns": SG_TURNS, "play_mode": "simultaneous", "opponent": "expert",
         "start_gold": 250, "raw_resource": 2, "fuel_resource": 2, "gold_resource": 2, "alien_derelicts": 0,
         "victory_limit": 1000, "teams": [sg_team(t) for t in teams]}
    g.update(kw)
    return g


def sg_team(spec):
    """spec: a preset name, or {"preset": P, "values": {...}, "switches": {...}, "strategy": N}"""
    if isinstance(spec, str):
        return {"economy": spec}
    entry = {}
    if spec.get("values"):
        economy = dict(spec["values"])
        economy["preset"] = spec["preset"]
        entry["economy"] = economy
    else:
        entry["economy"] = spec["preset"]
    if spec.get("switches"):
        entry["switches"] = dict(spec["switches"])
    if spec.get("strategy"):
        entry["strategy"] = spec["strategy"]
    return entry


def with_switch(spec, **switches):
    spec = dict(spec) if not isinstance(spec, str) else {"preset": spec}
    spec["switches"] = dict(spec.get("switches", {}), **switches)
    return spec


def with_values(spec, **values):
    spec = dict(spec) if not isinstance(spec, str) else {"preset": spec}
    spec["values"] = dict(spec.get("values", {}), **values)
    return spec


def in_slot(spec, others, slot):
    """the team list with spec in 1-based slot, the others in the remaining slots"""
    teams = list(others)
    teams.insert(slot - 1, spec)
    return teams


def sg_world_short(world):
    return short(world)


def sg0():
    """E0 checks: 2 teams 20 turns, the 4-team timing game (= the E1 cell, copy it to results/sg1), 8 teams
    LARGE_GREEN 60 turns, a score game, and one 60 turn game per switch (the switch on team 1 only)."""
    games = [sgame("e0_two", "NORMAL_GREEN.WRL", 1, ["Early Economy", "Balanced"], turns=20),
             sgame("e1_ee_normalgreen_s1001_slot1", "NORMAL_GREEN.WRL", 1001, in_slot("Early Economy", ["Balanced"] * 3, 1)),
             sgame("e0_large8", LARGE, 1, ["Early Economy", "Balanced", "Fortress", "Balanced", "Balanced", "Balanced",
                                          "Balanced", "Balanced"], turns=60),
             sgame("e0_score", "NORMAL_GREEN.WRL", 2, ["Early Economy"] * 4, turns=150, victory_type="score",
                   victory_limit=500)]
    for name, value in SWITCH_TESTS:
        games.append(sgame("e0_sw_%s" % name, "NORMAL_GREEN.WRL", 3,
                           [with_switch("Early Economy", **{name: value})] + ["Early Economy"] * 3, turns=60))
    games.append(sgame("e0_sw_no_end_estimate", "NORMAL_GREEN.WRL", 3,
                       [with_switch("Early Economy", no_end_estimate=1)] + ["Early Economy"] * 3, turns=60,
                       victory_limit=60))
    write("sg0", games)


def sg1(seeds=(1001, 1002), maps=SG_MAPS, lean=False):
    """E1: one team of the preset against 3 Balanced in slot 1 and slot 3, 4 x Balanced, 4 x Early Economy.
    lean: Early Economy (the base of E3 and E4) in slots 1 and 3, the other presets in slot 1 only."""
    games = []
    presets = [("ee", "Early Economy", 0), ("exp", "Expansion", 0), ("lm", "Large Map", 0),
               ("fort", "Fortress", FORTRESS_STRATEGY)]
    for seed in seeds:
        for world in maps:
            w = sg_world_short(world)
            games.append(sgame("e1_bal4_%s_s%d" % (w, seed), world, seed, ["Balanced"] * 4))
            games.append(sgame("e1_ee4_%s_s%d" % (w, seed), world, seed, ["Early Economy"] * 4))
            for slot in (1, 3):
                for tag, preset, strategy in presets:
                    if lean and slot == 3 and tag != "ee":
                        continue
                    spec = {"preset": preset}
                    if strategy:
                        spec["strategy"] = strategy
                    games.append(sgame("e1_%s_%s_s%d_slot%d" % (tag, w, seed, slot), world, seed,
                                       in_slot(spec, ["Balanced"] * 3, slot)))
    write("sg1", games)


def sg2(seeds=(1001, 1002), maps=SG_MAPS):
    """E2: Early Economy against 3 Balanced, 100 turns, victory_limit 100. The victory_limit 1000 side is the first
    100 turns of the E1 slot 1 games (the turn limit does not change the play)."""
    games = []
    for seed in seeds:
        for world in maps:
            games.append(sgame("e2_vl100_%s_s%d" % (sg_world_short(world), seed), world, seed,
                               in_slot("Early Economy", ["Balanced"] * 3, 1), turns=100, victory_limit=100))
    write("sg2", games)


def sg3(seeds=(1001, 1002), maps=SG_MAPS):
    """E3: the base (Early Economy, slot 1, against 3 Balanced) is the E1 cell; base plus one switch."""
    games = []
    for name, value in SWITCH_TESTS:
        for seed in seeds:
            for world in maps:
                games.append(sgame("e3_%s%d_%s_s%d" % (name, value, sg_world_short(world), seed), world, seed,
                                   in_slot(with_switch("Early Economy", **{name: value}), ["Balanced"] * 3, 1)))
    # no_end_estimate in a score game: four Early Economy teams, the switch on teams 1 and 2
    for seed in seeds[:2]:
        for world in maps[:2]:
            w = sg_world_short(world)
            sw = with_switch("Early Economy", no_end_estimate=1)
            games.append(sgame("e3_noend_on_%s_s%d" % (w, seed), world, seed, [sw, sw, "Early Economy", "Early Economy"],
                               turns=250, victory_type="score", victory_limit=500))
            games.append(sgame("e3_noend_off_%s_s%d" % (w, seed), world, seed, ["Early Economy"] * 4,
                               turns=250, victory_type="score", victory_limit=500))
    write("sg3", games)


def sg4(round_no, incumbent, variants, seed, maps=SG_MAPS):
    """One round of the tuning loop. incumbent: a team spec (see sg_team); variants: {name: spec}. 3 maps x 1 seed x
    slots 1 and 3 against 3 Balanced; the incumbent is played again in the same cells."""
    games = []
    entries = dict(variants)
    entries["incumbent"] = incumbent
    for name, spec in entries.items():
        for world in maps:
            for slot in (1, 3):
                games.append(sgame("e4r%d_%s_%s_s%d_slot%d" % (round_no, name, sg_world_short(world), seed, slot), world,
                                   seed, in_slot(spec, ["Balanced"] * 3, slot)))
    write("sg4r%d" % round_no, games)


def sg5(candidate, seeds=(2001, 2002, 2003), maps=SG_MAPS, large_seeds=(2001, 2002)):
    """E5: fresh seeds. The candidate against 3 Balanced, against 3 Early Economy, four of it together, 8 teams on
    LARGE_GREEN, a turn based set and a score game set (3 maps x 1 seed)."""
    games = []
    for i, seed in enumerate(seeds):
        for world in maps:
            w = sg_world_short(world)
            slot = 1 if i % 2 == 0 else 3
            games.append(sgame("e5_vsbal_%s_s%d" % (w, seed), world, seed, in_slot(candidate, ["Balanced"] * 3, slot)))
            games.append(sgame("e5_vsee_%s_s%d" % (w, seed), world, seed,
                               in_slot(candidate, ["Early Economy"] * 3, slot)))
            games.append(sgame("e5_cand4_%s_s%d" % (w, seed), world, seed, [candidate] * 4))
    for seed in large_seeds:
        fort = {"preset": "Fortress", "strategy": FORTRESS_STRATEGY}
        games.append(sgame("e5_large8_s%d" % seed, LARGE, seed,
                           [candidate, "Early Economy", fort] + ["Balanced"] * 5))
    for world in maps:
        w = sg_world_short(world)
        games.append(sgame("e5_turnbased_%s_s2101" % w, world, 2101, in_slot(candidate, ["Balanced"] * 3, 1),
                           play_mode="turn_based"))
        games.append(sgame("e5_score_%s_s2101" % w, world, 2101, in_slot(candidate, ["Balanced"] * 3, 1),
                           victory_type="score", victory_limit=500))
    write("sg5", games)


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--b1-seeds", type=int, default=4)
    p.add_argument("--b2-seeds", type=int, default=2)
    p.add_argument("--b3-seeds", type=int, default=3)
    p.add_argument("--b4-seeds", type=int, default=1)
    p.add_argument("--b5-seeds", type=int, default=2)
    p.add_argument("--sg", default="", help="write only these SG-T experiments: sg0,sg1,sg2,sg3,sg5 (sg4 and sg5 with "
                   "a candidate need --spec FILE: a JSON team spec)")
    p.add_argument("--spec", default="", help="JSON file with the incumbent / candidate team spec for sg4 / sg5")
    p.add_argument("--lean", action="store_true", help="sg1: Early Economy in slots 1 and 3, the rest in slot 1")
    p.add_argument("--turns", type=int, default=250, help="turns of the games of sg3, sg4, sg5 (default 250)")
    p.add_argument("--round", type=int, default=1)
    p.add_argument("--variants", default="", help="sg4: JSON file {name: spec}")
    p.add_argument("--seed", type=int, default=3001)
    p.add_argument("--seeds", default="", help="sg1/sg2/sg3/sg5: comma separated seeds")
    p.add_argument("--maps", default="", help="comma separated worlds (default NORMAL_GREEN.WRL,GREEN_3,DESERT_6)")
    a = p.parse_args()
    if a.sg:
        SG_TURNS = a.turns
        kw = {}
        if a.lean:
            kw["lean"] = True
        if a.seeds:
            kw["seeds"] = tuple(int(x) for x in a.seeds.split(","))
        if a.maps:
            kw["maps"] = a.maps.split(",")
        for name in a.sg.split(","):
            if name == "sg0":
                sg0()
            elif name == "sg1":
                SG_TURNS = 250
                sg1(**kw)
            elif name in ("sg2", "sg3"):
                kw.pop("lean", None)
                globals()[name](**kw)
            elif name == "sg4":
                sg4(a.round, json.load(open(a.spec)), json.load(open(a.variants)), a.seed,
                    **({"maps": kw["maps"]} if "maps" in kw else {}))
            elif name == "sg5":
                sg5(json.load(open(a.spec)), **kw)
        raise SystemExit(0)
    b1(a.b1_seeds)
    b2(a.b2_seeds)
    b3(a.b3_seeds)
    b4(a.b4_seeds)
    b5(a.b5_seeds)
