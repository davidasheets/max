#!/usr/bin/env python3
"""Stage 3b (#170): Antithetic Paired-CRN OpenAI-ES trainer for the Hierarchical Macro-Commander MLP.

Trains the 1,192-parameter 2-layer tanh MLP (32 -> 24 -> 16) in src/aicommander_core.cpp directly against
Balanced and a Hall-of-Fame of past checkpoints using shared mirrored (world, seed) pairs across multiple
regimes (duration, elimination, long). Pure Python stdlib (zero external ML deps), fully resumable.

Usage:
    python3 tools/aitest/train_commander.py --name cmd_v1 --generations 50 --pairs 4 --worlds 8 --jobs 8

Changes of 2026-12-08 (docs/plans/commander-metrics.md):
- policy version 2 by default for new runs (74 inputs, outputs that adjust the base arm's own values, so a policy of
  zeros plays exactly like the base arm without a commander); a resumed run keeps its version;
- the training opponent is the base arm without a commander (--versus none), so the fitness is the commander's own
  gain; --versus balanced trains against the Balanced yardstick as before;
- 4 perturbation pairs x 8 worlds by default instead of 8 x 4 (less noise per policy);
- a fixed validation set (--validate-every, --validate-worlds): the center policy and the base arm without a commander
  against Balanced on the same worlds, scored as the paired difference (what confirm_commander.py measures);
  best_policy.json is the best validated policy (best_center_policy.json the best by the noisy center score);
- worlds.csv (every policy and world of every generation), diagnostics.csv (gradient, step, signal against noise,
  validation) and gen_NNN/trace_summary.json (the commander inputs and outputs of all the generation's policies, the
  center's outputs under "center": dead inputs, inputs at the clamp, saturated outputs, the share of evaluations in each
  output's keep zone ("neutral"), how often each output changed a value);
- the binary is checked for the AI version of the source before the first generation.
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
import status

PARAM_COUNT = 32 * 24 + 24 + 24 * 16 + 16  # 1192 (version 1)
INPUT_SIZES = {1: 32, 2: 74}
OUTPUT_NAMES = ["mines_per_factory", "factory_spare", "build_speed", "attack_margin", "defense_depth", "mine_cover",
                "ecospheres", "material_priority", "bias_land_heavy", "bias_land_light", "bias_air", "bias_sea",
                "bias_counter", "research_offense", "research_range_scan", "research_defense_cost"]


def param_count(version):
    """parameters of the 2-layer network of a policy version (src/aicommander_core.hpp)"""
    return INPUT_SIZES[version] * 24 + 24 + 24 * 16 + 16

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


def save_policy(path, params, interval=5, version=1):
    with open(path, "w") as f:
        json.dump({"version": version, "interval": interval, "params": [round(float(x), 6) for x in params]}, f)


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


def read_team_finals(path):
    """the final records of a game's teams, keyed by team (read_final), and its commander lines"""
    finals = read_final(path)
    traces = []
    if os.path.exists(path):
        with open(path) as f:
            for line in f:
                if '"commander":1' in line.replace(" ", ""):
                    try:
                        traces.append(json.loads(line))
                    except ValueError:
                        pass
    return finals, traces


def run_experiment(games, out_dir, args, after=None):
    """plays the games with run.py; returns its exit status (0 all played, 1 some failed). after: the training's time
    after this experiment for run.py's estimate line ({"seconds": s} or {"runs": n}, see status.after_seconds)"""
    os.makedirs(out_dir, exist_ok=True)
    exp_path = os.path.join(out_dir, "experiment.json")
    with open(exp_path, "w") as f:
        json.dump(games, f, indent=1)
    cmd = [sys.executable, os.path.join(HERE, "run.py"), exp_path, "--out", out_dir, "--jobs", str(args.jobs)]
    if args.binary:
        cmd += ["--binary", os.path.abspath(args.binary)]
    env = dict(os.environ, AITEST_AFTER_LABEL="training")
    for key in ("AITEST_AFTER_SECONDS", "AITEST_AFTER_RUNS"):
        env.pop(key, None)
    if after and "seconds" in after:
        env["AITEST_AFTER_SECONDS"] = "%.0f" % after["seconds"]
    elif after and "runs" in after:
        env["AITEST_AFTER_RUNS"] = "%.2f" % after["runs"]
    return subprocess.call(cmd, env=env)


def training_after(state, gens_after):
    """the time the training needs after the current generation: the mean wall time of the last 5 generations
    (validation included) times the generations left, or, before the first one finished, that many runs"""
    recent = state.get("gen_seconds", [])[-5:]
    if recent:
        return {"seconds": gens_after * sum(recent) / len(recent)}
    return {"runs": gens_after}


def check_binary_version(game_template, out_root, args, ai_version):
    """plays one turn of one game: run.py refuses a result of another AI version (an old binary), as the last
    confirmation run found out after 128 games"""
    check_dir = os.path.join(out_root, "version_check")
    # a new game id each time: nothing to delete first (deleting and writing the same file again on the Windows drive
    # from WSL can fail), and run.py never takes an old result for this one
    game_id = "version_check_" + time.strftime("%Y%m%d_%H%M%S")
    game = dict(game_template, id=game_id, turns=1, timeout=600)
    rc = run_experiment([game], check_dir, args)
    finals = read_final(os.path.join(check_dir, game_id + ".jsonl"))
    if rc not in (0, 1) or not finals:
        reason = ""
        failures = os.path.join(check_dir, "failures.jsonl")
        if os.path.exists(failures):
            with open(failures) as f:
                mine = [line for line in f if game_id in line]
            reason = mine[-1].strip()[-400:] if mine else ""
        print(f"train_commander: the binary did not play a test game of AI version {ai_version}: {reason}\n"
              "train_commander: rebuild it (or pass --skip-version-check)", file=sys.stderr)
        sys.exit(2)


def summarize_traces(traces, finals_list, version):
    """the commander inputs and outputs of a set of games (gen_NNN/trace_summary.json)"""
    n_in = INPUT_SIZES.get(version, 32)
    inputs = [t["inputs"] for t in traces if len(t.get("inputs", [])) == n_in]
    outputs = [t["outputs"] for t in traces if len(t.get("outputs", [])) == 16]
    summary = {"evaluations": len(inputs), "inputs": [], "outputs": []}
    # |output| below which a version 2 output keeps the team's value (aicommander_core.cpp); the weights are continuous
    keep = {0: 0.25, 1: 0.125, 2: 0.2, 3: 0.25, 4: 0.25, 5: 0.5, 6: 0.5, 7: 0.5} if version == 2 else {}
    for i in range(n_in):
        col = [row[i] for row in inputs]
        if not col:
            break
        summary["inputs"].append({
            "index": i, "mean": round(sum(col) / len(col), 4), "min": round(min(col), 4), "max": round(max(col), 4),
            "at_clamp": round(sum(1 for x in col if abs(x) >= 2.0) / len(col), 3),
            "zero": round(sum(1 for x in col if x == 0.0) / len(col), 3)})
    uses = [[0, 0] for _ in range(16)]
    for finals in finals_list:
        for rec in finals:
            for k, pair in enumerate(rec.get("commander_use", [])[:16]):
                uses[k][0] += pair[0]
                uses[k][1] += pair[1]
    for k in range(16):
        col = [row[k] for row in outputs]
        entry = {"index": k, "name": OUTPUT_NAMES[k], "changed": uses[k][0], "reads": uses[k][1]}
        if col:
            entry.update({"mean": round(sum(col) / len(col), 4),
                          "saturated": round(sum(1 for x in col if abs(x) > 0.95) / len(col), 3),
                          "neutral": round(sum(1 for x in col if abs(x) < keep.get(k, 0.2 if version != 2 else 0.005)) /
                                           len(col), 3)})
        summary["outputs"].append(entry)
    summary["dead_inputs"] = [e["index"] for e in summary["inputs"] if e["min"] == e["max"]]
    summary["clamped_inputs"] = [e["index"] for e in summary["inputs"] if e["at_clamp"] > 0.5]
    summary["saturated_outputs"] = [e["name"] for e in summary["outputs"] if e.get("saturated", 0) > 0.5]
    summary["unused_outputs"] = [e["name"] for e in summary["outputs"] if e["reads"] > 0 and e["changed"] == 0]
    return summary


def effect_columns(finals, is_cand):
    """effect metrics of the candidate teams of a game (summed): units built by class, build rates, idle factories"""
    ub = [0] * 6
    br = [0] * 3
    ft = fi = bl = 0
    for t, rec in finals.items():
        if not is_cand(t):
            continue
        for k, v in enumerate(rec.get("units_built_class", [])[:6]):
            ub[k] += v
        for k, v in enumerate(rec.get("build_rates", [])[:3]):
            br[k] += v
        ft += rec.get("factory_turns", 0)
        fi += rec.get("factory_idle_turns", 0)
        bl += rec.get("builders_lost", 0)
    return ub + br + [round(fi / ft, 3) if ft else "", bl]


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
    ap.add_argument("--pairs", type=int, default=4, help="antithetic perturbation pairs per generation (2*pairs policies)")
    ap.add_argument("--worlds", type=int, default=8, help="shared mirrored worlds per policy per generation (2*worlds games)")
    ap.add_argument("--policy-version", type=int, choices=(1, 2), default=2,
                    help="network of a new run: 2 (74 inputs, adjusts the base arm's values) or 1 (32 inputs, absolute)")
    ap.add_argument("--versus", choices=("none", "balanced"), default="none",
                    help="training opponent: the base arm without a commander (none) or the Balanced yardstick")
    ap.add_argument("--validate-every", type=int, default=5, help="generations between validations (0 = never)")
    ap.add_argument("--validate-worlds", type=int, default=12, help="fixed mirrored worlds of the validation")
    ap.add_argument("--validate-seed", type=int, default=4242, help="seed of the validation worlds")
    ap.add_argument("--skip-version-check", action="store_true",
                    help="do not check that the binary has the AI version of the source before the first generation")
    ap.add_argument("--turns", type=int, default=None, help="override turns for all regimes (useful for smoke tests)")
    ap.add_argument("--interval", type=int, default=5, help="turns between commander evaluations")
    ap.add_argument("--sigma", type=float, default=0.08, help="ES perturbation std dev")
    ap.add_argument("--lr", type=float, default=0.03, help="Adam learning rate")
    ap.add_argument("--l2", type=float, default=0.005, help="L2 weight decay")
    ap.add_argument("--hof", type=int, default=2, help="Hall-of-Fame checkpoint count")
    ap.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 4) - 2))
    ap.add_argument("--binary", default=None)
    ap.add_argument("--timeout", type=int, default=None, help="override per-game timeout in seconds")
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
        state.setdefault("policy_version", 1)  # runs of before 2026-12-08
        rng = random.Random()
        v, internal, g = state["rng"]
        rng.setstate((v, tuple(internal), g))
        print(f"Resuming commander training '{args.name}' at gen {state['gen']} (AI version {ai_version}, "
              f"policy version {state['policy_version']})", flush=True)
    else:
        rng = random.Random(args.seed)
        count = param_count(args.policy_version)
        init_theta = [0.0] * count
        if args.init_from:
            with open(args.init_from) as f:
                pol = json.load(f)
            params = pol.get("params") if isinstance(pol, dict) else None
            if (not isinstance(params, list) or len(params) != count or
                    int(pol.get("version", 1)) != args.policy_version):
                print(f"train_commander: --init-from {args.init_from} must be a version {args.policy_version} policy "
                      f"with {count} params", file=sys.stderr)
                sys.exit(2)
            init_theta = [float(x) for x in params]
            print(f"Warm-starting commander '{args.name}' from {args.init_from} (AI version {ai_version})", flush=True)
        else:
            print(f"Starting commander training '{args.name}' (AI version {ai_version}, "
                  f"policy version {args.policy_version}, versus {args.versus})", flush=True)
        state = {
            "ai_version": ai_version,
            "policy_version": args.policy_version,
            "versus": args.versus,
            "gen": 0,
            "theta": init_theta,
            "m": [0.0] * count,
            "v": [0.0] * count,
            "best_fit": -1e9,
            "best_gen": 0,
            "best_val": None,
            "best_val_gen": 0,
            "hof": [],
        }
        with open(hist_path, "w", newline="") as f:
            csv.writer(f).writerow(["gen", "center_fit", "mean_fit", "best_cand_fit", "assets_diff", "points_diff",
                                    "win_diff", "combat_diff", "elapsed_s"])

    policy_version = state["policy_version"]
    versus = state.get("versus", "balanced")  # runs of before 2026-12-08 trained against Balanced
    count = param_count(policy_version)
    if len(state["theta"]) != count:
        print(f"train_commander: the state has {len(state['theta'])} params, policy version {policy_version} needs "
              f"{count}", file=sys.stderr)
        sys.exit(2)

    worlds_csv = os.path.join(out_root, "worlds.csv")
    diag_csv = os.path.join(out_root, "diagnostics.csv")
    if not os.path.exists(worlds_csv):
        with open(worlds_csv, "w", newline="") as f:
            csv.writer(f).writerow(["gen", "policy", "world", "regime", "map", "seed", "opponent", "fitness",
                                    "assets_diff", "points_diff", "win_diff", "combat_diff",
                                    "built_land_heavy", "built_land_light", "built_air", "built_sea", "built_counter",
                                    "built_other", "rate_x1", "rate_x2", "rate_x4", "factory_idle_share",
                                    "builders_lost"])
    if not os.path.exists(diag_csv):
        with open(diag_csv, "w", newline="") as f:
            csv.writer(f).writerow(["gen", "grad_norm", "step_norm", "theta_norm", "zero_rank_pairs", "fit_spread",
                                    "center_world_sd", "val_score", "val_se", "val_worlds", "dead_inputs",
                                    "clamped_inputs", "saturated_outputs", "unused_outputs"])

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

    yardstick = apply_team_defaults({"economy": "Balanced", "tag": "yardstick"})
    no_commander = apply_team_defaults(dict(base_arm, tag="none"))

    def make_game(game_id, reg, world, seed, cand_entry, opp_entry, swap):
        teams = ([dict(cand_entry), dict(opp_entry), dict(cand_entry), dict(opp_entry)] if swap == 0 else
                 [dict(opp_entry), dict(cand_entry), dict(opp_entry), dict(cand_entry)])
        return {
            "id": game_id, "world": world, "seed": seed, "turns": reg["turns"],
            "victory_type": reg["victory_type"], "victory_limit": reg["victory_limit"],
            "start_gold": start_gold, "raw_resource": res_level, "fuel_resource": res_level, "gold_resource": res_level,
            "alien_derelicts": 0, "opponent": args.opponent, "play_mode": "simultaneous",
            "timeout": args.timeout or max(900, (24 if is_elim_mode else 8) * reg["turns"]), "teams": teams,
        }

    def is_cand_team(swap):
        return lambda t: (t % 2 == 0) if swap == 0 else (t % 2 == 1)

    if not args.skip_version_check and state["gen"] < args.generations:
        reg0 = regimes[0]
        check_binary_version(make_game("version_check", reg0, reg0["maps"][0], 1, yardstick, yardstick, 0), out_root,
                             args, ai_version)

    # the fixed validation worlds (the same for the whole run)
    vrng = random.Random(args.validate_seed)
    val_worlds = []
    for w in range(args.validate_worlds):
        reg = regimes[w % len(regimes)]
        val_worlds.append((w, reg, reg["maps"][(w // len(regimes)) % len(reg["maps"])], vrng.randint(1, 99999999)))

    def validate(params, label, after=None):
        """the policy and the base arm without a commander against Balanced on the validation worlds; returns the
        mean paired fitness difference, its standard error and the number of worlds"""
        vdir = os.path.join(out_root, "validation")
        os.makedirs(vdir, exist_ok=True)
        pol_path = os.path.join(vdir, f"{label}.json")
        save_policy(pol_path, params, args.interval, policy_version)
        cand = apply_team_defaults(dict(base_arm, commander=pol_path, tag=label))
        games = []
        for w, reg, world, seed in val_worlds:
            for swap in (0, 1):
                games.append(make_game(f"val_{label}_w{w:02d}_p{swap}", reg, world, seed, cand, yardstick, swap))
                # the arm without a commander is the same every time: run.py plays it only once
                games.append(make_game(f"val_none_w{w:02d}_p{swap}", reg, world, seed, no_commander, yardstick, swap))
        rc = run_experiment(games, vdir, args, after)
        if rc == 130 or rc not in (0, 1):
            print(f"train_commander: validation run.py exited with {rc}", file=sys.stderr)
            sys.exit(rc)
        diffs = []
        for w, _, _, _ in val_worlds:
            res = [score_mirror_pair(read_final(os.path.join(vdir, f"val_{arm}_w{w:02d}_p0.jsonl")),
                                     read_final(os.path.join(vdir, f"val_{arm}_w{w:02d}_p1.jsonl")),
                                     elimination=is_elim_mode) for arm in (label, "none")]
            if res[0] is not None and res[1] is not None:
                diffs.append(res[0][0] - res[1][0])
        if not diffs:
            return None, None, 0
        mean = sum(diffs) / len(diffs)
        se = (math.sqrt(sum((d - mean) ** 2 for d in diffs) / (len(diffs) - 1) / len(diffs))
              if len(diffs) > 1 else 0.0)
        return mean, se, len(diffs)

    while state["gen"] < args.generations:
        gen = state["gen"] + 1
        t0 = time.time()
        gen_started = t0
        gendir = os.path.join(out_root, f"gen_{gen:03d}")
        os.makedirs(gendir, exist_ok=True)

        theta = state["theta"]
        eps_list = [[rng.gauss(0.0, 1.0) for _ in range(count)] for _ in range(args.pairs)]

        # Policy 0 is the current center theta (for exact progress tracking & HoF), followed by pos/neg pairs
        policies = [("center", theta)]
        for i, eps in enumerate(eps_list):
            pos = [theta[k] + args.sigma * eps[k] for k in range(count)]
            neg = [theta[k] - args.sigma * eps[k] for k in range(count)]
            policies.append((f"p{i:02d}_pos", pos))
            policies.append((f"p{i:02d}_neg", neg))

        pol_paths = {}
        for name, params in policies:
            pp = os.path.join(gendir, f"{name}.json")
            save_policy(pp, params, args.interval, policy_version)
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
                save_policy(opp_path, hof[(w_idx // 2) % len(hof)], args.interval, policy_version)
                opp_entry = apply_team_defaults(dict(base_arm, commander=opp_path, tag="hof"))
                opp_name = "hof"
            elif versus == "none":
                opp_entry = no_commander
                opp_name = "none"
            else:
                opp_entry = yardstick
                opp_name = "balanced"
            worlds.append((w_idx, reg, world, seed, opp_entry, opp_name))

        games = []
        for pname, _ in policies:
            cand_entry = apply_team_defaults(dict(base_arm, commander=pol_paths[pname], tag=pname))
            for w_idx, reg, world, seed, opp_entry, _ in worlds:
                for swap in (0, 1):
                    games.append(make_game(f"g{gen:03d}_{pname}_w{w_idx:02d}_p{swap}", reg, world, seed, cand_entry,
                                           opp_entry, swap))

        print(f"\n=== Gen {gen}/{args.generations}: {len(policies)} policies x {args.worlds} mirrored worlds = {len(games)} games ===",
              flush=True)
        rc = run_experiment(games, gendir, args, training_after(state, args.generations - gen))
        if rc == 130 or rc not in (0, 1):
            print(f"train_commander: run.py exited with {rc}", file=sys.stderr)
            sys.exit(rc)
        if rc == 1:
            print("train_commander: warning: some games failed/timed out (see failures.jsonl); scoring completed pairs",
                  file=sys.stderr)

        # Score each policy across its mirrored worlds
        pol_metrics = {}
        center_world_fits = []
        center_traces = []
        center_finals = []
        all_traces = []
        all_finals = []
        world_rows = []
        for pname, _ in policies:
            scores = []
            for w_idx, reg, world, seed, _, opp_name in worlds:
                f0, t0_traces = read_team_finals(os.path.join(gendir, f"g{gen:03d}_{pname}_w{w_idx:02d}_p0.jsonl"))
                f1, t1_traces = read_team_finals(os.path.join(gendir, f"g{gen:03d}_{pname}_w{w_idx:02d}_p1.jsonl"))
                res = score_mirror_pair(f0, f1, elimination=is_elim_mode)
                if res is not None:
                    scores.append(res)
                    effects = [a + b for a, b in zip(effect_columns(f0, is_cand_team(0))[:9],
                                                     effect_columns(f1, is_cand_team(1))[:9])]
                    idle = [effect_columns(f, is_cand_team(sw))[9] for sw, f in ((0, f0), (1, f1))]
                    idle = [x for x in idle if x != ""]
                    world_rows.append([gen, pname, w_idx, reg["name"], world, seed, opp_name, f"{res[0]:.4f}",
                                       f"{res[1]:+.4f}", f"{res[2]:+.4f}", f"{res[3]:+.4f}", f"{res[4]:+.4f}"] +
                                      effects + [f"{sum(idle) / len(idle):.3f}" if idle else "",
                                                 effect_columns(f0, is_cand_team(0))[10] +
                                                 effect_columns(f1, is_cand_team(1))[10]])
                    if pname == "center":
                        center_world_fits.append(res[0])
                traces = ([t for t in t0_traces if is_cand_team(0)(t.get("team", 0))] +
                          [t for t in t1_traces if is_cand_team(1)(t.get("team", 0))])
                cand_finals = ([r for t, r in f0.items() if is_cand_team(0)(t)] +
                               [r for t, r in f1.items() if is_cand_team(1)(t)])
                all_traces += traces
                all_finals.append(cand_finals)
                if pname == "center":
                    center_traces += traces
                    center_finals.append(cand_finals)
            if not scores:
                print(f"train_commander: policy {pname} had 0 valid paired games", file=sys.stderr)
                sys.exit(2)
            n = len(scores)
            pol_metrics[pname] = tuple(sum(s[k] for s in scores) / n for k in range(5))

        with open(worlds_csv, "a", newline="") as f:
            csv.writer(f).writerows(world_rows)

        # every policy of the generation (what the perturbations explore), with the center's outputs alongside
        summary = summarize_traces(all_traces, all_finals, policy_version)
        center_summary = summarize_traces(center_traces, center_finals, policy_version)
        summary["center"] = {"evaluations": center_summary["evaluations"],
                             "outputs": center_summary["outputs"],
                             "unused_outputs": center_summary["unused_outputs"]}
        with open(os.path.join(gendir, "trace_summary.json"), "w") as f:
            json.dump(summary, f, indent=1)

        # Rank-shaped antithetic ES gradient over the 2*pairs perturbations
        pert_names = [pname for pname, _ in policies[1:]]
        pert_fits = [pol_metrics[p][0] for p in pert_names]
        ranks = centered_ranks(pert_fits)
        grad = [0.0] * count
        scale = 1.0 / (2.0 * args.pairs * args.sigma)
        zero_pairs = 0
        for i, eps in enumerate(eps_list):
            diff = ranks[2 * i] - ranks[2 * i + 1]
            if diff != 0.0:
                c = diff * scale
                for k in range(count):
                    grad[k] += c * eps[k]
            else:
                zero_pairs += 1

        # Adam ascent step with L2 weight decay
        b1, b2, eps_adam = 0.9, 0.999, 1e-8
        m, v = state["m"], state["v"]
        new_theta = [0.0] * count
        bc1 = 1.0 - b1 ** gen
        bc2 = 1.0 - b2 ** gen
        for k in range(count):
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
            save_policy(os.path.join(out_root, "best_center_policy.json"), theta, args.interval, policy_version)
            if args.hof > 0:
                hof.append(list(theta))
                if len(hof) > args.hof:
                    del hof[:-args.hof]
                state["hof"] = hof

        save_policy(os.path.join(out_root, "latest_policy.json"), new_theta, args.interval, policy_version)

        # validation of the new center on the fixed worlds; best_policy.json is the best validated policy
        val_score = val_se = None
        val_n = 0
        if args.validate_every > 0 and (gen % args.validate_every == 0 or gen == args.generations):
            val_score, val_se, val_n = validate(new_theta, f"after_g{gen:03d}",
                                                training_after(state, args.generations - gen))
            if val_score is not None:
                print(f"Validation after gen {gen}: {val_score:+.3f} ± {val_se:.3f} against no commander "
                      f"({val_n} worlds)", flush=True)
                if state.get("best_val") is None or val_score > state["best_val"]:
                    state["best_val"] = val_score
                    state["best_val_gen"] = gen
                    save_policy(os.path.join(out_root, "best_policy.json"), new_theta, args.interval, policy_version)
        elif args.validate_every <= 0 and c_fit >= state["best_fit"]:
            save_policy(os.path.join(out_root, "best_policy.json"), theta, args.interval, policy_version)

        # wall time of the whole generation (games, scoring, validation) for the estimate of the time left
        state.setdefault("gen_seconds", []).append(round(time.time() - gen_started, 1))
        state["rng"] = [rng.getstate()[0], list(rng.getstate()[1]), rng.getstate()[2]]
        with open(state_path + ".tmp", "w") as f:
            json.dump(state, f)
        os.replace(state_path + ".tmp", state_path)

        with open(hist_path, "a", newline="") as f:
            csv.writer(f).writerow([gen, f"{c_fit:.4f}", f"{mean_fit:.4f}", f"{best_cand:.4f}",
                                    f"{c_da:+.4f}", f"{c_dp:+.4f}", f"{c_dw:+.4f}", f"{c_dc:+.4f}", f"{elapsed:.1f}"])

        grad_norm = math.sqrt(sum(g * g for g in grad))
        step_norm = math.sqrt(sum((a - b) ** 2 for a, b in zip(new_theta, theta)))
        theta_norm = math.sqrt(sum(x * x for x in new_theta))
        mean_pf = sum(pert_fits) / len(pert_fits)
        fit_spread = math.sqrt(sum((x - mean_pf) ** 2 for x in pert_fits) / max(1, len(pert_fits) - 1))
        cw_mean = sum(center_world_fits) / len(center_world_fits) if center_world_fits else 0.0
        center_world_sd = (math.sqrt(sum((x - cw_mean) ** 2 for x in center_world_fits) /
                                     (len(center_world_fits) - 1)) if len(center_world_fits) > 1 else 0.0)
        with open(diag_csv, "a", newline="") as f:
            csv.writer(f).writerow([gen, f"{grad_norm:.4f}", f"{step_norm:.4f}", f"{theta_norm:.4f}", zero_pairs,
                                    f"{fit_spread:.4f}", f"{center_world_sd:.4f}",
                                    "" if val_score is None else f"{val_score:+.4f}",
                                    "" if val_se is None else f"{val_se:.4f}", val_n,
                                    len(summary["dead_inputs"]), len(summary["clamped_inputs"]),
                                    " ".join(summary["saturated_outputs"]), " ".join(summary["unused_outputs"])])

        # the spread of the perturbations' scores against the noise of one policy's score (center over its worlds)
        noise = center_world_sd / math.sqrt(max(1, len(center_world_fits)))
        print(f"Gen {gen:3d} done in {elapsed:.1f}s | center_fit={c_fit:+.3f} (best={state['best_fit']:+.3f} @g{state['best_gen']}) "
              f"| assets={c_da:+.3f} pts={c_dp:+.3f} win={c_dw:+.3f} combat={c_dc:+.3f} "
              f"| spread {fit_spread:.3f} vs noise {noise:.3f}", flush=True)
        left = training_after(state, args.generations - gen).get("seconds", 0.0)
        print(f"Training: {gen} of {args.generations} generations, {status.format_eta(left)}", flush=True)

if __name__ == "__main__":
    main()
