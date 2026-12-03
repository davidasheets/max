# Elimination AI Customization, Training & Evaluation Guide

This guide walks through creating, evolving, confirming, and optionally training a Macro-Commander MLP specifically for **Elimination games (no ecospheres)** on the `max-updates` branch (`AI_VERSION = 25`).

---

## Prerequisites

- On branch `max-updates` with the Linux x64 Release binary built (`build/linux-x64-release/max-port`).
- If you haven't built it recently, `run_evolve.bat` / `run_evolve.sh` builds it automatically before starting.

---

## Step 1: Create the Elimination Evolution Spec

Create `tools/aitest/specs/evolve/elim_max.json` based on `tools/aitest/specs/evolve/v2_gauntlet_max.json`, tailored for pure combat/elimination:

- **All regimes set to `"victory_type": "elimination"`** (both 150-turn mid-game pressure and 250-turn late-game knockout/attrition).
- **Fitness shifted off points** (`"points": 0.0`) onto knockouts, economy/army dominance, and combat efficiency (`win: 2.0, assets: 1.5, combat: 1.5`).
- **Start population seeded** with `Balanced`, plus the combat-strong `g14_c13` and `g15_c06` baselines (with `ecospheres_early` removed).

```json
{
 "_comment": "Elimination-only evolution gauntlet (AI_VERSION 25): no ecospheres, combat/asset/knockout fitness across 150- and 250-turn elimination regimes.",
 "name": "elim_max",
 "start": [
  "Balanced",
  {
   "economy": {
    "preset": "Balanced",
    "ai_economy_surplus_raw": 15,
    "ai_economy_surplus_fuel": 1,
    "ai_economy_stockpile": 10,
    "ai_economy_artillery": 1,
    "ai_economy_attack_margin": 150
   },
   "research": {
    "ai_research_attack": 225,
    "ai_research_scan": 275,
    "ai_research_cost": 25
   },
   "switches": {"smart_strategy": 0, "counter_build": 0},
   "phases": {
    "early_until": 35,
    "mid_until": 75,
    "early": {"build_speed": 0, "mines_per_factory": 1},
    "late": {"factory_spare": 8}
   }
  },
  {
   "economy": {
    "preset": "Balanced",
    "ai_economy_surplus_fuel": 1,
    "ai_economy_stockpile": 10,
    "ai_economy_mine_cover": 1,
    "ai_economy_artillery": 1,
    "ai_economy_repair_giveup": 2,
    "ai_economy_attack_margin": 150,
    "ai_economy_attack_gather": 100
   },
   "research": {
    "ai_research_attack": 225,
    "ai_research_scan": 275,
    "ai_research_cost": 25
   },
   "strategy": 1,
   "switches": {"smart_strategy": 0, "counter_build": 0},
   "phases": {
    "early_until": 35,
    "mid_until": 75,
    "early": {"build_speed": 0, "mines_per_factory": 1},
    "mid": {"build_speed": 0, "factory_spare": 0}
   }
  }
 ],
 "population": 16,
 "games_per_candidate": 12,
 "generations": 20,
 "until_stable": 4,
 "min_improvement": 0.03,
 "stable_by": "key",
 "rank_by": "shrunk",
 "win_by": "points",
 "paired_crn": true,
 "normalize_fitness": true,
 "parsimony": 0.02,
 "hall_of_fame": 2,
 "strategy_gene": true,
 "phase_genes": true,
 "switch_genes": true,
 "top": 0.25,
 "elite": 2,
 "crossover": 0.5,
 "fitness": {"win": 2.0, "points": 0.0, "assets": 1.5, "combat": 1.5},
 "mutation": {
  "chance": 0.06,
  "min_changes": 1,
  "max_changes": 4,
  "step": 25,
  "jump": 0.25,
  "revert": 0.30
 },
 "players": 4,
 "game": {
  "start_gold": 150,
  "raw_resource": 1,
  "fuel_resource": 1,
  "gold_resource": 1,
  "alien_derelicts": 0,
  "opponent": "expert",
  "play_mode": "simultaneous"
 },
 "regimes": [
  {"name": "elim_150", "turns": 150, "victory_type": "elimination", "victory_limit": 300, "maps": ["DESERT_2", "GREEN_1", "CRATER_3", "SNOW_2"]},
  {"name": "elim_250", "turns": 250, "victory_type": "elimination", "victory_limit": 400, "maps": ["DESERT_2", "GREEN_1", "CRATER_3", "SNOW_2"]}
 ]
}
```

> **Note on `win_by: "points"` in elimination:** When `team_points` is 0 for all teams (no ecospheres), `evolve.py` awards the win to the last surviving team and breaks ties by `asset_value`.

---

## Step 2: Run the Genetic Search

From **Windows (`D:\Games\max-dev`)**:
```bat
tools\aitest\run_evolve.bat tools/aitest/specs/evolve/elim_max.json
```

Or from **WSL (`/mnt/d/Games/max-dev`)**:
```bash
tools/aitest/run_evolve.sh tools/aitest/specs/evolve/elim_max.json
```

- Resumes automatically if stopped (`Ctrl+C` or reboot).
- Results are written to `tools/aitest/results/evolve/elim_max/` (`history.csv`, `best.json`, `confirm.json`, `state.json`).
- **What to monitor in `history.csv`:**
  - `win_total`, `assets_total`, `fitness_total`, and `lower_total` (aim for `lower_total > +1.0` across 48+ games).
  - Late-generation elites (`gen_10+`) often outperform the single-slice `best.json` candidate on unseen maps — note the top 2–3 late-generation IDs before moving to Step 3.

---

## Step 3: Confirm on Unseen Maps (in Elimination Mode)

1. Open `tools/aitest/results/evolve/elim_max/confirm.json` and make two edits before running:
   - Change `"victory_type": "duration"` → `"victory_type": "elimination"` *(required because `evolve.py` currently defaults `confirm.json` to `"duration"`)*.
   - Consider bumping `"turns": 150` → `200` or `250` if you want to measure actual late-game knockouts as well as mid-game dominance.
   - Add your top 2 late-generation elites from `history.csv` into `"arms"` alongside the default 3 candidates (using `evolve.Space.team_entry(...)` from `state.json`), and optionally include `g14_c13` as a comparison benchmark.
2. Run confirmation:

   From **Windows**:
   ```bat
   tools\aitest\aitest.bat run tools/aitest/results/evolve/elim_max/confirm.json
   ```
   Or from **WSL**:
   ```bash
   tools/aitest/aitest.sh run tools/aitest/results/evolve/elim_max/confirm.json
   ```

3. **How to pick the winner** (from `tools/aitest/results/elim_max_confirm/report.md` and `report.csv`):
   - **Elimination / Asset Win %** (primary metric — highest share of 4-player wins on unseen maps).
   - **Survival %** (share of games still alive at the end — critical in elimination).
   - **Combat K/L ratio** (`kills_value / losses_value`, want ≥ 1.00 or clearly above `Balanced`).
   - **Head-to-Head Asset Share vs. `Balanced`** (want > 55%).

---

## Step 4: Export the Winning Base Arm

Export the confirmed winner from `confirm.json` into a standalone file `tools/aitest/results/evolve/elim_max/<winner>_arm.json` containing its `economy`, `research`, `strategy`, `phases`, and **explicit `switches`** (e.g., `"switches": {"smart_strategy": 0, "counter_build": 0}` so `train_commander.py` does not override them).

---

## Step 5: Train a Dedicated Elimination Macro-Commander (Optional)

In C++, `AiCommander_DecodeDirectives()` (`src/aicommander_core.cpp`) **already ignores ecosphere/points outputs whenever `is_elimination` is true**, so the 1,192-parameter MLP automatically devotes all of its dynamic decisions to economy, unit-mix biases (`land_heavy`, `land_light`, `air`, `sea`, `counter`), and research.

To train specifically for elimination in `tools/aitest/train_commander.py`:
1. Add a `--mode elimination` option (or copy `train_commander.py`) that:
   - Sets `DEFAULT_REGIMES` to elimination-only (`elim_150` + `elim_250`).
   - Updates `score_mirror_pair()` to drop `dp` (points) and weight `dw` (win), `da` (assets), and `dc` (combat K/L), e.g.:
     ```python
     fit = 2.0 * (dw / 0.35) + 1.5 * (da / 0.30) + 1.5 * (dc / 0.25)
     ```
2. Launch training (optionally warm-starting from your duration commander via `--init-from`):
   ```bash
   python3 tools/aitest/train_commander.py \
     --name cmd_v25_elim \
     --mode elimination \
     --base-arm tools/aitest/results/evolve/elim_max/<winner>_arm.json \
     --init-from tools/aitest/results/commander/cmd_v25_g15/best_policy.json \
     --generations 40 \
     --pairs 8 \
     --worlds 4 \
     --jobs 8 \
     --binary build/linux-x64-release/max-port
   ```
3. Confirm the trained commander (`best_policy.json` + `<winner>_arm.json`) against `<winner>_arm.json` alone and against `Balanced` on the 4 held-out elimination maps (`GREEN_6`, `SNOW_4`, `SNOW_5`, `CRATER_5`) to verify the MLP adds a real win-rate / K/L lift on top of the evolved base arm.

---

## Step 6: Wire the Winner Into the Game

Once confirmed on unseen maps:
1. Add the winning weights + phase schedule as a built-in AI economy preset (e.g., `"Elimination"`) in `src/aieconomy.cpp`, or have the AI automatically select it when `ini_setting_victory_type == VICTORY_TYPE_ELIMINATION`.
2. If Step 5's commander beat the base arm cleanly in confirmation, embed its `best_policy.json` parameters for elimination games (or load them when `is_elimination` is active).
3. Run `max_tests` and a quick 4-player elimination smoke game to verify clean play and zero regressions.
