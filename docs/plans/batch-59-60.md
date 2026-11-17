# Batch: item 59 (storage bars) and item 60 (auto badge), plus Colors window pages

Repo `/home/claude/src/max`, branch `feature/custom-maps` (HEAD d41e198). Read `docs/plans/DEV-NOTES.md` first (CRLF files
ONLY via `/home/claude/crlfedit.py`, check with `git ls-files --eol <file>`; JSON with `open(p, newline='')`, tab
indented, edit as text (nested sections); README in binary mode, it is all CRLF now; `git add` then `git clang-format`
then `git add` again; clang-format also touches assets/*.json in the working tree only: `git checkout -- assets/*.json`
after it, the staged version is right). Build in the background (2 cores, game_manager.cpp ~5 min, a tool call times
out after 10 min): `(cmake --build build/linux-x64-debug -j2 > /tmp/b.log 2>&1; echo done=$? >> /tmp/b.log) &`, poll;
tests `build/linux-x64-debug/test/max_tests`. Do NOT run the game, commit, push, or touch cmake/versions.cmake. New
language keys start at **ddc2** (check each with `grep -c '"ddxx"' assets/language.json` = 0), en-US only.
Design rule: every new display can be switched off; hover help and README for everything.

## Shared: drawing on the unit picture (src/drawmap.cpp)
The markers drawn on a unit's own picture are in `DrawMap_RenderUnit` (~1850): the upgrade arrow (upper right),
`DrawMap_RenderTargetMark` (upper left, item 55/56), `DrawMap_RenderCargoMarks` (item 48: X marks along the bottom edge,
material lower left; FULL badges). Follow their pattern exactly: unit picture bounds from `unit->x/y`,
`DrawMap_GetUnitHalfSize`, `Gfx_MapScalingFactor`, `Gfx_MapWindowUlx/Uly`; write into `WINDOW_MAIN_MAP` buffer;
**clip every pixel to the dirty zone** `group->GetBounds2()` and to the map window; nothing drawn when the tile is under
16 pixels (`DrawMap_TargetMarkMinTileSize`); only units of `GameManager_PlayerTeam`; draw nothing outside the unit's
own picture bounds (so the unit's redraw always erases it).

Left side layout: the storage bar runs along the left edge. When a unit has a bar, everything else drawn at the left
edge moves right by the bar's total width (bar + 1 px gap): the target mark (upper left), the material X of item 48
(lower left) and the auto badge (bottom left). Make one helper `DrawMap_GetLeftInset(unit)` = 0 without a bar.

Redraw: do not rely on events. In `DrawMap_UpdateOffBuildingMarkers` (runs on the marker pulse), keep a small cache
`std::map<uint16_t id, uint32_t state>` for the units that have a bar or a badge (state = the bar fill(s) in pixels
packed, plus a badge bit); scan the player's units (stationary + mobile land/sea + air lists) each pass, and for every
unit whose state changed (or that appeared / disappeared from the cache) add its picture bounds as draw bounds
(`DrawMap_GetUnitMapBounds` + `GameManager_AddDrawBounds`, as the cargo marks scan does). A switch or colour change
redraws all candidates (the existing `switched` logic). Keep the scan cheap (no path or complex searches beyond
`GetComplex()->GetCargoInfo`).

## Item 59: storage bars
Settings (PREFERENCES in settings.cpp): `storage_bar_buildings` (default 0), `storage_bar_units` (default 0),
`storage_bar_mining` (0 material, 1 fuel, 2 gold, 3 all three; default 3), colours `color_storage_buildings` (default
palette index 3, blue) and `color_storage_units` (default 241, lavender).
- **Buildings** (`storage_bar_buildings`): material storage (ADUMP), fuel tank (FDUMP), gold vault (GOLDSM): the bar shows
  the complex's store of that cargo / the complex's capacity of it (`Complex::GetCargoInfo(materials, capacity)`, as
  `DrawMap_IsComplexCargoFull` does), so every connected building of a kind shows the same level. Capacity 0: no bar.
- **Mining stations** (MININGST, same switch): `storage_bar_mining` picks material / fuel / gold of the complex; "all
  three" draws three thin bars side by side (material, fuel, gold, left to right). Single bar colour =
  `color_storage_buildings`; in "all three" fixed colours like the FULL badges: material 0xA2, fuel COLOR_GREEN, gold
  COLOR_YELLOW (say so in the help text).
- **Units** (`storage_bar_units`): mobile units whose cargo type (`ResourceManager_GetUnit(type).GetCargoType()`) is
  CARGO_TYPE_RAW, _FUEL or _GOLD and `ATTRIB_STORAGE > 0`: `unit->storage` / ATTRIB_STORAGE (cargo trucks, fuel
  tankers, gold trucks, constructors, engineers, repair units, supply trucks...). Transports of units are left out.
  Not for units stored inside another unit (`ORDER_IDLE` + `ORDER_STATE_STORE`).
- Look: like the hits bar (`DrawMap_RenderBarDisplay`, ~1330: black frame, filled part inside) but vertical along the
  left edge of the picture, filling from the bottom. Inner width max(2, tile_size / 16) pixels, 1 px black frame, top
  and bottom margin 2 px inside the picture; three bars touch frame to frame. Empty store: frame only.

## Item 60: auto badge
Setting `auto_badge` (PREFERENCES, default 1), colour `color_auto_badge` (default 44, white).
- Units of the player with `AutoUnits_IsAuto(unit)` (autounits.hpp: survey, bulldozer, repair, upgrade, supply) get a
  small "A" at the bottom left of their picture (right of the storage bar when there is one; above the item 48 X row is
  not needed, X marks are only on mining stations).
- Draw it as a bitmap glyph, NOT with the text functions (they do not clip to the dirty zone): a 5x7 "A" pattern scaled
  by max(1, tile_size / 32), in the badge colour with a 1 px black outline (8 neighbours, like the target mark), 2 px
  margin from the left and bottom edge of the picture (plus the left inset).

## Colors window: two pages (src/colorpickermenu.cpp)
Rows now: 9; this batch adds Building Storage, Unit Storage, Auto Badge = 12. Add a Page row at the top of the rows (like
the Page row of Actions and displays: label "Page", the page name in the swatch area, click cycles pages; left/right
arrows not needed, a click on the row is enough). Page 1 "Map markers": off buildings, off generators, debris, idle
constructors, idle engineers, idle surveyors, upgradable (7). Page 2 "Status marks": in enemy range, hidden in range,
building storage, unit storage, auto badge (5). Layout: Page row + up to 7 rows, row height back to 22 (or whatever
fits above the colour grid, which stays where it is); the selected row is per page (switching page selects the first
row of that page); clicking a colour sets the selected row's colour. Defaults resets all 12. Keep `colors[]` for all
12 (the arrays stay indexed by overlay, only the visible rows change).
Help: `HelpMenu_Menu("COLOR_PICKER_SETUP", ...)` (~423) uses help.json section COLOR_PICKER_SETUP hot-spots (fixed
rects). Make the section depend on the page: "COLOR_PICKER_SETUP" for page 1 and a new "COLOR_PICKER_SETUP_2" for
page 2 (copy the COLORS/DEFAULTS/CANCEL/DONE entries, a PAGE entry for the page row in both, row entries per page with
the new rectangles: screen = window coordinates + the window's offset; the existing entries show the offset: row 0 at
uy 78 for RowsUly 48, i.e. +30 y, +202 x). Update the DEFAULTS text (all twelve, list the defaults).

## Actions and displays (src/aisettingsmenu.cpp, ActionsModel ~1280)
Page 2 has 8 rows; add `storage_bar_buildings`, `storage_bar_units`, `storage_bar_mining`, `auto_badge` (12 rows; the
layout fits 14). ActionsModel rows are on/off or keys only: add a choice kind for `storage_bar_mining` (4 values with
names "Material", "Fuel", "Gold", "All three"; arrows step through them; the `Row` struct gets a value count or a kind;
keep keys and switches working; Defaults restores 3). Labels short enough for the label column (it has 12 px extra;
"Mark range of selected" is the longest that fits): e.g. "Storage bars: bldg", "Storage bars: units", "Mining bars",
"Auto badge". Descriptions per row.

## Docs
README: one section for 59 (with the mining choice and the fixed colours of "all three"), one for 60, Actions table rows,
Colors window section (pages) and colour table rows. help.json as above. ROADMAP: leave to the reviewer.

## Report
Concisely: what you did per part, the helper/caches added, sizes chosen, anything you could not do or did differently
and why, language keys used, then `git diff --cached --stat`. Leave everything staged (git add), not committed.
