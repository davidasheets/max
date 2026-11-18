# Batch: faster AI test games, and an AI version in the results

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol`; README in binary mode (CRLF); `git add`,
`git clang-format`, `git add`, then `git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did
not otherwise touch). Builds: `build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and
`build/linux-x64-relwithdebinfo` (timing). Build in the background (2 cores, a tool call times out after 10 min) and
poll. Do NOT run the GUI game, commit, push, or touch cmake/versions.cmake.

Benchmark: `/home/claude/prof/bench101.sh BINARY ID 150` (4 teams GREEN_3 seed 101, 150 turns; prints wall time,
assets, mines; output in `/home/claude/prof/b_ID/out.jsonl`). Use new IDs; do not delete existing `b_*` folders.
"Identical metrics" = every JSON line of out.jsonl equal after removing `wall_ms` and `turn_ms` (and `ai_version` once
part 4 adds it). First make a baseline with the current code: `bench101.sh .../relwithdebinfo/max-port fb_base 150`
(about 28 s).

## Part 1: path searches on the game thread in autoplay (same game, less time)
`PathsManager::DispatchJobs` (src/paths_manager.cpp ~225): in autoplay it submits each job to the worker thread and
then spins (`SDL_Delay(0)`) until the result is back. Instead, in autoplay run the job on the calling thread: add to
`WorkerThread` (src/worker_thread.hpp) a method, e.g. `RunInline(std::unique_ptr<TJob> job)`, that executes the job
exactly as `Run()` does (same try/catch) and appends the result to `m_completed_jobs` under the lock; in
`PrepareAndDispatchJob` (~481) call it instead of `Submit` when `Autoplay_IsOn()`. Keep the wait loop in DispatchJobs
(it now finds the result at once); results and order must stay identical. Check: identical metrics to fb_base, and the
time.

## Part 2: AI fix, a damaged recon unit taken from its repair again and again
Found by the reviewer (gdb): in fb_base 902,890 TaskRepair tasks are created, 99.9% for three units on three turns
(turn 39 a SCOUT 325,975 times, turn 86 a SCOUT 140,365, turn 91 an AWAC 436,463). The loop, all in one turn:
`TaskAttack::BeginTurn` -> `UpdateReconUnit` -> `FindReconUnit(SCOUT, ...)` (src/taskattack.cpp ~858) picks the team's
scout although it is badly damaged and in a TaskRepair (TaskRepair's priority is lower, so `ComparePriority > 0`),
calls `RemoveTasks` and makes it the recon unit; then `TaskAttack::Execute` (~355) sees a recon unit below half its
hits, `RemoveTasks` and appends a new TaskRepair; the next reminder runs BeginTurn again, and so on.
Fix: a recon candidate must not be one that `Execute` would send to repair at once: in `FindReconUnit` skip units with
`hits < base hits / 2` (the recon/leader threshold of Execute; use one small helper for the threshold so both places
share it). Check `IsUnitUsable`/`IsReconUnitUsable` (units offered to the task) and the other places that pick a recon
unit for the same hole, and say what you changed. Then: count TaskRepair constructions (temporary stderr print in the
constructor, remove it afterwards) in a 150-turn run: it must drop to a few dozen; report the time. Metrics change
here (the AI plays differently); that is expected.
This code is the reimplementation of the original game, so the bug is listed in changes.md (Bug fixes, AI), worded
for a player: the computer could spend a long turn taking a damaged scout or AWAC out of repair and sending it back
over and over.

## Part 3: link-time optimisation for the test build
`tools/aitest/run_local.sh` builds `build/linux-x64-release` with `cmake --preset linux-x64-release`. Make the test
build use IPO/LTO: configure with `-DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON` (check CMakeLists.txt and the bundled
libraries accept it; if the libraries' LTO makes the build much slower or fails, enable it for the `max-port` target
only, e.g. an option in CMakeLists.txt such as `MAX_ENABLE_LTO` default OFF that sets the target property). An
existing build folder configured without it must be reconfigured (check the CMakeCache entry; reconfiguring an
existing folder needs no download). No `-march=native` (it may change floating point results).
Also: run_local builds only when the binary is missing; make it ALWAYS run `cmake --build ... --target max-port`
(a no-op build is quick), so a pull is picked up without deleting anything. Update the comments and run_local.bat /
README / docs/plans/ai-test-plan-1.md text that tells David to delete max-port to rebuild.
Check here: configure a separate folder (e.g. `cmake --preset linux-x64-release -B build/lto-check
-DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON` or your option), build it in the background, run bench101 with it and with
a plain release build of the same code (or relwithdebinfo if a plain release folder is not available; say which):
identical metrics, and the times. Delete build/lto-check afterwards (disk).

## Part 4: AI version in the results
David: "put an AI version in the results so we can know when a result is old and recreate without me having to ensure
I delete old results".
- New header `src/ai_version.hpp` with `constexpr int32_t AI_VERSION = 1;` and a comment: raise it in every commit
  that changes what the computer players do in a test game (AI code, AI settings defaults, game rules the AI plays by,
  the autoplay setup); not for speed-only changes that keep the metrics identical.
- `Autoplay_GetTeamMetrics` (src/autoplay.cpp ~790) writes `line["ai_version"] = AI_VERSION;` in every line.
- run.py: a game counts as finished only when its output has a final record AND its `ai_version` equals the current
  one, read from `src/ai_version.hpp` of the repository (regex; exit 2 with a clear message if it cannot be read).
  A result without `ai_version` is old. Old results are played again automatically (overwritten); print how many games
  of an experiment are played again because their AI version is old.
- aggregate.py (and stalls.py/pairs.py/cells.py if they read results directly; check): leave out games whose
  ai_version is not the newest one found in the folder, and say in the report how many were left out, so a half-rerun
  experiment never mixes versions.
- The `game` command summary of aitest.sh prints the version too.
- DEV-NOTES: the rule to raise AI_VERSION (as in the header comment). README of aitest: one paragraph.

## Part 5: game working folders on the Linux disk
On David's PC the repository is on the Windows drive (`/mnt/d/...` in WSL), which is slow for many small writes. In
run.py each game's home (settings, stdout.txt log, console.txt) is in `results/NAME/homes/ID`, and the metrics are
written directly to `results/NAME/ID.jsonl`. Change: homes go to a folder on the Linux disk, `AITEST_HOMES` if set,
else `~/.cache/max-aitest/NAME/` (create it); the game writes its metrics into its home (`out.jsonl`); when the game
ends, copy the metrics to `results/NAME/ID.jsonl` and the log to `ID.log` as now; for a failed game copy the partial
metrics to `crashes/` with the logs, not to `ID.jsonl` (so a partial file is never taken for a result). Remove the home
of a finished game as now. Keep everything else (pids file, kill of leftovers, signals). The config `ID.json` stays in
the results folder. The `game` command of aitest.sh reads `results/NAME/ID.jsonl`: still works. Run a small experiment
here (e.g. make a 2-game spec, 20 turns) to check results, logs, a forced failure (e.g. `--sec-per-turn 0.01
--min-timeout 1`) and the rerun of old versions (edit one result's ai_version).

## Docs
changes.md: the AI fix (part 2), and in the test tools section the AI version / automatic rerun of old results and
that the test build is rebuilt on each run (state the final behaviour only, no history). README of aitest and
docs/plans/ai-test-plan-1.md: drop the "delete build/... and results" instructions, say old results are played again
by themselves. Also update the project copy note: none (the reviewer does it).

## Check
Tests pass, no warnings in the debug and relwithdebinfo builds.

## Report
Concisely, per part: what changed and where, identical-metrics results (parts 1, 3), times (fb_base, after part 1,
after part 2, LTO vs not), TaskRepair count after part 2, anything you could not do and why, `git diff --cached --stat`.
Leave everything staged, not committed.
