# Handoff: M.A.X. Port fork (max-updates), updated 2026-12-21

For a new Claude session picking up David's work. Read this first, then `docs/plans/ROADMAP.md` (the open items) and
`docs/plans/DEV-NOTES.md` (how to work here); `changes.md` describes every change of the fork against the original game
by topic. Finished work is in `docs/history/` (roadmap, handoff and dev-notes history): read those files only to look
up something specific.

## 1. Where things are

| what | where |
|---|---|
| David's repo | `D:\Games\max-dev` on his PC (WSL: `/mnt/d/Games/max-dev`), branch `max-updates` |
| Upstream | klei1984/max, merged through `9078eb91` on 2026-12-26 (before: 2026-12-09, item 231) |
| Plans, results write-ups | `docs/plans/` (ROADMAP.md, DEV-NOTES.md, ai-*.md, set-r-economy.md, batch-*.md); history in `docs/history/`; copies of the main ones in the claude.ai Project "MAX game editing" (`claude/*.md`) |
| Test harness | `tools/aitest/` (README.md describes every script and spec key) |
| Player documentation | `README.md` (short front page), `docs/MANUAL.md` (every feature and setting), `docs/WHATS-NEW.md` (tour) |
| Remotes | `origin` = David's fork davidasheets/max, `klei` = klei1984/max (fetch only); `master` = copy of klei's master |
| Releases | `docs/RELEASING.md`: a tag `v0.7.2-ds1` makes a draft release with all packages (`.github/workflows/release.yml`); a daily check opens an issue when klei has a release that is not merged |
| Test specs | `tools/aitest/specs/` (plan1-27, plan228, plan232, evolve, styles*.json) |
| Results | `tools/aitest/results/NAME/` on David's PC (report.md, report.csv, one .jsonl per game) |
| Bundles from Claude | `D:\Games\max-dev\bundles\` (how commits are delivered: bundle, fetch, fast-forward merge) |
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
- **AI_VERSION** (`src/ai_version.hpp`, now **63**, 2026-12-26, the merge of klei `9078eb91`; it was 46 since `hold_rich_ground=4` became the default after Plans 22 and 23, 2026-12-22; 45 was removing the dead test switches & adding `hold_rich_ground=4`, 2026-12-21 (stock Auto plays as in 44); 44 was promoting Set AK item 227 `hold_rich_ground=1` to default & adding item 295 `smart_strategy=3`, 2026-12-21; 43 was refined Set AK, 42 initial Set AK, 41 Set AL item 306, 40 item 305, 39 item 304, 38 Plan 17 Item 303 Rush fix, 37 item 303, 36 item 302, 35 Set P/Q review follow-ups; 34 review fixes, 33 item 239 extending `target_clearing_bulldozers` to all 2x2 workers, 32 test plan 8 Auto). David 2026-12-15: done with AI testing
  for now, raise it as needed (say so in the reply). Say so whenever a change alters
  what the computer players do; David runs tests on the current version and the harness reruns games of another
  version.
- **Save numbers**: klei's number + 1000, now 1071 (2026-12-23), own revision 2 since the merge of 2026-12-26; the rules for merges are in DEV-NOTES.md.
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
- **AI test resource mix (David 2026-12-21):** all future test plans run half the games at Standard
  (`raw/fuel/gold_resource: 1`) and half at Rich (`2`), AND half at Normal starting credits (`start_gold: 150`) and half
  at "Too Much!" (`start_gold: 250`), e.g. balanced across 4 `variants` (`std_150`, `std_250`, `rich_150`, `rich_250`). Plan 22 adds poor (`0`) at his request, one third each.
- **Commit as we go (David 2026-12-21):** commit verified changes directly while working (history can be reverted if
  something breaks or doesn't work out).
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
- `tools/linux-build.sh debug|relwithdebinfo|release`; `ctest --test-dir build/linux-x64-debug`. In WSL the build folders
  are links to `~/build/max-TYPE` on the Linux disk, and the script configures them with the real path (a full release
  build: 81 s, 208 s through the link, 360 s on `D:`). Do not run `cmake --preset linux-x64-...` by hand there: it sets
  the slow path again, until the next run of the script. The test runner uses the script too.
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
- Spec arms: profiles, styles, economy/research values, and per-team keys such as `"rescout": N`,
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

## 4. Open work (ROADMAP "Open work sets")

AI order (2026-12-25): **310 (range race) and 364 (weak spots of the Creeper) -> 126 at the end;** 318 when David has
played recorded games. 310 (`range_race`, `src/airangerace.cpp`) is Builder's default since AI version 61 (Test Plan 37, 768 games: rel +0.036, z 2.8); `AiPlayer_GetRangeRaceParts()`
says which team plays by it. Test Plan 38 (512 games, played 2026-12-26) passed it for the Creeper too (rel +0.054, z 2.4), its
default since AI version 62. Launcher batteries (`battery`, a kind of raid in `src/taskraid.cpp`)
and more launchers (`launchers`) are built as test switches, off, since the launchers did not use their range. **Test Plan 39 (768 games) is ready for David**, its rules
are in `docs/plans/ai-range.md`, 2b. The favorite attack
unit (item 367, rule `ai_favorite`, off, Rules dialog page Favorite Units, `src/aifavorite.cpp`, test switch `favorite`) is built; **Test Plan 40
(768 games) is ready for David**, its rules are in `docs/plans/ai-favorite.md`. Item 366 (computer players use our rule changes, each with a
switch "AI too") is planned in `docs/plans/ai-rule-use.md`. Next plan 41, seeds from 1124. Feature sets and AI items alternate (roadmap, "Open work sets"). The
sets P, Q, AL and AK are finished; on 2026-12-25 their items and 14 done ones (35 in all) moved from the roadmap to
`docs/history/roadmap-history.md`, with a short list of how each ended. Each AI change raises AI_VERSION.

David 2026-12-15: when many games are needed, set up a runner for his PC (a spec folder + the run_plan command), he
runs it and Claude analyses the results later (read them through the device bridge). Test plan 8 done (results in ai-auto-strategy-193.md, extracts in `Claude outputs/p8a.jsonl` and `p8b.jsonl`);
test plan 9 done 2026-12-16 (mine-growth switches: no gain, expansion costs points; set-r-economy.md). Test plan 10
done 2026-12-16 (item 298, everything together: x4 `fast_build`, `surplus_turns`, expansion, extras): no arm beats
Auto, x4 costs most; switches stay off (set-r-economy.md). Test plan 11 done 2026-12-16 (item 299: fewer early
combat units `early_units`, tower range first `tower_upgrades`, surplus gold: all lose; SinkExtras 1.05 points share,
needs confirming). Test plan 12 done (radar scan with the tower upgrades: no help, tower line closed). Test plan 13
done 2026-12-16: SinkExtras does not hold (0.86), material priority + radar cover cost about 0.14; no default change,
economy test line (plans 9-13) closed. Nothing waiting on his PC. David: don't change a plan once it runs, add a new
one. Extract results with
`$HOME/an/ext11.py DIR PATTERN OUT` (device_bash).

Attacks on a defended human base (David's saves b1-b8, 2026-12-21): analysis, two failed prototypes and the approaches A-E in `docs/plans/human-fortress-attacks.md`. 2026-12-22: all five built as test switches, off by default (`raid_exposed`, `strike_creep`, `group_decision`, `siege_army`, `risk_budget`; AI version stays 45). **Test Plan 24 played and read 2026-12-22** (480 games from his saves, none failed; results in the same file): no option helps, all stay off, C is dropped. Raids and strikes start but almost never fire, and nearly all go to other computer players; D stops the scouts but nothing is built in their place, the factories stand idle. Later that day: D fixed (it expands with heavy vehicle plants now), 1 against 1 saves with his base on both sides (`make_duel.py`, in `localtest/duels`, private, never commit them), and **Test Plan 25 played and read** (280 games, none failed; same file): no option passes, all stay off, AD is dropped. The air style passes (+41% damage, z +2.9), but only against a base that stands still and in the two big green saves. Next: an option that gives the Builder bombers against a fortress with thin anti-air.

Newest (2026-12-22): **AI version 47**: disabled factories no longer build on, computer players no longer switch disabled buildings on, a builder inside a transport is let out by the transport (failed checks `heatmap.cpp:137` and `groundpath.cpp:309` in test games). Results of older versions are not comparable with new games. **AI version 48**: a kill task takes the same unit at most 3 times in a turn (two targets of one attack took an infiltrator from each other without end, failed check `reminders.cpp:67`); 5 of 6 normal games stayed identical to version 47.

**Game records (2026-12-25, item 318, `docs/game-record.md`):** every game writes what each team did per turn to `game_records/DATE_TIME.maxrec` in the game folder; "Record the game" on the Safety page of the Rules dialog switches it per game (`game_record`, on by default, kept in the save). The Game Records screen (Records button of the Load screen) lists and deletes them and hides the other teams until the game is over (Show all teams switches that). `tools/gamerecord/gamerecord.py` shows a game (`show`) and compares David with the computer players (`compare`); test games record with `"record": true` in `game`. The records also hold what each team sees (scan range and seen-by mark of every unit, ground and enemies seen in passing, whether a hit came from an attacker the team saw): `compare` shows map in sight, enemies in sight and the share of damage from unseen attackers. Also in the records since 2026-12-25: ways and the order of all moves, shots and jobs (`gamerecord.py turn`), ammo, directions, rubble, deposits, surveys, research turns left, and a packed save of every 10th turn (`.maxsaves`; `gamerecord.py saves --turn N` unpacks one, a test game can `load` it to see how the computer players play David's position). The AI version stays 57, games are identical with and without. **Next: David plays recorded games**, then compare his build order, build speeds, loads and upgrades with the computer players' and turn the differences into test switches. First look at 20 test games: the computer players start 80% of their buildings at x1, 19% at x2 and under 1% at x4, with builders about half full (48%); David says he always builds at x4 and fills up.

**Being outranged (2026-12-24, `docs/plans/ai-range.md`, items 309 to 311):** `refit_towers` (upgrades standing towers that are behind in range) and metrics for ground and air range. **Test Plan 29 played and read 2026-12-24** (512 games, none failed): both arms pass, `refit_towers=2` goes on (rel +0.075, z 4.5; alive +3.9 %, z 3.5). **Test Plan 30 played and read 2026-12-24** (768 games, none failed): passes (rel +0.023, z 1.7; clear only against Auto, z 3.9), so `refit_towers=2` is **Builder's default since AI version 53**. **New test plans play at most 200 turns** unless there is a real need for 250 (David; `tools/aitest/README.md`, "How many turns"). The specs of a plan now run as one pool, with the game files read from the Linux disk (item 312, with seven small speedups in the code, identical games). **AI version 54** (item 313): test games no longer depend on the clock (`TickTimer_GetGameTime()`, use it for every wait that decides something), and the 10 second freeze when an infiltrator disabled a builder on its finished site is gone. **AI version 55** (item 314): no more endless turn when a unit's way led through a 2x2 block with a waiting constructor; the sentry wait and the time limit of scripts are off the clock too. **AI version 56** (item 311): the first version of the **Creeper**, a computer player of its own (strategy 16, profile `creeper`): Builder with a chain of connected towers toward the nearest known enemy mine (`src/towerchain.cpp`, `src/tasktowerchain.cpp`, test switch `tower_chain`: 2 whole blocks, 1 missile turret and radar, 0 plays exactly like Builder). All other strategies play as in version 55. **Test Plan 31 played and read 2026-12-25** (512 games, none failed): the Creeper is as strong as Builder, not stronger (rel 0.000), destroys 10 % more and takes 25 % less damage from unseen enemies, but its chain grows slowly; whole blocks go on. **AI version 57** (item 317): the towers of a block are built together by a **crew of 4 engineers at up to x4** (test switches `tower_crew`, `tower_speed`; `tower_crew=0` as before). **Test Plan 33 played and read 2026-12-25** (768 games, none failed): the crew of 4 at up to x4 stays the default (half as many blocks again), and with it the Creeper is stronger than Builder (rel +0.086, z 3.1). **Test Plan 34 played and read 2026-12-25** (768 games; one crashed, fixed as item 319 and played again): the Creeper passes, it is stronger than Builder against Vanguard and Apex and equal against Auto (rel +0.096, z 3.3). **AI version 58** (item 320, David agreed): **the Creeper is in Evolved Auto, and in Auto** in elimination games, but not on continents under 128x128 (trial games: 0.91 of an average team there, 0.42 of an even share in games for points). **Test Plan 35 passed 2026-12-25** (896 games): Auto keeps the Creeper (islands +0.23, large continents no weaker), and Builder keeps its opening against real scout hordes. **Test Plan 36 played and read 2026-12-25** (768 games, none failed; item 363, `docs/plans/ai-auto-strategy-193.md`): Apex becomes rare on large continents in elimination (always Apex 0.63 of Auto, z -6.5), and the Creeper may be picked with a limit of 200 turns or more (wins 53% instead of 25%), but not with a score limit (it dies more often, z -2.8). Both are the default since **AI version 60** (`auto_picks` = 3, 0 = as in version 59). **David: no more tests to tune what Auto picks for now.** Next free plan 37, seeds from 1095, roadmap item 365. **Games for points (item 321, `docs/plans/ai-points-race.md`):** test switch `points_race`: needed eco-spheres before the waiting mines. It works for Builder too (+0.38 points, wins 12% to 38%). Since AI version 59 it is the default of both, as one rule (`points_race` = 1). To improve next: against Auto its chain has no target in half of the turns, and on small continents it dies more often. Next: about 3 of 8 steps end because the site gets into an enemy's reach. The range race (ground and air apart) waits.

**AI log in every build (2026-12-26, item 365):** `[AILOG ON]` on the map starts it, off otherwise; the attack census is in it, test games take `"ai_log": true`. Checked: 16 games with the log off and 9 with it on play exactly as before, no measurable cost while off (+0.2 %, below the noise). The AI version stays 62.

**Faster building (2026-12-26, items 335, 333, 352, 337, 362):** price lines for x2 and x4 in the build menus, fill on arrival (`src/fillarrival.cpp`), the clone key K, Rotate and Mirror with a plan for building sets (`src/buildingsetlayout.cpp`, unit tests), dragging the map with the middle button. The Controls page Builder lines is called Builders. For human players only, the AI version stays 62. Where each part is: `docs/history/roadmap-history.md`.

**Replay with war diary and strategic view (2026-12-26, items 315 and 339):** Replay on the end screen and on the Game Records screen plays a record (`src/gamereplay.cpp` reads it and writes the diary, no game code, unit tests; `src/replaymenu.cpp` is the screen; `docs/plans/replay.md`). `GameReplay_GetView()` decides what may be shown. Zoomed out to 12 pixels a square or less, the main map draws symbols (`src/strategicview.cpp`, unit tests): `DrawMap_UpdateStrategicView()` builds them once per frame and marks only the changed ones for drawing, setting `strategic_view`. Neither changes the game or the AI version. Not checked in the game: the replay of a network game's record.

**Features David picked (2026-12-25):** items 322 to 362 of the roadmap, from the idea night, in 12 sets (AM to AX) in the order agreed with David: the replay with war diary and the strategic view (315, 339) and Faster building (335, 333, 352, 337, 362) are **done (2026-12-26, see below)**, next is Clear answers (340, 342, 356, 341); the rest is in the roadmap, "Open work sets". David may still take some out.

**Builder's opening (2026-12-25, `docs/plans/ai-opening.md`, item 316):** test switch `opening` (sum of seven rules, 127 = all). It came out of the idea night of 2026-12-25 (`docs/plans/ideas-2026-12-25.md`). **Test Plan 32 played and read 2026-12-25** (1280 games, none failed): passes against Builder, Auto, Vanguard, Apex and scout hordes (rel +0.209, z 9.2), so it is the **default of Builder and Creeper since AI version 57**.

**Test Plan 28 played and read 2026-12-24** (1,664 games, 2 crashed; results in `docs/plans/ai-screening.md`): `surplus_turns` = 10 passes (against Builder rel +0.111, z 4.3; no worse against Auto, Vanguard and Apex) and is the default of the Builder strategy since **AI version 52** (`AiEconomy_GetSurplusTurns()`). Original build speed in turns 36 to 60 fails (z 1.6) and is closed. Both crashes came from a hung WSL sound server: the game now runs without sound when the sound cannot start, and test games never open the sound device (`SDL_AUDIODRIVER=dummy` did nothing, the game uses miniaudio).

**Test Plan 27 played and read 2026-12-24** (1,024 games, none failed; results in `docs/plans/ai-screening.md`): of 26 settings of Builder only `surplus_turns` = 10 makes it stronger (rel +0.076, z 3.8). Builder already has the better value of the five settings with a clearly worse level; By need as the build speed is by far the worst (-0.513). Nothing is switched before Plan 28.

**Test Plan 26 played and read 2026-12-23** (1,024 games, none failed; results in `docs/plans/ai-waste.md`): `gold_refineries=8` passes (Builder rel +0.116, z 4.3, alive +6.8 points; Auto unchanged, it rarely has eight mines), the default for all presets since **AI version 50** (David, 2026-12-23; not tested against plain teams with Vanguard, Apex and the other presets). `army_plants` and `mine_platforms` stay off, `army_plants` adds nothing on top of the gold switch. **AI version 49**: a unit disabled while it waits to react to an attack no longer fires and a unit with two explosions is destroyed once (failed check `heatmap.cpp:137` in two of the Plan 26 games, both played clean again). **AI version 51**: a builder that an air transport picks up no longer hands over material from inside, which lost the builder and a place in the transport ("container count differs" in 13 Plan 26 games). The bomber option was dropped by David. Nothing waiting on his PC.

Before (2026-12-21): Test Plan 21 read (`docs/plans/set-ak-results.md`, `ai-auto-strategy-193.md`): `hold_rich_ground=1` confirmed (off costs `0.130 ± 0.026` rel, z -5.0), item 295 closed with `smart_strategy=3` off (`+0.008 ± 0.022`). 2026-12-22: Test Plan 22 played and read (4,416 games, `set-ak-results.md`): `Site` (`hold_rich_ground=4`) passes, `Repair` (`early_repair=2`) and so `New` (both) fail, `hold_rich_ground` stays on. Test Plan 23 played and read (1,280 games, same file): `Site` passed again and **is the default since AI version 46** (its win rate was 3.1 points lower, z -2.0, not part of the rules: watch it in the next plan), `early_repair` is dropped for all, Builder too. Test Plan 24 played and read too: no option helps (see the entry above). Read them with `plan_report.py` ("Paired with Auto", "Where it helps", "All experiments together"; errors clustered by map and seed). Specs of plans 14, 16, 18, 19 name removed switches and no longer run.

Earlier (2026-12-21): Test Plan 20 done (`1,280/1,280` games at `AI_VERSION` 43, `0` crashes, `64/64` Rush `Auto` parity vs Plan 18; `docs/plans/set-ak-results.md`): `hold_rich_ground=1` (`AKRichv2`) beat `Auto` across pooled 352 paired games (`+282.7 ± 109.3` assets `z=+2.59`, `+6.6% ± 2.7%` win `z=+2.41`, zero matchup regressions) — **promoted to default** and Set AK closed (`AI_VERSION` 44). Item 295 (`smart_strategy=3`: `AiAutoStrategy_GetWeightForGame` by map kind, `raw_resource`, `start_gold`, and `victory_type`) implemented and unit tested; Test Plan 21 ready (`tools\aitest\run_plan.bat tools/aitest/specs/plan21`, 1,280 games across `std_150`/`std_250`/`rich_150`/`rich_250`). Earlier (2026-12-21): Test Plan 19 done (`1,280/1,280` games at `AI_VERSION` 42, `0` crashes; `docs/plans/set-ak-results.md`): item 226 (`builder_safety`) dropped (lost more builders in every matchup); item 227 (`hold_rich_ground`) beat Turtle by `+0.149 ± 0.051 (z=+2.91)` and led on Continent Auto (`+0.091`) but lost on Islands (cross-water claims) and 4 Rush eliminations. Fixed the `CREATE_BUILDING_STATE_WAITING_FOR_SITE` parity bug, refined `hold_rich_ground` (`AI_VERSION` 43: `AiChokepoint_BuildLandReachableMask`, Rush-opening guards, ablation modes `1/2/3`), and prepared Test Plan 20 (`tools\aitest\run_plan.bat tools/aitest/specs/plan20`, 1,280 games). Earlier (2026-12-21): Test Plan 18 done (`1,216/1,216` games at `AI_VERSION` 41, `0` crashes, `0` offer-limit hits; `docs/plans/set-al-results.md`): bit-for-bit parity verified for `Auto` and `SetQv2`; no arm cleared 2 SE (`ALRepair` best at `+0.081 ± 0.072, z=+1.11` vs Air with no Rush drag; `ALStrategy` never switched at standard resources; `ALSiege` flat; `ALCombo` cut Rush drag from `-0.115` to `-0.077 ± 0.056`), all Set AL switches stay off. `tools/aitest/run_plan.sh` now also reports plan-wide remaining and finish time (`all runs`) on each `done` line and in the status block via `AITEST_AFTER_TURNS` and `AITEST_RATE_FILE` (not added to `FAILED` lines). Earlier (2026-12-15/20): Test Plan 16 done (`1,216/1,216` games at `AI_VERSION` 35, `0` crashes, `0` offer-limit hits; `docs/plans/set-q-results.md`): stock `Auto` remains the default baseline for Set AL (`SiegeRepair` and `SetQv2` kept as switch-`1` comparison arms; `SetPv2` retired as a default candidate); Set AL Item 301 (`src/aiexchange.{hpp,cpp}`, enemy model mix/confidence helpers, `AiPlayer::GetOwnForce`, `kIntelReference` calibrated from Plan 16 to `clamp(8 * turn, 200, 1200)`) implemented and unit tested (`303/303` `ctest`, additive, `AI_VERSION` still 35). Earlier: Set P/Q review follow-ups (`AI_VERSION` 35: group minimum 144 material, unseen enemy team counts 0) and Set AL planned (items 301-306, `docs/plans/set-al-exchange-value.md`); Set P/Q review fixes (`AI_VERSION` 34, `docs/plans/set-q-results.md` "Review fixes": enemy model costs in material where they meet the AI's own values, no superiority without a known defense, `early_repair` through the existing repair paths only, `adaptive_strategy` through `SetStrategy` for Auto teams only, model = saved spotted units); Plan 15 reviewed (`siege_turrets` and `early_repair` within the noise of `Auto`; `local_force` bugs and a `TaskMove` null-passenger crash fixed). Earlier: Set Q implemented (`AI_VERSION = 33`): item 239 ("Hit units on large sites", extending `target_clearing_bulldozers` to every 2x2 worker via `Access_GetUnitFootprint`) is active; items 276, 222+194b, 223+270 and 224 are behind off-by-default test switches (`siege_turrets`, `local_force`, `early_repair`). Plan 14 results reviewed (`docs/plans/set-p-results.md`: Set P switches stay off, P v2 fixes folded into `AiEnemyModel`, `AiPlayer` and `TaskDefenseReserve`). Earlier: Set P (items 218-221, 194a) behind off-by-default test switches (`adaptive_counter`, `adaptive_strategy`, `adaptive_upgrades`); cycling to a factory holding a finished unit (R and Tasks list) now enters unit-exit mode directly while advancing cleanly on subsequent cycle steps; Auto re-tune from test plan 8 (AI version 32), items 296/297 (bug reports 063/064, ghost constructor from a series pick; checks now leave units out with `MapHashIgnore` instead of taking them off the map), Set R (225 builder growth, stock factories, land mine sites; AI version 31), item 193 (Auto by map
kind; AI version 30), Set AH, Set AJ debug commands, item 294. Finished work of earlier days: `docs/history/handoff-history.md`
and `docs/history/roadmap-history.md`.

- **233 leftovers:** tell klei about the path search cost, or limit searches through danger.
- **Set P (Plans 14 & 16 done 2026-12-20, `docs/plans/set-p-results.md`, `set-q-results.md`):** `SetPv2` regressed in Plan 16 vs both `Auto` (`0.965`, `-0.046 ± 0.080`, K/L `0.909`) and `Air` (`0.725`, `-0.073 ± 0.039`, `8.1` vs `9.6` AA turrets, `4.3%` mobile intel). All Set P switches stay `0`; `SetPv2` (`= 1`) is retired as a default candidate in favor of Set AL (switch `= 2`).
- **Set Q (Plans 15 & 16 done 2026-12-20, `docs/plans/set-q-results.md`, `AI_VERSION = 35`):** item 239 ("Hit units on large sites") is active by default (setting key `target_clearing_bulldozers` kept for save compatibility). In Plan 16 (`1,216/1,216` games, `0` crashes, `0` offer-limit hits), `SiegeRepair` was `+0.025 ± 0.080` vs Auto, `+0.013 ± 0.031` vs Turtle, `+0.002 ± 0.056` vs Air, `-0.058 ± 0.037` vs Rush; `SetQv2` fixed its Plan 15 drag vs Auto/Turtle (`1.000` vs Auto, `+0.041 ± 0.035` vs Turtle) but held attacks ~3x as often vs Rush (`10.8` vs `3.7`, `-0.060 ± 0.041`). Stock `Auto` stays the default baseline; `SiegeRepair` and `SetQv2` stay as switch-`1` comparison arms in Plans 17–18.
- **Set AL (`docs/plans/set-al-exchange-value.md`, `docs/plans/set-al-results.md`, `AI_VERSION = 41`):** Baseline locked to stock `Auto`. Plans 17 & 18 done (`1,216/1,216` games each, `0` crashes): 302 dropped after Plan 17; in Plan 18 no arm cleared 2 SE (`ALRepair` `+0.081 ± 0.072, z=+1.11` vs Air with no Rush drag; `ALStrategy` effectively never switched at standard resources; `ALSiege` flat vs Auto and `-0.005` vs Turtle; `ALCombo` cut Rush drag from `-0.115` to `-0.077 ± 0.056`). All switches remain off by default; stock `Auto` stays the default.
- **Set R, 271 investigated 2026-12-15 (docs/plans/set-r-economy.md):** David's saves 11-17 (`D:\Games\max-port-dev`,
  map `maps\RANDOM_GREEN_7458.WRL`, copy it into the run root's `maps\` and the root's `max-port\maps\` for autoplay
  loads) read with autoplay `load` + `dump_turn`/`dump_file`. The AI plans mines only for needs, waits on water sites,
  has 5-7 constructors at turn 200 in new games. Test switches `expand_mines`, `survey_per_mines`, `mines_first`,
  `land_mines`, `expand_queue`, `expand_low` (off, AI version unchanged, results identical): expansion triples mines
  but costs points (share 0.6), left off; `land_mines` became a default in 225. Test plan 9 for David's PC
  (`tools/aitest/run_plan.sh tools/aitest/specs/plan9`, read with `plan_report.py`). Crash fix: `AiPlayer::BeginTurn` skips a builder in UNIT_READY
  without a parent (save10, human team taken over).
- **Set AK done / closed 2026-12-21 (`docs/plans/set-ak-results.md`, `AI_VERSION = 44`):** Plan 19 dropped item 226 (`builder_safety`). Plan 20 (`1,280/1,280`, `0` crashes, `64/64` Rush `Auto` parity) confirmed refined item 227 (`hold_rich_ground=1`: `+282.7 ± 109.3` assets `z=+2.59`, `+6.6% ± 2.7%` win `z=+2.41` across 352 paired games, zero matchup regressions) -> **promoted to default** (`hold_rich_ground=0` restores the previous rule).
- **295 (`AI_VERSION = 44`, `smart_strategy=3`):** Plan 8-fitted map-kind weights refined by `raw_resource`, `start_gold` (`>= 225`), and `victory_type` (`ELIMINATION`) via `AiAutoStrategy_GetWeightForGame` (`docs/plans/ai-auto-strategy-193.md`). **Closed:** Test Plan 21 found no gain; the switch stays off.
- **126 (Set H, last):** test plan 6 (difficulty ladder, styles, 1,000-game crash sweep, 40 save/load round trips, helpers).
