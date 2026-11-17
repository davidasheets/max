# Batch: item 78, auto units move at the start or at the end of the turn

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol`; JSON (language.json, help.json) edited as text
with `open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`, `git add`, then
`git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise touch). Build
`build/linux-x64-debug` in the background (2 cores, a tool call times out after 10 min) and poll; tests
`build/linux-x64-debug/test/max_tests`. Do NOT run the GUI game (the reviewer tests it), commit, push, or touch
cmake/versions.cmake. New language keys start at **de1e** (check each = 0 occurrences in assets/language.json), en-US
only.

## David's request
"Add an option for auto units to move at start or end of turn. Make it an individual option for scouts, surveyors,
repair units, supply units, and bulldozers, so each can be controlled individually."

## How moves work today (checked by the reviewer in the game)
- A human unit whose path ran out of movement points keeps its move order (ORDER_MOVE, ORDER_STATE_EXECUTING_ORDER,
  path set). At the start of its next turn it does NOT go on; it goes on when the player presses End Turn (the game
  moves it before the turn ends, the end of the turn waits for moving units, `Access_AreTaskEventsPending`), or with
  the Move Units button / Done (`UnitsManager_ResumePath`).
- Item 76 added `AutoUnits_ResumeMove` (src/autounits.cpp), called from `UnitsManager_PerformAutoScout`, `...AutoSupply`,
  `...AutoRepair`, `...AutoBulldozer` (src/units_manager.cpp, CRLF): auto units go on with such a move at once when
  their turn has started. Auto survey (`UnitsManager_PerformAutoSurvey`, the computer's TaskAutoSurvey with TaskMove)
  does not call it.
- The auto tasks (TaskAutoScout, TaskAutoSupply, TaskAutoRepair, TaskAutoBulldozer, TaskAutoSurvey) pick a job and order
  a move whenever the unit waits for orders during its team's turn.

## The option
Five preferences (PREFERENCES section, default 0): `auto_move_time_scouts`, `auto_move_time_surveyors`,
`auto_move_time_repair`, `auto_move_time_supply`, `auto_move_time_bulldozers`. 0 = "Start of turn", 1 = "End of turn".
A new page "Auto units" in the Controls dialog (src/aisettingsmenu.cpp, the Controls model) with the five rows as named
choices ("Start of turn" / "End of turn"), labels "Scouts move at", "Surveyors move at", "Repair units move at",
"Supply trucks move at", "Bulldozers move at" (shorten if they do not fit the label column; measure as the earlier
batches did), with descriptions. One helper, e.g. `AutoUnits_MovesAtEndOfTurn(const UnitInfo* unit)` in autounits,
decides from the unit's auto kind which setting applies.

## Start of turn (0, today's behaviour, also for surveyors)
The unit goes on with a move left from the last turn as soon as its turn starts (`AutoUnits_ResumeMove`; add it for
auto survey too) and picks and drives to new jobs during the turn as now.

## End of turn (1)
During the turn the unit stays where it is: no new job is picked and no move is ordered, and a move left from the last
turn is not continued at the start (no `AutoUnits_ResumeMove`). When the player ends the turn, before the turn really
ends, every auto unit of the team with "End of turn" and movement points left gets its turn: its task picks its job and
orders its move now, and the end of the turn waits until these moves are done (as it waits for other moving units).
A move left from an earlier turn goes on at the end of the turn too (the game does that already for moves of human
units, check it also holds for auto units).
- Where: find the End Turn path (`GameManager_TryEndTurn` -> `GameManager_RefreshOrders(team, ...)` in game_manager.cpp,
  CRLF, ~952, which sets `finished_turn` and goes to GAME_STATE_9_END_TURN) and how the end of the turn waits for moving
  units. Add an end-of-turn pass for the player's team before `finished_turn` is set: for each auto unit with End of
  turn, call into its task to pick and order now (a task function such as `ActNow()`/`Execute` with a flag that lets
  it act; keep the waiting check in the tasks' Execute so that during the turn they return early). The orders must be
  issued synchronously in that pass, so that `Access_AreTaskEventsPending` sees them (a new move order with a path
  request pending counts as pending). For auto survey (TaskAutoSurvey moves through child TaskMove tasks that run on
  later ticks) find how to make the end of the turn wait for them, or, if that is not possible without risk, explain
  and propose; do not leave a surveyor whose move starts during the next team's turn.
- In turn-based games the pass runs in the player's turn; in simultaneous games when the player presses End Turn. Not
  in network games (the auto rules are off there anyway).
- Exceptions that act at once in both modes: leaving enemy fire (`AutoUnits_LeaveDanger`) and the danger re-check of a
  planned move (`AutoUnits_CheckMoveDanger`); a unit with End of turn that stands in fire still backs off at once.
- An auto unit doing a job of several turns (a bulldozer clearing, a repair in progress) goes on with that job as now,
  the option is only about moves.
- The Move Units button and Done still move auto units at once, whatever the option.

## Docs
README: in the section on auto units (or a short new one) the option and the five rows, and the Controls dialog table
gets the new page. help.json/language: labels, choice names, descriptions, page name. ROADMAP: add row 78 to the
remaining items as "(in progress)" with the request; the reviewer moves it.

## Check
Tests pass, no warnings. Unit test for `AutoUnits_MovesAtEndOfTurn` if it can be kept free of game state.

## Report
Concisely: where the end-of-turn pass is and how the end of the turn waits for the moves, how each of the five kinds
waits during the turn and acts at the end, what you could not do or did differently and why, language keys,
`git diff --cached --stat`. Leave everything staged, not committed.
