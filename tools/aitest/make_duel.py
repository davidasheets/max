#!/usr/bin/env python3
"""Makes saved games of 1 against 1 with two equal bases out of normal saved games (duels.json).

usage: make_duel.py [--duels duels.json] [--binary BINARY] [--out FOLDER] [--saves FOLDER] [--only NAME,NAME]

For every duel the game loads the save, keeps the team "from" with its base, removes all other teams, and gives the same
base, turned by 180 degrees, to the team "to" (src/autoplayduel.hpp). Both get the army of the team "army" of the save.
The result is saved as FOLDER/duel_NAME.dta (default: localtest/duels), with the map files next to it: the folder is the
"saves_dir" of a spec with "saves" (make_experiment.py). The saves can also be loaded in the game itself.

The normal saves are only read. They and the duels hold private games: they do not belong in the repository.
"""
import argparse
import json
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)

import make_experiment
import run

NOBODY = {"auto": [], "areas": False, "follow": False, "wear": False}


def make(duel, saves, out, binary):
    """makes one duel, returns the line of the log that tells what was placed"""
    work = os.path.join(os.path.expanduser("~"), ".cache", "max-aitest", "duels")
    os.makedirs(work, exist_ok=True)
    to = int(duel.get("to", 1))
    teams = [{} for _ in range(max(to, duel.get("from", 0)) + 1)]
    teams[duel.get("from", 0)] = {"human": NOBODY}
    teams[to] = {"profile": "builder"}
    save = "duel_%s.dta" % duel["name"]
    config = {"id": "duel_" + duel["name"], "seed": 1, "turns": 0, "teams": teams,
              "load": os.path.join(saves, duel["file"]), "map_files": [os.path.join(saves, f) for f in duel["map_files"]],
              "duel": {k: duel[k] for k in ("from", "to", "army") if k in duel}, "save_turn": -1, "save_file": save}
    game = run.start_game(config, work, binary, os.path.join(work, "homes"))
    code = game["proc"].wait(300)
    game["log"].close()
    text = ""
    for name in ("console.txt", os.path.join("max-port", "stdout.txt")):
        path = os.path.join(game["home"], name)
        if os.path.isfile(path):
            with open(path, errors="replace") as f:
                text += f.read()
    made = os.path.join(game["home"], "max-port", save)
    line = re.search(r"Autoplay duel: .*", text)
    if code != 0 or not line or not os.path.isfile(made):
        sys.exit("duel %s failed (exit code %s), see %s" % (duel["name"], code, game["home"]))
    shutil.copy(made, os.path.join(out, save))
    for path in config["map_files"]:
        shutil.copy(path, out)
    return line[0]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--duels", default=os.path.join(HERE, "duels.json"))
    parser.add_argument("--binary", default=run.DEFAULT_BINARY)
    parser.add_argument("--out", default=os.path.join(ROOT, "localtest", "duels"))
    parser.add_argument("--saves", default=os.environ.get("AITEST_SAVES"))
    parser.add_argument("--only", default="")
    args = parser.parse_args()
    with open(args.duels) as f:
        spec = json.load(f)
    saves = make_experiment.local_path(args.saves or spec["saves_dir"])
    os.makedirs(args.out, exist_ok=True)
    for duel in spec["duels"]:
        if not args.only or duel["name"] in args.only.split(","):
            print("%s: %s" % (duel["name"], make(duel, saves, args.out, os.path.abspath(args.binary))), flush=True)


if __name__ == "__main__":
    main()
