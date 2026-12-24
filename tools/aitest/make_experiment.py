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
"switches" (the test switches of src/autoplay.hpp), "loadout", "opponent" (the level of that team: clueless ... god, or
"game") and "cheating" (its cheating: by_level, none, tolerable, shameless, insufferable, or "game"; the key "cheating" in
"game" sets it for all teams). The arm's name is put in its "tag", so the results group by it.

Layouts:
- "rotate" (default): every game has the arms in the team slots in turn (arm i in slot i, cycling when there are more
  slots than arms), and each map and seed is played once per rotation, so every arm starts from every slot. Best for
  comparing arms against each other in the same games (paired comparison).
- "versus_first": the first arm is the base; every other arm plays one game per map, seed and slot against base teams
  in all other slots. Best for "is this change better than the base" questions. "reference": the arm plan_report.py
  compares the others with (default: Auto if it is an arm).

Game variants: "variants": {"today": {}, "original": {"rules": {"original_game": 1}}} plays every game once per variant,
with the variant's game settings over those of "game" ("rules" is an object of game settings of the rules, e.g.
"original_game", "repair_upgrades", see src/settings.cpp; a rule is a setting of the whole game, so rules can only be
compared between games, not between teams of one game). The variant's name goes in the game id and after the arm name
in the tag ("Balanced_original"). plan_report.py compares each variant with the first one, game by game (same map, seed
and slot order). A variant may have its own "seeds" (instead of those of the spec): the same number of games then covers
more seeds, which helps when the arms are compared within each variant; the variants themselves cannot be compared game
by game then.

Crash sweep: "sweep": {"games": 1000, "seed": 1} makes that many short games with random settings (make_sweep.py)
instead of arms, maps and seeds; "timeout" in the spec's top level or "game" caps each game.

Random AI search: "random_ai": {"games": 1000, "seed": 71, "share": 0.3, "research": true} instead of arms makes games
whose teams draw random AI economy values and research weights (random_ai.py, which also writes the report). With
"settings" in it, the teams are a base team with random mixes of these settings, every mix from every seat (screening.py).

Save and load round trip: a spec with "roundtrip": {"games": 40, "save_turn": 50} is played by roundtrip_plan.py
(run_plan.sh calls it): the first games of the experiment are each played twice, saved and loaded, see roundtrip.py.

Same game, same result: "repeat": 2 (or more) plays every game that many times (ids ending in _rep2, _rep3 ...);
same_result.py compares the copies turn by turn, and plan_report.py counts only the first copy.

With "load": "<save file>" in the spec, the games start from that saved game instead of a new map ("maps" and the world
settings are then ignored); the arms apply to the teams of the save in order.

Several saves: "saves": [{"name": "b2", "file": "save12.dta", "turns": 40}, ...] plays every arm from every save, for
every seed and mode: all computer teams of the save play the arm. "saves_dir" is the folder of the files (or the
environment variable AITEST_SAVES; a Windows path is fine in WSL), "map_files" are the files of the save's map when it
is not one of the original planets (in that folder, or a full path). "target" is the team the arms play against (the
team number less one, default 0), and "modes" names what plays it: {"still": {"human": {"auto": []}}, "played": {}}; an
entry with "human" keeps the human player of the save, whom nobody plays. saves_report.py compares the arms.
"""
import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))


def resolve_loadout(value, spec_dir):
    if value is None or isinstance(value, dict):
        return value
    if not isinstance(value, str):
        sys.exit("loadout must be an object or a path to a loadout JSON file")
    for base in (os.getcwd(), spec_dir, HERE, ROOT):
        path = os.path.join(base, value)
        if os.path.isfile(path):
            with open(path) as f:
                return json.load(f)
    sys.exit("loadout file not found: %s" % value)


def local_path(path):
    """a Windows path as WSL sees it"""
    if os.name == "posix" and len(path) > 2 and path[1] == ":":
        return "/mnt/" + path[0].lower() + path[2:].replace("\\", "/")
    return path


def saved_games(spec, name):
    """the games of a spec with "saves" (see the text at the top of the file)"""
    folder = local_path(os.environ.get("AITEST_SAVES") or spec.get("saves_dir", "."))
    find = lambda file: os.path.join(folder, local_path(file))
    target = int(spec.get("target", 0))
    teams = int(spec.get("teams", 4))
    map_files = [find(file) for file in spec.get("map_files", [])]
    missing = [p for p in map_files + [find(s["file"]) for s in spec["saves"]] if not os.path.isfile(p)]
    if missing:
        sys.exit("%s: missing %s (set \"saves_dir\" in the spec or AITEST_SAVES)" % (name, ", ".join(missing)))
    out = []
    for save in spec["saves"]:
        for seed in spec.get("seeds", [1]):
            for mode, entry in (spec.get("modes") or {"played": {}}).items():
                for arm, settings in spec["arms"].items():
                    slots = [dict(entry, tag=mode) if i == target else dict(settings, tag=arm.replace(" ", "_"))
                             for i in range(teams)]
                    game = {"id": "_".join([name, save["name"], "s%s" % seed, mode, arm]).replace(" ", "").lower(),
                            "seed": seed, "turns": int(save.get("turns", spec.get("turns", 30))), "teams": slots,
                            "load": find(save["file"]), "map_files": map_files,
                            "save_key": {"save": save["name"], "mode": mode, "seed": seed, "arm": arm}}
                    game.update(spec.get("game", {}))
                    out.append(game)
    return out


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("spec")
    parser.add_argument("--out", default=None)
    args = parser.parse_args()

    with open(args.spec) as f:
        spec = json.load(f)

    name = spec.get("name") or os.path.splitext(os.path.basename(args.spec))[0]

    if "sweep" in spec or "random_ai" in spec:
        sys.path.insert(0, HERE)
        if "sweep" in spec:
            import make_sweep

            sweep = spec["sweep"]
            games = make_sweep.generate(int(sweep.get("games", 200)), int(sweep.get("seed", 1)), name)
            timeout = spec.get("timeout", spec.get("game", {}).get("timeout"))
            if timeout:
                for game in games:
                    game["timeout"] = min(int(timeout), game["timeout"])
        else:
            if "settings" in spec["random_ai"]:
                import screening

                games = screening.generate(spec, name)
            else:
                import random_ai

                games = random_ai.generate(spec, name)
            # the run's settings beside its results, for the report (share asked for, seed)
            results = os.path.join(HERE, "results", name)
            os.makedirs(results, exist_ok=True)
            with open(os.path.join(results, "random_ai_spec.json"), "w") as f:
                json.dump(spec, f, indent=2)
        path = args.out or os.path.join(HERE, "experiments", name + ".json")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w") as f:
            json.dump(games, f, indent=1)
        print("%s: %d games -> %s" % (name, len(games), path))
        return
    if "saves" in spec:
        games = saved_games(spec, name)
        path = args.out or os.path.join(HERE, "experiments", name + ".json")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w") as f:
            json.dump(games, f, indent=1)
        print("%s: %d games -> %s" % (name, len(games), path))
        return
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
    variants = spec.get("variants") or {None: {}}
    if not isinstance(variants, dict):
        sys.exit("variants must be an object of name: game settings")
    repeat = int(spec.get("repeat", 1))
    if repeat < 1:
        sys.exit("repeat must be 1 or more")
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

    spec_dir = os.path.dirname(os.path.abspath(args.spec))
    team_defaults = dict(spec.get("team_defaults", {}))
    if "loadout" in team_defaults:
        team_defaults["loadout"] = resolve_loadout(team_defaults["loadout"], spec_dir)

    def team(arm, variant):
        entry = dict(team_defaults)
        entry.update(arms[arm])
        if "loadout" in entry:
            entry["loadout"] = resolve_loadout(entry["loadout"], spec_dir)
        entry["tag"] = arm.replace(" ", "_") + ("_" + variant.replace(" ", "_") if variant else "")
        return entry

    def game_id(*parts):
        return "_".join(str(p).replace(".", "").replace(" ", "").lower() for p in parts if p is not None)

    games = []
    for variant in variants:
        settings = variants[variant]
        if not isinstance(settings, dict):
            sys.exit("variant %s must be an object of game settings" % variant)
        for world in maps:
            for seed in settings.get("seeds", seeds):
                if layout == "rotate":
                    rotations = len(arm_names) if len(arm_names) <= teams else teams
                    for r in range(max(rotations, 1)):
                        slots = [team(arm_names[(i + r) % len(arm_names)], variant) for i in range(teams)]
                        games.append((game_id(name, world, "s%s" % seed, variant, "r%d" % r), world, seed, slots,
                                      variant))
                elif layout == "versus_first":
                    base = arm_names[0]
                    for arm in arm_names[1:]:
                        for slot in range(teams):
                            slots = [team(arm if i == slot else base, variant) for i in range(teams)]
                            games.append((game_id(name, world, "s%s" % seed, variant, arm, "p%d" % slot), world, seed,
                                          slots, variant))
                else:
                    sys.exit("unknown layout %s" % layout)

    out = []
    for gid, world, seed, slots, variant in games:
        g = {"id": gid, "seed": seed, "turns": turns, "teams": slots}
        g.update(base_game)
        settings = variants[variant]
        rules = dict(base_game.get("rules", {}))
        rules.update(settings.get("rules", {}))
        g.update({k: v for k, v in settings.items() if k not in ("rules", "seeds")})
        if rules:
            g["rules"] = rules
        if load:
            g["load"] = load
        else:
            g["world"] = world
        out.append(g)
        for copy in range(2, repeat + 1):
            again = dict(g)
            again["id"] = "%s_rep%d" % (gid, copy)
            out.append(again)

    path = args.out or os.path.join(HERE, "experiments", name + ".json")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        json.dump(out, f, indent=1)
    print("%s: %d games -> %s" % (name, len(out), path))


if __name__ == "__main__":
    main()
