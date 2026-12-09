#!/usr/bin/env python3
"""Save and load round trip: does a game that is saved and loaded play on like the game that was not?

usage: roundtrip.py SPEC.json GAME_ID [--save-turn N] [--binary BIN] [--out DIR]
       roundtrip.py --experiment EXPERIMENT.json GAME_ID ...

Plays the game twice: A plays all its turns and saves at the start of turn N (going on with the random numbers a load
starts with, the safe save rule); B loads that save as a player does and plays the rest. Both write the state of every
unit and team at the start of turn N (dump_turn), and their per-turn records. The report names:
- state: units and team values that differ right after the load (something the save does not keep or the load sets
  differently);
- play: the first turn and value where B's records differ from A's (the computer players' tasks are not saved, the
  game builds them again after a load, so the games may go apart later; what matters is when and why).
Counters that test games keep outside the save (kills, losses, damage, safety nets) start over in B and are left out.
Exit status 1 when the state after the load differs.
"""
import argparse
import glob
import json
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)

import same_result  # noqa: E402

# counted by the test game itself, not part of the game state: they start over after a load
NOT_SAVED = {"kills", "kills_value", "losses_value", "damage_dealt", "first_attack_turn", "first_hit_turn", "mines_lost",
             "builders_lost", "builders_lost_far", "builders_lost_working", "builders_lost_seen",
             "builders_lost_to_turrets", "builders_lost_to_air", "builders_lost_constructors",
             "builders_lost_distance_sum", "offer_limit_units", "round_limit_turns", "attacks_held_margin", "attacks_held_gather",
             "units_built_class", "build_rates", "factory_turns", "factory_idle_turns", "commander_use",
             "turrets_destroyed", "turrets_destroyed_by", "buildings_destroyed", "building_damage", "attacks",
             "attack_turns", "attack_idle_turns", "switch_uses", "label", "wall_ms", "turn_ms",
             # item 232: the vision metrics start over after a load (nothing seen, no records dropped)
             "map_seen_pct", "map_seen_recent_pct", "records_forgotten", "records_disproved", "records_explained",
             "damage_from_unseen", "hits_from_unseen",
             # step 4: the watch posts are the explore task's, which a loaded game builds again
             "watchers", "watch_counts", "explore_counts", "scout_tasks"}


def load_game(args):
    if args.experiment:
        games = json.load(open(args.experiment))
    else:
        out = os.path.join(args.out, "experiment.json")
        subprocess.run([sys.executable, os.path.join(HERE, "make_experiment.py"), args.spec, "--out", out], check=True,
                       stdout=subprocess.DEVNULL)
        games = json.load(open(out))
    for game in games:
        if game["id"] == args.game:
            return game
    sys.exit("no game %s" % args.game)


def run(entry, name, args):
    path = os.path.join(args.out, name + ".json")
    with open(path, "w") as f:
        json.dump([entry], f)
    env = dict(os.environ, AITEST_KEEP_HOMES="1", AITEST_HOMES=os.path.join(args.out, "homes"))
    subprocess.run([sys.executable, os.path.join(HERE, "run.py"), path, "--out", os.path.join(args.out, "results"),
                    "--binary", args.binary, "--jobs", "1"], env=env, check=True, stdin=subprocess.DEVNULL)
    return os.path.join(args.out, "results", entry["id"] + ".jsonl")


def compare_state(a, b):
    """lines describing the differences of two state dumps"""
    lines = []
    units_a = {(u["team"], u["id"]): u for u in a["units"]}
    units_b = {(u["team"], u["id"]): u for u in b["units"]}
    for key in sorted(set(units_a) - set(units_b)):
        lines.append("unit %s (type %d) only in A" % (key, units_a[key]["type"]))
    for key in sorted(set(units_b) - set(units_a)):
        lines.append("unit %s (type %d) only in B" % (key, units_b[key]["type"]))
    for key in sorted(set(units_a) & set(units_b)):
        for field in units_a[key]:
            if units_a[key][field] != units_b[key].get(field):
                lines.append("unit %s (type %d) %s: %s / %s" % (key, units_a[key]["type"], field, units_a[key][field],
                                                                units_b[key].get(field)))
    for team in sorted(set(a["teams"]) | set(b["teams"])):
        ta, tb = a["teams"].get(team, {}), b["teams"].get(team, {})
        for field in sorted(set(ta) | set(tb)):
            if ta.get(field) != tb.get(field):
                lines.append("team %s %s: %s / %s" % (team, field, ta.get(field), tb.get(field)))
    return lines


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("spec", nargs="?")
    parser.add_argument("game")
    parser.add_argument("--experiment")
    parser.add_argument("--save-turn", type=int, default=0, help="default: half of the game's turns")
    parser.add_argument("--binary", default=os.path.join(ROOT, "build", "linux-x64-release", "max-port"))
    parser.add_argument("--out", default=None)
    args = parser.parse_args()
    if not args.spec and not args.experiment:
        sys.exit(__doc__)

    args.out = os.path.abspath(args.out or os.path.join(HERE, "results", "roundtrip", args.game))
    shutil.rmtree(args.out, ignore_errors=True)
    os.makedirs(args.out)
    game = load_game(args)
    turns = int(game["turns"])
    save_turn = args.save_turn or max(2, turns // 2)

    a = dict(game, id=game["id"] + "_A", save_turn=save_turn, save_file="roundtrip.dta", dump_turn=save_turn,
             dump_file=os.path.join(args.out, "A_state.json"))
    a_records = run(a, "A", args)
    saves = glob.glob(os.path.join(args.out, "homes", "A", a["id"], "**", "roundtrip.dta"), recursive=True)
    if not saves:
        sys.exit("A did not write its save (did the game reach turn %d?)" % save_turn)
    save = os.path.join(args.out, "roundtrip.dta")
    shutil.copy(saves[0], save)

    b = {k: v for k, v in game.items() if k not in ("world", "rules")}
    b.update(id=game["id"] + "_B", load=save, player_load=True, turns=turns - save_turn, dump_turn=save_turn,
             dump_file=os.path.join(args.out, "B_state.json"))
    b_records = run(b, "B", args)

    state = compare_state(json.load(open(a["dump_file"])), json.load(open(b["dump_file"])))
    print("round trip of %s, saved at turn %d:" % (game["id"], save_turn))
    print("  state after the load: %s" % ("the same" if not state else "%d differences" % len(state)))
    for line in state[:40]:
        print("    " + line)

    same_result.IGNORED |= NOT_SAVED
    # the records of the save turn itself are written before the loaded game has built its computer players' tasks
    # again (idle builders etc.); the state dump compares that turn, the play starts at the next one
    ra = {k: v for k, v in same_result.records(a_records).items() if (k[0] or 0) > save_turn}
    rb = {k: v for k, v in same_result.records(b_records).items() if (k[0] or 0) > save_turn}
    diff = same_result.first_difference(ra, rb)
    if diff is None:
        print("  play after the load: the same to the end")
    else:
        turn, team, field, va, vb = diff
        print("  play after the load: first difference turn %s team %s %s: %s / %s" % (turn, team, field, va, vb))

    # the summary for roundtrip_plan.py
    with open(os.path.join(args.out, "result.json"), "w") as f:
        json.dump({"game": game["id"], "save_turn": save_turn, "state_differences": state,
                   "first_play_difference": list(diff) if diff else None,
                   "assets_a": final_assets(ra), "assets_b": final_assets(rb)}, f, indent=1, default=str)
    sys.exit(1 if state else 0)


def final_assets(recs):
    """the asset value of every team at the last turn of the records"""
    final = {k: v for k, v in recs.items() if k[2]} or recs
    if not final:
        return {}
    last = max(k[0] or 0 for k in final)
    return {str(k[1]): v.get("asset_value") for k, v in final.items() if (k[0] or 0) == last}


if __name__ == "__main__":
    main()
