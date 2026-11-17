# Batch: item 65, settings layout redesign with colour buttons

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`, check every touched file with `git ls-files --eol`; JSON (language.json, help.json) edited
as text with `open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`, `git add`,
then `git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise touch). Build
`build/linux-x64-debug` in the background (2 cores, a tool call times out after 10 min) and poll; tests
`build/linux-x64-debug/test/max_tests`. Do NOT run the GUI game (the reviewer tests it), commit, push, or touch
cmake/versions.cmake. New language keys start at **ddfc** (check each = 0 occurrences), en-US only.

The approved design is docs/plans/settings-layout-and-fast-ai.md part 1, with David's change (2026-11-17): **there is no
separate Colors dialog; a row that has a colour gets a small colour button next to its value field that shows the
current colour; a click on it opens the colour grid right next to the dialog row to pick a new colour.** Answers to the
open questions (David did not object to the proposals): the Follow button is in Controls, End turn confirm is in
Displays > Warnings, Rules stays reachable from the custom game options as now (EliminationMenu_Edit from
gameconfigmenu.cpp) and from the hub.

## What exists
- The dialog framework: `AiSettingsModel` / `AiSettingsMenu` in src/aisettingsmenu.cpp (rows with label, arrows, a value
  field, hover help box, Defaults/Cancel/Done, pages via a Page row as in `ActionsModel`, a fixed row height per dialog
  from the largest page, reopen on a page change with another row count, `GetExtraLabelWidth`, `IsLocked`, keys
  (`IsKey`, `CheckKey`, `UsesScancodes`), `GetSwatchColor` (already a hook, check what it draws), row actions).
- Models today: `ActionsModel` (3 pages, rows of settings with on/off, choice counts, keys), `TogglesModel` (hotkeys),
  `EliminationModel` (Rules, 16 rows, in-game locking, applies through the RepairUpgrade/AutoBulldozers... functions),
  the AI models (unchanged).
- More Preferences (src/morepreferencesmenu.cpp): the map marking checkboxes, the grid lines choice, two warning
  checkboxes, the buttons Colors (colorpickermenu.cpp), Actions, Toggles, Rules, AI.
- The colour grid and the 12 colour settings: src/colorpickermenu.cpp (`ColorPicker_Overlays`, `ColorPicker_Palette`
  32 entries, the cell drawing, the PREFSPIC frame layout).

## 1. Framework additions (aisettingsmenu.cpp)
- **Colour button per row**: model hook `int32_t GetRowColorSetting(row)` → the colour setting key (or nullptr). The
  menu draws a small button right of the value field (width about 20 px, the field gets narrower for every row of a
  dialog that has any colour row, so all fields line up), filled with the colour, 1 px black frame and the bevel of the
  other buttons. A click opens the **colour grid popup** next to that row: the 32 colours of `ColorPicker_Palette` in a
  grid (8 x 4 cells, about 14 x 12 px each, white frame on the current colour, as the Colors window draws them),
  placed to the right of the dialog's rows (inside the dialog frame if it fits, else over the right part of the dialog;
  keep it on screen), with a black background and frame. A click on a cell sets that colour for the row (kept in the
  model, written on Done like the other values, Cancel drops it), closes the popup and redraws the row's button; a click
  elsewhere or Escape closes it. Hover help of the button: "Click to pick the colour". Several rows may share one colour
  setting (Upgradable buildings and Upgradable units both use `color_upgradable`): their buttons show and change the
  same value.
- **Named choices**: a row kind with a list of names for the values (generalise the `choices` of `ActionsModel`, e.g.
  Grid lines: the names of the grid emphasis values from morepreferencesmenu.cpp; Mining bars as now).
- Defaults resets every page of the dialog, colours included (the colour defaults are in `ColorPicker_Overlays`).
- Keep every existing dialog working (AI dialogs, Strategy, Loadout).

## 2. The dialogs (one model class each, generalise ActionsModel into a table-driven `SettingsPagesModel` if that keeps
it simple: pages of rows, each row {setting key, default, kind (switch/choice with names/key/scancode), colour key})
Rows and pages exactly as in the plan's tables:
- **Rules**: keep `EliminationModel`'s behaviour (in-game application, locking, network rules) but in 4 pages: Victory
  (Eliminate at units, For turns, Human players too), Units and buildings (Repair units upgrade, Supply busy builders,
  Bulldozer pile fix, Pick up builders, Factories keep progress, Use spare mining), Automation (Auto bulldozers, Auto
  repair, Auto supply, Auto units avoid fire (`auto_units_avoid_danger`), Auto abandon action
  (`auto_units_abandon_action`)), Safety (Remove lost units, Safe AI turn save). Mark lost production / Mark full
  storage move to Displays. The two auto-unit switches are preferences (settings), not saved game rules; that does not
  change, they only move dialogs.
- **Displays**: Map markers (Off buildings [colour], Off generators [colour], Debris [colour], Debris value, Flash debris
  under bulldozer (`flash_rubble_bulldozer`), Upgradable buildings [colour upgradable], Upgradable units [colour
  upgradable], Idle constructors [colour], Idle engineers [colour], Idle surveyors [colour], Grid lines (named choice));
  Status marks (Mark range of selected [colour in range], Mark all in range [colour in range], Mark hidden in range
  [colour hidden], Lost production X, Full storage badge, Storage bars: buildings [colour], Storage bars: units
  [colour], Mining bars (choice), Auto badge [colour], Draw auto area, Follow line (new setting `follow_line`, default 1;
  make the follow line drawing read it instead of `follow_button`)); Panels and reports (Unit info lines, Upgrade cost
  hints, Turn overview, Economy report tab); Warnings (Trapped builders, Debris overflow, End turn confirm).
  The colour settings keys: color_off_buildings, color_off_generators, color_debris, color_idle_builders,
  color_idle_engineers, color_idle_surveyors, color_upgradable, color_in_range, color_hidden_in_range,
  color_storage_buildings, color_storage_units, color_auto_badge.
- **Controls**: Unit actions (Fill and Empty, Repeat build, Square build button, Max Material button, Connector
  transfer, Start new buildings, Default build speed checkboxes, Follow button); Panel buttons (Cycle buttons, Tasks
  button (`end_turn_checklist`), Move button, Fast computer turns).
- **Keys**: Actions (Fill, Empty, Repeat build: the key rows of ActionsModel, letters), Displays (the hotkeys of
  `TogglesModel`, scancodes). Two kinds of key rows in one dialog: check how `IsKey`/`UsesScancodes` work per model and
  make them per row if needed.
- Labels must fit the label column (the longest that fits today is about "Mark range of selected"; measure as the
  previous batches did and shorten if needed). Every row has a description (reuse the existing description keys).

## 3. More Preferences becomes the hub (morepreferencesmenu.cpp)
Remove the map marking checkboxes, the grid choice and the warning checkboxes (they are in Displays now) and the Colors
button; the options row has the buttons **Rules, Displays, Controls, Keys, AI** (same button style as now, laid out in
the space the checkboxes leave; titles and the info text as now). The settings the removed checkboxes wrote are written
by the new dialogs. Remove colorpickermenu.cpp's window if nothing calls it any more (keep the palette table and the
overlay defaults where the framework needs them, e.g. move them to a small header).

## 4. Docs
help.json: hot-spots of More Preferences change (the checkbox entries go, the five buttons get entries); the
COLOR_PICKER sections go if the window goes. README: one section per dialog with a table of its rows in dialog order
(replace the scattered "Actions and displays" / "Toggles" / "Rules" / "Overlay colors" tables; keep the feature
sections and point them to the new place). language.json: new labels and page names.

## Report
Concisely: the framework changes (colour button, popup, named choices), the models, the hub layout, anything you could
not do or did differently and why, language keys, `git diff --cached --stat`. Leave everything staged, not committed.
