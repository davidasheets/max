# Batch B: eliminate a nearly dead team (item 11), engineer 2x2 square build (item 7)

Written 2026-11-03 by the coordinating session. Decisions from David (2026-11-03) for item 11: it is a game option
kept in the save file; computer teams can always be eliminated, human teams only when a second option is on
(default off).

## Ground rules (from DEV-NOTES.md)
- Repo `/home/claude/src/max`, branch `feature/eight-teams`. Implement, build, run the unit tests, report.
  Do NOT commit, push or run the game. Never stage or touch `cmake/versions.cmake`.
- Line endings: check every file with `git ls-files --eol <file>` before editing. LF files (e.g. saveload.cpp,
  aisettingsmenu.cpp/.hpp, settings.cpp, aitargeting.cpp, src/CMakeLists.txt): normal Edit tool. CRLF files
  (game_manager.cpp, buildmenu.cpp, gameconfigmenu.cpp, units_manager.cpp, menu.cpp, ...): ONLY
  `python3 -c "import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path, [(old, new)])"`
  (patterns with `\n`, each `old` must match exactly once).
- New source files: add them to `src/CMakeLists.txt` (LF is fine for new files).
- `assets/language.json` and `assets/help.json` are TAB indented: edit with Python `open(p, newline='')`, keep tabs and
  line endings. Next free language keys: **d79d .. d7ac** (verified unused). Use them in order.
- README.md has mixed line endings: edit in binary mode in Python; keep the line endings of the lines you touch.
- Build: `cmake --build build/linux-x64-debug -j2 2>&1 | grep -E "error|warning"` (2 cores, use a long timeout).
  Allowed pre-existing warnings: `-Wformat-overflow` in game_manager.cpp (2), `-Wformat-truncation` in
  reportstats.cpp. Nothing new. Tests: `build/linux-x64-debug/test/max_tests` (48 pass). Run the tests on the FINAL
  code (after clang-format).
- Before reporting: `git add`, `git clang-format -- <changed .cpp/.hpp>`, `git add` again, then
  `git ls-files --eol <each changed CRLF file>` must still say `i/crlf`; fix if clang-format converted it.

## Item 11: eliminate a nearly dead team

### Rule
Settings (section OPTIONS in settings.cpp's table, read when a new custom/hot seat game starts):
- `eliminate_units`: 0 = off (default), 1..10.
- `eliminate_turns`: 1..10, default 2.
- `eliminate_humans`: 0 (default) / 1.

Once per game turn, at the end of the turn: in `GameManager_TeamTurnFinish` (game_manager.cpp ~596) right before
`menu_check_end_game_conditions(...)`, call a new `Elimination_EndTurn()`. For every team that is in play (team_type
PLAYER or COMPUTER; never REMOTE, NONE, ELIMINATED, never the aliens):
- "real buildings" = units of the team in `UnitsManager_StationaryUnits` EXCEPT ground covers (anything also in
  `UnitsManager_GroundCoverUnits`, or of type ROAD, BRIDGE, WTRPLTFM, CNCT_4W, LRGSLAB, SMLSLAB, or with flags
  GROUND_COVER / CONNECTOR_UNIT), land/sea mines (LANDMINE, SEAMINE), and turrets/radar (GUNTURRT, ANTIAIR, ARTYTRRT,
  ANTIMSSL, RADAR — check the exact ResourceID names in enums/resource ids) which count as units instead.
- units = team units in `UnitsManager_MobileLandSeaUnits` + `UnitsManager_MobileAirUnits` + the turrets/radar above.
  Units being built (still inside a factory build) do not exist as units yet; units stored inside transports/
  factories count.
- builders = CONSTRCT or ENGINEER among them.
- If real buildings == 0 and builders == 0 and units <= `eliminate_units`: counter[team]++; else counter[team] = 0.
- When counter[team] >= `eliminate_turns` and the team may be eliminated (computer, or human with eliminate_humans):
  eliminate it (below). Log every turn a counter is > 0:
  `Elimination: team %i has %i units and no buildings or builders, turn %i of %i.` and on elimination
  `Elimination: team %i eliminated.` (0-based team numbers like the other logs).
- Entirely off when `eliminate_units` == 0, in network games (`Remote_IsNetworkGame`), and in campaign / scenario
  / training games (only custom and hot seat games: use the same test the AI targeting uses, `Ai_IsCustomGameSetup()`,
  at game start to decide whether the settings apply; otherwise the rule is off).

### Eliminating a team
- Destroy every unit of the team in all unit lists (mobile land/sea, air, stationary, ground covers incl. mines).
  Prefer the normal destruction path with explosion and rubble that a unit killed in combat gets. Find how a unit
  with 0 hits is blown up (UnitsManager_StartExplosion / ORDER_EXPLODE path in units_manager.cpp) and whether it can
  safely run for many units at the end of a turn (orders processed before the turn advances, see
  `Access_AreTaskEventsPending`/`GameManager_ProgressTurn`). If that is not safe, use
  `UnitsManager_DestroyUnit(unit)` for each unit (iterate over a copy of the list) and say so in the report.
- Computer team: set `UnitsManager_TeamInfo[team].team_type = TEAM_TYPE_ELIMINATED` and
  `ResourceManager_GetSettings()->SetNumericValue(menu_team_player_setting[team], TEAM_TYPE_ELIMINATED)` (same as
  menu.cpp ~657). Its turns are then skipped (game_manager.cpp ~2536).
- Human team (only with eliminate_humans): destroy its units and let the existing defeat path in
  `menu_check_end_game_conditions` (called right after) handle it. Find the win/loss script used by custom games
  (WinLossHandler / mission winloss_conditions) and confirm a team without units is VICTORY_STATE_LOST; if not, set
  the human team eliminated the same way as a computer team. Report what you found.
- Show `MessageManager_DrawMessage` (MESSAGE_BOX_WARNING, modeless) with a new string, e.g. d79d =
  `"%s team was eliminated: too few units for %i turns."` filled with `menu_get_team_color_name(team)`.

### State and saves
- New files `src/elimination.cpp/.hpp` (LF): config {units, turns, humans}, `int32_t counters[PLAYER_TEAM_MAX]`,
  `Elimination_Init()` (new game: read the settings if custom/hot seat and not network, else off; counters 0),
  `Elimination_EndTurn()`, `std::string Elimination_SaveState()`, `bool Elimination_LoadState(const std::string&)`,
  `Elimination_InitOff()`.
- Call `Elimination_Init()` where a new game initialises (next to `AiTargeting_Init()` in `Ai_Init()` in ai.cpp, or
  wherever is the right place for new games only; loading must not reset it after LoadState — check the order).
- saveload.cpp extensions JSON: `extensions["elimination"] = {"units":..,"turns":..,"humans":..,"counters":[9]}`.
  In `SaveLoad_LoadExtensions`, missing key / no extensions block / damaged -> `Elimination_InitOff()` (old saves keep
  playing without the rule).

### UI: Options Menu (gameconfigmenu.cpp, CRLF)
- The bottom row has free space between the AI weights button (`MNUBTN2U` at 140,438, ~105 px wide) and Cancel
  (starts at ~355). Add an `Elimination` button with the same image (MNUBTN2U/MNUBTN2D) at about (248, 438) so it
  ends before x 353 (check the image width from the button; if it does not fit, report and propose another place —
  do not overlap Cancel). Only shown where the AI targeting controls are shown (custom and hot seat games).
  Caption key d79e = `Elimination`.
- The button opens a dialog built on the generic AI settings dialog (`AiSettingsMenu` in aisettingsmenu.cpp; see how
  `AiStrategyMenu_Edit` builds a simple `AiSettingsModel`). New model `EliminationModel` with 3 rows:
  - d79f `Eliminate at units`: choice/number 0..10, text `Off` (d7a0) for 0, else the number.
    Description d7a1: `A team with no buildings and no constructors or engineers that has at most this many units
    (turrets count as units) for the turns below is eliminated. Roads, connectors and platforms do not count.`
  - d7a2 `For turns`: 1..10. Description d7a3: `How many turns in a row the team has to stay that weak.`
  - d7a4 `Human players too`: choice No/Yes (use existing No/Yes strings if there are any, otherwise d7a5/d7a6).
    Description d7a7: `Off: only computer players are eliminated this way.`
  - Defaults button restores 0 / 2 / No. Title d7a8 `Elimination`. Keep descriptions short (they wrap in a fixed
    box; compare with the AI targeting descriptions).
  Public function in aisettingsmenu.hpp, e.g. `void EliminationMenu_Edit();` that reads and writes the three
  settings. The values are stored into the game at start (Elimination_Init) so a saved game keeps them.
- Keyboard focus / button IDs: follow how ai_weights_button is registered (pvalue/rvalue numbering) and handle its
  click next to the ai_weights_button handler (~line 677).
- help.json `OPTIONS_SETUP`: add a hot spot for the new button with an en-US text (look at how the AI weights button
  hot spot was added, if any; otherwise add one for both).

### README
Short section "Eliminating nearly dead teams" (near the AI targeting/economy sections or the Options Menu text):
rule, the three settings with defaults, saved with the game, off in network and campaign games, human players only
with the option.

## Item 7: engineer 2x2 square build

### Build menu (buildmenu.cpp, CRLF)
- `MobileBuildMenu` for ENGINEER: the Path button (`BLDPTH_U/D`, 63x23, at 347,427) moves left to (312,427) and a new
  `Square` button with the same images goes to (379,427) (4 px gap; must end before x 470 and not overlap the rate
  buttons at x 292..~350 y <= 418 — 427 is below them). Caption d7a9 `Square`. Button value 1107 like Path's 1106
  (press/release handling, sound, event flag `event_click_square_build`).
- `BuildMenu_StartBuild` gets a build mode instead of `bool path_build`: NORMAL, PATH, SQUARE. Square: same as path
  but the tape is `LRGTAPE` (2x2) and a flag tells the site selection it is a square, e.g. a file-static in
  game_manager.cpp set through a small function `GameManager_SetSquareBuild(bool)` declared in game_manager.hpp
  (cleared when the site selection ends or is cancelled — find where the SELECT_SITE state is left, e.g. ~3659 where
  the tape is destroyed, and in GameManager_PathBuild).
- `BuildMenu_LastBuilds` remembers the mode too; `BuildMenu_RepeatLastBuild` (key C) starts the same mode, so a
  repeated path or square enters the site selection again.

### Site selection (game_manager.cpp, the ORDER_STATE_SELECT_SITE branch of the builder cursor function ~6250)
- Square mode for an ENGINEER: anchor the 2x2 so it contains the engineer's tile, picked by the mouse grid position:
  ulx = mouse x >= engineer x ? engineer x : engineer x - 1 (same for y) — this is the computation the non-engineer
  branch already does for 2x2 buildings; reuse it.
- All four tiles must be valid for the selected build type for this team, judged the way a single path tile is
  judged today (find what `UnitsManager_MoveUnitAndParent` checks for the engineer's SMLTAPE and apply that check to
  each tile; the engineer's own tile is valid as at the start of any engineer build). Tiles outside the map are
  invalid. Valid -> move the LRGTAPE there and return CURSOR_MAP2; invalid -> CURSOR_UNIT_NO_GO (a red outline is not
  needed).
- A tile that already has the same item (e.g. a road on a road square) stays valid; it is handled the way a path
  build handles such a tile today. Report what that is.

### Starting the square (GameManager_PathBuild)
- In square mode, from the tape's upper-left corner (tx,ty) and the engineer (ex,ey): dx = tx == ex ? +1 : -1,
  dy = ty == ey ? +1 : -1. Order: engineer tile E, then A = (ex+dx, ey), B = (ex+dx, ey+dy), C = (ex, ey+dy); every
  step is adjacent. `unit->move_to_grid_x/y` = C; `unit->path = new GroundPath(C.x, C.y)` and append the three steps
  with `AppendLinearSteps(dx,0)`, `AppendLinearSteps(0,dy)`, `AppendLinearSteps(-dx,0)` (check AppendLinearSteps
  appends to the existing steps; if not, add the steps another way). Then the same network packet
  (Remote_SendNetPacket_38 after setting the path), `UnitsManager_StartBuild`, auto select next — exactly like the
  path. The trapped-builder warning at the top of GameManager_PathBuild uses the tape position as the end: in square
  mode pass C.
- Saving/loading and the network keep working because the square is an ordinary path (verify the path is saved with
  the unit and packet 38 sends the steps; report).

### Help and README
- help.json `CONSTRUCTOR_BUILD_SETUP`: update `PATH_BUTTON` coordinates to the new place (312,427,375,450) and add
  `SQUARE_BUTTON` (379,427,442,450) with an en-US text: `Clicking "Square" builds the selected unit on a 2x2 square
  that includes the engineer's square, one square after the other, starting under the engineer. Move the mouse to
  choose which of the four squares.`
- README: a short paragraph where engineer/path features or the repeat build key (C) are described.

## Report
Concise, per item: what changed, deviations from this plan and why, the findings asked for (elimination destruction
path, custom-game loss rule, Elimination_Init order vs loading, Elimination button fit, path tile with existing item,
path saved/sent), build warnings (none new), test result on the final code, then `git diff --cached --stat`. Leave
everything staged, nothing committed.
