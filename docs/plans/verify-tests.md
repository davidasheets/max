# Verification tests for the features not yet seen in a game

Written 2026-11-08 by the coordinating session. Goal: check every feature that was built but never seen working,
with a handful of test games instead of long play. A Sonnet session runs it and reports. Nothing here is committed
except, at the end, the report file `docs/plans/verify-results.md` (the coordinating session commits it).

## Ground rules

- Repo `/home/claude/src/max`, branch `feature/eight-teams`. Do NOT commit, push, or touch `cmake/versions.cmake`.
  The test hook of step 0 is applied to the working tree only and removed again at the end
  (`git stash`/`git checkout` of exactly those files; `git status` must show only `cmake/versions.cmake` afterwards).
- Build: `cmake --build build/linux-x64-debug -j2` runs long (2 cores, debug). Run it in the background
  (`nohup ... > <scratchpad>/build.out 2>&1 &`) and poll; any command that runs longer than ~9 minutes is killed.
  After a header change, check that every file including that header was rebuilt (stale objects crashed a test once).
- Harness: `/home/claude/run`. Scripts:
  - `./tomenu.sh` starts one game on display `:99` and waits for the main menu; `./start.sh` only starts it.
  - `./shot.sh NAME [x,y | key:KEY ...]` clicks in game coordinates (640x480, offset +80+60 on the Xvfb screen),
    then saves `/home/claude/run/NAME.png`.
  - `./startn.sh N` starts instance N (1-8) on display `:9N`, home `homes/hN` (instance 1 uses `home`);
    `./shotn.sh N NAME [x,y | key:KEY | type:TEXT ...]` is `shot.sh` for instance N.
  - Clicks need a slow press: always use the scripts (mousedown, 0.15 s, mouseup); a quick `xdotool click` is lost on
    the map. A click right after a screen opens can be lost, so take a screenshot and repeat it if nothing happened.
  - Game log: `<home>/max-port/stdout.txt` (`home` or `homes/hN`). Game data: `/home/claude/run/data` (MAX.RES etc.),
    assets the game reads (language.json, help.json): `/home/claude/run/max-port/` — copy them from `assets/` first.
  - Look at every screenshot you base a result on (Read tool). Crop and scale small details with ImageMagick
    (`convert in.png +repage -crop WxH+X+Y +repage -scale 300% out.png`).
  - Useful positions (game coordinates): Files 40,12; Preferences 110,12; End Turn 420,12; Reports 75,261;
    Chat 124,261; in Preferences: More... 535,423; in More Preferences (in a game): Rules... 335,330, AI... 445,330,
    Actions... ~400,295, Toggles... ~510,295 (check with a screenshot); main menu: New Game 485,188, Load Game
    485,223, Multiplayer 485,258; multiplayer: Host 485,188, Join 485,223, then click the host line ~460,38.
  - The map window is 448x448 pixels at 180,18. The status bar at the bottom shows the 1-based coordinates of the unit
    under the mouse; use the `view` and `select` test commands below instead of hunting for squares.
- Report: `docs/plans/verify-results.md` (LF): one table row per test id: PASS / FAIL / NOT RUN, what was seen
  (screenshot names, log lines), for FAIL the steps to reproduce. Keep the screenshots in
  `/home/claude/run/verify/` (create it). Do not fix product code; if something fails, describe it.

## Step 0: the test command hook (test-only, never committed)

Add `src/testcommands.cpp/.hpp` (LF, add to `src/CMakeLists.txt`) and one call in `GameManager_ProgressTurn()`
(game_manager.cpp ~2705, CRLF file: edit with `crlfedit` as in DEV-NOTES.md): `TestCommands_Process();` at the start.
Mark every added line or block with `TESTONLY`.

`TestCommands_Process()`: when the environment variable `MAX_TEST_COMMANDS` names a file that exists, read all of its
lines, delete the file, and run them in order on the main thread; write `TEST: <line> -> ok|error <reason>` to the log
(`SDL_Log`) for each. Squares are 0-based map coordinates. Commands:

| command | effect |
|---|---|
| `deploy TYPE TEAM X Y` | `UnitsManager_DeployUnit(ResourceManager_GetResourceID(TYPE), TEAM, nullptr, X, Y, 0)`; TYPE is a resource name such as `AIRTRANS`, `SEATRANS`, `ENGINEER`, `BULLDOZR`, `GREENHSE`, `ADUMP`, `TANK` |
| `view X Y` | `GameManager_UpdateMainMapView(MAP_VIEW_CENTER, X, Y)` |
| `select X Y` | select the player's unit on the square (`Access_GetTeamUnit(X, Y, GameManager_PlayerTeam, SELECTABLE)`, then the same call the map click uses, `GameManager_UnitSelect` - make it reachable) |
| `gold TEAM N` | `UnitsManager_TeamInfo[TEAM].team_units->SetGold(N)` |
| `upgrade TEAM TYPE ATTR` | raise ATTR (0 attack ... 6 scan, the RESEARCH_TOPIC numbers) of the team's current values of TYPE by one step, as `AiPlayer::UpgradeUnitType()` does (copy, `UpdateVersion`, `MarkAsNotInUse`, `AddAttribute`, `SetCurrentUnitValues`) - existing units of TYPE become upgradable |
| `storage X Y N` | set `storage` of the player's unit on the square to N (fill a bulldozer, a truck) |
| `setting KEY N` | `ResourceManager_GetSettings()->SetNumericValue(KEY, N)` |
| `rule NAME 0/1` | the game-state setters `RepairUpgrade_SetOn`, `BuilderSupply_SetOn`, `BulldozerFix_SetOn`, `TransportBuilders_SetOn` for NAME `repair_upgrades`, `supply_busy_builders`, `bulldozer_pile_fix`, `transport_builders` |
| `units X0 Y0 X1 Y1` | log every unit in the rectangle (all lists: mobile land/sea, air, stationary, ground cover): id, team, type name, grid, order, order state, storage, hits, parent type |
| `voice TEAM LINE` | `TeamVoices_Play(TEAM, LINE)` (LINE 0-3) |

Build, start one game with `MAX_TEST_COMMANDS=/home/claude/run/cmd.txt` exported (add it to `start.sh`/`startn.sh`
in the harness copy, as `MAX_TEST_COMMANDS=/home/claude/run/cmdN.txt` per instance), load save 2 and check that
`units 30 230 40 240` writes lines to the log. All tests below write their commands with
`printf '...\n' > /home/claude/run/cmd.txt`, wait 1-2 s and check the `TEST:` lines.

## Test games

- **G1 - save 2** (custom game, LARGE_GREEN, turn 77, player team 1 with a big base, 6 computer teams). Load:
  `./tomenu.sh; ./shot.sh ld 485,223 130,165 565,457` (Load Game, slot 2, Load). Most single-player tests run here.
  Reload it before each test group so the groups do not depend on each other.
- **G2 - new custom game on Snowcrab** (water). New Game > Custom Game (485,188 then 485,258), Options Done, pick
  Snowcrab on the planet screen, choose-player screen: team 1 human, teams 2 and 5 computer, the rest none; buy the
  default units; land on the big northern island. Used for the sea transport and for the choose-player screen.
- **G3 - network, turn based, 3 instances**: host team 1, clients on teams 5 and 8 (`startn.sh 1/2/3`; host:
  Multiplayer > Host; clients: Multiplayer > Join, click the host line; clients go to the Teams 5-8 page (565,352)
  and take jars 5 (103,195) and 8 (235,312); Ready 565,457; host Start 565,457; buy, land with slow clicks on land).
- **G4 - network, simultaneous moves, 2 instances** (host team 1, client team 6): the lobby takes the play mode from
  the host's settings: set `"play_mode": 1` in the host's `settings.json` before starting (or choose it in the
  lobby's Options), and check that the lobby text says Simultaneous Moves.

## Tests

### Single player (G1 unless noted)

| id | feature | steps | pass when |
|---|---|---|---|
| S1 | upgrade arrows (5/6) | More Preferences: Upgradeable Buildings and Units on. `upgrade 0 GUNTURRT 0` and `upgrade 0 TANK 0` (or any type the player has: `units` around the base), `view` there | small green arrow with a black outline at the upper right of every gun turret / tank of team 1; none on units inside a depot; after zooming out until squares are < 16 px, no arrows |
| S2 | upgrade cost hover (28) | select an upgradable building (S1), open its popup, move the mouse over Upgrade and Upgrade All | cost text and the complex's material appear; Actions and displays > Upgrade cost hints Off: no text |
| S3 | debris number after a surveyor passes (31) | Debris + Debris Value on, zoom in; find debris with material in save 2 (`units` lists the small and large debris types, the Debris marking shows them); `deploy SURVEYOR 0 X Y` next to it and move it over and past the debris | the blue number in the dark circle stays on the debris square after the surveyor passed |
| S4 | eco-sphere line (20) | `deploy GREENHSE 0 X Y` on free land next to the base complex (connected to power) or find one with `units`; power it on; select it; end one turn | the corner window shows "N points so far" under the status lines |
| S5 | bulldozer line (23) and pile fix | `deploy BULLDOZR 0 X Y` next to large debris (2x2), order Clear on it, select it | corner window "N turns, M material" (or "1 turn, ..."); M is the material of that pile only (compare with the Debris Value number) |
| S6 | debris overflow prompt (33) | Warnings > Debris Overflow on; a bulldozer next to debris holding more than its free cargo: `storage X Y <capacity-1>`; order Clear | a prompt asks to clear anyway or leave it; Leave keeps the bulldozer idle |
| S7 | trapped builder prompt (17) | Warnings > Trapped Builders on; `deploy CONSTRCT 0 X Y` with buildings or water on all sides of the 2x2 site it would build (pick a pocket in the base with `units`); order a 2x2 building there | a prompt asks to build anyway or cancel |
| S8 | transfer from a connector (24) | select a connector of a complex that has a storage building (ADUMP); x-fer onto a truck next to it | the transfer dialog opens and moves material between the complex storage and the truck; a connector of a complex without storage offers no x-fer |
| S9 | survey display after deselect | select a surveyor (survey overlay appears), click empty ground | the overlay disappears at once unless the Survey button is on |
| S10 | AI screen in a game | Preferences > More > AI...: hover the four buttons, open each | hover texts fit; AI Strategy is enabled (computer teams exist) and opens the strategy list; Economy/Targeting/Research open and Cancel back |
| S11 | AI research per player, save/load | AI Research: Computer row = one computer team, Preset Long range, Done; save to slot 4; quit to the main menu; load slot 4; open AI Research for that team | the team shows Long range values; "All computers" still Balanced; the log after the next end turn has `AI research: team N ...` lines only for that team |
| S12 | pick up builders by sea on real water (G2) | rule `transport_builders` on (Rules or `rule transport_builders 1`); an engineer on the coast builds a small building (e.g. Gun Turret) on the shore; end turns until it is finished (engineer waits); `deploy SEATRANS 0 X Y` on a water square next to the building; select the transport, popup Load, click the engineer | cursor is the load cursor over the engineer and its building; the engineer moves onto the transport (cargo 1/...); the building starts up (`units` shows it out of BUILDING_READY) |
| S13 | numbers 5-8 at other window sizes | quit; set `window_width`/`window_height` to 1024x768 and then 1280x960 in settings.json (screen_mode 0), restart Xvfb with a 1600x1200 screen (edit `start.sh` for the test), go to the choose-player screen of a new custom game, Teams 5-8 | the numbers 5-8 sit where 1-4 are, no remains of 1-4, same look as at 640x480 (crop and compare); restore the settings afterwards |
| S14 | help hot spots | in More Preferences, the Options Menu, the Save/Load screen, the network lobby (host) and the chat window (G3): press ?, click each element | every element shows its own help text; the new ones (Options buttons, Teams 5-8, chat 5-8, Rules..., AI...) exist; list the ones that show another element's text or none |
| S15 | Safe AI turn save in simultaneous moves | a custom game with play mode Simultaneous and 2 computer teams (start as G2 with Options > Simultaneous); while units move after End Turn, Files > Save to a slot | the message says the save waits; the log has `Save: "..." waits until ...` and later `Save: writing "..." now.`; the save loads |

### Network (G3, G4)

| id | feature | steps | pass when |
|---|---|---|---|
| N1 | Rules/AI disabled in network games | in G3 (any instance), Preferences > More | Rules... and AI... are greyed and do nothing |
| N2 | moves stay in sync | in G3 each player moves a unit and ends the turn, 3 rounds; then on each instance `units` around every start site | the same units at the same squares with the same hits on all three; no desync message box; logs have no "desync" |
| N3 | save and load with teams 5-8 | in G3 host: Files > Save to slot 5; all quit to the main menu; host: Multiplayer > Host > Load (516,268) slot 5; clients join (they get their jars back); start | the game continues at the saved turn with teams 1, 5 and 8 in place; one more round without desync |
| N4 | simultaneous moves (G4) | both players move units at the same time and end the turn, 3 rounds | turns advance for both, no desync |
| N5 | team voices on leave | copy `/mnt/user-data/uploads/MAX/F025.SPW` (stage it from `D:\Games\GoG\MAX` if missing - ask the coordinating session) to `data/team8-indigo-left-game-1.wav`; in G3 close instance 3 (team 8) | the host log has `Team voice: team 8 plays team8-indigo-left-game-1.wav`; with the file removed the next run has no such line and no wrong voice |
| N6 | different build warning | start the host normally; start the client under gdb and before the lobby change one character of the revision string: `set {char}TransportUdpDefault_Revision = 'z'` (check the symbol with `info variables Revision`); join | both lobbies show "Warning: other build ..., this one ..." on the message line; joining still works |
| N7 | refused older version | as tested before (client under gdb with protocol 3, see `/home/claude/run/oldclient.gdb`); re-run once on the final build | host line "Refused a player: ..."; client message box names both versions |

## Cannot be done here (leave NOT RUN, say why)

- Hearing any sound (the harness uses the dummy audio driver).
- A real LAN between two PCs, more than 3 instances at once (memory) unless it works.
- Item 10 with David's own recordings.

## Order and time

Step 0 first (build ~10-20 min). Then G1 tests S1-S11, S14 (one session of the game per group, reload save 2
between groups), G2 for S12, S13, S15, then G3/G4 for N1-N7. Write the result rows as you go, so a cut-off run still
leaves a report. At the end remove the hook, rebuild once (so the binary in `build/` is the product again), confirm
`git status`, and give a short summary: counts of PASS/FAIL/NOT RUN and every FAIL in one line each.
