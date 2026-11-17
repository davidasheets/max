# Batch: item 80, colour buttons for the work area, the follow line and the range circles

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol`; JSON (language.json, help.json) edited as text
with `open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`, `git add`, then
`git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise touch). Build
`build/linux-x64-debug` in the background (2 cores, a tool call times out after 10 min) and poll; tests
`build/linux-x64-debug/test/max_tests`. Do NOT run the GUI game (the reviewer tests it), commit, push, or touch
cmake/versions.cmake. New language keys start at **de2d** (check each = 0 occurrences in assets/language.json), en-US
only.

## What David asked for
Colour buttons (the colour button of item 65 that opens the colour grid) for four more displays, each a new setting
whose default is the colour drawn today, so nothing changes until the player picks a colour:

| # | Display | Where it is drawn | Row that gets the colour button | Setting | Default |
|---|---|---|---|---|---|
| 1 | the work area outline of an auto unit (item 54) | game_manager.cpp, the function after the comment with `"auto_area_draw"` (~1347, four `draw_line(... COLOR_YELLOW)`) | Displays > Status marks "Draw auto area" | `color_auto_area` | COLOR_YELLOW |
| 2 | the follow line (TaskFollow) | game_manager.cpp `GameManager_RenderFollowIndicator` (~1422, `draw_line(... COLOR_YELLOW)`) | Displays > Status marks "Follow line" | `color_follow_line` | COLOR_YELLOW |
| 3 | enemy range circles held with their keys | game_manager.cpp `GameManager_RenderHeldCircles` (~1241): ground COLOR_RED, air COLOR_CHROME_YELLOW, scan COLOR_YELLOW for own AND enemy units | Keys > Displays rows "Enemy Ground Ranges", "Enemy Air Ranges", "Enemy Scan Ranges" | `color_range_enemy_ground`, `color_range_enemy_air`, `color_range_enemy_scan` | NEW defaults that differ from the own colours: pick from `ColorPalette_Colors` (src/colorpalette.hpp) a dark red / maroon for ground, a purple / magenta for air, a light blue / cyan for scan, each clearly visible on green, desert, snow and crater terrain; say which palette indices and why |
| 4 | own range circles held with their keys | the same function, own units | Keys > Displays rows "Own Ground Ranges", "Own Air Ranges", "Own Scan Ranges" | `color_range_own_ground`, `color_range_own_air`, `color_range_own_scan` | COLOR_RED, COLOR_CHROME_YELLOW, COLOR_YELLOW |

The selected unit's own range and scan circles (game_manager.cpp ~1267-1276 and ~1311, the Range and Scan buttons of
the panel) use the own colours of 4, so they keep matching the held own circles. Check other places that draw these
circles (e.g. the attack cursor, enemy range of the selected enemy) and say whether they should follow and why; change
only what is clearly the same display.

## How
- Settings in src/settings.cpp (PREFERENCES), the overlay table in src/colorpalette.hpp (`ColorPalette_Overlays` and its
  enum) if the framework reads colour defaults from there (Defaults of the dialog resets colours from it: check how
  `GetRowColorSetting` and Defaults work in src/aisettingsmenu.cpp and follow the same way for the new keys).
- The drawing code reads the colour from the settings; do not look a setting up per pixel or per unit in a loop: read
  it once per frame / per call (see how drawmap.cpp keeps `DrawMap_ColorOffBuildings` etc. and refreshes them, and do
  the same or read once at the top of the function).
- Keys dialog: the hotkey rows are scancode rows; give them colour buttons through the same per-row hook
  (`GetRowColorSetting`). Check that a key row with a colour button lays out right (field width with the colour column,
  as Displays does for all its rows when any row has a colour) and that clicking the key field still captures a key
  and clicking the colour button opens the grid. The Bug report row has no colour.
- Labels must still fit (the fields get narrower when a dialog has colour rows; measure as earlier batches did).

## Docs
README: the rows in the Displays and Keys tables get "[color]" / the colour settings like the other colour rows, the
range circle section says the circles have their own colours and the enemy defaults, the auto area and follow line
sections name their colour settings. help.json / language: the descriptions of the changed rows mention the colour
button where the other colour rows do. ROADMAP: add row 80 "(in progress)" to the remaining items (the reviewer moves
it).

## Check
Tests pass, no warnings.

## Report
Concisely: the settings and defaults (with the palette indices chosen for the enemy circles), where each colour is
read, which other circle drawings follow the own colours and which do not (why), the Keys dialog layout change, language
keys, `git diff --cached --stat`. Leave everything staged, not committed.
