# Developer notes history (moved out of docs/plans/DEV-NOTES.md on 2026-12-15)

Older notes; read only to look up something specific.

## Per-item notes on the test commands and harness (items 46-230)

- Test commands (debug builds only, item 46, src/debugcommands.cpp): typed on the map like the cheat codes. With the
  harness: `./cmd.sh "[DEBRIS 20]" 300,240` (moves the mouse to game coordinates 300,240 first, types, screenshots
  `cmd.png`, prints the result line from stdout.txt). Commands: `[HELP]`; `[POS]` grid square under the mouse (0- and
  1-based) and the units on it; `[GOTO x y]` centers the view (x, y as the game shows them, 1-based); `[SELECT id]`
  centers on a unit and selects it if it is the player's; `[LOG]` the selected unit's state (also in stdout.txt);
  `[DEBRIS n]` / `[DEBRISL n]` small / large debris worth n under the mouse; `[UNIT TYPE]` / `[UNIT TYPE team]` a
  unit by its resource name (SPLYTRCK, BULLDOZR, CONSTRCT, TANK, ...; team = index, the player's by default) under the
  mouse; `[CARGO n]` / `[HITS n]` for the selected unit; `[RULES]` lists the game rules, `[RULE NAME 0|1]` sets one
  (names as their settings, e.g. AUTO_BULLDOZERS; lookup is case-insensitive, the input comes in upper case, settings
  keys of the Preferences dialog like mark_lost_production work too). Not in network games. Use these instead of
  temporary code.
  Item 230 additions: `[POS x y]` the units on a grid square (0-based, as the map hash and the logs have them);
  `[SERIES dx dy n]` the selected constructor, waiting in the 2x2 block it finished, goes on with a series of n more
  blocks of that kind, 2 squares apart in the direction dx, dy (e.g. `[SERIES 0 1 3]` downward).
  Item 48 additions: `[ENDTURN]` ends the player's turn immediately (menu-click equivalent); `[SURVEY x y r]` raw/
  fuel/gold totals in a radius; `[MARKS]` the selected unit's complex store/capacity, net production and flags;
  `[FILLCOMPLEX]` fills every store of the selected unit's complex (fills X marks / FULL badges deterministically);
  `[CENTER id]` centers the view on a stationary unit by id (no side effects, use before screenshots). Note: the map
  redraws its markers only when a zone re-renders - after scrolling or view centering re-run `[FILLCOMPLEX]` (or any
  access update) to refresh them at the new scroll.
  Item 196: `[RESEARCH]` opens the Research Topics screen of the player (any research center of the team). Harness notes
  (2026-12-08): copy assets/language.json into run/max-port/ after adding strings; SDL_Log lines reach
  home/max-port/stdout.txt only when the game exits (buffered); a Path is picked by clicking inside the tape, Shift must
  be down at that click (xdotool keydown shift, mousedown/mouseup).
  Item 50 additions: `[RULE end_turn_checklist 0|1]` / `[RULE end_turn_confirm 0|1]` set the new settings keys; note
  that only the Preferences flow (Actions dialog Done) creates/removes the checklist button and applies the confirm
  switch live, `[RULE]` changes take effect at the next load or Preferences visit.
  Item 52 additions: `[RULE auto_repair 0|1]` switches the new Auto repair rule (same group as `auto_bulldozers`); a
  spawned repair unit (mouse over an empty map square, `[UNIT REPAIR]`) gets its Auto flag via popup key 6 (key 0 for
  Auto upg when `repair_upgrades` is on), `[LOG]` shows the flags and the task; the ai_log (`log_file_debug` 1 in
  settings.json, in the `settings.DEBUG` section) shows the task's picks ("Auto repair: drive to / repair / upgrade
  ..."). Note the AI log itself slows turn ends to tens of seconds - turn off for turn-end timing tests.
  Item 53 additions: `[RULE auto_supply 0|1]` switches the new Auto supply rule; `[UNIT SPLYTRCK]` spawns a supply
  truck, its Auto flag comes via popup key 6, `[LOG]` shows the flag and the task. To test a delivery: spawn a
  constructor next to it, `[CARGO n]` a small amount on the builder, key 1 (Build) opens the Construction Menu, click
  the item row, Done, then click inside the tape - the tape sits at the builder's own square, the mouse does not move
  it. A builder is supplied when it has nothing to spare over its build reserve, so any builder at work gets topped
  up eventually. The speed rows in the menu only offer what the builder's cargo can pay for.
  Item 54 additions: `xdotool key shift+6` (or `key shift+1` on a surveyor) starts the work area picking of the
  selected auto unit, two map clicks store the corners; the popup key handlers read the shift state, not the text
  event - `input.cpp` now delivers the shifted digit codes (`GNW_KB_KEY_SHIFT_n`) on the key down and skips the
  redundant text input events (they arrive unreliably and sometimes out of order for Shift + digit). The `[LOG]`
  output shows `area [x,y to x,y]` (1-based) or `area none`. `[RULE]`-style debug for the drawing switch is not
  needed: set `auto_area_draw` in the OPTIONS section of settings.json and reload. With an area that holds nothing
  to survey the auto survey task gives up immediately (`auto_survey` false again) - that is the filter working, not
  a broken toggle.
  Item 57 additions: the overview needs TWO ended turns before it shows (the first record only stores the baseline);
  set `turn_overview` in the OPTIONS section of settings.json (or click the Actions page 2 row, value box of the
  last row) and reload. The game auto-selects a unit whenever nothing is selected (the panel picks a default), so
  the overview owns the corner while it is on: `GameManager_MenuCreateFlic` and the status rows of
  `GameManager_UpdateInfoDisplay` are guarded, the status panel below the corner keeps working. `win_print` into
  WINDOW_CORNER_FLIC needs SCREEN coordinates (all WindowManager windows share one screen-sized GNW window; local
  x,y garble the text). Dialog row coordinates: the value boxes sit at screen y 102/122/.../242 (15px tall) - a
  click at the label's height misses. The etwait turn-end waits: one kit-7 end turn takes ~80-90s, a bare sleep 50
  ends before the AI is done and the second [ENDTURN] is swallowed silently.

## Handing work to Sonnet (what worked, 2026-11)

- Batches of 2-4 items that touch the same code; one cold-start read per area. Sonnet runs cost ~90k-230k tokens.
- Spec template: repo path/branch; "implement, build, report; do NOT commit/push/run the game; do not touch
  cmake/versions.cmake"; the editing rules above (crlfedit, JSON, README binary, clang-format CRLF check); build and
  test commands with the allowed warnings; the next free language key; then per item: exact files/functions/line hints,
  the behaviour, edge cases, settings keys and defaults, UI placement constraints, help.json/README updates; finally
  "report concisely + `git diff --cached --stat`, leave changes staged".
- Always review the staged diff, rebuild, and check the UI in the harness yourself. Sonnet's typical misses: text that
  does not fit (wrong font height or field width), layouts it could not see, LF conversion by clang-format.
- Map editor work happens on a copy (stage `D:\Games\max-dev\mapeditor`, `git init` it locally for diffs,
  commit changed files back with device_commit_files using expectedMtimeMs). Tkinter is not available in the cloud;
  run its pytest suite with `MAX_DIR=/home/claude/run/data`.
