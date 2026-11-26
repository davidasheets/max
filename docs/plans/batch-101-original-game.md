# Batch: item 101, an "Original game" switch in the settings hub

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol` before editing; JSON (language.json, help.json)
edited as text with `open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`,
`git add`; undo any reflow clang-format makes in code you did not otherwise touch; leave assets/*.json out of
clang-format). Builds: `build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and
`build/linux-x64-relwithdebinfo`; start a build with `setsid nohup cmake --build ... > log 2>&1 &` and poll (a tool call
times out after 10 min). Do NOT run the GUI game (the reviewer tests it), commit, push, or touch cmake/versions.cmake.
New language keys: the next free ones after de56 (check each = 0 occurrences), en-US only.

## What David asked
"Put the original game button in the top level settings menu; when it is selected grey out (but don't change the
selections for) all the options in the new sub menus that would modify rules. So if the original game button is then
deselected it goes back to the set of selections that were selected before it was selected."

## Design
- **Where:** the settings hub, `MorePreferencesMenu` (src/morepreferencesmenu.cpp; More Preferences: Rules, Displays,
  Controls, Keys, AI). Add an "Original game" checkbox (on/off, like the other checkboxes of the game, e.g. those in
  src/optionsmenu.cpp; measure that the label fits) in the free space of the frame, with a description in the hub's
  information line when the mouse is over it ("Plays by the rules of the original game: every rule of the Rules dialog
  is off, your choices there are kept and come back when this is off"). Disabled in network games, like the Rules
  button (the rules are off there anyway).
- **What it covers:** every row of the Rules dialog (src/aisettingsmenu.cpp: find the Rules model and all its pages and
  rows; Rules > Units and buildings, Automation and the others; e.g. `repair_upgrades`, `supply_busy_builders`,
  `bulldozer_pile_fix`, `target_clearing_bulldozers`, `line_builders_wait`, `transport_builders`,
  `factory_keeps_progress`, `mining_spare_capacity`, `auto_bulldozers`, `auto_repair`, `auto_supply`, `auto_scouting`,
  the Elimination rule, and any other row of those pages). List them all in the report. Displays, Controls, Keys and
  the AI dialogs are not rules and are not affected.
- **State:** a new setting `original_game` (0/1, default 0) stored and saved with the game exactly like the rules
  (follow `line_builders_wait` through settings.cpp, repairupgrade.cpp state/save/load/defaults, gameconfigmenu,
  network handling), so a saved game keeps it, and new custom/hot seat games take it from settings.json like the
  rules. A save without the value loads with 0.
- **Effect:** while it is on, every rule reads as the original game's value (off for the switches; for a rule with
  several values, the value that is the original behaviour; say which those are) wherever the game reads it, without
  changing the stored values. The simplest place: the `X_IsOn()` accessors of repairupgrade.cpp already return false in
  network games (`X_On && !Remote_IsNetworkGame`); add the original switch there. Rules that are read elsewhere (grep the
  keys of every Rules row, e.g. `GetNumericValue("auto_scouting")`) must get the same treatment through one helper (e.g.
  `OriginalGame_IsOn()` and a `Rules_GetValue(key)` that returns the original value while it is on). Make sure no rule
  reader is missed: grep each key.
- **Rules dialog while it is on:** the dialog still opens; every rule row is shown greyed out (the row's arrows and
  value disabled, its stored value shown dimmed) and cannot be changed; Defaults is disabled too; a line at the top or
  the information line says "Original game is on: the rules are off and kept". Find how the dialog greys rows today (e.g.
  rows disabled in network games or by another row) and reuse that. When the switch goes off, the rows show and use the
  stored values again.
- **Test command:** add `ORIGINAL_GAME` to the rule table of src/debugcommands.cpp so `[RULE ORIGINAL_GAME 1]` works.

## Docs
README (a short section near the Rules table: the switch, what it covers, that the choices are kept), help.json (the
hub's help text if it lists its contents), language.json, changes.md (final state only).

## Check
Tests pass, no warnings in both builds. A unit test of the accessor logic if it can be kept free of the GUI (e.g.
`RepairUpgrade_SetOn(true)`, `OriginalGame_SetOn(true)` -> `RepairUpgrade_IsOn()` false, off again -> true); else skip
and say so.

## Report
Concisely: the switch (key, where shown, language keys), every rule covered and where it is read, the original values
of the multi-value rules, how the dialog greys the rows, `git diff --cached --stat`. Leave everything staged, not
committed.
