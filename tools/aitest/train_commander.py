#!/usr/bin/env python3
"""Stage 3b (#170): Antithetic Paired-CRN OpenAI-ES trainer for the Hierarchical Macro-Commander MLP.

Trains the 1,192-parameter 2-layer tanh MLP (32 -> 24 -> 16) in src/aicommander_core.cpp directly against
Balanced and a Hall-of-Fame of past checkpoints using shared mirrored (world, seed) pairs across multiple
regimes (duration, elimination, long). Pure Python stdlib (zero external ML deps), fully resumable.

Usage:
    python3 tools/aitest/train_commander.py --name cmd_v1 --generations 50 --pairs 8 --worlds 4 --jobs 8
"""
import argparse
import csv
import json
import math
import os
import random
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
RESULTS = os.path.join(HERE, "results", "commander")
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import run as aitest_run

PARAM_COUNT = 32 * 24 + 24 + 24 * 16 + 16  # 1192

DEFAULT_REGIMES = [
    {"name": "std_150",  "turns": 150, "victory_type": "duration",    "victory_limit": 300,
     "maps": ["DESERT_2", "GREEN_1", "CRATER_3", "SNOW_2"]},
    {"name": "elim_150", "turns": 150, "victory_type": "elimination", "victory_limit": 300,
     "maps": ["DESERT_2", "GREEN_1"]},
    {"name": "long_250", "turns": 250, "victory_type": "duration",    "victory_limit": 400,
     "maps": ["CRATER_3", "SNOW_2"]},
]

ELIM144_REGIMES = [
    {"name": "elim144_250", "turns": 250, "victory_type": "elimination", "victory_limit": 400,
     "maps": ["ELIM144_GREEN_1.WRL", "ELIM144_DESERT_1.WRL", "ELIM144_CRATER_1.WRL", "ELIM144_SNOW_1.WRL"]},
    {"name": "elim144_300", "turns": 300, "victory_type": "elimination", "victory_limit": 450,
     "maps": ["ELIM144_GREEN_1.WRL", "ELIM144_DESERT_1.WRL", "ELIM144_CRATER_1.WRL", "ELIM144_SNOW_1.WRL"]},
]


def save_policy(path, params, interval=5):
    with open(path, "w") as f:
        json.dump({"interval": interval, "params": [round(float(x), 6) for x in params]}, f)


def read_final(path):
    finals = {}
    if not os.path.exists(path):
        return finals
    with open(path) as f:
        for line in f:
            if '"final":1' in line.replace(" ", ""):
                try:
                    r = json.loads(line)
                except ValueError:
                    continue
                if r.get("final") and "asset_value" in r:
                    finals[r["team"]] = r
    return finals


def score_mirror_pair(f0, f1, elimination=False):
    """Returns (fitness, rel_assets_diff, rel_points_diff, win_diff, kv_lv_diff) for a mirrored 4p CRN pair."""
    if len(f0) != 4 or len(f1) != 4:
        return None
    cand = {"w": 0.0, "p": 0.0, "a": 0.0, "c": 0.0}
    opp = {"w": 0.0, "p": 0.0, "a": 0.0, "c": 0.0}
    for swap, fin in ((0, f0), (1, f1)):
        ma = sum(fin[t]["asset_value"] for t in range(4)) / 4.0
        mp = sum(fin[t]["team_points"] for t in range(4)) / 4.0
        order = {t: (fin[t]["team_points"], fin[t]["asset_value"]) for t in range(4)}
        best = max(order.values())
        winners = [t for t in range(4) if order[t] == best]
        for t in range(4):
            is_c = (t % 2 == 0) if swap == 0 else (t % 2 == 1)
            d = cand if is_c else opp
            w = (1.0 / len(winners)) if t in winners else 0.0
            rp = fin[t]["team_points"] / mp if mp > 0 else 1.0
            ra = fin[t]["asset_value"] / ma if ma > 0 else 1.0
            kv = float(fin[t].get("kills_value", 0))
            lv = float(fin[t].get("losses_value", 0))
            cmb = min(3.0, kv / max(50.0, lv))
            d["w"] += w / 4.0
            d["p"] += rp / 4.0
            d["a"] += ra / 4.0
            d["c"] += cmb / 4.0
    dw = cand["w"] - opp["w"]
    dp = cand["p"] - opp["p"]
    da = cand["a"] - opp["a"]
    dc = cand["c"] - opp["c"]
    if elimination:
        fit = 2.0 * (dw / 0.35) + 1.5 * (da / 0.30) + 1.5 * (dc / 0.25)
    else:
        fit = 2.0 * (dw / 0.35) + (dp / 0.40) + (da / 0.30) + 0.5 * (dc / 0.25)
    return fit, da, dp, dw, dc


def centered_ranks(values):
    """Maps a list of scalar rewards to centered ranks in [-0.5, 0.5] (standard OpenAI-ES rank shaping)."""
    n = len(values)
    order = sorted(range(n), key=lambda i: values[i])
    ranks = [0.0] * n
    for r, idx in enumerate(order):
        ranks[idx] = (r / max(1, n - 1)) - 0.5
    return ranks


def main():
    ap = argparse.ArgumentParser(description="Antithetic Paired-CRN OpenAI-ES trainer for AiCommander MLP")
    ap.add_argument("--name", default="cmd_v1")
    ap.add_argument("--generations", type=int, default=40)
    ap.add_argument("--pairs", type=int, default=8, help="antithetic perturbation pairs per generation (2*pairs policies)")
    ap.add_argument("--worlds", type=int, default=4, help="shared mirrored worlds per policy per generation (2*worlds games)")
    ap.add_argument("--turns", type=int, default=None, help="override turns for all regimes (useful for smoke tests)")
    ap.add_argument("--interval", type=int, default=5, help="turns between commander evaluations")
    ap.add_argument("--sigma", type=float, default=0.08, help="ES perturbation std dev")
    ap.add_argument("--lr", type=float, default=0.03, help="Adam learning rate")
    ap.add_argument("--l2", type=float, default=0.005, help="L2 weight decay")
    ap.add_argument("--hof", type=int, default=2, help="Hall-of-Fame checkpoint count")
    ap.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 4) - 2))
    ap.add_argument("--binary", default=None)
    ap.add_argument("--seed", type=int, default=170)
    ap.add_argument("--opponent", default="expert", help="AI difficulty level (default: expert)")
    ap.add_argument("--init-from", default=None, help="optional policy JSON path to warm-start theta")
    ap.add_argument("--base-arm", default=None, help="optional evolve best.json path to use as candidate base arm")
    ap.add_argument("--mode", choices=("default", "elim144"), default="default",
                    help="training regime: default (mixed 112x112 medium) or elim144 (144x144 rich elimination)")
    ap.add_argument("--start-gold", type=int, default=None,
                    help="starting credits (default: 250 in elim144 mode, 150 in default mode)")
    ap.add_argument("--clan", type=int, default=None,
                    help="fixed clan index for all tested teams (default: 8 [Axis Inc.] in elim144 mode, random in default)")
    ap.add_argument("--loadout", default=None,
                    help="path to starting loadout JSON for all tested teams (default: Engineers_Full.json in elim144 mode)")
    args = ap.parse_args()

    ai_version = aitest_run.read_ai_version()
    out_root = os.path.join(RESULTS, args.name)
    os.makedirs(out_root, exist_ok=True)
    state_path = os.path.join(out_root, "state.json")
    hist_path = os.path.join(out_root, "history.csv")

    base_arm = {"economy": {"preset": "Balanced", "survey_coordination": 1},
                "switches": {"smart_strategy": 1, "counter_build": 1}}
    if args.base_arm:
        with open(args.base_arm) as f:
            loaded = json.load(f)
        base_arm = {k: v for k, v in loaded.items() if k in ("economy", "research", "strategy", "switches", "phases")}
        # Convert flat evolve best.json phases ("phase_early_factory_spare": 0) to autoplay's nested format
        ph = base_arm.get("phases")
        if isinstance(ph, dict) and any(k.startswith("phase_") for k in ph):
            nested = {
                "early_until": int(ph.get("phase_early_until", ph.get("early_until", 35))),
                "mid_until": int(ph.get("phase_mid_until", ph.get("mid_until", 75))),
            }
            for p in ("early", "mid", "late"):
                pref = f"phase_{p}_"
                p_obj = {k[len(pref):]: int(v) for k, v in ph.items()
                         if k.startswith(pref) and not k.endswith("_until") and int(v) >= 0}
                if p_obj:
                    nested[p] = p_obj
            base_arm["phases"] = nested
        base_arm.setdefault("switches", {"smart_strategy": 1, "counter_build": 1})

    if os.path.exists(state_path):
        with open(state_path) as f:
            state = json.load(f)
        if state.get("ai_version") is not None and state.get("ai_version") != ai_version:
            print(f"train_commander: '{args.name}' was trained on AI version {state.get('ai_version')}, "
                  f"but src/ai_version.hpp has {ai_version}; start a new --name (optionally with --init-from)",
                  file=sys.stderr)
            sys.exit(2)
        state["ai_version"] = ai_version
        rng = random.Random()
        v, internal, g = state["rng"]
        rng.setstate((v, tuple(internal), g))
        print(f"Resuming commander training '{args.name}' at gen {state['gen']} (AI version {ai_version})", flush=True)
    else:
        rng = random.Random(args.seed)
        init_theta = [0.0] * PARAM_COUNT
        if args.init_from:
            with open(args.init_from) as f:
                pol = json.load(f)
            params = pol.get("params") if isinstance(pol, dict) else None
            if not isinstance(params, list) or len(params) != PARAM_COUNT:
                print(f"train_commander: --init-from {args.init_from} must contain {PARAM_COUNT} params", file=sys.stderr)
                sys.exit(2)
            init_theta = [float(x) for x in params]
            print(f"Warm-starting commander '{args.name}' from {args.init_from} (AI version {ai_version})", flush=True)
        else:
            print(f"Starting commander training '{args.name}' (AI version {ai_version})", flush=True)
        state = {
            "ai_version": ai_version,
            "gen": 0,
            "theta": init_theta,
            "m": [0.0] * PARAM_COUNT,
            "v": [0.0] * PARAM_COUNT,
            "best_fit": -1e9,
            "best_gen": 0,
            "hof": [],
        }
        with open(hist_path, "w", newline="") as f:
            csv.writer(f).writerow(["gen", "center_fit", "mean_fit", "best_cand_fit", "assets_diff", "points_diff",
                                    "win_diff", "combat_diff", "elapsed_s"])

    is_elim_mode = (args.mode == "elim144")
    res_level = 2 if is_elim_mode else 1
    start_gold = args.start_gold if args.start_gold is not None else (250 if is_elim_mode else 150)
    team_clan = args.clan if args.clan is not None else (8 if is_elim_mode else None)
    loadout_path = args.loadout if args.loadout is not None else (
        os.path.join(HERE, "loadouts", "Engineers_Full.json") if is_elim_mode else None
    )
    team_loadout = None
    if loadout_path:
        with open(loadout_path) as f:
            team_loadout = json.load(f)

    def apply_team_defaults(entry):
        out = dict(entry)
        if team_clan is not None:
            out["clan"] = team_clan
        if team_loadout is not None:
            out["loadout"] = team_loadout
        return out

    regimes = [dict(r) for r in (ELIM144_REGIMES if is_elim_mode else DEFAULT_REGIMES)]
    if args.turns is not None:
        for r in regimes:
            r["turns"] = args.turns
            r["victory_limit"] = max(r["victory_limit"], args.turns + 50)

    while state["gen"] < args.generations:
        gen = state["gen"] + 1
        t0 = time.time()
        gendir = os.path.join(out_root, f"gen_{gen:03d}")
        os.makedirs(gendir, exist_ok=True)

        theta = state["theta"]
        eps_list = [[rng.gauss(0.0, 1.0) for _ in range(PARAM_COUNT)] for _ in range(args.pairs)]

        # Policy 0 is the current center theta (for exact progress tracking & HoF), followed by pos/neg pairs
        policies = [("center", theta)]
        for i, eps in enumerate(eps_list):
            pos = [theta[k] + args.sigma * eps[k] for k in range(PARAM_COUNT)]
            neg = [theta[k] - args.sigma * eps[k] for k in range(PARAM_COUNT)]
            policies.append((f"p{i:02d}_pos", pos))
            policies.append((f"p{i:02d}_neg", neg))

        pol_paths = {}
        for name, params in policies:
            pp = os.path.join(gendir, f"{name}.json")
            save_policy(pp, params, args.interval)
            pol_paths[name] = pp

        # Shared worlds for this generation (paired CRN)
        worlds = []
        hof = state.get("hof", [])
        for w_idx in range(args.worlds):
            reg = regimes[(gen + w_idx) % len(regimes)]
            world = rng.choice(reg["maps"])
            seed = rng.randint(1, 99999999)
            if args.hof > 0 and hof and (w_idx % 2 == 1):
                opp_path = os.path.join(gendir, f"hof_{w_idx}.json")
                save_policy(opp_path, hof[(w_idx // 2) % len(hof)], args.interval)
                opp_entry = apply_team_defaults(dict(base_arm, commander=opp_path, tag="hof"))
            else:
                opp_entry = apply_team_defaults({"economy": "Balanced", "tag": "yardstick"})
            worlds.append((w_idx, reg, world, seed, opp_entry))

        games = []
        for pname, _ in policies:
            cand_entry = apply_team_defaults(dict(base_arm, commander=pol_paths[pname], tag=pname))
            for w_idx, reg, world, seed, opp_entry in worlds:
                for swap in (0, 1):
                    teams = ([dict(cand_entry), dict(opp_entry), dict(cand_entry), dict(opp_entry)]
                             if swap == 0 else
                             [dict(opp_entry), dict(cand_entry), dict(opp_entry), dict(cand_entry)])
                    games.append({
                        "id": f"g{gen:03d}_{pname}_w{w_idx:02d}_p{swap}",
                        "world": world, "seed": seed, "turns": reg["turns"],
                        "victory_type": reg["victory_type"], "victory_limit": reg["victory_limit"],
                        "start_gold": start_gold, "raw_resource": res_level, "fuel_resource": res_level, "gold_resource": res_level,
                        "alien_derelicts": 0, "opponent": args.opponent, "play_mode": "simultaneous",
                        "timeout": max(900, (12 if is_elim_mode else 8) * reg["turns"]), "teams": teams,
                    })

        exp_path = os.path.join(gendir, "experiment.json")
        with open(exp_path, "w") as f:
            json.dump(games, f, indent=1)

        cmd = [sys.executable, os.path.join(HERE, "run.py"), exp_path, "--out", gendir, "--jobs", str(args.jobs)]
        if args.binary:
            cmd += ["--binary", os.path.abspath(args.binary)]
        print(f"\n=== Gen {gen}/{args.generations}: {len(policies)} policies x {args.worlds} mirrored worlds = {len(games)} games ===",
              flush=True)
        rc = subprocess.call(cmd)
        if rc != 0:
            print(f"train_commander: run.py exited with {rc}", file=sys.stderr)
            sys.exit(rc)

        # Score each policy across its mirrored worlds
        pol_metrics = {}
        for pname, _ in policies:
            scores = []
            for w_idx, _, _, _, _ in worlds:
                f0 = read_final(os.path.join(gendir, f"g{gen:03d}_{pname}_w{w_idx:02d}_p0.jsonl"))
                f1 = read_final(os.path.join(gendir, f"g{gen:03d}_{pname}_w{w_idx:02d}_p1.jsonl"))
                res = score_mirror_pair(f0, f1, elimination=is_elim_mode)
                if res is not None:
                    scores.append(res)
            if not scores:
                print(f"train_commander: policy {pname} had 0 valid paired games", file=sys.stderr)
                sys.exit(2)
            n = len(scores)
            pol_metrics[pname] = tuple(sum(s[k] for s in scores) / n for k in range(5))

        # Rank-shaped antithetic ES gradient over the 2*pairs perturbations
        pert_names = [pname for pname, _ in policies[1:]]
        pert_fits = [pol_metrics[p][0] for p in pert_names]
        ranks = centered_ranks(pert_fits)

        grad = [0.0] * PARAM_COUNT
        scale = 1.0 / (2.0 * args.pairs * args.sigma)
        for i, eps in enumerate(eps_list):
            diff = ranks[2 * i] - ranks[2 * i + 1]
            if diff != 0.0:
                c = diff * scale
                for k in range(PARAM_COUNT):
                    grad[k] += c * eps[k]

        # Adam ascent step with L2 weight decay
        b1, b2, eps_adam = 0.9, 0.999, 1e-8
        m, v = state["m"], state["v"]
        new_theta = [0.0] * PARAM_COUNT
        bc1 = 1.0 - b1 ** gen
        bc2 = 1.0 - b2 ** gen
        for k in range(PARAM_COUNT):
            gk = grad[k] - args.l2 * theta[k]
            m[k] = b1 * m[k] + (1.0 - b1) * gk
            v[k] = b2 * v[k] + (1.0 - b2) * (gk * gk)
            m_hat = m[k] / bc1
            v_hat = v[k] / bc2
            new_theta[k] = theta[k] + args.lr * m_hat / (math.sqrt(v_hat) + eps_adam)

        c_fit, c_da, c_dp, c_dw, c_dc = pol_metrics["center"]
        mean_fit = sum(pert_fits) / len(pert_fits)
        best_cand = max(pert_fits)
        elapsed = time.time() - t0

        state["gen"] = gen
        state["theta"] = new_theta
        if c_fit > state["best_fit"]:
            state["best_fit"] = c_fit
            state["best_gen"] = gen
            save_policy(os.path.join(out_root, "best_policy.json"), theta, args.interval)
            if args.hof > 0:
                hof.append(list(theta))
                if len(hof) > args.hof:
                    del hof[:-args.hof]
                state["hof"] = hof

        save_policy(os.path.join(out_root, "latest_policy.json"), new_theta, args.interval)
        state["rng"] = [rng.getstate()[0], list(rng.getstate()[1]), rng.getstate()[2]]
        with open(state_path + ".tmp", "w") as f:
            json.dump(state, f)
        os.replace(state_path + ".tmp", state_path)

        with open(hist_path, "a", newline="") as f:
            csv.writer(f).writerow([gen, f"{c_fit:.4f}", f"{mean_fit:.4f}", f"{best_cand:.4f}",
                                    f"{c_da:+.4f}", f"{c_dp:+.4f}", f"{c_dw:+.4f}", f"{c_dc:+.4f}", f"{elapsed:.1f}"])

        print(f"Gen {gen:3d} done in {elapsed:.1f}s | center_fit={c_fit:+.3f} (best={state['best_fit']:+.3f} @g{state['best_gen']}) "
              f"| assets={c_da:+.3f} pts={c_dp:+.3f} win={c_dw:+.3f} combat={c_dc:+.3f}", flush=True)


if __name__ == "__main__":
    main()
