# Batch: bugs 131, 135, 137, 138, 154, 155, 158, 159 and feature 140

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`; check `git ls-files --eol` before editing; JSON edited keeping its exact formatting
(language.json round-trips with `json.dumps(d, indent='\t', ensure_ascii=False) + '\n'`); README in binary mode (CRLF);
`git add`, `git clang-format`, `git add`; undo reflows in code you did not touch). Builds: `build/linux-x64-debug`
(tests `build/linux-x64-debug/test/max_tests`) and `build/linux-x64-relwithdebinfo`; start long builds with
`setsid nohup cmake --build ... > log 2>&1 &` and poll. Do NOT commit, push, or touch cmake/versions.cmake. New language
keys (only if needed): next free after the last used de/e key, in ALL SIX languages. These are fixes of our own code
(items 42, 54, 52/34, 43/50, 65, 101): changes.md describes only the final state, so a fix of our own bug needs no
changes.md line unless the described behaviour changes (140 does: one line in the Follow entry). Computer players are
not affected (AI_VERSION stays 21).

GUI harness (you may run it for these bugs): `/home/claude/run` — `./tomenu.sh`, `./load.sh N [secs]` (slot N of
`/home/claude/run/home/max-port/saveN.dta`), `./shot.sh NAME [x,y ...|key:K]` (game coords 640x480, screenshot
NAME.png), `./cmd.sh "[TEST COMMAND]" [x,y]` (debug build: `[SELECT id]`, `[LOG]`, `[GOTO x y]`, `[HELP]`). Start with
`./start.sh` (debug binary by default). David's bug report saves are already in the harness slots (map
RANDOM_GREEN_70386 is installed): slot 3 = report 009 (turn 170), slot 5 = report 004, slot 6 = report 005, slot 8 =
report 007, slot 9 = report 011. Originals: `/mnt/user-data/uploads/max-port-dev/bugreports/NNN/` (game.dta,
screen.bmp, stdout.txt). Shift+click with xdotool needs `xdotool keydown Shift_L` before mousedown (see below).

The causes below come from the triage (Opus). Confirm each in the code or the harness before fixing; if a cause is
wrong, find the real one and say so in the report.

## A. Map overlays leave stale pixels (137, 158, 159, rally line)

Cause (reproduced on slot 3): `GameManager_RenderAutoAreaIndicator`, `GameManager_RenderFollowIndicator` and
`GameManager_RenderRallyIndicator` (src/game_manager.cpp, called after `DrawMap_RenderMapTiles` in the render loop
~line 2078) draw into the map window buffer and then call `GameManager_AddDrawBounds` with the bounds of what they
just drew. The tiles under the PREVIOUS drawing are never rendered again, so when the shape moves (follow line while
the leader drives, work-area preview following the mouse, rally line) the old lines stay. Reproduction: slot 3,
`[SELECT 5866]`, click the surveyor (popup), Auto off, open the popup again, hold Shift and click Auto
(`xdotool keydown Shift_L; mousedown 1; mouseup 1; keyup Shift_L`), click a first corner, move the mouse over the map:
every rectangle of the preview stays drawn (see David's report 009 screen.bmp: the "wrong" area drawing).
Compare the multi-select rectangle (~line 2001): it adds the union of the old and new bounds BEFORE the tiles are
rendered.

Fix: each of the three indicators remembers the map bounds it drew last frame (or none); before
`DrawMap_RenderMapTiles` (where the multi-select does it) the union of last frame's bounds and this frame's bounds is
added as dirty, so the tiles under the old drawing are rendered again; when an indicator stops drawing (deselect,
Auto off, follow ended, rally cleared) its last bounds are made dirty once. Make sure a frame is rendered when only
the shape changed (e.g. the mouse moved to another square while picking an area, the leader moved one step):
`GameManager_RenderFlag1`/`GameManager_RenderEnable` as the multi-select does. One shared helper for the three
indicators is welcome.

158 crash: in `GameManager_RenderAutoAreaIndicator` the horizontal lines are drawn from `map_ulx2 = max(map_ulx, 0)` to
`map_lrx2 = min(map_lrx, MapWidth - 1)` whenever the line's y is inside the window, without checking that the
rectangle overlaps the window horizontally: an area entirely left or right of the view gives `map_lrx2 < 0` or
`map_ulx2 >= MapWidth`, and `draw_line` (no clipping) writes outside the row or before the buffer (the same for the
vertical lines with y). Memory corruption, later crashes (David had a crash in the renderer on that game). Fix: draw
only the parts that intersect the window (skip a line whose clipped span is empty), as `GameManager_RenderMapLine`
clips. Check the multi-select and the rally square code for the same mistake.

159: the work area is drawn while the unit is selected even with every auto mode off. Draw it only while the unit is
in an auto mode that uses the area (auto survey, bulldozer, repair, upgrade, supply, scout) or while its corners are
being picked. Keep the stored area (Auto on again uses it; Shift+Auto still removes it). When Auto is switched off the
drawing goes away at once (part A's "stopped drawing" dirty bounds).

## B. Follow (138, feature 140)

138: a follower sometimes waits for the Move button or End Turn instead of following at once. `TaskFollow::Execute`
(src/taskfollow.cpp) only plans when the follower is in ORDER_AWAIT / EXECUTING_ORDER. Likely cause: the follower's
own move was cut short (its path blocked, e.g. by the leader stepping into it, or it ran out of the path's first leg)
and it is left in ORDER_MOVE with a path, which the top bar Move button resumes (item 43), so it never re-plans. A
second possible cause: `OrderMove` refuses the same move from the same square twice in a turn (`last_move_*`), which
blocks a legitimate retry after the leader moved. Reproduce (any save with two own land units: start Follow, drive the
leader by hand in short hops, including hops that cross the follower's path and a hop that makes the leader block the
follower's route); fix so that a follower with moves left always reacts to its leader's new position at once: a
follower stuck in a cut-short move re-plans when its leader's square changed; the same-move guard only refuses a move
if the leader has not moved since. Do not make followers re-plan every frame (keep the idle delay when nothing
changed).

140 (feature, David's list no. 11): followers avoid ending their move on a square that blocks the leader's path next
turn. Practical rule: when choosing among candidate squares, skip (or put last) squares that lie on the leader's
current path (`unit->path` of the leader, if it has a ground path) and the square directly in front of the leader in
its current facing direction; if only such squares are left, keep today's choice. No new switch (it is part of Follow;
the Follow switch turns it all off). One line in changes.md's Follow entry.

137 is part A (the follow line). Check bug reports 011/012 (slot 9: surveyor 5824 follows a unit) after the fix.

## C. Repair-unit upgrades (154, 155)

155 (reports 004/005; slot 6: auto-upgrade repair unit 857 with cargo 10/30 between two units to upgrade at shown
132,024 and 134,027): `TaskAutoRepair` (src/taskautorepair.cpp) ping-pongs. Cause: `PickJob` drives to the nearest
upgrade target even when the cargo cannot pay its upgrade cost; on arrival `OrderJob` fails, `PickJob` marks
`material_needed` for the adjacent unit, then drives to the next candidate (returns true), so `Refill()` is never
reached; at the second unit the same happens back. Fix: an upgrade candidate whose cost the cargo cannot pay is not a
drive target: `PickJob` sets `material_needed` for it and moves on to repair jobs it can pay; if there is no job it
can pay, `Execute` refills first (drive to the complex) and comes back. If no complex has the material, it idles
(no driving back and forth). Same check for repair jobs with storage 0 (already refilled at the start). Verify on slot 6
over two or three turns ([LOG] the unit each turn, end the turn with the End Turn button; computer turns take a while).

154: after a repair unit upgrades a unit, the "upgradeable" mark stays until the unit is selected. `UnitInfo::UpgradeInt`
calls `DrawMap_InvalidateUpgradeMarkers()`, but the redraw in `DrawMap_UpdateOffBuildingMarkers` (src/drawmap.cpp
~1160-1235) seems to redraw only units that still have a hatch, so the upgraded unit's tile is not drawn again. Find
the real path; fix by making the upgraded unit's map area dirty (e.g. `DrawMap_GetUnitMapBounds` +
`GameManager_AddDrawBounds`, or `unit->RefreshScreen()`), or by redrawing every unit whose marker state changed. Check
both the manual Upgrade popup action of a repair unit and auto upgrade.

## D. Screens (131, 135)

135 (crash, three crash files on David's PC): Rules dialog with "Original game" ticked. Resolved from David's
crash dumps: `RulesModel::GetDescription` (src/aisettingsmenu.cpp ~1648) calls `GetRowData(row)` for every row,
including the page selector row (`IsPageRow(row)`), whose index is outside the page's rows: an out-of-bounds read.
Fix: page row first (as the base class does), then the Original-game text. Check the other `RulesModel` overrides
(and the other models) for `GetRowData` on the page row. Verify in the harness: tick Original game, open Rules, move
the mouse over every row including the page row, change pages.

131: the Move and Tasks top bar buttons (items 43, 50, src/game_manager.cpp `GameManager_RedrawTopBarButtons` and the
creation of the buttons) show on the start site screen (GAME_STATE_7_SITE_SELECT), cut off at the bottom. They should
not be shown (nor clickable) while the player picks the start site; they appear once the game starts. Check hot seat
(each player picks) and a loaded game.

## Check

Tests pass, no warnings in both builds. Harness screenshots for: area preview while picking (no stale rectangles),
area hidden after Auto off, follow line while the leader moves, Rules + Original game (no crash), start site screen
without the buttons, slot 6 repair unit refilling instead of ping-ponging, the upgrade mark gone right after an
upgrade. Restore any harness settings you changed (backup `/home/claude/run/home/max-port/settings.json` first).

## Report

Per item: the cause you confirmed (or the real one), the fix (files, functions), how you tested it (screenshots by
name), anything left open. `git diff --cached --stat`. Leave everything staged, not committed.
