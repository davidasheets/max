# Batch: faster AI, part 2 (path reachability fill, reaction check)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol`; `git add`, `git clang-format`, `git add`, then
`git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise touch). Builds:
`build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and `build/linux-x64-relwithdebinfo` (timing).
Build in the background (2 cores, a tool call times out after 10 min) and poll. Do NOT run the GUI game, commit, push,
or touch cmake/versions.cmake. Do NOT change AI_VERSION: this batch must keep every game identical.

## The rule: same game, less time
After each part the metrics must be identical (every JSON line of out.jsonl equal after removing `wall_ms`, `turn_ms`)
to the baselines made by the reviewer with the current HEAD (acd058b), relwithdebinfo:
- 4 teams: `/home/claude/prof/bench101.sh BINARY ID 150` vs `/home/claude/prof/b_pf4/out.jsonl` (9.5 s)
- 8 teams: `/home/claude/prof/bench8.sh BINARY ID 150` vs `/home/claude/prof/b_pf8/out.jsonl` (201.6 s; it runs
  longer than a tool call: start it in the background with nohup and poll)
Use new IDs; do not delete or overwrite existing `b_*` folders. A part that changes the metrics is wrong: find out why
or drop it and say so. Profile with `perf` (`/usr/lib/linux-tools/6.8.0-149-generic/perf record -F 200 --call-graph
dwarf,16384`, then `perf report --children --sort symbol --stdio -g none`) before/after if useful.

## Part 1: reachability fill stops at the destination
`PathWorkerJob::Execute` (src/path_worker.hpp ~61) floods the whole reachable area from the start (`PathFill`, based
on `MAXFloodFill`, src/pathfill.cpp, src/maxfloodfill.cpp) and returns no path if the destination did not get the
0x20 mark; then `context->RunSearch()`. In the 8-team profile this fill is 27% of the game (10% with 4 teams).
Make the fill stop as soon as the destination is marked: e.g. give PathFill an optional target point and let
MAXFloodFill end its loop when a fill step reports it is done (look at how the fill works: scanline runs,
`FindNextFillable`, `MarkRun`, `FindRunBottom`; the check belongs where a run is marked, cheap: is the target in this
run). Other users of MAXFloodFill/PathFill (ContinentFiller, SiteMarker, TransporterMap::Search) keep filling
everything. Before you rely on it, check that nothing after the fill reads the 0x20 marks of other squares (the
searchers mask costs with 0x1F, src/searcher.cpp; check `PathSearchContext`, `ExtractPath`, `RunSearch`, the access
map copy) and say what you checked. Identical metrics, times.

## Part 2: the reaction check walks only the tasks that react
`TaskManager::CheckComputerReactions` (src/task_manager.cpp ~270) is called several times a tick and calls the virtual
`CheckReactions()` of EVERY task (thousands late in an 8-team game; 16% self time). Only TaskKillUnit and
TaskWaitToAttack override it (src/taskkillunit.cpp, src/taskwaittoattack.cpp; check there are no others and what the
base Task::CheckReactions does). Keep a second list in TaskManager of the tasks that react, kept in the SAME order as
they appear in the task list (find how tasks enter and leave the list: AppendTask, RemoveTask, any insert/clear/load
paths, and whether the main list is ever reordered; if order cannot be kept trivially, e.g. by appending where the main
list appends, say how you kept it). How a task says it reacts: a virtual `bool HasReactions() const` (false in Task,
true in the two) or the task type; your choice. Loop over that list with the same conditions and early return as now
(`GameManager_IsActiveTurn`, return on the first true). Careful with removal while iterating (a CheckReactions call can
remove tasks; look at how the current loop copes with that, e.g. SmartList iterators holding references, and do the
same). Identical metrics, times.

## Docs
changes.md: no entry (speed only, nothing a player sees changes in behaviour). If changes.md has a performance /
speed line for the AI, you may add a few words to it; say if you did.

## Check
Tests pass, no warnings in debug and relwithdebinfo.

## Report
Concisely: per part what changed and where, what you checked about the 0x20 marks / list order, identical-metrics
results (4 and 8 teams), times before/after, the new profile top 10 for 8 teams, `git diff --cached --stat`. Leave
everything staged, not committed.
