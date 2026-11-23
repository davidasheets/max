# Batch: item 88, a bulldozer clearing large debris can be attacked on every square of the pile (rule)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol`; JSON (language.json, help.json) edited as text
with `open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`, `git add`, then
`git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise touch). Build
`build/linux-x64-debug` in the background (2 cores, a tool call times out after 10 min) and poll; tests
`build/linux-x64-debug/test/max_tests`. Do NOT run the GUI game (the reviewer tests it with the saved game), commit,
push, or touch cmake/versions.cmake. New language keys: find the next free ones after the highest de2x key in
assets/language.json (check each = 0 occurrences), en-US only.

## The bug (found by the reviewer with bug report 003)
A bulldozer that clears a large debris pile moves into the middle of the 2x2 pile (`UnitInfo::PositionInTape`), but its
`grid_x`/`grid_y` stay on the corner square of the pile (the pile's own square). Lookups on all four squares find it
(through its LRGTAPE), so the attack cursor shows "attack" when the player points at the square nearest to the
attacker, and `GameManager_GetMilitaryCursor` checks the range from that square. But the order then aims at the
bulldozer's own square: `GameManager_SetUnitOrder(ORDER_MOVE_TO_ATTACK, ...)` sets the enemy, and
`UnitsManager_PursueEnemy` / `UnitsManager_CheckDelayedReactions` take the aim square from
`UnitsManager_GetAttackPosition(unit1, unit2)` (src/units_manager.cpp ~5371), which uses `unit2->grid_x/y`. In the save:
a missile turret (range 25) at 90,64; the bulldozer at 92,39, pile 92-93 x 39-40; 92,40 is in range (distance 24.08),
92,39 is not (25.08), so the turret never fires.
`UnitsManager_GetAttackPosition` already handles the same case for a constructor building a 2x2 building: it takes the
construction utility (`Access_GetConstructionUtility`, the tape) and, for a BUILDING, the square of the 2x2 nearest to
the attacker. `UnitInfo::Attack` (`Access_GetAttackTarget`) maps a hit on a tape square to the tape's parent, so a shot
at any square of the pile hits the bulldozer.

## The rule
New game rule `target_clearing_bulldozers` (Rules dialog, the page and group where `bulldozer_pile_fix` is, saved with
the game like it: follow `bulldozer_pile_fix` through settings.cpp, repairupgrade.cpp (state, save, load, defaults),
aisettingsmenu.cpp (row, Defaults, apply), gameconfigmenu.cpp/.hpp, network/campaign handling, README, help, language).
Default ON (David's request). Label e.g. "Hit clearing bulldozers" (measure that it fits), description: a bulldozer
clearing large debris can be attacked on any square of the pile, as a constructor building a large building; off =
the original game, only on the pile's corner square.
- When on: in `UnitsManager_GetAttackPosition`, treat a BULLDOZR with `ORDER_CLEAR` (and a large tape under it) like the
  constructor: use its construction utility and the nearest square of the 2x2. Keep the constructor case as it is.
- Check the other places that take a target's square for range when the target is a unit: the AI's
  (`AiAttack_*`, `Access_IsWithinAttackRange(..., target->grid_x, target->grid_y, ...)` calls, TaskKillUnit,
  reaction fire in units_manager) and whether they should use the same position for a clearing bulldozer. Change the
  places that decide whether a unit can fire at it now (reaction fire, the AI's "can I hit it from here"), through one
  helper (e.g. `UnitsManager_GetAttackPosition` made public or a small Access_ helper), only when the rule is on. Say
  which places you changed and which you left (and why).
- Small debris (1x1) needs nothing.

## Docs
README (the rule in the Rules table and a short section near Bulldozer pile fix), help.json, language.json,
changes.md (Rules section: the new rule; Bug fixes: say it is a rule), ROADMAP row 88 "(in progress)".

## Check
Tests pass, no warnings. A unit test of the position helper if it can be kept free of game state (else skip and say so).

## Report
Concisely: the rule and where it is read, the position change, the other places checked/changed, language keys,
`git diff --cached --stat`. Leave everything staged, not committed.
