# Handoff: M.A.X. Port fork (max-updates), 2026-12-09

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
  - **Step 4 (in progress, see section 5):** watching enemy bases.
- **233 speed:** see section 3.

## 5. In progress: item 232 step 4, watching enemy bases

David's idea (2026-12-09): instead of periodic re-scouting, park scouts/AWACs near enemy bases, outside attack range,
to keep the edges of the bases in sight. He also noted mobile radars (SCANNER) could do the same but need defensive
support.

Committed on max-updates after 098b7e5b (built, 254 unit tests pass; with the switch off a p232_rescout game played
identical to the 098b7e5b binary, 608 rows; one smoke game with watch on, GREEN_3 seed 1, ran clean: 1 watcher at its
post at turn 75, then 0 at the checkpoints, 20 of 221 enemy buildings known at turn 150: the posts may be too rare or
too easily lost, look at this first):
- `src/airescout.cpp/.hpp`: `AiRescout_SetWatch/IsWatching`, `AiRescout_FindWatchPost(unit, watchers, post)`:
  known enemy buildings (the team's records, not ground cover) grouped into bases (within `AIRESCOUT_BASE_GAP` = 10
  squares); for each base no other watcher covers, the post with the most buildings in scan range, then the nearest;
  the post and its 8 neighbours must have 0 on the unit's damage potential map (caution avoid all damage) and be
  accessible. Watcher count for metrics.
- `src/taskexplore.cpp/.hpp`: `Watch(unit)` before `FindDestination`: retreat from danger, pick a post, TaskMove there
  (avoid all damage); a blocked move makes the unit explore for the rest of the turn; with watching on the task keeps
  its units and keeps asking for scouts. Posts by unit id, cleared in `RemoveUnit`.
- Setting `ai_watch_bases` (0 = off), autoplay key `"watch": true` (label `+watch`), metric `watchers` (aggregate.py
  Vision table column; roundtrip NOT_SAVED).
- Off by default: play must stay identical with it off (check against 098b7e5b on a few games) and AI_VERSION stays.

Next steps:
1. Done: build, ctest, identical play with the switch off.
2. Watch a game (screen harness or log) to see the posts are sensible: out of turret range, covering base edges.
3. Spec `tools/aitest/specs/plan232/p232_watch.json`: Balanced, Watch, Watch + Rescout 10, versus_first, 4 maps x 4
   seeds, 150 turns; compare wins, relative points and the Vision table (known buildings/units, damage from unseen,
   watchers).
4. Then mobile radars (SCANNER, larger scan): `TaskEscort_AppendEscorts` already gives SCANNERs a TANK and SP_FLAK
   escort when built through TaskCreateUnit; a scanner watcher could reuse that, posts further out thanks to its scan.
5. If watching helps: offer it in the AI settings menu and ask David about AI_VERSION before making it default.

## 6. Open items after that (ROADMAP "Planned work sets")

- **233 leftovers:** tell klei about the path search cost, or limit searches through danger.
- **Set P:** 218 enemy army model per team (on top of klei's threat model) -> 219 counter-building -> 220 mid-game
  strategy re-evaluation -> 221 research/upgrades answering the enemy (with 194a).
- **Set Q:** 222 siege task for turret lines (with 194b), 223 attacks judged on local force, 224 repair before death.
- **Set R:** 225 economy bottleneck rules, 226 builder safety, 227 hold rich ground.
- **193** context-aware "Auto" AI and map-adaptive loadouts; **126** test plan 6 (difficulty ladder, crash sweep, save
  and load round trips).
- The "Evolved" preset from the evolution results (section 3) is still to be confirmed and added.
