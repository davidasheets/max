# M.A.X. Port feature roadmap (branch feature/eight-teams)

Status as of 2026-11-04 (after item 3).

Decisions from David (2026-11-03): ME3 dropped (keep counting the majority by cells); 21 symmetric lead score;
32 only in Balanced/Free-for-all, attacks prefer the rushed team's eco-spheres; 11 is a game option stored in the save,
computer teams always, human teams only with a second checkbox (default off); 13 table first, history + graphs later
(13b); 38 port the generator to C++ (no Python subprocess). Read `docs/plans/DEV-NOTES.md` first for the environment, editing rules, test harness,
delivery steps and the Sonnet hand-off procedure.

Routing legend:
- **Sonnet**: hand to a Sonnet subagent with a short spec (pattern already exists in the code).
- **Plan -> Sonnet**: the coordinating Opus session writes a detailed plan (decisions, exact hooks, edge cases) into
  `docs/plans/batch-<x>.md`, then hands it to Sonnet; Opus reviews the diff and tests in-game.
- **Opus**: needs investigation or judgment all the way through (AI behaviour, network, save state, exploits, art).

Work in batches of 2-4 items that touch the same code; write each batch plan just before handing it over (lessons
from the previous batch change the next plan).

## Done (do not redo)

Item numbers are the ones used with the user (David).

| Item | Commit | Notes |
|---|---|---|
| Stranded factory unit bug (assert `unit->storage > 0` in UnitsManager_ActivateUnit) | 7e5e72e | TaskCreateUnit::ReleaseStoredUnit + no negative count |
| Mining station output line | 519234f | |
| 15 AI builder lines in debug view, 20 eco-sphere points, 23 bulldozer lines, 25 finished builder name | 16799a4 | |
| 5/6 upgrade arrows, 14 debris circle, 16 grid emphasis, 22 new building marked off, 30 idle builders, 31 surveyor wiping debris number | a3cc8cf | |
| 17 trapped builder warning, 33 bulldozer overflow warning | b3ea071 | |
| 27 Max Material, 28 upgrade cost hover, 24 transfer from connector, 37 repeat last build (key C) | 066c06b | B was taken by the "Build" popup letter |
| 26 Fill (Q) / Empty (E) | bac43f2 | F is a map key; keys in settings.json `key_fill`/`key_empty` |
| 9 AI strategies dialog (Files screen), 12 autosave backups + Autosaves screen, survey display after deselect bug | ddbfaee | |
| 35 overlay colour picker, 8 AI economy presets (buttons; values provisional) | d71303e | |
| 21 AI targeting lead % of the goal + threshold, 32 rush a near-winner (+ prefer its eco-spheres) | Batch A commit | plan docs/plans/batch-a.md; rush default 0 = off |
| 11 eliminate nearly dead teams (Options Menu > Elimination), 7 engineer Square build (+ C repeats Path/Square) | Batch B commit | plan docs/plans/batch-b.md; units are removed without explosions; eliminate_units default 0 = off |
| 13 Economy tab on the Reports screen, 13b per-turn economy history (saved) + charts per total row | Batch C commit | plan docs/plans/batch-c.md; debug view (MaxSpy/all_visible) cycles teams via the header line |
| 1 surveyor coordination (player auto survey + AI, claims saved) | Batch D commit | plan docs/plans/batch-d.md; `auto_survey_coordination` (settings.json, on), AI economy row Coordinated surveyors (Balanced off); direction split around the base not done |
| 4 material for busy builders: x-fer to/from a builder at work, reserve to finish the current item locked | item 4 commit | UnitInfo::GetBuildReserve; ProcessTransfer clamps; the other unit carries out the order; rule `supply_busy_builders` (Rules, default on, off in network/campaign/older saves) |
| 34 repair units upgrade adjacent land/sea units (rule `repair_upgrades`, Options > Rules), AI TaskUpgrade uses repair units | item 34 commit | src/repairupgrade.cpp; popup Upgrade = cursor mode CURSOR_ARROW_SE; Elimination button/dialog renamed Rules |
| 36 zero-health surveyor: stale map hash entry (in-transit entry kept when a moving unit was picked up/stored, in-transit state not saved); fixed both, plus load-time repair (Rules: Remove lost units) | item 36 commit | src/maphashrepair.cpp; save6/save7 entry at 6,185 was surveyor id 4757, dead at 16,174; reproduced without transports: a save taken in the first half of a step (UnitInfo::FileLoad resets IN_TRANSITION, flag not saved) leaves the next square's entry after reload (gdb + SaveLoadMenu_Save at groundpath.cpp:381) |
| 2 safe AI turn save: saves asked for during computer turns / while units move wait for the next human turn (or calm units in simultaneous moves), cancel prompt; deterministic save seed, game continues with the seed a load starts with (rule `safe_save`, Rules, default on, not network) | item 2 commit | src/savequeue.cpp; autosave right after a load keeps the seed; gdb check: Randomizer state after save == after load; AI plans are rebuilt on load (Ai_FileLoad -> Ai_Init), so play after a load can still differ |
| Switches for new UI/quick actions: More Preferences > Actions... dialog (Fill/Empty, Repeat build with chosen keys; Square, Max Material, connector transfer, unit info lines, upgrade cost hints, Economy tab on/off) | Batch E commit | plan docs/plans/batch-e.md; popup letters count as used keys; new UI features must get a switch there |
| Batch F menu structure: More Preferences sections Map Markings / Warnings / Options (Colors, Actions, Toggles, Rules, AI buttons), Toggles dialog for the display keys, AI screen (Economy / Targeting / Strategy, strategy moved off the save screen), AI economy Preset row, hover help in all settings dialogs, Options Menu Rules... / AI... instead of the targeting selector, Rules in a game edit the running game | Batch F commit | plan docs/plans/batch-f.md; hover coordinates fixed in review (WindowInfo rect starts at 0, use the Window ulx/uly); toggle keys may repeat (defaults share Shift/Ctrl); older/campaign saves show the game rules locked |
| 29 research priorities per computer player: AI research weights (settings, saves, dialog, presets) steer the research topic and gold upgrades; topics above 100% also bought for other values of ordered unit types | Batch G commits | plan docs/plans/batch-g.md; weights 100 / cost Off = original choices (cross-multiplied compares); test: save2 Long range -> team 2 researched range instead of armor, team 3 bought range; preset values provisional (8b) |
| 19 numerals 5-8 on the choose-player screen in the style of 1-4 (masks: bars 5 px, stems 12 px, rounded right corners; muted team color as bright as 1-4, light top/left edge, dark inner edge, shadow) | item 19 commit | src/chooseplayermenu.cpp; the old 1-4 (fill masks dilated by 2) are replaced by the texture left of them; colors via Color_MapColor on the menu palette |
| 18 transports pick up a builder waiting in its finished building (rule `transport_builders`, Rules, default on, off in network/campaign/older saves): AIRTRANS load cursor on the builder or its building, lands on the builder's square; SEATRANS next to the building, the builder leaves onto it (ActivateEngineer -> ORDER_MOVE_TO_UNIT) | item 18 commit | src/builderpickup.cpp; air: BuilderPickup_LeaveBuilding in UnitsManager_ProgressLoading (builder shrinks first, prior order BUILD/UNIT_READY); tested on save2 with test-deployed transports (constructor 2x2 power station by air, engineer AA turret by sea, building starts, unload works); AI does not use it |
| 10 voice lines for teams 5-8: team voices go through src/teamvoices.cpp; teams 1-4 play the original resources, 5-8 play `team<n>-<color>-<line>[-<v>].wav` from the game data / user / game folder when present (SoundManager::PlayVoiceFile), silent otherwise; also fixed 5-8 taking the lead or ending a turn playing unrelated voices | item 10 commit | variant choice uses SDL_rand, not the game RNG (network sync); README lists the names; tested with copies of F098/F025 via gdb calls (log lines, missing file silent) - audio itself not heard (dummy driver) |
| 3 network games with 8 players: TRANSPORT_MAX_TEAM_COUNT 8 (all per-team network arrays/packets), transport protocol version 0x0004 (older builds rejected), lobby Teams 5-8 page (jars, names, numerals 5-8 via shared src/teamnumerals.cpp), chat window 5-8 page (also fixed a crash: Send read buttons of teams 5-8 that did not exist) | item 3 commit | tested with 3 local instances (host team 1, clients on teams 5 and 8): lobby sync, start, purchase, site selection, chat to teams 5/8, turn order 1-5-8 into turn 2; not tested: simultaneous moves, saving/loading a network game with teams 5-8, more than 3 machines, real LAN |
| Version warnings in the network lobby: the transport handshake also sends the build revision (older builds ignore it); a refused client is told the host's and its own version and network protocol, the host shows refused versions on the lobby message line, same version with another revision gives a warning | version-warning commit | TransportVersionNotice queue (Transport::PopVersionNotice), Remote_ProcessVersionNotices; tested with a client faking protocol 3 via gdb; revision warning not tested (needs a second build) |
| 38 random map in the game: C++ port of the map editor's generator (tile sets by palette, majority terrain, neighbour-statistics land/water, coastline solver, stamps, blob mask with symmetry levels, rock placement); Generate button on the Custom Maps screen opens the Random Map screen (tile set arrows, 10 option rows, live preview with the same seed after a 150 ms pause, New Map/space = new seed, editable name, Done saves NAME.WRL + NAME.json in the user's maps folder and starts the game on it) | item 38 commit | src/randommap.cpp (generator, no game deps, own xoshiro RNG so seeds are portable), src/randommapmenu.cpp; settings section RANDOM_MAP (`random_map_button` hides the button); test/randommap.cpp (stamp counts equal stamps.py: 17/22/118/130/25/35; set MAX_DATA for the generation test); debug build: library ~2 s once per session, 112x112 ~0.6 s; played a game on a generated map |
| Map editor in the game (follow-up to 38, plan docs/plans/batch-editor.md): Edit / Open on the Random Map screen; Map Editor screen with zoomable view, minimap, Land / Water / Rocks brushes, Pencil / Box / Fill, automatic coastline, rock group strip with size filter and Random, Undo / Redo; opened maps saved as "TITLE (edited)" or replaced after asking; Custom Maps screen: Edit button under the arrows (straight into the editor), the arrows select the previous / next map | map editor commits | RandomMap::Editor in src/randommap.cpp (region coastline, foreign tiles of opened maps kept, stamps land-only), src/mapeditormenu.cpp, CustomMapMenu_Pick; test RandomMapTest.EditorStrokesCoastAndUndo; harness: pencil island, box lake, undo/redo, stamps, fill, open LARGE_GREEN 255x255, save copy (original sha unchanged), replace prompt keeps json keys, landed on the edited map |
| Computer loadouts: Loadouts button on the Custom Game Menu, a saved loadout or AI choice per computer team; applied in AiPlayer::RollTeamMissionSupplies (free-unit cargo, units, upgrades in order, cut from the first item that does not fit); warnings for over budget, unspent credits, clan free units (Axis) | loadouts commit | src/ailoadout.cpp, AiLoadoutModel in aisettingsmenu.cpp; estimate uses the loadout's recorded cost + clan credits (GetMissionLoadout cannot run before the game: the script reads team unit values); tested: Tank rush on team 2 used 249 of 250 credits, dialog warnings |
| Elimination victory: Options Menu checkbox "Elimination only" (victory_type 2 = VICTORY_TYPE_ELIMINATION): no turn/score limit, the existing last-team-standing end check decides; AI builds no eco-spheres (taskmanagebuildings: the greenhouse share goes to research centers); options/lobby texts, Task_EstimateTurnsTillMissionEnd 1000, autoplay "elimination" | elimination commit | checkbox at 450,267 in the Victory panel; not yet played to the end in the harness |
| Map editor: majority terrain value in stamps, `scan_twins.py` | mapeditor folder (not in this repo) | see "Map editor" below |
| Debris flash: marked debris with a bulldozer of the player parked on it, not clearing, blinks (setting `flash_rubble_bulldozer`, default 1) | d52cdf5 | drawmap.cpp `DrawMap_IsRubbleAwaitingBulldozer` |
| 39 auto bulldozers: Auto popup button, nearest debris that fits, deliver to nearest complex, claims; rule `auto_bulldozers` (Rules, default on, any game but network) | c57dc2a, ad07158, d01a0f4 | src/taskautobulldozer.cpp; plan docs/plans/item-39-auto-bulldozer.md; moves with ORDER_MOVE (TaskMove drops human units) |
| Fill/Empty and X-fer with a factory at work (busy factories were skipped) | 2ac8ec7 | `GameManager_IsComplexTransferBuilding` |
| Rules missing from a save load with their defaults and stay changeable | d01a0f4 | `RepairUpgrade_InitDefaults`, `Elimination_InitDefaults` |
| Windows build warnings (enet strict aliasing patch, unused counters) | be4a1e2, cbd1029 | cmake/patches/enet.patch |
| 40 false trapped-builder warning (save4): the check took a builder's square for the upper left square of its 2x2 building, but a constructor stands on whichever of the four it came from, so the exits around the wrong 2x2 were tested | item 40 commit | `GameManager_GetBuilderSiteOrigin` (finished building's grid, else position / 64 - 1); in save4 constructor 5 builds a research centre on 118-119 x 124-125 from grid 119,124 |
| 46 test commands in debug builds: [HELP] [POS] [GOTO x y] [SELECT id] [LOG] [DEBRIS n] [DEBRISL n] [UNIT TYPE team] [CARGO n] [HITS n] [RULES] [RULE NAME 0/1] | item 46 commit | src/debugcommands.cpp (only without NDEBUG), list in DEV-NOTES; harness run/cmd.sh types them |
| 47 test-save library in the dev kit: saves/ + maps/ + saves/SAVES.md, setup.sh puts them on slots 7/4/3, run/load.sh N; setup.sh also installs the X11/ALSA headers and harness tools | dev kit (D:\Games\max-dev\devkit\max-devkit.tar.gz) | add every bug save David gives |
| 41 + 49 unit cycle buttons above Play/Pause: category (W waiting builders, B idle builders, S idle surveyors, D damaged, M moves left, O buildings off; right click goes back) and previous/next; switch `cycle_buttons` in Actions, category kept in `cycle_category` | items 41/49/44 commit | src/cyclebuttons.cpp; buttons drawn in code (beige bevel like Play/Pause), windows appended to the window table; plan docs/plans/batch-41-49-44.md |
| 44 default build speed checkboxes beside Build x1/x2/x4 (constructor/engineer menu and factory menu each keep their own default; the default always wins over the unit's last speed, material cap unchanged); switch `build_rate_checkboxes` in Actions | items 41/49/44 commit | buildmenu.cpp; settings `default_build_rate_builder` / `_factory` (0 none, 1, 2, 4); training halls only x1 |
| 51 auto units avoid known enemy fire (`auto_units_avoid_danger`, default on): auto surveyors/bulldozers skip targets in range of visible armed enemies (already so via TransporterMap caution), now also route around enemy fire (path request caution for auto units) and leave enemy fire first; off = no avoidance | items 51/55/56 commit | src/autounits.cpp (`AutoUnits_IsAuto`: add future auto kinds there), src/enemyrange.cpp; plan docs/plans/batch-51-55-56.md; harness-tested on save4 with a placed enemy tank |
| 55/56 own units in enemy range blink red on their own picture: 55 while an enemy unit is selected (default on), 56 for any visible enemy (default off); colour "In Enemy Range" in the colour picker | items 51/55/56 commit | drawmap.cpp `DrawMap_IsInRangeMarked`; Actions and displays dialog now has two pages (page 2 "Displays, auto units") |
| 58 default build speed: picking another unit in the build menu goes back to the checked speed (a lowered speed from the first pick, e.g. Storage Tank x2, used to stick); a speed clicked by hand still applies to the current pick only; the Build x1/x2/x4 buttons always follow the effective speed | a96b156 | src/buildmenu.cpp AbstractBuildMenu::Draw; verified in the local Xvfb harness on save7 (spawned constructor, cargo 500, menu opens x4 with only the x4 checkbox checked; Air Units Plant capped to x2; picking Mining Station went back to x4; a hand-clicked x1 was forgotten for the next pick). Factory menu shares the same Draw path. The cloud kit setup.sh works locally via WSL2 + Xvfb (localtest/run) |
| 48 wasted production markers: X marks (black material lower left, green fuel bottom middle, gold gold lower right) on player mining stations whose complex loses that cargo this turn, and a FULL badge (grey/green/gold box with outlined yellow text, as wide as the text needs) on player storage buildings (material store, fuel tank, gold vault) of a complex whose store of that cargo is full; switches `mark_lost_production` / `mark_full_storage` in the Rules dialog (default on) | item 48 commit | drawmap.cpp `DrawMap_RenderCargoMarks` + `DrawMap_InvalidateCargoMarkers` (called from `Access_UpdateResourcesTotal`), settings rows 12/13 of the Rules dialog (14 rows now); harness-verified on save7: [FILLCOMPLEX] fills the big base complex, yellow/black X marks on mine 148, FULL badges on gold vaults 432/411 and the whole west cluster, [RULE mark_lost_production 0] / [RULE mark_full_storage 0] clear all marks and 1 brings them back |
| 50 end-of-turn checklist: a drop-down button left of End Turn lists the unfinished kinds (builders waiting to leave, idle builders, idle surveyors, buildings switched off, units with moves left, damaged units, wasted production) with a count per line, "none" when empty; a line click selects and centers the next unit of that kind and closes the panel; button switch `end_turn_checklist` (Actions page 2, default on), ESC and the turn end close the panel; optional prompt "N things are unfinished, end turn anyway?" on End Turn, switch `end_turn_confirm` (Actions page 2, default off) | item 50 commit | game_manager.cpp `Checklist_*` (reuses the cycle-button categories; wasted production via drawmap.cpp `DrawMap_CountLosingCargoUnits`), window WINDOW_CHECKLIST_BUTTON; harness-verified on save7: counts 1/10/0/5/18/0, [FILLCOMPLEX] makes Wasted production 26 and its line centers mining station 6, prompt shows 34, Cancel keeps the turn, the panel closes when the turn ends |
| 52 auto repair units: Auto popup button (key 6) and, with the repair_upgrades rule on, Auto upg popup button (key 0) for repair units of human players; on Auto the unit drives to the nearest damaged own unit (buildings, land, sea, aircraft on the ground) and repairs it, with repair_upgrades also to the nearest upgradeable unit and upgrades it from its cargo, refills material from the nearest complex when empty or a job needs more, waits and retries every turn when there is nothing to do or nothing reachable; targets are claimed so two repair units do not pick the same one; rule `auto_repair` (Rules dialog row, default on, off in network games); manual orders turn Auto off, state kept in the save files | item 52 commit | taskautorepair.cpp/.hpp (TaskAutoRepair), repairupgrade.cpp `AutoRepair_*` rule, units_manager.cpp popup buttons + driver after PerformAutoBulldozer, saveload.cpp extension `auto_repair`; harness-verified on save7: unit drove from spawn to damaged mine 148 and repaired it to full, [RULE auto_repair 0] leaves the mine damaged, upgrade task picked the nearest upgradeable Missile Crawler, two units claimed different tanks, status "Auto repairing"/"Auto repair+upgrade", flags + task survive the autosave/load round trip |
| 53 auto supply trucks: Auto popup button (key 6) on supply trucks of human players; a builder at work whose material will not last the item it builds (nothing to spare over the reserve, `GetBuildReserve`) is claimed and the truck drives to it, fills its free cargo space and goes to the next builder that needs material, refills at the nearest complex with raw material when empty or a delivery needs more, waits and retries every turn when there is nothing to do or nothing reachable; rule `auto_supply` (Rules dialog row, default on, off in network games); manual orders turn Auto off, state kept in the save files | item 53 commit | taskautosupply.cpp/.hpp (TaskAutoSupply), refill extracted to autounits.cpp `AutoUnits_RefillFromComplex` (shared with TaskAutoRepair), repairupgrade.cpp `AutoSupply_*` rule, units_manager.cpp popup button in InitReloaders + driver after PerformAutoRepair, saveload.cpp extension `auto_supply`; harness-verified on save7: empty truck refilled 50 at the complex, drove to a constructor building a Mining Station and delivered, builder topped up 32→52 and kept building, [RULE auto_supply 0] drops task and flag at the turn end, a manual move order turns Auto off, status "Auto supplying" |
| 54 work areas of auto units: Shift + the Auto popup button (mouse or its key) of a human auto unit starts the area picking, map click 1 and click 2 store the two corners and the rectangle becomes the work area; while picking, the area from the first corner to the square under the cursor is drawn; while the unit is selected the area is drawn as a yellow rectangle (switch `auto_area_draw` in Actions and displays, default on); Shift + Auto again drops the picking and removes the area; auto survey only surveys inside the area, auto bulldozer only clears debris inside it, auto repair / auto upgrade only pick units inside it, auto supply only supplies builders inside it; area kept in the save files, cleared on a team change, `[LOG]` shows it | item 54 commit | unitinfo area fields, autounits.cpp `AutoUnits_*` area helpers + json extension `auto_areas`, game_manager.cpp cursor + map clicks + `GameManager_RenderAutoAreaIndicator`, popup handlers shift branch, task filters in taskautosurvey/autobulldozer/autorepair/autosupply, settings key + Actions row, input.cpp shifted digit delivery + text event dedupe; harness-verified on save7: truck area via shift+6 drawn as a yellow rectangle, delivery to a builder inside (cargo 30→10, builder 40→44), cleared via shift+6 twice, surveyor area via shift+1 (nothing surveyable inside -> task gives up, without the area it surveys far), area survives the autosave/load round trip, auto_area_draw 0 keeps the area but hides the drawing |
| 57 turn overview: while the switch `turn_overview` (Actions page 2, default off) is on, the corner window shows the last turn's summary instead of the unit portrait: stores now and per-turn change of gold/material/fuel, units and buildings built, units and buildings lost (red when losses), gold spent on upgrades, research topics finished and underway, score with change, rank of teams; a click on the overview flips to the totals since the first recorded turn ("Since turn N"), another click flips back; summary kept in the save files (extension `turn_summaries`); the first turn of a game has nothing to show, enemies killed left out for now, earned/spent shown as one net value per store | item 57 commit | turnsummary.cpp/.hpp per-team snapshots + deltas recorded at the end of every turn next to `EconomyReport_RecordTurn`, game_manager.cpp `GameManager_DrawTurnOverview` (rows drawn every frame into WINDOW_CORNER_FLIC in screen coordinates — the windows share one screen-sized GNW window) + guards in `GameManager_MenuCreateFlic` and `GameManager_UpdateInfoDisplay` (status panel below keeps working) + click-to-flip button, saveload.cpp extension, settings key + Actions row (ddb4/ddb5, rows ddb6-ddc1); harness-verified on save7: overview appears after the second end turn with plausible values (gold +45, mat +50, built 1 u), click flips to "Since turn 77" totals and back, Actions row toggles it off (portrait returns) and on, summary survives the autosave/load round trip and shows right after the load |
| Review fixes of items 48-57 (Opus): task names for AutoRepair/AutoSupply (the AI log read past the name table), auto upgrade only picks own units, auto repair/supply/refill work right away when already next to the target (crowded bases marked every target out of reach: probable cause of bug 61), Rules dialog shows Auto supply in a running game (was uninitialized) and gets a tall layout for its 16 rows (the last rows ran into the help box), turn overview cleared for a new game, overview Mat no longer counts fuel/gold truck cargo (fuel cargo counts as fuel), overview button and checklist panel removed when the game screen closes | review fixes commit | harness: packed tanks around a damaged tank, a repair unit next to it on Auto repaired it at once; Rules dialog in game shows all 16 rows above the help box |
| 59 storage bars: a vertical bar along the left edge of the picture, filling from the bottom: storage buildings (material store, fuel tank, gold vault) show the complex's store of their cargo against its capacity, mining stations material, fuel, gold or all three (fixed colours 0xA2/green/yellow); units with material/fuel/gold cargo show their own cargo; switches `storage_bar_buildings` / `storage_bar_units` (default off), choice `storage_bar_mining` (default all three) on Actions page 2; colours Building Storage / Unit Storage; the Colors window has two pages (Map markers, Status marks) | items 59/60 commit | drawmap.cpp `DrawMap_GetStorageBars`, `DrawMap_GetLeftInset` (target mark and material X move right of the bar), redraw by a per-unit state cache scanned on the marker pulse (`DrawMap_UpdateStorageMarks`); ActionsModel rows got a choice count; help sections COLOR_PICKER_SETUP / _2; harness: bars on vaults and mining stations, Mining bars Material shows one bar |
| 60 auto badge: units of the player in any auto mode show a small outlined "A" at the bottom left of their picture (right of a storage bar); switch `auto_badge` (Actions page 2, default on), colour Auto Badge (default white) | items 59/60 commit | drawmap.cpp `DrawMap_RenderAutoBadge` (5x7 bitmap glyph clipped to the dirty zone); harness: repair unit on Auto shows the A |
| 45 AI build speed mode: AI economy value Build speed (page 2): By strategy (default of new custom games: Defensive/Combined arms/Espionage By need, Missiles/Air/Sea/Tank horde Military x4, Scout horde/Fast attack Early rush, Fortress By surplus, not chosen yet Original), Original (built-in default, old saves, campaigns), x1 only, By need, Prefer x4, By surplus, Early rush (20 turns), Military x4; presets keep the value; factories keep a reserve of max(50, capacity/4) | item 45 commit | src/aibuildspeed.cpp `AiBuildSpeed_Choose` (called from taskcreateunit / taskcreatebuilding with the old rule as original_rate), aieconomy `AiEconomy_GetBuildSpeedMode`, per-page row counts in the AI economy dialog and a reopen loop for all AI team dialogs (a page change used to close the dialog); harness: dialog page 2 with 11 rows, modes step, Prefer x4 logged 'Engineer builds Anti Aircraft at x2 (fastest affordable)'. Not yet measured with aitest runs (each mode against Original) |
| 43 Move Units button: a "Move" button in the top bar left of the checklist button resumes every player unit that ran out of movement with a path left (order MOVE / MOVE_TO_ATTACK, state EXECUTING_ORDER, speed > 0), like the unit's action does; only moves, End Turn stays separate; switch `move_units_button` (Actions page 2, default on); not in network games | item 43 commit | units_manager.cpp `UnitsManager_ResumePath` (extracted from PerformAction), game_manager.cpp `MoveUnits_*`; harness: save 7 had 2 waiting units, the click moved them, a second click says none left |
| Checklist / top bar fixes (David 2026-11-16): the cursor vanished over the top bar left of End Turn (the default window cursor table was read past its end for the windows added since item 41 and for the screen outside every window), the checklist button says "Remaining tasks" (End Turn-like bevel and font) and its panel drops down under it, a new line "Non-generators switched off", the button backgrounds are taken once per game screen (switching a button off left its picture behind), the AI dialogs keep the same row height on every page | item 43 commit | cursor.cpp `Cursor_GetDefaultWindowCursor`; top bar: Move (196,2)-(247,22), Remaining tasks (250,2)-(387,22) |
| 42 Follow: popup button Follow (mouse only, F is the Find key) on human mobile units, then click one of your mobile units; the follower keeps to target square + the offset it had (at most 6 squares), tries rings 1-2 around a blocked square, waits when nothing is reachable; stops when the target is gone, captured or stored, when the follower is stored, builds or gets any order; loops refused; status "Following <name>", yellow line to the target while selected; switch `follow_button` on the new Actions page 3 "Commands" (with `move_units_button`); not in network games; save extension `follow` | item 42 commit | src/taskfollow.cpp (TaskFollow, Follow_*), UnitsManager_PerformFollow; harness: a tank followed another tank across the map keeping its diagonal offset, line and status shown |
| UI and auto fixes (David 2026-11-16): the Move and Tasks buttons are built from the End Turn picture (72x21, font 5, End Turn colours); the cycle buttons are built from the Play picture; hand cursor over the open Tasks panel (map clicks skipped there); cycle category N non-generators switched off (also the Tasks line); auto units re-check enemy fire before every move and cancel a move left from an earlier turn whose end is now in fire (`AutoUnits_CheckMoveDanger`) | UI/auto-danger commit | game_manager.cpp `GameManager_CreateTopBarButton`, `GameManager_DrawCycleButtonImage`; autounits.cpp; harness: top bar and cycle buttons look like End Turn / Play, Tasks panel, auto repair still repairs |
| 67 Tasks panel in the End Turn style (name left, count right, font 5), stays open after a click, "k of n" box next to the panel at the clicked line; `auto_units_abandon_action` (Actions page 2, label "Auto abandon action", default on): an auto bulldozer clearing in enemy fire stops (same order as Stop) and leaves; the Move/Tasks buttons are redrawn when the game screen comes back from a menu (`GameManager_RedrawTopBarButtons` in EnableMainMenu) | item 67 commit | harness: panel, two clicks on Idle builders showed "2 of 10" and kept the panel open, Files menu and back keeps the buttons whole |
| History repair: 68c04c7 / cbd1029 were missing on feature/eight-teams (later bundles were built on a copy without them), re-applied as e88ee04 / 76916cf; David reset his branch to the bundle so pulls fast-forward | 76916cf | always build on the newest delivered bundle, never rewrite delivered history |
| 65 settings layout: More Preferences is a hub (Rules, Displays, Controls, Keys, AI); Rules 4 pages, Displays 4 pages (map markers, status marks, panels and reports, warnings), Controls 2 pages, Keys 2 pages (letters and scancodes); a colour button right of every row with a colour opens the 32-colour grid in its own window to the right of the button (below the row when the screen has no room); named choices; Defaults resets all pages; new setting `follow_line`; Colors window removed | item 65 commit | src/aisettingsmenu.cpp (`SettingsPagesModel`, `RulesModel`), src/colorpalette.hpp, src/morepreferencesmenu.cpp; plan docs/plans/batch-65-settings.md |
| 66 fast AI test games: repeatable autoplay (synchronous paths, fixed think budget per tick, tick-counted turn timer), task list and threat map cache fixes, attack reserve request cap, autoplay `load` and early stop, `fast_computer_turns` (Controls, default on), tools/aitest runner for Linux and Windows (WSL) | 1af779d and earlier | plan docs/plans/settings-layout-and-fast-ai.md part 2; tools/aitest/README.md |
| 64 cycle category button: the letter is drawn like the Play/Pause glyphs (blocky 2 px strokes, lit edges up/left in the cream of the Play glyph, shaded edges down/right in its red); A-Z table, other characters fall back to the text font | item 64 commit | game_manager.cpp `GameManager_CycleGlyphs`, `GameManager_DrawCycleLetter` |
| 61 auto repair units on Auto/Auto upg did not move while own units nearby needed upgrades: fixed by the review fixes (adjacent units first, team check for upgrades), verified by David in his game | review fixes commit | src/taskautorepair.cpp |
| 68 AI test combat metrics: kills, kills_value, losses_value, damage_dealt, first_attack_turn, first_hit_turn, territory (squares in scan range of own buildings) per metrics line; Combat section and value exchange ratio in the aitest report | item 68 commit | autoplay.cpp `Autoplay_RecordDamage`/`Autoplay_RecordKill` called from `UnitInfo::AttackUnit`; aggregate.py; plan docs/plans/batch-68-combat-metrics.md |
| 73 bug report key: F12 (Keys > Displays `hotkey_bug_report`, None = off) and test command [BUGREPORT] write `bugreports/NNN/` with screen.bmp, game.dta (not in network games), the logs, settings.json and info.txt (version, turn, map, teams, selected unit, mouse square); works during computer turns too | item 73 commit | src/bugreport.cpp, src/bugreportfolder.cpp, `Svga_CaptureScreen`; plan docs/plans/batch-73-bug-report.md |
| 76 auto scouting: rule `auto_scouting` (Rules > Automation), Auto popup button (key 1) on SCOUT, AWAC, FASTBOAT of human players; per-team last seen map (not saved), destination = most unseen squares in scan range / (1 + distance/10) on a 4-square grid, claims so scouts split up, danger avoidance and work areas; all auto units now continue a move that ran out of movement points in their next turn | item 76 commit | src/scoutmap.cpp, src/taskautoscout.cpp, `AutoUnits_ResumeMove`; plan docs/plans/batch-76-auto-scouting.md |
| 72 faster late game with identical results: union of enemy visibility cached by heat map change counters in GetThreatMap, builder type cache and compiled Lua chunk cache, string_view settings lookups, Animate skips units without effects; 8 teams 100 turns 148.5 s -> 86.8 s, 4 teams 26.4 -> 23.6 s, save 7 8 turns 16 -> 9.2 s, all metrics identical. Next: TerrainDistanceField in TaskUpdateTerrain::BeginTurn (12%, gated by wall time) | item 72 commit | plan docs/plans/batch-72-faster-late-game.md |
| 78 auto units move at the start or the end of the turn, one option each for scouts, surveyors, repair units, supply trucks and bulldozers (Controls > Auto units, `auto_move_time_*`, default start); End of turn: the unit waits during the turn and picks and drives when End Turn is pressed (`AutoUnits_RunEndTurnPass` in GameManager_RefreshOrders), leaving enemy fire stays immediate | item 78 commit | src/automovetime.cpp, src/autounits.cpp; plan docs/plans/batch-78-auto-move-time.md |
| 79 queued moves of units not on Auto go on at the start or the end of the turn: Controls > Moves "Other units move at" (`queued_moves_time`, 1 = End of turn as in the original game by default; 0 = they go on once at the start of the team's turn, like the Move button) | item 79 commit | game_manager.cpp `MoveUnits_ProcessStartOfTurn` |
| 8c test: computer players start with full builders (3C 6E / 5C 4E loadouts) against David's early mines | test only | docs/plans/bs-results.md; plan docs/plans/ai-builder-start.md |
| 80 colour buttons for the auto work area (`color_auto_area`), the follow line (`color_follow_line`) and the held range circles, own (`color_range_own_*`, defaults as before) and enemy (`color_range_enemy_*`, new defaults 43 dark red, 45 purple, 51 teal) on the Keys page; panel Range/Scan circles follow the own or enemy colours | item 80 commit | plan docs/plans/batch-80-more-colors.md |
| 81 settings dialogs: the Page row label shows the page number ("Page 2 of 4"); dialogs with color buttons (Displays, Keys) get a ResetClr button that resets only the colors, Defaults no longer resets colors; debris value centred on its drawn pixels with a black outline, ring left open | item 81 commit | aisettingsmenu.cpp `RestoreDefaultColors`, drawmap.cpp `DrawMap_RenderCenteredOutlinedText` |

### In-game verification (docs/plans/verify-tests.md, results in docs/plans/verify-results.md)
Verified in the harness on 2026-11-08 (S1-S13, S15, N1-N7; N6 failed on the client, fixed in ba797e7 and passed on
re-test): 5/6 upgrade arrows, 28 upgrade cost hover, 31 debris number after a surveyor passes, 20 eco-sphere line,
23 bulldozer line and pile fix, 33 debris overflow prompt, 17 trapped builder prompt, 24 transfer from a connector,
survey display after deselect, AI screen and 29 per-player research through save/load, 18 sea pickup of a waiting
builder, 19 numerals 5-8 at 1024x768 and 1280x960, 2 safe save in simultaneous moves, network N1-N7 (Rules/AI greyed,
sync, save/load with teams 5-8, simultaneous moves, team voice on leave, build warning, older version refused).
S6 OK path of the debris overflow prompt checked by David in his game (2026-11-12). S1 redraw finding explained (2026-11-12): the test command used the AI upgrade path
(AiPlayer::UpgradeUnitType), the only SetCurrentUnitValues caller that did not call DrawMap_InvalidateUpgradeMarkers;
it does now. Real research (ResearchMenu_ApplyUpgrades via gdb on save 7) shows the arrows at once, and Upgrade All
removes them at once. 38 random map checked on 2026-11-12 (generate, rename, save, landed and played on the map).

Still open:
- S14 help hot spots: Options Menu, More Preferences and Save/Load are fine; network lobby (host) inconclusive (most
  clicks showed nothing or the Jars text, machine overloaded by 3 instances); chat window 5-8 line not run.
- Gaps inside passed tests: S1 arrows on units stored in a depot (no depot in the save), S12 the load cursor shape
  (screenshots miss the cursor).
- Not possible in the harness: hearing sound, a real LAN or more than 3 instances, item 10 with David's recordings.

Findings to look at (passed, but not ideal):
- S15: a save requested during a simultaneous-moves turn is only written at the start of the next turn; the computer
  teams never count as finished during the turn.

## Remaining items, easiest to hardest

| # | Item | Size | Route | Batch |
|---|---|---|---|---|
| 8b | Tune the AI economy preset values with test runs | M | Opus + test harness | data: docs/plans/ai-test-plan-1.md (David runs it) |
| 8d | Test: economy drivers (surveyors, builder cargo and stock counted against mines, 5C 4E start, constructor cap) | S | Sonnet, test only | data: docs/plans/ai-test-plan-1.md (David runs it) |
| 62 | Bug: the economy display is messed up — find out what David sees (screenshot or description of the wrong values), diagnose and fix | M | Opus investigates, then Sonnet | bug report |
| 63 | Bug: the unit display showed several hit lines at the same time, overlapping each other — reproduce, diagnose the status line drawing, fix | M | Opus investigates, then Sonnet | bug report |
| 69 | Automatic AI baseline check: a fixed aitest spec run after each bundle, report compared with the previous baseline to catch AI regressions | S | Opus | David 2026-11-17 |
| 70 | AI defends mines: raids on mines and builders get a response (nearby combat units, a turret order); check in test games first | M | Opus investigates, then Sonnet | data: docs/plans/ai-test-plan-1.md (David runs it) |
| 71 | AI economy preset "Auto": chosen from map size, resources and team count, mapping decided from aitest results | S-M | Opus + aitest | data: docs/plans/ai-test-plan-1.md (David runs it) |
| 75 | Control groups: Ctrl+1-9 stores the selected group, 1-9 selects it, a second press centres the map; keys on the Keys page, switchable off | M | Opus plan, Sonnet | David 2026-11-17 |
| 77 | Screenshot checks for dialogs: harness scripts in the repo, a command opens every settings dialog and page and compares with reference images | S-M | Opus | David 2026-11-17 |
| 82 (done fe0cd28) | Dead kill tasks in attacks: a TaskKillUnit whose target is gone stays in the secondary/primary targets of an attack that merged it (only its own parent is told); unguarded GetUnitSpotted()/GetSpottedUnit() uses in TaskAttack::IsTargetGroupInSight, the site search (~1306), MoveReconUnit, AssessEnemyUnits (SetTask), CopyTargets; primary_targets never pruned. Prune dead kill tasks at the start of the attack's work and guard the uses | S-M | Opus plan, Sonnet | survey 2026-11-18 |
| 83 (done fe0cd28) | Stale connector bits: a finished building waiting for its builder (ORDER_IDLE / BUILDING_READY) is invisible to Access_GetTeamBuilding but has connectors from NewOrderWhileScaling; a neighbour destroyed meanwhile does not clear them. UpdateConnectors recomputes the unit's own bits from zero | S | Sonnet | survey 2026-11-18 |
| 84 (done fe0cd28) | Production planner counts dying buildings: power generators/stations and habitats in ORDER_EXPLODE or ORDER_STATE_DESTROY count in the ProductionManager census and in UpdateUnitLifeConsumption (wrong power/worker totals, possible endless loop); leave them out (AI version bump) | S | Sonnet | survey 2026-11-18 |
| 85 (done fe0cd28) | Null complex checks at the ~25 `GetComplex()->` uses (repairs, transfers, reports, AI tasks) for a building that has just left its complex | S | Sonnet | survey 2026-11-18 |
| 86 | Slow long games of plan 2 C (300 turns, AI version 5), most of them over 2,000 s: desert_6 s203 r0 3086 s, r2 2596 s, r1 2436 s, r3 2316 s; crater_3 s201 r2 2526 s; snow_2 s203 r0 2166 s, r2 2228 s, r3 2240 s (list all C games over 1,200 s from results/p2_c_long when starting). snow_2 s203 r1 (its hang at turn 155 fixed in aee7780) is slow from turn 217 on (turn 223 51 s). snow_2 s202 r0 got stuck in turn 281 for 1,800 s (4,000 s timeout): check whether that is a hang. The end-turn round cap (AI version 6) ends turns that never finished (large_green s203 r0 turn 249); with it desert_6 s203 r0 reached turn 270 in 958 s (two games sharing 2 cores), the cap firing 12 times in that game: the remaining late-game time is real work, profile it. In desert_6_s203_r0 102 turns over 5 s, the worst 139 s (turn 254), 135 s (276), 121 s (262), 112 s (251), mostly after turn 230. Replay with `aitest game`, profile, find the loop (as for the repair and frontal attack loops) | M | Opus | David 2026-11-18 |

Fixed (rule `bulldozer_pile_fix`, Rules dialog, default on): large debris pickup counted the 2x2 from the bulldozer's
own square and swept up small debris next to the pile; the rule counts from the pile (`UnitInfo_GetDebrisOrigin`).

## Plans per item

### Batch A: AI targeting (src/aitargeting.cpp/.hpp, src/aisettingsmenu.cpp, assets, README)

**21 points as % of the goal.** Today the candidate score has `weights[AI_WEIGHT_POINTS] * (their points - my points)`
(aitargeting.cpp ~line 400). Change the points term to a lead in percent of the goal:
- Score games (`victory_type` VICTORY_TYPE_SCORE, `victory_limit`): lead% = lead * 100 / victory_limit.
- Turn-limit games: lead% = lead * 100 / max(1, highest team_points in play).
- New weight `AI_WEIGHT_POINTS_THRESHOLD` (default 2 %, range 0-50): leads below it count 0.
- Rescale the points weight default/range for percent; convert old per-team settings on load so existing weights keep
  roughly their effect (document the conversion).
- The "AI targeting" log line shows each candidate's lead in %.
- Help texts in the targeting dialog and README updated.

**32 all-in on a near-winner.** New per-team toggle + weight in the targeting config: `AI_WEIGHT_RUSH_TURNS` (0 = off,
1-50 turns). Each turn estimate every candidate's points per turn (eco-spheres powered on = points/turn; count
GREENHSE with ORDER_POWER_ON of that team) and turns to win = (victory_limit - points) / rate. If any enemy wins
within the setting, it becomes the target of every computer player that has the toggle on, overriding lock turns and
switch margin; log "AI targeting: team X rushes team Y (wins in N turns)". Only in score games. Consider also making
the AI's attack tasks prefer eco-spheres of that team (find where AiAttack picks targets; keep it minimal, maybe a
follow-up).

### Batch B: rules / builder tools

**11 eliminate a nearly dead team.** More Preferences or game options (decide; it changes game rules, so it belongs
with the game options saved in the save file — check how `OPTIONS` settings are stored into saves and use that).
Settings: `eliminate_units` (0 = off, 1-10) and `eliminate_turns` (1-10, default 2). Per team counter saved in the
save file (extend the team info save, keep old saves loadable). At the start of each team's turn: the team has no
"real" buildings (stationary units excluding GroundCover list items — roads, bridges, connectors, water platforms,
slabs — and excluding land/sea mines; turrets/radar count as units, not buildings) and mobile units + turrets <= X,
and no constructor/engineer -> counter++; else counter = 0. When counter >= Y: destroy remaining units with the
normal explosions, mark the team defeated through the existing defeat path (see src/menu.cpp ~line 600-660 victory
checks / TEAM_TYPE_ELIMINATED), skip its turns. Off in network games until rules are synced. Applies to computer
teams; to human teams only if a second checkbox says so.

**7 engineer 2x2 square build.** In MobileBuildMenu (src/buildmenu.cpp) for ENGINEER, move the Path button left and
add a "Square" button to its right (reuse the BLDPTH images with a different caption; check 347,427 area for room).
Square = a 2x2 block containing the engineer's tile, built in series, starting on the engineer's tile. Selection: use
the LRGTAPE 2x2 outline anchored so it includes the engineer; mouse position picks which of the 4 squares; click
confirms. Implement as a path: engineer tile, then a U through the other three (side, diagonal, other side), each
step adjacent; reuse the path-build machinery (GameManager_PathBuild, unit->path GroundPath with AppendLinearSteps,
UnitsManager_BuildNext) so material checks, network packet and saving keep working. Refuse squares with blocked
tiles (outline in red); skip tiles that already have the item. The C repeat-build key should also remember "square".

### Batch C: economy screen (item 13)
New "Economy" tab on the Reports screen (src/reportmenu.cpp; tabs at x 509, y 71/100/129/158; add at y 187, hide
the unit filter checkboxes on this tab). Rows, per complex and team total:
- Workers (habitats): available / used / needed if every worker building were on.
- Material, fuel, gold: mined / used per turn; max used if all factories/builders ran; max mined if all mines maxed.
- Power: generated / used; max used if all buildings on; max generated if all generators on.
- Counts: active turrets; combat units; builders (constructors and engineers ONLY); support units (all other
  non-combat: trucks, transports, repair, surveyor, bulldozer, mine layers, AWAC, scanner); air units; sea units
  (air/sea overlap the others). "Active" = not disabled, not being built.
Use Cargo_GetNetProduction and the cargo.cpp consumption functions. Phase 2: record one row per team per turn into the
save (like the score history) and draw a line chart per row (click a row), same drawing style as the Score tab.
Optionally show other teams in the debug view (MaxSpy / all_visible, not network).

### Batch D (optional to Sonnet): 1 surveyor coordination
Both `TaskAutoSurvey` (player automation, src/taskautosurvey.cpp) and `TaskSurvey` (AI, src/tasksurvey.cpp) choose
the nearest suitable square without knowing other surveyors' destinations. Plan: a per-team registry of claimed
destinations (claim on choose, release on arrival/death/automation off); score candidates with a penalty for
distance < ~2x scan radius to another surveyor or its claim; optionally split directions around the base by surveyor
count. Shared scoring function used by both tasks. Toggles: PREFERENCES `auto_survey_coordination` (More
Preferences, page is full: needs a layout change or a second page) and a new AI economy value
`AI_ECONOMY_SURVEY_COORDINATION` (per team in the AI economy dialog). Test on a large map with 3-4 surveyors.

### Opus items

**36 zero-health surveyor.** Stage `D:\Games\max-port-dev\SAVE6.DTA` (check which save6 — the dev folder one),
load it, inspect the unit at 1-based tile 6,185 (0-based 5,184) under gdb: hits, orders, flags, which list it is in,
whether it is a leftover after destruction (hash map / unit list desync). Find how it got there if possible; at least
make loading clean such units up and log it.

**2 deterministic saving during AI turns.** When a save (Files button or autosave) is requested while a computer team
is active (GameManager_ActiveTurnTeam is TEAM_TYPE_COMPUTER, or AI tasks pending), defer it: show "Saving after the
computer finishes its turn" and perform it at the next turn boundary; loading is never deferred; allow cancelling the
pending save. Verify: save, load, continue == continue without saving (compare logs/unit hashes).

**4 mid-build material transfer.** Builders pay per turn from their own storage (UnitInfo::UpdateProduction).
Reserve = per-turn cost at the current rate x turns left of the current item. Transfer dialog: allow transfer in up to
capacity; allow out only down to the reserve (show the locked part greyed). Allow a busy builder as transfer source /
target (today blocked). Path/square builds: later items are not reserved (each start checks material). Must be the
same on every network peer. Test: add material mid path build; try draining below reserve; save/load; x2/x4 rates.

**19 numerals 5-8.** src/chooseplayermenu.cpp `DrawPageNumerals` scales a font digit. Better: compose 5-8 from
segments of the background's beveled 1-4 numerals (keep bevel/lighting), fallback: draw smooth beveled digits filled
with the screen texture. Compare screenshots with 1-4.

**18 transports pick up a trapped builder.** Builder waits in ORDER_BUILD / ORDER_STATE_UNIT_READY inside the
finished building. Allow AIRTRANS load cursor over that building (land on it, load the builder) and SEATRANS from an
adjacent water square; CLNTRANS excluded. "Leaving into a transport" must run the same completion steps as leaving
onto a square (building finished, builder order reset, cargo +1), then normal load/unload. Network: existing load
packet. AI use optional later.

**29 per-AI research priorities.** AI research: `AiPlayer::DetermineResearchProjects` (aiplayer.cpp ~311); gold
upgrades: `ChooseInitialUpgrades`, `UpgradeUnitType`, `ChooseUpgrade`. Add per-team weights per research topic
(attack, shots, range, armor, hits, speed, scan, cost) as a new settings group like AI economy/targeting (per-team
model in src/aiteams.hpp, dialog via AiSettingsMenu), with presets (balanced, range, attack, armor). Apply the weights
in topic selection and upgrade choice.

**34 repair units upgrade.** Toggle; when on, a repair unit (REPAIR) next to a unit whose values are older than the
team's researched values can upgrade it for the normal upgrade cost (UnitInfo::GetUpgradeCost / Upgrade), paid from
the repair unit's material. New popup action/cursor, network packet like repair. AI: TaskUpgrade currently sends
units to depots — teach it to use nearby repair units when the toggle is on.

**38 random map.** Done (see the Done table). Possible follow-ups: generator options in network games (custom maps
are not offered there yet), a busy cursor while the tile library loads in debug builds.

**8b preset tuning.** Run AI-only games (all teams computer) on small/medium/large maps with 1/3/7 opponents for a
fixed number of turns per preset, several seeds; collect the "AI economy:" log lines (mines, factories, capacity),
unit counts and scores; adjust the table in src/aieconomy.cpp; consider an "Auto" preset by map size/opponents.

## Map editor (D:\Games\max-port 0.7.0\mapeditor, Python, not in this repo)
- Done: `PaletteGroup.majority_pass`, stamps/brushes/coastlines use majority tiles, `scan_twins.py` (report, CSVs,
  contact sheets in mapeditor\scan_out, `--fix-map` writes `<name>_fixed.WRL`). Tests: `MAX_DIR=<GoG MAX folder>
  python -m pytest tests` (22 pass).
- ME3 dropped by David (2026-11-03): the majority stays counted by map cells (counting by maps was proposed
  because one map using a tile a lot can outvote several maps).
- The GUI needs Tkinter (not available in the cloud container); test non-GUI modules only.
