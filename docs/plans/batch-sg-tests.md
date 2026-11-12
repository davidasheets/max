# Batch SG-T: automated tests for early and sustained AI economy growth (Rich resources)

Written 2026-11-10 for Sonnet. Background: `ai-sustained-economy.md` (findings S0-S9, proposals G0-G7),
`docs/plans/ai-early-economy.md`, `docs/plans/8b-results.md` (the autoplay tooling this batch extends).

Goal: computer-only games that answer three questions for Rich resources, and a report with the numbers.
1. **Presets:** how do the present presets grow over 250 turns, early (turns 21, 42) and sustained (100 to 250)?
2. **Stalls:** which rules stop the growth, and how much growth does each one cost? Measured by switching one rule at a
   time (Part C).
3. **Tuning:** which values of the existing AI economy settings, together with the switches that helped, give the best
   growth without losing strength? Found by a fixed search loop (Part D, E4).

Sonnet extends the tooling (Parts A-C), runs the experiments (Part D) and writes `docs/plans/sg-results.md` (Part E).
Sonnet does NOT change preset values, defaults, the AI Economy dialog, language/help files or the README, and does not
turn a switch of Part C into a real setting. The coordinating session does that from the report.

## Ground rules
- Repo `/home/claude/src/max`, branch `feature/eight-teams`, at commit e7efd35 or later (`git log --oneline -1`; the
  Early Economy preset must exist in `src/aieconomy.cpp`). If the repo, the release build
  (`build/linux-x64-release/max-port`) or the game data (`/home/claude/run/data`, `/home/claude/run/max-port`) are
  missing, stop and report; the coordinating session sets them up (DEV-NOTES.md "Bootstrapping").
- Do NOT commit or push. Never stage or touch `cmake/versions.cmake`. Leave the code changes staged at the end.
- Line endings: `git ls-files --eol <file>` first. CRLF files only with
  `python3 -c "import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path, [(old, new)])"`
  (patterns with `\n`, each `old` must match once). LF files (`src/autoplay.*`, `tools/aitest/*`) with the Edit tool.
  After `git clang-format -- <changed .cpp/.hpp>` check the line endings again.
- Builds: release for the games, debug for the unit tests (`build/linux-x64-debug/test/max_tests` must pass on the
  final code). Allowed warnings as in DEV-NOTES.md, nothing new.
- Long commands in the background (`nohup ... &`, poll with `sleep`); a foreground command over about 9 minutes is
  killed. 2 CPU cores: `--jobs 2`. `run.py` skips finished games, so every experiment can be restarted.
- Every game code change of this batch must be behind `Autoplay_IsOn()` so that a normal game cannot change.
- Games are not deterministic and the starting position matters (8b: equal players end within 0.2-0.3 of the mean).
  Never conclude from one game. Compare a variant with its base in the same (map, seed, team slot) cell.
- The B4 mistake of batch 8b: before reading any result, check in the JSONL that every team has the label and the
  values the experiment meant (Part A writes them out).

## Common game settings ("David's settings")
Rich resources (`raw_resource`, `fuel_resource`, `gold_resource` 2), `start_gold` 250, `opponent` "expert",
`alien_derelicts` 0, 4 teams, 250 turns, `play_mode` "simultaneous", strategies and clans random unless stated.
Maps (112x112): `NORMAL_GREEN.WRL` (David's map; the coordinating session puts it next to `LARGE_GREEN.WRL`), `GREEN_3`,
`DESERT_6`. Large map: `LARGE_GREEN.WRL`, 8 teams.

**Victory settings matter.** Autoplay plays a duration game with `victory_limit` 100 by default, and the computer
refuses constructors when fewer than 25 turns are left and mines, turrets and units when fewer turns are left than
their build time (`Task_EstimateTurnsTillMissionEnd`, task.cpp). Every earlier 100-turn test therefore ordered no
constructor after turn 75. All games of this batch use `victory_limit` 1000 unless the experiment says otherwise. (The
limit also picks one of three purchase behaviours in aiplayer.cpp near line 1427: below 100, below 200, above. 1000
keeps it constant.)

Reference, David's own games on Rich: 7 mines at turn 21 and 14 at turn 42 on NORMAL_GREEN; on LARGE_GREEN 28 at turn
78, 84 at turn 122, 171 at turn 172. Computer players in his log: 5 to 10 mines at turn 110 (Balanced), at best 28 at
turn 172.

## Part A: tooling changes

### A1 Autoplay config (`src/autoplay.cpp`, `Autoplay_LoadConfig`, `Autoplay_ApplySettings`)
- `victory_type`: "duration" (default) or "score"; with "score" the game is a score game with `victory_limit` points.
  Autoplay must still stop after `turns` and must stop cleanly (final records, exit 0) when a team reaches the limit.
- Per team `switches`: an object of integer switches, see Part C. Unknown names fail the run (exit 2).
- The team `label` in the metrics: the preset name, plus the overridden values, plus the switches, short and stable
  (for example `Early Economy+mine_turns=5+reserve=3`), so that aggregation by label works.
- First metrics line of a game: one line per team with `"config":1`, the full list of its AI economy values as the
  game uses them (`AiEconomy_GetConfig(team)`), its strategy and its switches. This is the check against the B4 mistake.

### A2 Metrics (`Autoplay_GetTeamMetrics`), integers only, added to the existing fields
| field | meaning |
|---|---|
| `mined_raw`, `mined_fuel`, `mined_gold` | what the team's mining stations mine this turn (`raw_mining` etc., not the maximum) |
| `storage_raw`, `storage_fuel`, `storage_gold` | storage capacity of the team (the existing `stored_*` is the content) |
| `mines_waiting` | planned mines no constructor works on (`TaskManager_GetWaitingMineCount`) |
| `mines_building` | mines under construction |
| `constructors`, `engineers` | live units |
| `builders_idle` | constructors and engineers without a task (`GetTask()` null) or with order ORDER_AWAIT and no build |
| `ecospheres` | working eco-spheres |
| `turns_left` | `Task_EstimateTurnsTillMissionEnd()` |
| `power_short` | 1 when a mine, factory or eco-sphere of the team is off for lack of power or fuel, else 0 |
| `turn_ms` | wall time of the previous turn |

### A3 Keep the game log
`run.py`: copy each game's `stdout.txt` to `results/<experiment>/<id>.log` before the home folder is removed (failed
games too). The `AI economy: team N turn T: ... mining: <reason>.` lines in it are the input of Part B.

### A4 Aggregation (`tools/aitest/aggregate.py`)
- `--checkpoints 21,42,78,100,150,200,250` (default as now). New fields in the CSV and the summary.
- A growth table per label: mean and spread of mines, `mined_raw`, capacity, factories, `units_combat`, turrets and
  relative asset value at each checkpoint, and the same for the base label of the same cells (paired difference).
- `--reference` prints David's mine counts next to the 112 map rows (21: 7, 42: 14).

## Part B: stall report (`tools/aitest/stalls.py`, new, Python 3, no packages)
Input: the JSONL and `.log` files of an experiment folder. Output: `stalls.md` and `stalls.csv`, per label and per game.

- **Reason shares.** From the log, per team and per phase (turns 1-42, 43-100, 101-175, 176-250): the share of turns
  for each `mining:` reason (production covers the needs, no known site, every constructor has enough jobs, too close
  to the end of the game, too few mines for a factory, other building jobs first, maximum mines reached, mine planned).
- **Detectors**, each reported as first turn, number of turns, and share of team-games in which it fired:
  | name | rule |
  |---|---|
  | plateau | no new mine for 25 turns while the team is alive and has at least one constructor |
  | starved queue | `mines_waiting` 3 or more for 15 turns in a row |
  | no builder | `constructors` 0 for 10 turns in a row |
  | no surveyor | `surveyors` 0 for 10 turns in a row |
  | full storage | `stored_raw` at least 90% of `storage_raw` for 10 turns in a row; also the sum of `mined_raw` over those turns (material lost at most) |
  | idle builders | `builders_idle` 2 or more for 10 turns in a row |
  | power | `power_short` 1 for 5 turns in a row |
  | end estimate | `turns_left` below 25 |
  | slow turn | `turn_ms` above 60000; a game killed by the timeout is listed with its last turn |
- Per label: mines gained per 10 turns in each phase (the growth rate), so that "stops growing" has a number.

## Part C: hypothesis switches (autoplay only)
Small per-team switches that turn one suspected limit off, so that its cost can be measured before anything is
designed. New in `src/autoplay.hpp`: `int32_t Autoplay_GetSwitch(uint16_t team, AutoplaySwitch id, int32_t normal)`,
which returns `normal` when autoplay is off or the team does not set the switch. No setting, no save data, no UI.
Every use is one line at the place named below (line hints for e7efd35; find the code by the quoted text).

| switch (JSON name) | value | place | effect |
|---|---|---|---|
| `no_end_estimate` | 1 | `Task_EstimateTurnsTillMissionEnd` (task.cpp:325); needs the asking team, so add an optional team argument at the call sites in taskmanagebuildings.cpp:2595, task_manager.cpp:160, taskcreatebuilding.cpp:200, taskdefenseassistant.cpp:44, taskradarassistant.cpp:41 | these callers get 1000 turns left (S0) |
| `reserve` | 1-6 | `TaskManageBuildings::PlanMiningJob`: `is_below_minimum` is also true while `TaskManager_GetWaitingMineCount(m_team)` is below the value | always this many mines planned ahead, whatever the needs say (S1, G1) |
| `constructor_cap` | 4-24 | `TaskManager_IsBuilderShort` (task_manager.cpp), `constructors < 6` | more constructors for waiting mines (S2) |
| `idle_ok` | 1 | `TaskManager::IsUnitNeeded`, `if (!(*it).GetTask()) return false;` is skipped for CONSTRCT while mines wait | an idle constructor no longer stops an order (S2) |
| `storage_cap` | 500-5000 | `TaskManageBuildings::EndTurn`, the three `< 500` tests | storage keeps growing (S4) |
| `survey_ring` | 1 | tasksurvey.cpp, the `AiEconomy_Get(m_team, AI_ECONOMY_SURVEY_FIRST)` test around `FindRingSite` | surveyors search the base ring without the building rule of Survey first (S5) |
| `mine_reach` | 10-30 | `TaskManageBuildings::MarkMiningAreas`, `mining_for_minimum ? 14 : 10` (the 14) | mines for the minimum may go farther out (S5) |
| `factory_per_mines` | 2-10 | `TaskManageBuildings::PlanNextBuildJob`, after `total_unit_count = ... + AiEconomy_GetFactoryBonus(m_team)`: add `GetMineCount(false) / value` | factories grow with the mines (S4, G4) |

Check for each switch with one short game (60 turns, NORMAL_GREEN, the switch on team 1 only) that the effect shows in
the metrics or the log of team 1 and not in the others, and say so in the report. If a switch needs more than about
15 changed lines, stop and describe the problem instead of building it.

## Part D: experiments
`tools/aitest/gen_experiments.py` gets functions for these (`sg0` ... `sg5`); results in `tools/aitest/results/sgN`.
Measure first: E0 gives the minutes per 250-turn game. Budget about 14 hours of wall time in total at 2 jobs; where the
plan below does not fit, cut seeds before maps, and say what was cut.

- **E0 Checks (about 10 games).** 2 teams 20 turns; 4 teams 250 turns on NORMAL_GREEN (time, `turn_ms` curve); 8 teams
  LARGE_GREEN 60 turns; a score game (`victory_type` "score", limit 500, 150 turns) ends cleanly; the config lines show
  the right values; the switch checks of Part C; a normal game without `MAX_AUTOPLAY` still reaches the main menu
  (harness screenshot) and the unit tests pass.
- **E1 Presets over 250 turns.** One team of the preset against 3 Balanced, the preset in slot 1 and in slot 3:
  Balanced (all four), Early Economy, Expansion, Large Map, Fortress (strategy Fortress with its preset). 3 maps x 2
  seeds x 2 slots. Then 4 x Early Economy on 3 maps x 2 seeds (does it hold when everyone expands). Output: growth
  table and stall report per preset. This answers question 1 and gives the base for everything else.
- **E2 Old test conditions.** Early Economy against 3 Balanced, 100 turns, `victory_limit` 100 (as the earlier tests)
  against `victory_limit` 1000, 3 maps x 2 seeds: how much of the earlier results was the end-of-game rule.
- **E3 One switch at a time.** Base: Early Economy in slot 1 against 3 Balanced, the cells of E1. Variants: base plus
  one switch: `reserve` 3, `constructor_cap` 12, `idle_ok` 1, `storage_cap` 2000, `survey_ring` 1, `mine_reach` 20,
  `factory_per_mines` 4. 3 maps x 2 seeds each. Plus `no_end_estimate` 1 in a score game (limit 500, 250 turns, four
  Early Economy teams, the switch on teams 1 and 2 only, compared with teams 3 and 4 and with the same games without
  the switch) on 2 maps x 2 seeds; report from which turn `turns_left` falls below 25 and what the teams without the
  switch stop building then. For each switch:
  paired difference in mines and `mined_raw` at 42, 100, 200, which detector of Part B it removes, and what it costs
  (factories, combat units, relative assets, survival). Rank the switches by gain. This answers question 2.
- **E4 Tuning loop.** Start (the incumbent): Early Economy plus every switch of E3 that gained mines at turn 200 in at
  least 5 of 6 cells without breaking a guard. Each round tries one change at a time against the incumbent, in the same
  6 cells (3 maps x 1 seed x slots 1 and 3; new seed each round):
  - values: `mine_turns` 5 / 8 / 10, `min_mines` 3 / 6 / 10, `builders` 1 / 2 / 3, `mines_per_factory` 0 / 2 / 4,
    `surveyors` 2 / 3 / 4, `factory_turns` 0 / 20 / 40, `factory_divisor` 2 / 3, `stockpile` 50 / 80,
    `defense_depth` 1 / 2, `first` 0 / 1; switches: `reserve` 2 / 3 / 5, `constructor_cap` 8 / 12 / 20,
    `factory_per_mines` 3 / 4 / 6.
  - **Score** of a team-game: mean of (mines at 42 / 14), (mines at 100 / 30), (`mined_raw` at 200 / the best
    `mined_raw` at 200 seen in E1), each capped at 1.5. Early and sustained growth count the same.
  - **Guards:** not eliminated more often than the incumbent; relative asset value at turn 200 at least 0.9 of the
    incumbent's; `units_combat` at turn 150 at least 0.6 of a Balanced team's in the same games; no new timeouts.
  - **Accept** the best change of the round when its score is higher than the incumbent's in at least 5 of the 6 cells
    and all guards hold; otherwise the incumbent stays. Skip values that E3 or an earlier round showed to do nothing.
  - **Stop** after 4 rounds, or when a round accepts nothing, or when the budget is used. Keep a table of every round:
    what was tried, score, guards, accepted or not.
- **E5 Confirmation (fresh seeds, nothing seen before).** The final incumbent ("Long Game candidate") against 3
  Balanced, against 3 Early Economy, and four of it together: 3 maps x 3 seeds. One 8-team game on LARGE_GREEN x 2
  seeds (candidate, Early Economy, Fortress, 5 Balanced). One set in `play_mode` "turn_based" (David plays turn based)
  and one set as a score game with limit 500, 3 maps x 1 seed each, to see that the result does not depend on the
  mode. Report against the targets below.

Targets on 112 maps (proposals of the plan, report how close the candidate comes, do not tune past the guards to reach
them): 6 mines at turn 42, 20 at turn 100, 40 at turn 200 or the detectors show the sites are used up; less than 5% of
the mined material lost to full storage; relative assets at turn 150 and later not below Balanced; no more
eliminations than Balanced; mean `turn_ms` not above 1.5 x Balanced.

## Part E: report `docs/plans/sg-results.md`
1. Tooling: what changed in autoplay and the scripts, how a normal game is guaranteed unchanged, minutes per game,
   how to run each experiment again.
2. E1: growth table per preset (mines, mined material, factories, combat units, assets at 21, 42, 78, 100, 150, 200,
   250) with David's numbers next to it, and the stall report: for every preset, from which turn the growth rate
   drops and which reasons and detectors are behind it.
3. E2: the effect of the end-of-game rule on the earlier tests.
4. E3: the ranked table of switches (gain, cost, which stall it removes), and for each switch one sentence on whether
   it is worth turning into a real AI economy value.
5. E4: the round table and the final candidate as a list of values and switches.
6. E5: candidate against the targets and the guards, per mode; what still stalls it (stall report of the candidate).
7. A proposed preset row in the format of the README table for the values that exist today, and separately the list
   of switches it needs, with the value used.
8. Crashes, timeouts and slow turns: game id, turn, last log lines; crash reports kept in `results/crashes/`.
9. Caveats: number of games behind each number, what was cut from the plan.

## Report back to the coordinating session
Concise: files changed and `git diff --cached --stat`; unit tests and warnings on the final code; games run and failed
per experiment; the three answers (presets, stalls ranked, candidate) in a few lines each with the key numbers; what
you are unsure about. Everything staged, nothing committed; raw results under `tools/aitest/results/` (not staged).
