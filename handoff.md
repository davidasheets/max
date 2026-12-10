# Handoff: M.A.X. Port fork (max-updates), updated 2026-12-09 21:57

For a new Claude session picking up David's work. Read this first, then `docs/plans/ROADMAP.md` (the master list of
items, done and open) and `changes.md` (every change of the fork against the original game, by topic).

## 1. Where things are

| what | where |
|---|---|
| David's repo | `D:\Games\max-dev` on his PC (WSL: `/mnt/d/Games/max-dev`), branch `max-updates` |
| Upstream | klei1984/max, merged into max-updates on 2026-12-09 (item 231) |
| Plans, results write-ups | `docs/plans/` (ROADMAP.md, ai-*.md, batch-*.md), copies of the main ones in the claude.ai Project "MAX game editing" (`claude/*.md`) |
| Test harness | `tools/aitest/` (README.md describes every script and spec key) |
| Test specs | `tools/aitest/specs/` (plan1-7, plan228, plan232, evolve, styles*.json) |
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
- **AI_VERSION** (`src/ai_version.hpp`, now **28**): never raise it without asking. Say so whenever a change alters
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
- Write plain, short answers; tables for results.
- Keep this file (handoff.md) up to date with status and changes in every commit that changes them; a copy is in
  the Project as `claude/handoff.md`.

## 3. Building and testing

### Builds (WSL / Linux)

- Presets: `build/linux-x64-debug` (ctest, 254 unit tests), `build/linux-x64-relwithdebinfo` (-O2, for profiling),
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

## 6. Open items (ROADMAP "Planned work sets"); next in the planned order: 193, then Set P

- **233 leftovers:** tell klei about the path search cost, or limit searches through danger.
- **Set P:** 218 enemy army model per team (on top of klei's threat model) -> 219 counter-building -> 220 mid-game
  strategy re-evaluation -> 221 research/upgrades answering the enemy (with 194a).
- **Set Q:** 222 siege task for turret lines (with 194b), 223 attacks judged on local force, 224 repair before death.
- **Set R:** 225 economy bottleneck rules, 226 builder safety, 227 hold rich ground.
- **234 (Set U)** Behavior panel: Shift + picking a mode applies it to all existing units of that kind, with an
  "APPLY TO ALL" cursor while Shift is held (player-only, no AI change).
- **235 (Set U, bug)** a unit finished but still waiting in its factory ignores a Behavior default changed before it is
  placed (stays waiting instead of e.g. auto survey); likely `BehaviorDefaults_ApplyIfPending` runs while it is still
  inside and uses up the pending mark with the old mode.
- **236 (Set U, bug report 028)** the player's missile turret at 45,129 (id 9976, turn 156, turn based) on sentry
  against units and buildings fires at none of the enemy buildings in range at the end of the turn; report in
  `D:\Games\max-port-dev\bugreports\028` (game.dta, load as save10.dta).
  Update (report 030, turn 158): in 028 it was really on Sentry units; set to Sentry both again and kept selected
  through the turn, it still fired at no seen building in range (status shows "Sentry (buildings)", 2/2 shots
  unused); `D:\Games\max-port-dev\bugreports\030`.
- **237 (Set V, bug)** random map generation screen: the seed field's right arrow opens the text box instead of
  adding 1; arrows should step the seed, only a click in the middle opens text input, plus a new-random-seed button
  to the left of the field.
- **238 (Set W)** remove the rule `bulldozer_pile_fix` and keep the fix always on (a bug fix, not a preference).
- **239 (Set W)** the rule `target_clearing_bulldozers` (hit a clearing bulldozer on any square of its pile) should
  cover every unit on a 2x2 site (constructors building 2x2 buildings too); new wording; changes AI play, so ask
  David about AI_VERSION.
- **240 (Set X)** while building a series of move-to commands (Shift waypoints, item 176), a second click on a point
  already in the series removes it.
- **241 (Set X)** a builder working on a series gets a "Cont" entry in its unit menu: a new line with the same options
  it was given (building, x1/x2 ...), Shift adds more line portions as in chained Path builds (item 205).
- **242 (Set X, bug)** chained line builds with Shift have no way to end the set: a second click on the last end
  square removes that segment (as for waypoints, 240), a right click ends the set and starts the builder.
- **243 (Set Y)** build hotkeys: a "Hotkey" button on the constructor/engineer build screens assigns a key to the
  building with its line/square and x1/x2/x4 choices (keys the game uses are refused, an earlier building hotkey is
  moved); pressing it with a unit that can build it opens placement as if chosen in the build menu; roads, bridges
  and Road/Bridge hotkeys work for both engineers and constructors.
- **193** context-aware "Auto" AI and map-adaptive loadouts; **126** test plan 6 (difficulty ladder, crash sweep, save
  and load round trips).
- The "Evolved" preset from the evolution results (section 3) is still to be confirmed and added.
