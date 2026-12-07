#!/usr/bin/env python3
"""Confirmation of commander training results (item 170): fixed worlds, Balanced opponents only.

The training scores its center policy on only 4 mirrored worlds per generation, new maps and seeds every time and half
of them against Hall-of-Fame opponents, so its history is noisy and not comparable between generations. This script
plays a few policies on the SAME fixed set of mirrored worlds against Balanced only, set up exactly like the training
games (base arm, clan, loadout, start gold, resources, regimes, opponent level), and scores them with the training's
own fitness (score_mirror_pair), with standard errors and paired differences against the arm without a commander.

Usage (WSL, from the repository):
    python3 tools/aitest/confirm_commander.py make  [--train cmd_elim144_axis] [--worlds 16] [--arms ...]
    python3 tools/aitest/run.py tools/aitest/results/commander/cmd_elim144_axis_confirm/experiment.json \\
        --out tools/aitest/results/commander/cmd_elim144_axis_confirm --jobs 10 \\
        --binary build/linux-x64-release/max-port
    python3 tools/aitest/confirm_commander.py score [--train cmd_elim144_axis]

`make` copies the policy files into the confirmation folder, so the training going on does not change them.
Default arms: best (best_policy.json), latest (latest_policy.json), g003 (gen_003/center.json), none (no commander).
An arm is NAME=PATH (a policy JSON) or NAME=none; PATH may be relative to the training folder.
"""
import argparse
import json
import math
import os
import random
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import train_commander as tc  # noqa: E402  (ELIM144_REGIMES, read_final, score_mirror_pair)

DEFAULT_ARMS = ["best=best_policy.json", "latest=latest_policy.json", "g003=gen_003/center.json", "none=none"]


def load_base_arm(path):
    """The candidate base arm as train_commander builds it from an evolve best.json."""
    with open(path) as f:
        loaded = json.load(f)
    base = {k: v for k, v in loaded.items() if k in ("economy", "research", "strategy", "switches", "phases")}
    ph = base.get("phases")
    if isinstance(ph, dict) and any(k.startswith("phase_") for k in ph):
        nested = {"early_until": int(ph.get("phase_early_until", ph.get("early_until", 35))),
                  "mid_until": int(ph.get("phase_mid_until", ph.get("mid_until", 75)))}
        for p in ("early", "mid", "late"):
            pref = f"phase_{p}_"
            p_obj = {k[len(pref):]: int(v) for k, v in ph.items()
                     if k.startswith(pref) and not k.endswith("_until") and int(v) >= 0}
            if p_obj:
                nested[p] = p_obj
        base["phases"] = nested
    base.setdefault("switches", {"smart_strategy": 1, "counter_build": 1})
    return base


def mean_se(values):
    n = len(values)
    if n == 0:
        return float("nan"), float("nan")
    m = sum(values) / n
    if n < 2:
        return m, float("nan")
    var = sum((v - m) ** 2 for v in values) / (n - 1)
    return m, math.sqrt(var / n)


def cmd_make(args, train_dir, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    base_arm = load_base_arm(args.base_arm)
    with open(args.loadout) as f:
        loadout = json.load(f)

    def team(entry):
        out = dict(entry)
        out["clan"] = args.clan
        out["loadout"] = loadout
        return out

    arms = []
    for spec in args.arms:
        name, _, path = spec.partition("=")
        if not name or not path:
            sys.exit(f"confirm_commander: bad arm '{spec}', use NAME=PATH or NAME=none")
        if path == "none":
            arms.append((name, None))
            continue
        src = path if os.path.isabs(path) else os.path.join(train_dir, path)
        if not os.path.exists(src):
            sys.exit(f"confirm_commander: policy file not found: {src}")
        dst = os.path.join(out_dir, f"policy_{name}.json")
        shutil.copyfile(src, dst)
        arms.append((name, os.path.abspath(dst)))

    rng = random.Random(args.seed)
    regimes = tc.ELIM144_REGIMES
    worlds = []
    for w in range(args.worlds):
        reg = regimes[w % len(regimes)]
        maps = reg["maps"]
        worlds.append((w, reg, maps[(w // len(regimes)) % len(maps)], rng.randint(1, 99999999)))

    opp = team({"economy": "Balanced", "tag": "yardstick"})
    games = []
    for name, policy in arms:
        cand = dict(base_arm, tag=name)
        if policy:
            cand["commander"] = policy
        cand = team(cand)
        for w, reg, world, seed in worlds:
            for swap in (0, 1):
                teams = ([dict(cand), dict(opp), dict(cand), dict(opp)] if swap == 0 else
                         [dict(opp), dict(cand), dict(opp), dict(cand)])
                games.append({
                    "id": f"conf_{name}_w{w:02d}_p{swap}", "world": world, "seed": seed, "turns": reg["turns"],
                    "victory_type": reg["victory_type"], "victory_limit": reg["victory_limit"],
                    "start_gold": args.start_gold, "raw_resource": 2, "fuel_resource": 2, "gold_resource": 2,
                    "alien_derelicts": 0, "opponent": args.opponent, "play_mode": "simultaneous",
                    "timeout": args.timeout, "teams": teams,
                })
    exp = os.path.join(out_dir, "experiment.json")
    with open(exp, "w") as f:
        json.dump(games, f, indent=1)
    with open(os.path.join(out_dir, "arms.json"), "w") as f:
        json.dump({"arms": [a for a, _ in arms], "worlds": args.worlds, "seed": args.seed,
                   "train": os.path.basename(train_dir)}, f, indent=1)
    print(f"{len(games)} games ({len(arms)} arms x {args.worlds} mirrored worlds x 2) written to {exp}")
    print("Maps: " + ", ".join(f"w{w:02d} {reg['name']} {world} seed {seed}" for w, reg, world, seed in worlds))


def cmd_score(args, out_dir):
    with open(os.path.join(out_dir, "arms.json")) as f:
        meta = json.load(f)
    arms, n_worlds = meta["arms"], meta["worlds"]
    per = {}
    for name in arms:
        per[name] = {}
        for w in range(n_worlds):
            f0 = tc.read_final(os.path.join(out_dir, f"conf_{name}_w{w:02d}_p0.jsonl"))
            f1 = tc.read_final(os.path.join(out_dir, f"conf_{name}_w{w:02d}_p1.jsonl"))
            res = tc.score_mirror_pair(f0, f1, elimination=True)
            if res is not None:
                per[name][w] = res
    print(f"Fixed worlds: {n_worlds}, Balanced opponents, fitness of train_commander (elimination).")
    print(f"{'arm':10s} {'pairs':>5s} {'fitness':>14s} {'assets':>8s} {'wins':>7s} {'combat':>7s}")
    for name in arms:
        vals = list(per[name].values())
        m, se = mean_se([v[0] for v in vals])
        cols = [mean_se([v[k] for v in vals])[0] for k in (1, 3, 4)]
        print(f"{name:10s} {len(vals):5d} {m:7.2f} ±{se:5.2f} {cols[0]:+8.3f} {cols[1]:+7.3f} {cols[2]:+7.3f}")
    ref = args.reference if args.reference in per else None
    if ref:
        print(f"\nPaired difference against '{ref}' on the worlds both finished (fitness, ± standard error):")
        for name in arms:
            if name == ref:
                continue
            common = sorted(set(per[name]) & set(per[ref]))
            m, se = mean_se([per[name][w][0] - per[ref][w][0] for w in common])
            print(f"  {name:10s} - {ref}: {m:+6.2f} ±{se:5.2f} over {len(common)} worlds")
    missing = {name: n_worlds - len(per[name]) for name in arms if len(per[name]) < n_worlds}
    if missing:
        print("\nWorlds without a complete pair (failed or not played yet): " +
              ", ".join(f"{k} {v}" for k, v in missing.items()))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("command", choices=("make", "score"))
    ap.add_argument("--train", default="cmd_elim144_axis", help="training name under results/commander")
    ap.add_argument("--out", default=None, help="confirmation folder (default: results/commander/<train>_confirm)")
    ap.add_argument("--arms", nargs="+", default=DEFAULT_ARMS)
    ap.add_argument("--worlds", type=int, default=16, help="mirrored worlds per arm (2 games each)")
    ap.add_argument("--seed", type=int, default=20261207)
    ap.add_argument("--timeout", type=int, default=7200)
    ap.add_argument("--opponent", default="expert")
    ap.add_argument("--start-gold", type=int, default=250)
    ap.add_argument("--clan", type=int, default=8)
    ap.add_argument("--loadout", default=os.path.join(HERE, "loadouts", "Engineers_Full.json"))
    ap.add_argument("--base-arm", default=os.path.join(HERE, "results", "evolve", "elim144_rich", "best.json"))
    ap.add_argument("--reference", default="none", help="arm the paired differences are taken against")
    args = ap.parse_args()
    train_dir = os.path.join(tc.RESULTS, args.train)
    out_dir = args.out or os.path.join(tc.RESULTS, args.train + "_confirm")
    if args.command == "make":
        cmd_make(args, train_dir, out_dir)
    else:
        cmd_score(args, out_dir)


if __name__ == "__main__":
    main()
