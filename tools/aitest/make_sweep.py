#!/usr/bin/env python3
"""Crash sweep: an experiment of short games with random settings, to be played with a debug build (asserts on).

usage: make_sweep.py [--games N] [--seed S] [--out experiments/sweep.json]
then:  run.py experiments/sweep.json --binary build/linux-x64-debug/max-port

Every game draws its own settings: 2-8 teams, a planet, start gold, resources, alien derelicts, turn based or
simultaneous moves, the victory type, the rules (each on or off, sometimes Original game), and per team an AI economy
preset or random AI economy values (every value of src/aieconomy.cpp within its range), a strategy and a clan. The
failures (crash, assert, timeout) are in results/NAME/failures.jsonl; plan_status.py lists them.
"""
import argparse
import json
import os
import random
import re

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))

PLANETS = ["%s_%d" % (kind, n) for kind in ("SNOW", "CRATER", "GREEN", "DESERT") for n in range(1, 7)]
PRESETS = ["Balanced", "Expansion", "Industry", "Turtle", "Large Map", "Fortress", "Early Economy"]
RULES = ["repair_upgrades", "supply_busy_builders", "bulldozer_pile_fix", "target_clearing_bulldozers",
         "line_builders_wait", "transport_builders", "factory_keeps_progress", "mining_spare_capacity"]


def economy_ranges():
    """(key, minimum, maximum, step) of every AI economy value, read from src/aieconomy.cpp"""
    text = open(os.path.join(ROOT, "src", "aieconomy.cpp")).read()
    ranges = []
    for key, low, high, step in re.findall(r'\{"(ai_economy_[a-z_]+)",\s*[^,]+,\s*(-?\d+),\s*([^,]+),\s*(\d+)\}', text):
        high = high.strip()
        if not high.lstrip("-").isdigit():
            high = "8" if "BUILD_SPEED" in high else "1"  # AI_BUILD_SPEED_COUNT - 1
        ranges.append((key, int(low), int(high), int(step)))
    return ranges


def generate(count, seed, name):
    """the games of a sweep: count games with settings drawn from seed, ids name_000 ..."""
    rng = random.Random(seed)
    ranges = economy_ranges()
    games = []

    for i in range(count):
        teams = []
        for _ in range(rng.choice([2, 3, 4, 4, 4, 5, 6, 8])):
            team = {"strategy": rng.randint(0, 10), "clan": rng.randint(0, 8)}
            if rng.random() < 0.5:
                team["economy"] = rng.choice(PRESETS)
                team["tag"] = team["economy"].replace(" ", "_")
            else:
                economy = {"preset": rng.choice(PRESETS)}
                for key, low, high, step in ranges:
                    if rng.random() < 0.4:
                        economy[key] = low + step * rng.randint(0, (high - low) // step)
                team["economy"] = economy
                team["tag"] = "random"
            teams.append(team)

        turns = rng.choice([40, 60, 80, 100, 120])
        victory = rng.choice(["duration", "duration", "score", "elimination"])
        game = {"id": "%s_%04d" % (name, i), "seed": 1000 + i, "world": rng.choice(PLANETS), "turns": turns,
                "teams": teams, "opponent": rng.choice(["average", "expert", "master", "god"]),
                "start_gold": rng.choice([0, 75, 150, 250]), "raw_resource": rng.randint(0, 2),
                "fuel_resource": rng.randint(0, 2), "gold_resource": rng.randint(0, 2),
                "alien_derelicts": rng.randint(0, 2), "play_mode": rng.choice(["simultaneous", "turn_based"]),
                "victory_type": victory, "victory_limit": turns + 100 if victory == "duration" else 400,
                "timeout": 60 * turns}
        if rng.random() < 0.3:
            game["eliminate_units"] = rng.randint(1, 5)
            game["eliminate_turns"] = rng.randint(1, 4)
        rules = {rule: rng.randint(0, 1) for rule in RULES if rng.random() < 0.5}
        if rng.random() < 0.15:
            rules["original_game"] = 1
        if rules:
            game["rules"] = rules
        games.append(game)

    return games


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--games", type=int, default=200)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--name", default="sweep")
    parser.add_argument("--out", default=None)
    args = parser.parse_args()

    games = generate(args.games, args.seed, args.name)

    path = args.out or os.path.join(HERE, "experiments", args.name + ".json")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        json.dump(games, f, indent=1)
    print("%s: %d games -> %s" % (args.name, len(games), path))


if __name__ == "__main__":
    main()
