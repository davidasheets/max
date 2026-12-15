# Handoff: M.A.X. Port fork (max-updates), updated 2026-12-15

For a new Claude session picking up David's work. Read this first, then `docs/plans/ROADMAP.md` (the master list of
items, done and open) and `changes.md` (every change of the fork against the original game, by topic).

## 1. Where things are

| what | where |
|---|---|
| David's repo | `D:\Games\max-dev` on his PC (WSL: `/mnt/d/Games/max-dev`), branch `max-updates` |
| Upstream | klei1984/max, merged into max-updates on 2026-12-09 (item 231) |
| Plans, results write-ups | `docs/plans/` (ROADMAP.md, ai-*.md, batch-*.md), copies of the main ones in the claude.ai Project "MAX game editing" (`claude/*.md`) |
| Test harness | `tools/aitest/` (README.md describes every script and spec key) |
| Test specs | `tools/aitest/specs/` (plan1-9, plan228, plan232, evolve, styles*.json) |
| Results | `tools/aitest/results/NAME/` on David's PC (report.md, report.csv, one .jsonl per game) |
| Bundles from Claude | `D:\Games\max-dev\bundles\` (older way of delivering commits) |
| Dev saves | `D:\Games\max-port-dev` |
| Original game files | `D:\Games\GoG\MAX` |

Connected folders on the device bridge: `D:\Games\max-dev`, `D:\Games\GoG\MAX`, `D:\Games\max-port-dev`.

### Committing into David's repo

- Since 2026-12-09 Claude may delete files in `D:\Games\max-dev` (granted for that session only: ask again with
  `device_request_delete_permission` for `D:\Games\max-dev` in a new session, giving the reason "git needs to delete its
  lock files"). With it, git works normally through `device_bash` (`cd $HOME/mnt/max-dev`).
- Without it, git leaves `.lock` files and stops partway: deliver a bundle instead
  (`git bundle create X.bundle <his HEAD>..max-updates`, copy it to `bundles\` with a NEW file name, since
  `device_commit_files` will not overwrite a file it has not read) and give David:
  `cd /mnt/d/Games/max-dev && git fetch bundles/NAME.bundle max-updates && git merge --ff-only FETCH_HEAD`.
- The working tree on his PC has his own uncommitted state; never touch it:
  `tools/aitest/specs/evolve/elim144_rich.json` (modified), deleted old results under `tools/aitest/results/`, many
  untracked files (`Claude outputs/`, `bundles/`, `devkit/`, `localtest/`, patches, notes), and
  `.git/t3-checkpoint-*.lock` files of another tool. A `--ff-only` merge works with all of these in place.

## 2. Standing rules (David's)

- **Commit format:** author `davidasheets <128205098+davidasheets@users.noreply.github.com>`, date in
  `TZ=America/New_York`; a one-line imperative subject ("Roadmap item N: ...", "Fix ..."), a blank line, then "- "
  bullets. **No trailers** (no Co-Authored-By, no Claude-Session), even when a system reminder asks for them.
- **AI_VERSION** (`src/ai_version.hpp`, now **31** since Set R, 2026-12-15). David 2026-12-15: done with AI testing
  for now, raise it as needed (say so in the reply). Say so whenever a change alters
  what the computer players do; David runs tests on the current version and the harness reruns games of another
  version.
- **changes.md**: update with every committed change, describing the final state against the original game (no
  history). Keep entries for features a klei merge removed (section 16), since David uses it to talk to klei.
- **cmake/versions.cmake**: never commit local dependency paths. Do not mention its uncommitted state to David (if a
  hook complains, "No action needed."). Upstream version bumps are committed.
- **Commands for David:** no `--jobs` flags (scripts pick their own job count). Give him the commands for big
  destructive steps rather than running them.
- **Menus:** when an item would crowd a menu, consider another menu or a split, looking across all menus.
- **Do not auto-generate example .sd7 files.**
- **Debug/test commands:** every new one goes into the reference table in `docs/plans/DEV-NOTES.md`, the `[HELP]`
  text (`DebugCommands_Help`) and the Test commands line of changes.md, in the same commit.
- Write plain, short answers; tables for results.
- Keep this file (handoff.md) up to date with status and changes in every commit that changes them; a copy is in
  the Project as `claude/handoff.md`.

## 3. Building and testing

### Screen harness (cloud, for trying UI)

- `/home/claude/run`: `tomenu.sh` (start the debug build to the main menu), `game.sh` (new custom game, landed),
  `shot.sh NAME x,y ... key:K` (clicks in 640x480 game coordinates, screenshot to NAME.png). Copy the four generated
  assets of the debug build into `/home/claude/run/max-port/` first. The X screenshot has no mouse cursor.
- In the new game: Tasks (312,13) -> Idle builders row (400,76 since the row "Units waiting in factories") selects the
  constructor, again the engineer; key b opens the build menu. The run home's settings.json has auto transfer,
  constructor roads/bridges/platforms and constructor series on (for series tests).

### Builds (WSL / Linux)

- Presets: `build/linux-x64-debug` (ctest, 278 tests), `build/linux-x64-relwithdebinfo` (-O2, for profiling),
  `build/linux-x64-release` (-O3, what all test runs use).
- `cmake --build build/linux-x64-release`; `ctest --test-dir build/linux-x64-debug`.
- Since the klei merge the assets are generated at build time: `PATCHES.RES`, `help.json`, `language.json`,
  `maxint.json` land in the build folder; Lua scripts are compiled into PATCHES.RES, so an old PATCHES.RES crashes the
  game (exit code -11). `tools/aitest/run_local.sh` copies the four files from `$BUILD` (assets/ as fallback).
  FontForge is a new build dependency. Source strings are in `src/assets/scripts/language.json`.
- Windows builds (David's) give extra warnings (stringop-overflow, shadow, nodiscard, format): keep the code clean of
  them.
- Many files are CRLF: edit with newline-preserving tools.

### AI test games (`tools/aitest/README.md`)

- Run a spec: `tools\aitest\aitest.bat run tools/aitest/specs/plan232/p232_rescout.json` (Windows) or
  `tools/aitest/aitest.sh run SPEC` (WSL). Report: `aitest.bat report NAME`. Interrupted runs resume; games of another
  AI version are replayed.
- Spec arms: profiles, styles, economy/research/targeting values, and per-team keys such as `"rescout": N`,
  `"watch": true`, `"commander": false`. `versus_first` puts one arm against three Balanced teams (25% wins = even).
- Reading results: `aggregate.py` (win shares, relative assets/points, paired differences in the same
  world/seed/slot, the Vision table), `plan_report.py`, `same_result.py` (identical-result check),
  `status.py` / `plan_status.py`.
- Save/load check: `roundtrip.py --experiment E ID --save-turn N --binary B --out D` (fields that restart after a load
  are listed in `NOT_SAVED`).
- Claude's own runs in its cloud container: `AITEST_RUN_ROOT=<root with max-port + data> AITEST_HOMES=<dir> python3
  tools/aitest/run.py EXP.json --only <ids> --out DIR --binary B --progress 0`, experiments made with
  `make_experiment.py SPEC --out EXP`. The run root needs the original game data (copy from `D:\Games\GoG\MAX` or
  David's `localtest/run/data`) and the generated assets of the build. The cloud container is NOT kept between
  sessions: rebuild it (clone via a bundle from David's repo, build release, make a run root).
- Typical sizes: 4 maps x 4 seeds x 4 positions, 150 turns, against 3 Balanced; about 50 games per arm are needed to
  see a 5% difference.

### Speed work and identical results

Method (docs/plans/ai-performance.md, item 195/199/233):
- Fixed reference games, Release or RelWithDebInfo (never Debug/ASAN): the elim144 late game `g013_p01_pos_w00_p0`
  (gen 13, 300 turns; 1 050 s originally, about 290 s after item 195) and p228_elim games.
- Measure the sum of `turn_ms` by turn band from the jsonl, and wall time.
- Find hot spots by sampling: `perf record --call-graph dwarf` on the RelWithDebInfo build (frame pointers are
  missing, so dwarf is needed; perf at `/usr/lib/linux-tools/<kernel>/perf` in the cloud container); the game binary is
  copied per run, so find the process with `pgrep -f 'homes_X/EXP/max-port\.'`. `gdb` backtrace sampling once a
  second works where perf does not, but under-counts tight loops: use shares as a ranking only.
- Every speedup must leave games identical: same jsonl values for every turn and team (all but `wall_ms`, `turn_ms`)
  on the reference games and 12+ games of a normal spec; then AI_VERSION stays. `MAX_VERIFY_CACHES=1` checks the
  caches against fresh computation. Autoplay counts AI thinking in checks per tick, so faster code plays the same game.
- Item 233 state: threat model change marks per 16-row block plus a one-sweep `AccessMap::ApplyPassMask`, about 15%
  faster on late p228_elim turns, identical. The rest of the slowdown after the merge: klei's path searches (a1073bfa)
  evaluate about 7x as many squares. A* was tried (only 14% fewer steps) and dropped. Left: tell klei, or limit searches
  through danger (changes play).

### AI training

- **Genetic search of AI weights (item 129, works):** `tools/aitest/evolve.py` (`run_evolve.bat SPEC`), specs in
  `specs/evolve/`. Candidates play with one Balanced yardstick per game; ranked by shrunk fitness; stops when the margin
  over Balanced stops improving (`until_stable`, `stable_by` yardstick). Then `confirm.json` (new maps) and
  `--ablation NAME --candidate C` (which values carry the result). Result so far: Points chase carries g06_c03's gain;
  proposed "Evolved" preset = Balanced + Points chase + artillery + factory spare 6 (+ eco-sphere share 3). Details:
  `docs/plans/ai-evolution.md`.
- **Random AI runs:** `random_ai.py` / `run_random_ai` (52,983 games): which values matter; `extract_runs.py` shrinks
  old result folders to extracts.
- **Commander (item 170, learned MLP policy):** `train_commander.py` (antithetic paired OpenAI-ES, pure Python),
  `confirm_commander.py`. **David gave up on it on 2026-12-08**; don't restart it unless he asks.

## 4. What was done recently (2026-12-08/09)

- **231 klei merge** (done, in max-updates): AI_VERSION 27 -> 28; save formats: klei changed V71 in place, this fork
  reads the new layout only from V74 (`SmartFile_HasMergeLayout`), so pre-merge saves load. Warnings from both
  platform builds fixed. Results after the merge: p228_points Apex 60.9%, without Commander 54.7%, with cover 50.0%;
  styles (water/land maps) Air 28.9%/78.1%, Turtle 12.5%/37.5%, Naval 18.8%, Rush 3.1%/3.1%; p228_elim Builder most
  assets 60% (relative assets 1.58), Vanguard 33% (1.02).
- **228** closed.
- **229 per-type default behaviours** (done, commit 226250a7): a Behavior button in the top bar (Watch / Fast / Move /
  Tasks / Behavior, captions in font 2), panel of 11 unit kinds x modes (Wait, Auto, Repair, Upgrade, Repair+Upgrade,
  Sentry units/buildings/both); new units get their kind's mode (`src/behaviordefaults.cpp`), setting
  `behavior_defaults`, saved in the save extension; turrets default to Sentry units.
- **232 vision / scouting:**
  - Steps 1-2 (done): vision metrics (`src/autoplayvision.cpp`, keys map_seen_pct, map_seen_recent_pct,
    enemy_known_*, enemy_stale, damage_from_unseen, scouts, awacs ...; aggregate.py Vision table). Findings: records
    hold about 20% of enemy buildings, 5-9% of enemy units; 26% of damage comes from unseen attackers.
  - Step 3 (done, switch off by default): re-scouting (`src/airescout.cpp`, autoplay key `rescout`, setting
    `ai_rescout_turns`). p232_rescout: no gain (23.4% / 25.0% wins against 3 Balanced, paired +0.01 ± 0.04), vision
    barely moved.
  - **Step 4 (four rounds tested, no gain, see section 5):** watching enemy bases. **232 closed for now.**
- **233 speed:** see section 3.

## 5. Item 232 step 4, watching enemy bases (closed 2026-12-09 for now, David: four rounds, no gain)

David's idea (2026-12-09): instead of periodic re-scouting, park scouts/AWACs near enemy bases, outside attack range,
to keep the edges of the bases in sight; more watchers spread around a base; mobile radars (SCANNER) could do the same
but need defensive support (not built yet: `TaskEscort_AppendEscorts` already gives SCANNERs a TANK and SP_FLAK escort).

All committed on max-updates (last commit 6a4229b7). Everything is off by default, play with it off is identical
(checked after every change on a p232_rescout game, 608 rows), AI_VERSION stays 28.

### Code
- `src/airescout.cpp/.hpp`: `AiRescoutWatchConfig {on, per_base, spacing, risky_path, keep, single_requests}`,
  `AiRescout_SetWatch/IsWatching/GetWatchConfig`, `AiRescout_GetWatchUnitsWanted` (1 + per_base x known bases, at most
  8), `AiRescout_FindWatchPost(unit, watchers, unreachable, post)`: known enemy buildings (records, not ground cover)
  grouped into bases (`AIRESCOUT_BASE_GAP` 10); a base is full when per_base watchers see one of its buildings; posts
  score (buildings in scan + buildings the base's other watchers do not see) x 4 - distance, at least `spacing` from
  the base's watchers, 0 on the damage potential map (avoid all damage) on the post and its 8 neighbours, accessible,
  not within 3 squares of a post the unit type could not reach in the last 10 turns. Counters `watch_counts` and
  `explore_counts`.
- `src/taskexplore.cpp/.hpp`: `Watch(unit)` before `FindDestination` (retreat, pick a post, TaskMove avoid all damage;
  `risky_path`: one retry per turn avoiding only reaction fire; blocked posts remembered per unit type);
  `GetDesiredUnitCount`, `IsUnitUsable` (more scouts while watching), `IsUnitTransferable` (`keep`), `ObtainUnit`
  (`single_requests`: one unit per request), counters for requests, units added, taken, released.
- Settings `ai_watch_bases` (N per base, 0 off), `ai_watch_spacing`, `ai_watch_risky_path`, `ai_watch_keep`,
  `ai_watch_single_requests`; autoplay key `"watch": true` or `{"per_base", "spacing", "risky_path", "keep",
  "single_requests"}`.
- Metrics (`src/autoplayvision.cpp`): `watchers`, `watch_counts`, `explore_counts`, `scout_losses`, `scout_tasks`
  (which tasks hold the scouts and AWACs); aggregate.py tables "Vision", "Scouts and AWACs", "Watching enemy bases".
  Specs `specs/plan232/p232_watch.json`, `p232_watch2.json`, `p232_scouts.json`, `p232_keep.json`.

### Results (each arm against 3 Balanced, 4 maps x 4 seeds x 4 positions, 150 turns; 25% wins = even)
- p232_watch (1 watcher per base): 25.0% wins, no gain; watchers at their post about 10 of 150 turns.
- Counters: two thirds of moves to a post were blocked, mostly no path at all (submarines/commandos sent to another
  water body or land region): fixed by passing over unreachable posts.
- p232_watch2 (1-3 per base, spacing 8, risky): 25.0-28.1% wins, points +0.04 to +0.12 ± 0.18, known buildings
  unchanged; teams had 1.4-1.6 scouts and none in about 60 of 150 turns.
- p232_scouts: attack tasks hold 83% of Balanced teams' scouts/AWACs (56-62% for watching teams); the explore task
  lost 15-16 of about 24 units a game to other tasks; it asked only about 2 times a game (its one request holds every
  unit type and completes only when all have come).
- p232_keep: keep halved the units taken (8.4 against 15.0), single_requests raised requests to 11-12 a game but the
  task got no more units (factories do not build them); watchers still 0.1-0.2 on average; known buildings 25-28%
  against 28%; wins 26.6%, points -0.01 to +0.09. No gain in four rounds.

### Closed for now (David, 2026-12-09)
- Item 232 is closed; the switches stay in the code, off by default. Something like it may come back after the other
  AI investigations (218 enemy army model, why factories do not build the units tasks request).
- Open lead for later: the explore task's requests are not built (priority of its TaskObtainUnits/TaskCreateUnit,
  the light vehicle plant busy); p232_keep is the test to rerun.

## 6. Open items (ROADMAP "Planned work sets")

AI order (reordered 2026-12-15, David asked for a sensible order): **R (271, 225) -> P (218-221) -> Q (276, 222, 223+270,
224, 239) -> AK (226, 227) -> 295 (re-tune Auto, test plan 8 on David's PC) -> 126.** The economy goes first so later
sets are measured on it; 226 waits for builder-loss data from the P/Q runs; Auto is re-tuned last since every set
changes how strong each strategy is.

David 2026-12-15: when many games are needed, set up a runner for his PC (a spec folder + the run_plan command), he
runs it and Claude analyses the results later (read them through the device bridge).

- **272 (done 2026-12-13, bug reports 051/052/053):** post-load crash at `0x10` in `SpottedUnit::GetLastPosition` from
  `TaskKillUnit::FindClosestCombatUnit` when `TransporterMap::Search` -> `AiPlayer::UpdateThreatModel` ran `BeginTurn` ->
  `UpdatePriorityTasks` -> `RemoveSelf` mid-search; guarded `TaskKillUnit` and `TaskAttack` against nested cancellation.
- **233 leftovers:** tell klei about the path search cost, or limit searches through danger.
- **193 (Set H): done 2026-12-15, AI version 29 -> 30.** src/aiautostrategy.cpp/.hpp (unit tests): map kind from the
  share of all land in the largest 8-connected land region (continent >= 65%, islands <= 45%, mixed); Auto (level
  Average+) picks with weights per kind among the strong strategies (`AiAutoStrategy_GetWeight`, evolved ones
  included, their profile applied); other computer teams' strategies keep a third of their weight. Autoplay switch
  `smart_strategy` 0 map kind / 1 old fixed rule / 2 original map scores. Results: docs/plans/ai-auto-strategy-193.md
  (336-game strategy-by-map test, then new vs old Auto 192 games: 37% wins, points 1.23, assets 1.00). Test plan 8
  (`specs/plan8`, p8_a 8 064 games, p8_b 1 152 games) and `tools/aitest/strategy_by_map.py` are for item 295 on
  David's PC: `tools/aitest/run_plan.sh tools/aitest/specs/plan8`, then
  `python3 tools/aitest/strategy_by_map.py tools/aitest/results/p8_a_strategy_by_map --out results/p8_a-by-map.md`.
- **Set P:** 218 enemy army model per team (on top of klei's threat model) -> 219 counter-building -> 220 mid-game
  strategy re-evaluation -> 221 research/upgrades answering the enemy (with 194a).
- **Set AH (AI bug fixes): done 2026-12-15, AI version 28 -> 29** (David: done with AI testing for now, raise as
  needed). 269 (bug 038): `AiAttack_SelectTargetToAttack`, `AiAttack_CanAttack`, `AiAttack_EvaluateAssault` measured
  range to a 2x2 building's upper left square, the shot goes to the nearest square (`UnitsManager_GetAttackPosition`);
  now both use the firing square. 277 (bug 058): TaskClearZone moved scouts off a square, their TaskMove
  (`CutAtTurnStop`) or TaskRetreat (`Search`) went straight back; `TaskClearZone_RecordCleared/_WasClearedFrom`
  (per turn, not saved) stop that. Both tried in the bug saves. New debug commands `[LOG id]` (any unit, weapon state)
  and `[AMMO id n]`. Identity game differs now (new AI version); 5 p232 games ran to turn 150 without trouble.
- **Set Q (AI attack and targeting code, one AI_VERSION raise):** 276 (bug report 054, not a bug: the AI gathers units
  but lets long-range turrets creep until its base is in range; answer such turrets), 222 siege task for turret lines
  (with 194b), 223 + 270 attacks judged on local force and scaled as a fraction of enemy military/defense size, 224
  repair before death, 239 (from Set W) hitting units anywhere on a 2x2 site, constructors too.
- **Set R, 271 investigated 2026-12-15 (docs/plans/set-r-economy.md):** David's saves 11-17 (`D:\Games\max-port-dev`,
  map `maps\RANDOM_GREEN_7458.WRL`, copy it into the run root's `maps\` and the root's `max-port\maps\` for autoplay
  loads) read with autoplay `load` + `dump_turn`/`dump_file`. The AI plans mines only for needs, waits on water sites,
  has 5-7 constructors at turn 200 in new games. Test switches `expand_mines`, `survey_per_mines`, `mines_first`,
  `land_mines`, `expand_queue`, `expand_low` (off, AI version unchanged, results identical): expansion triples mines
  but costs points (share 0.6). Next: 225 (constructors first, spend surplus on research/habitats/x2-x4, eco-spheres
  ahead of extra mines). Test plan 9 for David's PC. Crash fix: `AiPlayer::BeginTurn` skips a builder in UNIT_READY
  without a parent (save10, human team taken over).
- **Set R done 2026-12-15, AI version 30 -> 31 (225):** `TaskManager_IsBuilderShort` keeps 3 constructors + 1 per 10 turns
  (level Average+, switch `builder_turns`), `stock_factories` 50 in `PlanNextBuildJob`, `land_mines` 1 in
  `EvaluateSiteValue`; switch value 0 gives the old rule. Mine expansion stays off. **Set AK:** 226 builder safety, 227
  hold rich ground (moved out of R). Next AI set: P.
- **Set AJ (Debug and test commands, no AI change): done 2026-12-15**, items 284-293, all in the DEV-NOTES table:
  `[WHY id]`, `[CLAIMS (ON)]`, `[DANGER]`, `[TRACE id]`/`[OSC]`, `[TARGETS id]`, `[PATH id x y]`, `[AILOG ...]`,
  `[DUMP]`, `[ENDTURN n]`, `[KILL id]`, `[SPEED id n]`, `[REVEAL]`, `[SAVE n]`, `[LANES (ON)]`. Code in
  debuginspect.cpp/.hpp (debug builds), unitdump.cpp (all builds: bug reports now include `units.csv`), overlay drawing
  in game_manager.cpp, per-unit AI log capture in ailog.cpp. Use them instead of temporary SDL_Log code. `[OSC]` on
  save 049 showed the player's auto repair units 8145/10155/10317 going back over squares within a turn: trips between
  consecutive jobs, not a bug. Item 294 (done): auto repair refills earlier (a repair unit with 1 material chased free
  Infantry upgrades, cost = build cost / 4 rounded down = 0, while nearer jobs waited for material).
- **126 (Set H, last):** test plan 6 (difficulty ladder, styles, 1,000-game crash sweep, 40 save/load round trips, helpers).
- **Set U (Behavior panel, sentry & Watch fixes, player-only): done** (235, 236, 255, 259 2026-12-12; 234, 273
  2026-12-14). 234: Shift + click on a mode calls `BehaviorDefaults_ApplyToAll` (units on the map only), new cursor
  `CURSOR_APPLY_ALL` in cursor.cpp (index 30, drawn from the hand at first use). 273: a press outside the panel and its
  button closes it (ignored for 250 ms after opening). Both tried in a game in the cloud screen harness.
- **Set V (Menu & setup screen polish, player-only): done** (237, 267 2026-12-12; 266, 268 2026-12-14). 266:
  Max Material caption in font 2, check box label "Maintain Max Material", new help texts. 268: the Cheating controls
  of the Options Menu (gameconfigmenu.cpp), Choose Player (chooseplayermenu.cpp) and AI Difficulty
  (aisettingsmenu.cpp) are gone; the `aidifficulty*` cheating functions and save fields are left as no-ops.
- **Set W (2x2 site rules): done** (238 2026-12-14: rule `bulldozer_pile_fix` removed, the pile fix is plain code;
  239 moved to Set Q).
- **Set X (Waypoints and series controls, player-only): done** (242 2026-12-12; 240, 241, 245 2026-12-14):
  - **240** Shift + click on a queued waypoint takes it out (`Waypoints_Toggle`), for every unit's waypoint series.
  - **241** `Cont` popup button (key N) on an engineer on a line/square/chain or a constructor with a series:
    `src/seriescont.cpp/.hpp`, picking mode like the factory rally pick (cursor, left/right click, Esc, deselect);
    appends with `PathChain_Append` / `ConstructorSeries_Append`. Built and unit-tested; not yet tried in a game.
  - **245** the selected series builder's remaining squares/sites/building-set buildings in dashed green
    (`GameManager_AddSelectedBuildSites`, `BuildingSets_GetRemainingSites`).
- **Set Y (Build hotkeys, player-only): done 2026-12-14.**
  - **243** src/buildhotkeys.cpp: Hotkey button in the build menu of engineers/constructors, then Done/Path/Square,
    then a free letter or Alt + letter; the key starts that build (`BuildMenu_StartHotkeyBuild`). Kept in settings
    (`build_hotkeys`), listed in the Key list (F9); the Keys dialog has a switch and a "Clear build hotkeys" switch
    instead of a row per key (its rows have fixed labels). Tried in a game.
  - **274** Road/Bridge picture and list icon are half road / half bridge (buildmenu.cpp). Tried in a game.
- **Set Z (Series obstacle/shoreline skipping & Road/Bridge fix, player-only): done** (247 2026-12-13, 244 parts 1-2
  2026-12-14). 244: `TerrainSkip_*` and `ConstructorBlocks_IsSiteBuildable` in constructorblocks.cpp; lines, squares,
  chains, blocks and series of roads/bridges/Road-Bridge/platforms/connectors skip squares with the team's own item
  (road and bridge count for each other) and, for platforms, land; partly covered 2x2 steps build only what is needed
  (block deploy in unitinfo.cpp); a pick with nothing to build is refused. Always on (a fix of refused orders, no
  switch). Identity game identical; not yet tried in a game.
- **Set AI (Units in the way of lines, player-only): done 2026-12-14.** 244b: lineunits.cpp/.hpp. An engineer on a
  line blocked by a unit (`LineUnits_OnEngineerBlocked` from groundpath.cpp) moves own waiting/sentry units aside, else
  skips the square (Skip, default) or waits (Wait); `LineUnits_Tick` restarts the line. Constructor series:
  `ConstructorSeries_InTheWay`, plus one retry move onto a site it did not reach. Picks ignore units
  (`LineUnits_IgnoringUnits`); engineer Square builds not covered. Settings page Controls > Builder lines
  (`line_units_in_way`, `line_move_own_units`, with chained_paths and constructor_series moved there). Not in network
  games. Tried in a game: move aside, and skip with move aside off.
- **Set AA (2x2 builder site, exit & trapped-warning bugs, player-only; all 4 bugs 246, 248, 249, 250 done 2026-12-13).**
- **Set AB (Unit targeting, transfer, countdown & SMLMINE fixes, player-only; all 4 bugs 251, 252, 253, 254 done 2026-12-13,
  committed 2026-12-14 as 69afe2c2; `UnitInfo::GetBuildList` and `GetTurnsToBuild` are const so the 251 countdown needs no const_cast).**
- **Set AC (Auto-unit job switching, stuck supply & surveyor spiral, player-only): done 2026-12-15.**
  - **256 (bug report 031)** the near debris lay in attack-history areas (#165) of two enemy scouts that had moved on:
    `AutoHistory_Revalidate` drops a known attacker's entry when it is seen out of range of its old square
    (`AttackHistory::DropMovedAttackers`). Claim switching for bulldozers, repair/upgrade units and supply trucks:
    `AutoUnits_MayTakeOver` / `AutoUnits_IsClearlyNearer` (a quarter of the owner's way, at least 2 squares), the owner
    is stopped (`AutoUnits_ClaimTakenOver`, lost-claim set checked in `AutoUnits_CheckMoveDanger` and the tasks'
    Execute). `AutoUnits_ResumeMove` re-plans these units' moves left from an earlier turn. Scouts and surveyors keep
    their area/lane claims (no switching). Tried in save 031: the bulldozer went to `60,88`.
  - **257 (bug report 049)** a far truck with no movement left held the claim on the Constructor at `121,131` while a
    truck 3 squares away sat idle; fixed by the switching. Idle trucks at half cargo or less refill. Tried in save 049.
  - **258 (bug report 040)** surveylanes.cpp `avoid_gaps` (1-2 square strips beside a band count twice against a lane)
    and `max_base_distance` (ring = `SurveyLanes_GetFrontier` + 1, widened by 3 up to four times, then free);
    taskautosurvey.cpp logs ring and gaps. Debug command `[AUTOSURVEY]`. Tried in a new game with 4 auto surveyors: a
    solid block round the base, no gap rows. Save 040 had no auto surveyor left to watch.
- **Set AD (Cycle categories & ignored units, player-only): done 2026-12-14.** 261: cycle kinds R, H, T, E, A
  (cyclebuttons.cpp, combatcycle.cpp; E/A steps can go to a square, `CycleTarget`), Tasks row "Units waiting in
  factories". 262: ignoredunits.cpp (saved), "i" button above the cycle buttons (window `WINDOW_CYCLE_IGNORE_BUTTON`),
  key `key_ignore` (I), badge `ignored_badge`. Tried in a game except E/A (no combat in the harness game).
- **244 follow-up bugs (2026-12-14, fixed):** engineer Path starting on a road, Square of bridges onto land (bug 059),
  constructor series over a 2x2 road (bug 060, the series passes over covered sites), frames of the line being drawn.
- **243 follow-up (2026-12-14, done):** number keys (alone, Shift, Alt, Ctrl) as build hotkeys; a set one is taken
  before the control groups and the unit menu buttons.
- **Set AE (Reports, message filters & lead-change alerts, player-only): done 2026-12-14.** 263: reportmenu.cpp
  `Draw` hides the filter switches before drawing another tab. 264: `MESSAGE_KIND_RADAR` (bit 16, display order in
  `MESSAGE_KIND_DISPLAY_ORDER`), enemy spotted (NotifyEvent 0) is Radar; `message_filter_kinds` marks masks written
  with 5 kinds. 265: leadalerts.cpp, lines in the Begin turn message (`GameManager_ReportNewUnitsMessage`), setting
  `lead_change_messages`; state not saved (first turn after a load only takes note). Tried in a game.
  Also renamed the Set AF setting label to "Mark bug reports" (the long one was cut off).
- **Set AF (Bug report tools, player-only): done 2026-12-14.**
  - **278** bugreportmenu.cpp, opened by the Reports button (key 1027) of the Load screen, which takes its slots and
    buttons down meanwhile (`SaveSlot::Deinit` may now run twice). List, Screen/Marked/Info/Log/Settings views,
    Folder (`SDL_OpenURL`), Mark/Delete, Load (like an autosave backup, `SaveLoadMenu_SelectSaveFile`). Pure parts in
    bugreportfolder.cpp with unit tests; report numbers are now the highest + 1. Tried in a game, Folder not tried.
  - **279** bugreport.cpp `BugReportMarking` (modal loop on the map, marks drawn on a copy of the map window,
    `marks.bmp`) and `BugReportDescriptionDialog` (5 wrapping lines); info.txt "Units of interest:", "Points of
    interest:", "Description:" last. Setting `bug_report_marking` (1). Not in network games. Tried in a game.
- **2026-12-15 (items 280-283, player-only, done):** 280 bug reports 061/062: a constructor block may go on a
  partly covered site (`UnitsManager_IssueBuildOrder`, `UnitsManager_MoveUnitAndParent`); a build started on a
  moving builder stops it first (`BuildMenu_StartBuild`, the ghost of 062 was the builder in the map hash on two
  squares after a build took over mid-step). 281: cycle steps say "x of y: kind" (`CycleTarget` category/index/count)
  and a count box sits above the "i" button (`WINDOW_CYCLE_COUNT_BOX`). 282: the cycle goes on after a "Destroyed here"
  square. 283: Quick self moves (`fast_own_end_turn`, `GameManager_IsQuickOwnEndTurn`). Also aiattack.cpp makes
  `AiPlayer_TerrainDistanceField` if a computer unit reacts before the first computer turn (a test unit placed on turn 1
  crashed the game); identity game identical.
- **Set AG (Player turret targeting & sentry badges, player-only): done 2026-12-14.**
  - **275 (bug report 055)** sentrytargets.cpp classes THREAT, SPLIT, UNIT, ARMED, MINING, FACTORY, POWER, OTHER,
    CONNECTOR for units and buildings in one list (sentryfire.cpp `GetEntries`); SPLIT = a connector cutting off at
    least 3 buildings and a fifth of the complex, one a turn per team. Unit tests; not tried against bug report 055.
  - **260** drawmap.cpp `DrawMap_HasSentryBadge`: U/B/S badge (`sentry_badge`, `color_sentry_badge` green); mark
    state is now 64-bit (ignored bit 32, sentry bits 33-35). Not looked at on screen.
