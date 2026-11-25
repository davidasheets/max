# AI test plan 3: a defensive mining economy

1,608 computer-only games in three experiments, run with the aitest tools on David's PC. Specs:
`tools/aitest/specs/plan3/`. Goal: find AI economy settings that beat the default (Balanced) on the theme David asked
for: early defense with turrets and extra range, mines built without pause, material first, enough surveyors, and turret
range and radar scan covering every building against air and ground.

## New AI economy values (all Off by default, Off = the original game)

| Value | Key | Meaning |
|---|---|---|
| Early defense | `ai_economy_early_defense` (turns, 0-60 in 10s) | until this turn turret orders come right after power stations in the builders' queue (before habitat, radar, research, factories) |
| Artillery | `ai_economy_artillery` (Off/On) | the computer also wants artillery turrets (long range, ground) by every building, with Defense depth and orders like the other turrets |
| Radar cover | `ai_economy_radar_cover` (Off/On) | radars are placed so that every building is inside a radar's scan, not only the turrets |

Test arms can also set research weights per team: `"research": {"ai_research_range": 300, ...}`. The results have a new
per-team count `radars`.

## The theme as settings

- **eco** (mines, material, surveyors): Mines per factory 2, Minimum mines 3, Mine every 15 turns, Material priority,
  Surveyors 3, Coordinated surveyors.
- **def** (early towers, more of them): Early defense 30, Defense depth 2, Defense orders 2.
- **range**: Artillery on, research weight range 300%.
- **radar**: Radar cover on, research weight scan 200%.

## The experiments

Common: opponent expert, start gold 150, medium resources, no alien derelicts, simultaneous turns, clans and strategies
random (fixed by the seed), victory limit above the turns played.

| Spec | Question | Arms | Maps x seeds | Turns | Layout | Games |
|---|---|---|---|---|---|---|
| `p3_a_defense_economy` | which parts of the theme beat Balanced | vs Balanced: mpf2 (plan 2 leader), eco, def, bastion (eco+def), bastion_range, bastion_radar, bastion_full (all four), mpf2_def_full (mpf2 + def + range + radar, without the rest of eco) | M4 x 12 | 150 | versus_first | 1,536 |
| `p3_b_long` | does it hold in the late game | Balanced, mpf2, bastion, bastion_full | M4 x 3 | 300 | rotate | 48 |
| `p3_c_large` | and on a 128x128 map | the same four | RANDOM_DESERT_50881 x 6 | 200 | rotate | 24 |

M4 = GREEN_3, DESERT_6, SNOW_2, CRATER_3. In A every arm gets 192 team-games against Balanced (a difference of about
0.03 in relative assets counts). Comparing the arms in pairs tells which part helps: eco vs def vs bastion, bastion vs
bastion_range / bastion_radar / bastion_full, mpf2 vs mpf2_def_full.

## Running it

From a Windows command prompt in `D:\Games\max-dev`, after pulling the bundle:

```
tools\aitest\run_plan.bat tools/aitest/specs/plan3
```

Everything else as in plan 2 (stop and start at any time, a third argument filters the experiments, e.g. `... plan3 0
p3_a`, a fourth sets the timeout). Timeouts: A 450 s, B 1,600 s, C 2,400 s. Expect about an hour for A, 30-50 minutes
for B and 20-40 for C.

## What Claude will look at

- A: relative assets at turns 50, 100, 150, wins, mines, factories, turrets by type, radars, research, kills and
  losses, per arm against Balanced; which parts of the theme help and which hurt.
- B, C: whether the best arms of A stay ahead late and on a larger map.
- The best set becomes a candidate preset (e.g. "Bastion") or new Balanced values (item 8b).
