# Batch: item 76, auto scouting

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol`; JSON (language.json, help.json) edited as text
with `open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`, `git add`, then
`git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise touch). Build
`build/linux-x64-debug` in the background (2 cores, a tool call times out after 10 min) and poll; tests
`build/linux-x64-debug/test/max_tests`. Do NOT run the GUI game (the reviewer tests it), commit, push, or touch
cmake/versions.cmake. New language keys start at **de1a** (check each = 0 occurrences in assets/language.json), en-US
only.

## Goal
A new kind of auto unit for human players: scouts that explore on their own. The player puts a scout on Auto, and it
keeps driving to the parts of the map (or of its work area) that the team has not seen for the longest time, keeping
out of enemy fire.

## Read first: the existing auto units
All of these are the pattern to follow, do it the same way and reuse their helpers:
- src/taskautorepair.cpp/.hpp and src/taskautosupply.cpp/.hpp (items 52/53): the newest auto units of human players,
  the popup Auto button (key 6), how the task is created and removed (the player's orders stop it), moving human units
  with the unit's move order (not TaskMove), unreachable lists, idle waits, the status log.
- src/taskautosurvey.cpp: a unit that searches the map for the next destination.
- src/autounits.cpp/.hpp: `AutoUnits_IsAuto` (add the new kind), danger avoidance (`AutoUnits_IsSquareDangerous`,
  `AutoUnits_LeaveDanger`, `AutoUnits_CheckMoveDanger`, `AutoUnits_GetPathCautionLevel`), the work areas of item 54
  (Shift + Auto picks the area; a unit with an area only works inside it), the auto badge (item 60), "Draw auto area".
- src/repairupgrade.cpp/.hpp: the rules `auto_repair`/`auto_supply` (`AutoSupply_IsOn`, `_IsAvailable`, `_SetOn`, saved
  in the game's options, switchable in every game but network games) and how the Rules dialog (src/aisettingsmenu.cpp,
  `RulesModel`, page "Automation") shows them.
- src/task.cpp: the task type names (add one) and the static_assert there.

## The rule
`auto_scouting` (OPTIONS, default on, the same handling as `auto_supply`: in the save's options, available in every
game but network games). A row "Auto scouting" on the Rules page Automation, with a description.

## Which units
Units whose job is to look: `SCOUT` and `AWAC` (check the unit type names in the resource tables; also add the sea
unit with the largest scan of its class if the game has a sea scout, and say which). Human players only, as the other
auto units.

## What the unit does (TaskAutoScout)
- **Last seen map:** per human team, the game turn in which each map square was last in the scan range of one of the
  team's units (a `uint16_t` per square, 0 = never). Update it once at the start of each turn of the team and whenever
  a scout picks a destination (from the team's current visibility; find what marks a square as seen by a team: the
  team's heat map in src/ctinfo.hpp / heatmap.cpp, `HeatMap` with its complete map, or the scan code in
  units_manager.cpp; use the existing one, do not compute scan circles yourself). Keep it in a small module (e.g.
  src/scoutmap.cpp) with a clear API; it need not be saved (after a load every square counts as never seen, say so in
  the README).
- **Picking a destination:** among the squares the scout can reach (land or water or air as for the unit; use the
  existing reachability/path helpers the other auto units use), inside its work area if it has one, not dangerous
  (`AutoUnits_IsSquareDangerous` when avoidance is on), choose the square that maximises the scouting gain: the number
  of squares within the unit's scan range around the destination that were never seen or not seen for many turns
  (weight: never seen = the number of turns played + 10; else turns since seen), divided by (1 + the distance in
  squares / 10) so that nearby gains win. Sample the candidates on a grid (e.g. every 4th square) so the search stays
  cheap on 255x255 maps (measure: one pick must take well under 50 ms in the debug build on LARGE_GREEN; say the time).
  Claim the destination area: two scouts of the team do not pick destinations whose scan circles overlap by more than
  half (keep the claims in the module, released when the task stops or the destination is reached).
- **Moving:** with the unit's move order, as the other auto units; when it arrives (or the move ends early, out of
  movement points) the next turn it picks again. Stay out of danger (the helpers above), and leave danger at once when
  an enemy appears (`AutoUnits_LeaveDanger`), so a scout that spots an enemy backs off and keeps watching.
- **Idle:** if no destination has any gain (all seen this turn), wait like the other auto units (idle_turn/idle_tick)
  and look again the next turn.
- The player's orders, a Stop, or Auto pressed again end it, as for the other auto units. A computer team taking over
  the team ends it.

## Docs
README: a section "Auto scouts" like the sections of the other auto units (what it does, the rule, the work area, the
danger avoidance, the last seen map is not saved), and the row of the rule in the Rules dialog table. help.json /
language: the rule row and its description, the popup button hint if the other auto units have one. ROADMAP: leave row
76 (the reviewer moves it).

## Check
The tests pass, the build has no warnings. Add unit tests for the destination scoring (a small map, a last seen map,
the expected pick) if the scoring can be kept free of game state; that is preferred.

## Report
Concisely: the files, the units that get the button, how "seen" is taken from the game, the scoring and its measured
cost, the claims, what you could not do or did differently and why, language keys, `git diff --cached --stat`. Leave
everything staged, not committed.
