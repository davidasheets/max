# Batch F: new menu structure (More Preferences, Toggles, AI screen, presets row, hover help)

Written 2026-11-03 by the coordinating session from David's list (9 points). David's answers to the open questions:
Rules opened during a game EDIT THE CURRENT GAME (like AI economy does in a game); Grid Lines gets its own row after
Idle Builders.

## Ground rules (from DEV-NOTES.md)
- Repo `/home/claude/src/max`, branch `feature/eight-teams`. Implement, build, run the unit tests, report.
  Do NOT commit, push or run the game. Never stage or touch `cmake/versions.cmake`.
- Line endings: `git ls-files --eol <file>` first. CRLF (game_manager.cpp, saveloadmenu.cpp, optionsmenu.cpp, ...):
  ONLY `python3 -c "import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path, [(old, new)])"`
  (patterns with `\n`, each `old` must match once). LF (morepreferencesmenu.cpp, aisettingsmenu.cpp/.hpp,
  gameconfigmenu.cpp, elimination.cpp, repairupgrade.cpp, settings.cpp, ...): normal Edit tool. New files LF, add them
  to `src/CMakeLists.txt`.
- language.json / help.json: TAB indented, Python `open(p, newline='')`. New keys from **d850 .. d894** (verified free;
  d895 is taken; check each with `grep -c '"d85x"' assets/language.json`). The marking/grid keys d74b, d74e, d755,
  d766, d76c, d76d, d76e, d772, d773, d76f, d770, d771 are used only by morepreferencesmenu.cpp and have only en-US:
  change their text in place. README.md: binary-mode Python.
- Build `cmake --build build/linux-x64-debug -j2 2>&1 | grep -E "error|warning"` (2 cores, 10 min timeout). Allowed
  warnings: 2x `-Wformat-overflow` game_manager.cpp, `-Wformat-truncation` reportstats.cpp, `-Wsign-compare`
  taskabstractsearch.cpp:105 and resource_allocator.cpp:207. Tests `build/linux-x64-debug/test/max_tests` (48) on the
  FINAL code. Then `git add`, `git clang-format -- <changed .cpp/.hpp>`, `git add`; CRLF files still `i/crlf`.

## 1-4. More Preferences (src/morepreferencesmenu.cpp, PREFSPIC frame)

New layout, top to bottom (y values are a suggestion; keep rows 20 px, the info box at 345 and Cancel/?/Done at 383):

| y | content |
|---|---|
| 45 | title "Map Markings" (d758), gold. The Colors button moves away from this line. |
| 65 | [ ] Off Buildings (left, x 25) · [ ] Off Generators (column x 210) |
| 85 | [ ] Debris · [ ] Debris Value (still greyed while Debris is off, as now) |
| 105 | [ ] Upgradeable Buildings · [ ] Upgradeable Units |
| 125 | [ ] Idle Builders (right column empty) |
| 145 | label "Grid Lines" at x 25 (no checkbox, text where the checkbox labels start or at 25 — pick what lines up), the black value field in the right column (x 210 .. 370) cycling "Off" / "Even" / "Odd" on click |
| 175 | title "Warnings" (new key), gold, same style as Map Markings |
| 195 | [ ] Trapped Builders (`warn_trapped_builder`) · [ ] Debris Overflow (`warn_debris_overflow`) |
| 225 | title "Options" (new key), gold |
| 245 (+30) | five buttons `Colors...`, `Actions...`, `Toggles...`, `Rules...`, `AI...` |

- Label texts (en-US, in place): d74b "Off Buildings", d74e "Off Generators", d755 "Debris", d766 "Debris Value",
  d76c "Upgradeable Buildings", d76d "Upgradeable Units", d76e "Idle Builders", d772 "Trapped Builders",
  d773 "Debris Overflow", grid values d76f "Off", d770 "Even", d771 "Odd"; new key "Grid Lines". (David's spelling
  "Upgradeable"; the Actions dialog or help may say "Upgradable" elsewhere — leave those.)
- `MorePreferences_Markings` gets a section/row per entry (markings rows 0-3, warnings row 0); `MorePreferences_GridRow`
  becomes 4. Settings keys and Accept() stay the same.
- The "Keys" section and all key capture code leave this screen (they go to Toggles, below). The bottom-row AI
  targeting / AI economy buttons (d700, d730) are removed (they move into the AI screen).
- Options buttons: same image as Colors today (SBLNK_UP/DN), captions `Colors...` (d78c), `Actions...` (d830),
  `Toggles...` (new), `Rules...` (new key; d79e is "Rules" without dots — check and reuse only if it already has the
  dots), `AI...` (new). Measure the button width; if five do not fit in one row between x 25 and the right edge with
  >= 4 px gaps, use two centred rows (3 + 2). Report the positions.
- Actions: Colors -> `ColorPickerMenu_Menu(in_game)`, Actions -> `ActionsMenu_Edit()`, Toggles -> new
  `TogglesMenu_Edit()`, Rules -> `EliminationMenu_Edit(in_game)` (see 9/Rules), AI -> new `AiPreferencesMenu_Menu(in_game)`.
  In network games Rules and AI are drawn disabled (Button::Disable, as the AI buttons are hidden today) — the
  rules and computer player values are off there.
- Each checkbox, the grid field and each Options button gets a description (new keys, one or two short lines that fit
  the 30 px info box, e.g. "Marks buildings that are switched off." / "Opens the computer player settings."). Shown
  with hover (point 7). The generic text d763 stays when the mouse is over nothing.

## 1. Toggles dialog (the 7 display keys)

- Title "Toggles" (new key). Rows = the HOTKEY_COUNT actions of hotkeys.hpp (own ground/air/scan range, enemy
  ground/air/scan range, survey toggle), label `Hotkeys_GetActionName(action)`, value `Hotkeys_GetKeyName(key)`.
- Build it on the generic `AiSettingsMenu` with a `TogglesModel` whose rows are all key rows (`IsKey` true). The generic
  key capture is ASCII (A-Z, 0-9, used by ActionsModel); these keys are SDL scancodes with their own rules
  (`Hotkeys_IsAllowed`, `Hotkeys_Normalize`, Esc keeps, Backspace clears, refused key -> d765). Add a model hook such
  as `virtual bool UsesScancodes() const { return false; }` and, in scancode mode, run the capture the way
  MorePreferencesMenu::ProcessCapture does today (move that logic, including `held_keys`, into AiSettingsMenu). Keep
  ActionsModel's behaviour unchanged. Also refuse a scancode another toggle row already uses (info text naming it).
- Defaults: the built-in keys (find them in hotkeys.cpp / settings.cpp), Done -> `Hotkeys_SetKey` for each + settings
  Save, Cancel discards. Descriptions per row (new keys, short).
- If moving the capture into the generic dialog turns out messy, a small dedicated window reusing the current code is
  acceptable; report which you did and why.

## 5. AI screen (new `AiPreferencesMenu_Menu(bool in_game)`, in aisettingsmenu.cpp or a new LF file)

- Small window (HELPFRAM like `AiSettingsMenu_SmallLayout`), title "AI" (new key, or "Computer players" — use "AI").
- Three buttons, stacked and centred: `AI Economy` -> `AiEconomyMenu_Edit(in_game)`, `AI Targeting` ->
  `AiTargetingMenu_Edit(in_game)`, `AI Strategy` -> `AiStrategyMenu_Edit()` (point 8). AI Strategy is disabled when not
  in a game or when there is no computer player (AiStrategyModel row count 0). A description box with hover text per
  button, and one `Done` button (each sub-dialog keeps or discards its own changes). Esc/Enter close.
- Help: give it a help section/hot spots in help.json if the small dialogs have help; otherwise skip and report.

## 6. AI economy: Preset row instead of the Preset button

- In `AiTeamSettingsModel` when `Rows::PresetCount > 0`: a row "Preset" (new key) directly after the team ("Computer")
  row (row 0 when there is no team row). Value = `GetPresetName(FindPreset())`, or "Custom" (new key) when the values
  match no preset. Left/right arrows step to the previous/next preset (from Custom: right -> first, left -> last) and
  apply it with `Rows::ApplyPreset(GetWritableConfig(), preset)` (a team without own values gets its own copy, as when
  any other row changes). A click on the field = next. Description = the preset's description (`GetPresetDescription`)
  or for Custom a new short text. The row is never dimmed. Defaults restore as today.
- Remove `button_preset`, `AI_SETTINGS_MENU_KEY_PRESET`, `ApplyNextPreset`, the "(Preset: x)" suffix in DrawInfo if
  the row now shows it, and the model preset methods the menu no longer needs (keep what the model uses).
- The economy dialog grows to 14 rows (team + preset + 12). Check the LargeLayout row shrink (> info_uly) still leaves
  readable rows (>= 16 px) and report the row height. AI targeting has no presets: no preset row there.

## 7. Hover help in the generic dialog and the new screens

- `AiSettingsMenu::Run()`: each loop read `mouse_get_position(&x, &y)` (see cursor.cpp:567), make it window-relative
  (`window.window.ulx/uly`), and find the row whose label, arrows or field rectangle contains it. If it is a row and
  differs from the last hovered row, draw that row's description; when the mouse leaves all rows, draw the selected
  row's (`info_row`) description again. Redraw only on change (no per-frame redraw). While a key capture or a text
  edit is active, do not change the info text. Messages from clicks (refused key, etc.) stay until the mouse moves to
  another row.
- Same for More Preferences (checkbox + its label as one rectangle, the Grid Lines label + field, the Options
  buttons) and the AI screen buttons. This covers every dialog built on AiSettingsMenu (Rules, Actions, Toggles, AI
  economy/targeting/strategy).

## 8. AI Strategy leaves the save screen

- saveloadmenu.cpp (CRLF): remove the AI button (buttons[7], key 1025, `AiStrategyMenu_Edit` call) and its help hot
  spot in help.json SAVELOAD_SETUP. Leave the Autosaves button where it is. The strategies dialog itself stays as is.

## 9. Options Menu (new custom game, gameconfigmenu.cpp) and Rules in a game

- Replace the AI targeting area (GameConfigMenu_AiTargetingArea 18,436..236,474: caption d700, the Balanced arrows,
  `AI weights` and `Rules`) with two buttons `Rules...` and `AI...` in the same place and button image as today's
  AI weights / Rules buttons. Rules -> `EliminationMenu_Edit(false)`, AI -> `AiPreferencesMenu_Menu(false)` (strategy
  disabled there). The targeting mode stays editable as row 0 of the AI Targeting dialog.
- Options Menu Cancel today restores `ini_ai_targeting` and the rule `ini_*` values; also save/restore the AI economy
  settings (`AiEconomy_GetSettingsTeamConfigs` / `AiEconomy_SetSettingsTeamConfigs`) so Cancel undoes everything
  changed through AI... there. Remove code only the old selector used. Update help.json OPTIONS_SETUP hot spots.
- `EliminationMenu_Edit(bool in_game)`: with in_game false it edits the settings as today. With in_game true it edits
  the RUNNING game: rows 0-5 read from and Apply() writes to the game state (`Elimination_Config` units/turns/humans in
  elimination.cpp, `RepairUpgrade_On`, `BuilderSupply_On`, `BulldozerFix_On` in repairupgrade.cpp — add small
  getters/setters), so the next save keeps them; the settings are not touched for those rows. Rows 6-7
  (`repair_lost_units`, `safe_save`) are read live from the settings in every case and keep writing the settings.
  In a game where the rules are forced off (campaign games, older saves, see the `*_InitOff` calls in saveload.cpp
  ~405-468 — find or add a flag that says so), rows 0-5 are dimmed and do not change, with a description saying the
  rules are off in this game. Check what Elimination does when units/turns change mid-game (counters) and report;
  the change applies from the next end of turn.

## README / help
- README: update the More Preferences description (sections Map Markings / Warnings / Options, new names), the Keys
  text -> Toggles dialog, the AI economy Preset row, the AI screen, Rules from the preferences editing the running
  game, the removed save screen AI button and Options Menu AI targeting selector. Keep it short.
- help.json: MORE_PREFS_SETUP hot spots moved/added for the new layout, OPTIONS_SETUP, SAVELOAD_SETUP.

## Report
Concise: what changed per point, button/row positions, Toggles approach (generic or dedicated), economy row height,
Elimination mid-game findings, deviations and why, build warnings (none new), tests on the final code,
`git diff --cached --stat`. Leave everything staged, nothing committed.
