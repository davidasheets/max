# Batch: Tasks panel look and behaviour, auto units can abandon an action, top bar buttons redraw

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`, check every touched file with `git ls-files --eol`; JSON edited as text with
`open(p, newline='')`; README in binary mode (CRLF); `git add`, `git clang-format`, `git add`, then
`git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise touch). Build in the
background (2 cores, a tool call times out after 10 min): `(cmake --build build/linux-x64-debug -j2 > /tmp/b.log 2>&1;
echo done=$? >> /tmp/b.log) &`, poll; tests `build/linux-x64-debug/test/max_tests`. Do NOT run the game, commit, push,
or touch cmake/versions.cmake. New language keys start at **ddf7** (check each = 0 occurrences), en-US only.
All requests are David's (2026-11-16).

## 1. The Tasks panel (game_manager.cpp, the checklist section: `Checklist_OpenPanel`, `Checklist_ClosePanel`,
`Checklist_SelectRow`, `Checklist_DrawRowImage`; the Tasks button itself is made by `GameManager_CreateTopBarButton` /
`GameManager_DrawTopBarImage` from the End Turn picture)
a) Look: "the menu under Tasks has a very different design, make it closer to the Tasks button itself". Build each line
   of the panel the same way as the Tasks button: from the End Turn pictures (ENDTRN_U up, the blank down picture the
   Tasks button uses), stretched to the line's width with the same edge copy and middle tiling, at the End Turn height
   (21 pixels, the window scale applied like the buttons), caption in font 5 with the End Turn colours
   `FontColor(0xA0, 0xA2, 0xE6)`, left aligned with a small margin, the count right aligned in the same line (two
   captions are not possible with SetCaption: draw the text into the up/down pictures yourself with the text functions
   the Button caption uses, `Text_TextLine` into a WindowInfo over the picture buffer, see `Button::SetCaption` in
   button.cpp). Panel width = the widest line in font 5 + the count column + margins; lines touch (no gaps); the panel
   still drops down under the Tasks button, its left edge at the button's, kept inside the map window.
b) Stays open: a click on a line selects and centres the next unit of that line as now, but the panel stays open, so
   the next click goes on to the next unit. It closes with a click on the Tasks button, Escape, the end of the turn, and
   when another dialog/menu opens (the existing `Checklist_ClosePanel` calls). The line buttons are recreated after every
   click (counts change); keep the click handling in `GameManager_ProcessKey` through the key values (not in a button
   callback; the panel deletes its buttons).
c) Position display: next to the line that was clicked last, a small display shows which unit of that line is
   selected: "3 of 9". Draw it as a small box right of the panel at the height of that line, in the style of the turn
   counter display of the top bar (black box, the colours and font the turn counter / `GameManager_DrawDisplayPanel`
   use; find them), wide enough for "999 of 999". It shows only while the selected unit belongs to that line and the
   panel is open; it goes away with the panel. Index = the 1-based position of the selected unit in the line's order
   (unit ids, the order `CycleButtons_FindUnit` / `DrawMap_FindLosingCargoUnit` step through); add
   `CycleButtons_GetIndex(category, team, unit)` (cyclebuttons.cpp) and an index helper for wasted production
   (drawmap.cpp) next to the find functions. The box is part of the screen next to the map: redraw it after the map
   redraws like the panel buttons (if it is drawn into the map window buffer it must be drawn again every frame while
   open, e.g. from `GameManager_RenderMap` after the map, with its draw bounds; choose what works with how the panel
   buttons are kept visible and say what you chose). Closing the panel removes it (the map redraw under it).
d) Cursor over the panel and the box: the hand (the panel check already exists: extend the bounds to the box).

## 2. Auto units can abandon an action (David: "an additional option below 'Auto units avoid fire' to allow units that
are on auto and in the middle of performing an action (i.e. a bulldozer in a multi-turn clean operation) to abandon that
action to get out of enemy range. The preference can be called 'Auto units can abandon action'")
- Setting `auto_units_abandon_action` (PREFERENCES, default 1), an `ActionsModel` row on page 2 directly below
  `auto_units_avoid_danger` (aisettingsmenu.cpp; page 2 has 12 values now, it becomes 13 with the Page row = 14, the
  maximum the layout holds; check), label "Auto units can abandon action" (check it fits the label column; the
  longest that fits is "Mark range of selected"; if it does not fit use "Auto units abandon work" and say so),
  description. Only acts when `auto_units_avoid_danger` is on too.
- Behaviour: an auto unit (`AutoUnits_IsAuto`) of a human team that is busy with a job of several steps or turns and
  stands where a known enemy can fire at it (`EnemyRange_IsThreatened(unit)`): a bulldozer clearing (ORDER_CLEAR in
  progress), a repair unit repairing or upgrading (ORDER_REPAIR / ORDER_UPGRADE in progress), a supply truck or refill
  transfer that has not finished, a surveyor that is in a move counts as a move (item 5 of the last batch already handles
  moves). Stop the job the way the player's Stop button does for that order (find the popup Stop / StopRemove handlers
  in units_manager.cpp and call the same code, so build lists, tapes, the cleared debris and the parent links are
  undone correctly), release the task's target (claims) and mark it unreachable for this turn, then let the existing
  `AutoUnits_LeaveDanger` move the unit out (it runs once the unit is back in ORDER_AWAIT). AILOG "abandons <job>,
  enemy fire". Do it in one function `AutoUnits_AbandonJobInDanger(UnitInfo* unit)` (autounits.cpp) called from where
  the order of the busy unit is processed each frame for player units (find the per-order processing in
  units_manager.cpp for ORDER_CLEAR / ORDER_REPAIR / ORDER_UPGRADE, or the perform hooks if they run for those orders);
  cheap: `EnemyRange_IsThreatened` is cached.
- README: the "Auto units and enemy fire" section, Actions table row.

## 3. Top bar buttons not redrawn after the Files menu (David, screenshot: after Files is opened and closed, the
bottom of the Move and Tasks buttons is missing)
The Move and Tasks buttons span y 2-22 (window_manager.cpp `windows[]`), the main map window starts at y 18, so the map
redraw paints over their bottom 5 rows; End Turn (also y 2-22) is part of `WINDOW_TOP_INSTRUMENTS_WINDOW` (384,0)-(639,24)
and is redrawn when the game screen comes back. Find what redraws End Turn / the top instruments after the Files menu
(and the other full screen menus: Preferences, Reports, the AI dialogs) closes (`GameManager_MenuClickFileButton`, the
code after the menu returns, `GameManager_EnableMainMenu`, the re-init of the menu buttons), and make the Move and
Tasks buttons (and the open Tasks panel, if any) redraw there too (e.g. `win_draw_rect` of their windows after the map
has been drawn, or redraw the buttons' pictures). If the map rendering itself overwrites them every time the map redraws
the top rows, they must be redrawn after every map redraw that touches y < 23 at their x range: check, and say which it
is. Do the same for the cycle buttons only if they have the same problem (they do not overlap the map).

## Report
Concisely per part: what you did, where, the choices you made (display box drawing, redraw hook), anything different and
why, language keys, `git diff --cached --stat`. Leave everything staged, not committed.
