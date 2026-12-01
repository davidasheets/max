# Batch: item 165, auto units attack history

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`; check `git ls-files --eol` before editing; language.json round-trips with
`json.dumps(d, indent='\t', ensure_ascii=False) + '\n'` (the top level is a dict with "$schema", "author", ...: find the
key where it is, recursively); README in binary mode (CRLF); `git add`, `git clang-format`, `git add`, never let
clang-format change JSON files; undo reflows and include re-sorting in code you did not touch). Builds:
`build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and `build/linux-x64-relwithdebinfo`; long
builds with `setsid nohup cmake --build ... > log 2>&1 &` and poll. Do NOT commit, push, or touch cmake/versions.cmake.
New language keys: next free after the last used key (def9 is the last used; check that the next ones are free), in
ALL SIX languages. Docs: README (settings rows, the "Auto units and enemy fire" section, the test/cheat command list),
help.json where the Rules dialog help lists pages/rows, changes.md (final state), docs/WHATS-NEW.md.
**Menu rule (David):** when a page gets too many rows, move or split, looking across the pages for the most logical
layout; say what you did.
Computer players are not affected (only teams of human players keep a history): AI_VERSION stays 23; check one autoplay
game (no human team) gives identical records.

GUI harness: `/home/claude/run` (`./tomenu.sh`, `./load.sh N`, `./shot.sh NAME [x,y|key:K ...]`, `./cmd.sh "[CMD]"`;
Shift-click needs `xdotool keydown Shift_L`). Back up `/home/claude/run/home/max-port/settings.json` and every
`home/max-port/save*` file first, put them back at the end.

## What David wants (2026-12-01)
"A new toggle "Auto units attack history", requires auto units avoid fire. When set on, the player keeps a history of
where all units were attacked for the set number of turns (minimum 2, maximum 100). Where those attacks occurred, auto
units avoid that area (if it can tell the range of who attacked it, that whole range, otherwise within a 5x5 square)
until the set number of turns makes them forget that attack. If that area is revealed again and no units are there or
in range, the attack history is also cleared without waiting for the timeout. Provide a debug command [autohis] that
displays in a highlighted color all the auto areas being avoided, to debug potential issues."

## What exists (read these)
- src/autounits.cpp/.hpp (item 51 "Auto units avoid fire", `auto_units_avoid_danger`, PREFERENCES, shown on Rules >
  Automation): `AutoUnits_AvoidsDanger`, `AutoUnits_IsSquareDangerous` (target choice of every auto task: survey,
  bulldozer, repair, upgrade, supply, scout), `AutoUnits_GetPathCautionLevel` / `AutoUnits_GetCautionLevel` (paths and
  TransporterMaps: caution > 0 makes `AccessMap::ApplyCautionLevel` call `AccessMap::ProcessDangers` for player teams,
  src/accessmap.cpp, which zeroes the squares in range of visible armed enemies), `AutoUnits_LeaveDanger`.
- src/enemyrange.cpp: what "a known enemy can fire at a square" means (visible, armed, not disabled, valid target type,
  within range).
- The hit: `UnitInfo::AttackUnit` (src/unitinfo.cpp ~1630) calls `GameManager_RecordAttackMarkers(this, enemy, ...)`
  (item 114, src/game_manager.cpp ~2006, src/attackmarkers.cpp: the attacker counts as known when
  `attacker->IsVisibleToTeam(target->team)`; turn starts: `AttackMarkers_Teams[team].StartTurn()` ~12633).
- Squares in view of a team: `UnitsManager_TeamInfo[team].heat_map->IsVisible(x, y)` (src/heatmap.hpp).
- Save extension blocks: `auto_areas` in src/saveload.cpp (~736 load, ~1253 save) is the pattern.
- The Rules dialog pages: src/aisettingsmenu.cpp `MakePages()` (~1800-1870). A page shows at most 8 rows plus the Page
  row; Automation (de00) already has 8.
- Drawing an overlay on the map with clipping and dirty bounds: the work area of item 54/158/159
  (`GameManager_RenderAutoAreaIndicator`, `GameManager_GetAutoAreaBounds`, `GameManager_UpdateOverlayBounds`,
  src/game_manager.cpp ~1476-1600, ~1882, ~2447).
- Commands typed on the map: cheat codes `GameManager_ProcessCheatCodes` (all builds) and test commands
  src/debugcommands.cpp (debug builds only, `DebugCommands_Process`, called first at ~7755).

## Build
1. **Settings** (PREFERENCES, like `auto_units_avoid_danger`; they change only the player's own auto units):
   - `auto_units_attack_history` switch, default 0, "Auto units attack history", needs `auto_units_avoid_danger`; its
     row carries a color button for the drawing of item 5 (`color_attack_history`, default a strong highlight that is
     not yellow (the work area) nor the attack marker color: e.g. COLOR_RED or magenta; say which; follow how
     `auto_area_draw` / `OVERLAY_COLOR_AUTO_AREA` do it).
   - `auto_units_attack_history_turns` number 2-100, default 10, "Attack history turns", needs
     `auto_units_attack_history`.
   - The Original game setting turns both off like the other auto rules (see how `auto_units_avoid_danger` reads off
     there, README ~1004).
   - **Pages (menu rule):** Automation is full. Split it: "Automation" keeps the auto modes (Auto bulldozers, Auto
     repair, Auto supply, Auto scouting, Coordinated surveyors, Surveyor coverage) and a new page "Auto safety" (or a
     better name; new language key) gets Auto units avoid fire, Auto abandon action, Auto units attack history, Attack
     history turns, right after Automation. If you find a more logical layout across the pages, use it and say why.
2. **A pure module** src/attackhistory.cpp/.hpp (unit tested, test/attackhistory.cpp), per team (human teams only):
   - An entry: the area (known attacker: a circle of the attacker's attack range at the time around the attacker's
     square, the same shape as `AccessMap::ProcessSurface` (dx^2 + dy^2 <= r^2); unknown attacker: a 5x5 square centred
     on the square of the unit that was hit), the key square (attacker's square / hit square), the attacker's unit type
     when known (for the target type filter of item 3), the attacker id when known, the turn it was recorded or last
     refreshed, and the reveal state of item 4.
   - Record: from `UnitInfo::AttackUnit` (next to `GameManager_RecordAttackMarkers`), when the target's team is
     TEAM_TYPE_PLAYER, the attacker's team differs and the rule is on (record nothing when off; switching it off drops
     every history). Known = `attacker->IsVisibleToTeam(target team)` at the hit, and the attacker is not a mine (a
     land or sea mine counts as unknown: the 5x5 around the hit, other mines may lie next to it). Merge: a hit by the
     same known attacker from the same square refreshes its entry; an unknown hit whose 5x5 overlaps an unknown entry's
     key square refreshes it (or grows it only to cover both, keep it simple and say); at most 128 entries per team,
     the oldest go. Area damage (`ATTRIB_ATTACK_RADIUS`) hitting several units makes one entry per attacker, not per
     unit.
   - Expire: at the start of the team's turn (where the attack markers do `StartTurn`) entries recorded more than
     `auto_units_attack_history_turns` turns ago go (recorded on turn T, gone at the start of turn T + N; check the turn
     counter semantics in simultaneous and turn based games and say what N = 2 means in practice).
   - **Cleared when revealed (item 4).**
3. **Avoiding** (only for units for which `AutoUnits_AvoidsDanger(unit)` is true and the rule is on):
   - `AutoUnits_IsSquareDangerous(unit, square)` is also true when the square lies in an entry's area (for a building
     target, any of its squares, as the function does now), unless the entry's known attacker type cannot target the
     unit's type (`Access_IsValidAttackTargetType`); unknown entries apply to every unit.
   - Paths and TransporterMaps: `AccessMap::ProcessDangers` (or the caution path for player teams) also zeroes the
     entries' areas for that unit, **except** an entry whose area contains the unit's own square (else a unit standing in
     an old area could never get out: it may drive out of or through the one it stands in, as `AutoUnits_GetPathCautionLevel`
     already does for real fire). Make sure the goal square of an order can still be inside an area only when the task
     itself chose it knowingly (it should not: item 3's first point keeps targets out).
   - `AutoUnits_LeaveDanger` stays about real enemy fire only (do not make units run from old areas); say if you think
     otherwise.
   - Measure the cost: path requests with 128 entries should not be noticeably slower (precompute a per-team bitmap of
     unknown areas and one per attacker type class, rebuilt only when the history changes, if needed).
4. **Cleared when the area is seen again without enemies**, checked at the start of the team's turn and whenever the
   team's view changes cheaply enough (e.g. after a unit of the team ends a move step, or once per tick throttled to
   every 250 ms like EnemyRange's cache; choose and say):
   - Known attacker: the key square (where the attacker stood) is in the team's view now, the attacker is not visible
     at a square from which it could fire into the area, and no other visible armed enemy that can target the units
     the entry applies to can fire into the area (centre/key square test is enough; say what you used). Then drop the
     entry. (If the attacker is still visible, the normal avoid fire handles it anyway; the entry may also be dropped
     then: it is redundant. Your choice, say which.)
   - Unknown attacker: the hit unit usually still stands there, so "in view" alone would drop it at once. The entry is
     dropped only when its key square has been **out of the team's view** at some check after the hit and is **in view
     again** now with no visible armed enemy that can fire at the key square ("revealed again").
   - Unit test the decisions as pure functions (inputs: in view, enemy can fire, was out of view).
5. **Debug display `[AUTOHIS]`** (David typed `[autohis]`: accept both cases if the input keeps the case): a toggle,
   available in ALL builds (release builds on David's PC have no test commands): check it before
   `DebugCommands_Process` / the cheat codes; it is not a cheat (shows only the player's own history), not saved, off
   at game start; works in network games too (it only draws). On: every entry of the player's team
   (`GameManager_PlayerTeam`) is drawn on the main map as the outline of its area in `color_attack_history` (the border
   squares' outer edges, or a dashed square outline per area square edge; readable at every zoom), known attacker
   entries also with a small mark on the key square; clipped to the map window (item 158's out-of-buffer lesson) and
   redrawn through the overlay bounds mechanism when the history or the toggle changes. A message box says "Attack
   history display on: N areas" / "off" (language keys). Also log the entries ([LOG]-style SDL_Log lines: team, key
   square, radius or 5x5, known/unknown, turn, reveal state) when it is switched on.
6. **Saves:** extension block `attack_history` (per human team: entries), loaded like `auto_areas`; an older save has
   none (empty history).
7. **Network and hot seat:** say where auto units of human players decide (only on the owner's machine, orders sent as
   normal moves?) and whether the history needs to be identical on every machine; it is recorded from `AttackUnit`,
   which runs everywhere, so per-team histories should match anyway. Hot seat: each human team has its own history and
   the display shows the current player's.

## Check
Tests pass (attackhistory unit tests: area shapes, merge, expiry turn, the reveal decisions, the type filter), no
warnings in both builds, the autoplay identity check (one game without a human team: identical records).
Measure with the helpers test (`tools/aitest/specs/helpers.json`, an autoplay human team with auto units, item 109):
rule off and on (10 turns), same seeds, a few games: auto units lost and the "Auto unit skips a target" / cancelled
move log lines; say the numbers (a small effect or none is fine: the helpers may rarely be shot at).
Harness screenshots: the Rules dialog pages after the split (Automation, Auto safety, rows greyed when their needs are
off), `[AUTOHIS]` on a save where the player's units were attacked (e.g. one of slots 3/5/6/8/9 after an End Turn, or
make an attack with test commands: `[UNIT ...]` an enemy tank next to a player surveyor, End Turn), the drawing at two
zoom levels, a save/load keeping the history.

## Report
What changed and where, settings keys and rows and the page split, the area/merge/expiry/reveal choices made, how the
display looks, network/hot seat findings, the timings and helper numbers, language keys, screenshot names, anything left
open, `git diff --cached --stat`. Leave everything staged, not committed.
