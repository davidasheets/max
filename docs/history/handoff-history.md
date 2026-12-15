# Handoff history (moved out of handoff.md on 2026-12-15)

Finished work as it was described in the handoff; read only to look up something specific.

##  What was done recently (2026-12-08/09)

- **231 klei merge** (done, in max-updates): AI_VERSION 27 -> 28; save formats: klei changed V71 in place, this fork
  reads the new layout only from V74 (`SmartFile_HasMergeLayout`), so pre-merge saves load. Warnings from both
  platform builds fixed. Results after the merge: p228_points Apex 60.9%, without Commander 54.7%, with cover 50.0%;
  styles (water/land maps) Air 28.9%/78.1%, Turtle 12.5%/37.5%, Naval 18.8%, Rush 3.1%/3.1%; p228_elim Builder most
  assets 60% (relative assets 1.58), Vanguard 33% (1.02).
- **228** closed.
- **229 per-type default behaviours** (done, commit 226250a7): a Behavior button in the top bar (Watch / Fast / Move /
  Tasks / Behavior, captions in font 2), panel of 11 unit kinds x modes (Wait, Auto, Repair, Upgrade, Repair+Upgrade,
  Sentry units/buildings/both); new units get their kind's mode (`src/behaviordefaults.cpp`), setting
  `behavior_defaults`, saved in the save extension; turrets default to Sentry units.
- **232 vision / scouting:**
  - Steps 1-2 (done): vision metrics (`src/autoplayvision.cpp`, keys map_seen_pct, map_seen_recent_pct,
    enemy_known_*, enemy_stale, damage_from_unseen, scouts, awacs ...; aggregate.py Vision table). Findings: records
    hold about 20% of enemy buildings, 5-9% of enemy units; 26% of damage comes from unseen attackers.
  - Step 3 (done, switch off by default): re-scouting (`src/airescout.cpp`, autoplay key `rescout`, setting
    `ai_rescout_turns`). p232_rescout: no gain (23.4% / 25.0% wins against 3 Balanced, paired +0.01 ± 0.04), vision
    barely moved.
  - **Step 4 (four rounds tested, no gain, see section 5):** watching enemy bases. **232 closed for now.**
- **233 speed:** see section 3.

##  Item 232 step 4, watching enemy bases (closed 2026-12-09 for now, David: four rounds, no gain)

David's idea (2026-12-09): instead of periodic re-scouting, park scouts/AWACs near enemy bases, outside attack range,
to keep the edges of the bases in sight; more watchers spread around a base; mobile radars (SCANNER) could do the same
but need defensive support (not built yet: `TaskEscort_AppendEscorts` already gives SCANNERs a TANK and SP_FLAK escort).

All committed on max-updates (last commit 6a4229b7). Everything is off by default, play with it off is identical
(checked after every change on a p232_rescout game, 608 rows), AI_VERSION stays 28.

### Code
- `src/airescout.cpp/.hpp`: `AiRescoutWatchConfig {on, per_base, spacing, risky_path, keep, single_requests}`,
  `AiRescout_SetWatch/IsWatching/GetWatchConfig`, `AiRescout_GetWatchUnitsWanted` (1 + per_base x known bases, at most
  8), `AiRescout_FindWatchPost(unit, watchers, unreachable, post)`: known enemy buildings (records, not ground cover)
  grouped into bases (`AIRESCOUT_BASE_GAP` 10); a base is full when per_base watchers see one of its buildings; posts
  score (buildings in scan + buildings the base's other watchers do not see) x 4 - distance, at least `spacing` from
  the base's watchers, 0 on the damage potential map (avoid all damage) on the post and its 8 neighbours, accessible,
  not within 3 squares of a post the unit type could not reach in the last 10 turns. Counters `watch_counts` and
  `explore_counts`.
- `src/taskexplore.cpp/.hpp`: `Watch(unit)` before `FindDestination` (retreat, pick a post, TaskMove avoid all damage;
  `risky_path`: one retry per turn avoiding only reaction fire; blocked posts remembered per unit type);
  `GetDesiredUnitCount`, `IsUnitUsable` (more scouts while watching), `IsUnitTransferable` (`keep`), `ObtainUnit`
  (`single_requests`: one unit per request), counters for requests, units added, taken, released.
- Settings `ai_watch_bases` (N per base, 0 off), `ai_watch_spacing`, `ai_watch_risky_path`, `ai_watch_keep`,
  `ai_watch_single_requests`; autoplay key `"watch": true` or `{"per_base", "spacing", "risky_path", "keep",
  "single_requests"}`.
- Metrics (`src/autoplayvision.cpp`): `watchers`, `watch_counts`, `explore_counts`, `scout_losses`, `scout_tasks`
  (which tasks hold the scouts and AWACs); aggregate.py tables "Vision", "Scouts and AWACs", "Watching enemy bases".
  Specs `specs/plan232/p232_watch.json`, `p232_watch2.json`, `p232_scouts.json`, `p232_keep.json`.

### Results (each arm against 3 Balanced, 4 maps x 4 seeds x 4 positions, 150 turns; 25% wins = even)
- p232_watch (1 watcher per base): 25.0% wins, no gain; watchers at their post about 10 of 150 turns.
- Counters: two thirds of moves to a post were blocked, mostly no path at all (submarines/commandos sent to another
  water body or land region): fixed by passing over unreachable posts.
- p232_watch2 (1-3 per base, spacing 8, risky): 25.0-28.1% wins, points +0.04 to +0.12 ± 0.18, known buildings
  unchanged; teams had 1.4-1.6 scouts and none in about 60 of 150 turns.
- p232_scouts: attack tasks hold 83% of Balanced teams' scouts/AWACs (56-62% for watching teams); the explore task
  lost 15-16 of about 24 units a game to other tasks; it asked only about 2 times a game (its one request holds every
  unit type and completes only when all have come).
- p232_keep: keep halved the units taken (8.4 against 15.0), single_requests raised requests to 11-12 a game but the
  task got no more units (factories do not build them); watchers still 0.1-0.2 on average; known buildings 25-28%
  against 28%; wins 26.6%, points -0.01 to +0.09. No gain in four rounds.

### Closed for now (David, 2026-12-09)
- Item 232 is closed; the switches stay in the code, off by default. Something like it may come back after the other
  AI investigations (218 enemy army model, why factories do not build the units tasks request).
- Open lead for later: the explore task's requests are not built (priority of its TaskObtainUnits/TaskCreateUnit,
  the light vehicle plant busy); p232_keep is the test to rerun.


## Finished items and sets (handoff section 6 until 2026-12-15)

- 
**272 (done 2026-12-13, bug reports 051/052/053):** post-load crash at `0x10` in `SpottedUnit::GetLastPosition` from
  `TaskKillUnit::FindClosestCombatUnit` when `TransporterMap::Search` -> `AiPlayer::UpdateThreatModel` ran `BeginTurn` ->
  `UpdatePriorityTasks` -> `RemoveSelf` mid-search; guarded `TaskKillUnit` and `TaskAttack` against nested cancellation.
- **193 (Set H): done 2026-12-15, AI version 29 -> 30.** src/aiautostrategy.cpp/.hpp (unit tests): map kind from the
  share of all land in the largest 8-connected land region (continent >= 65%, islands <= 45%, mixed); Auto (level
  Average+) picks with weights per kind among the strong strategies (`AiAutoStrategy_GetWeight`, evolved ones
  included, their profile applied); other computer teams' strategies keep a third of their weight. Autoplay switch
  `smart_strategy` 0 map kind / 1 old fixed rule / 2 original map scores. Results: docs/plans/ai-auto-strategy-193.md
  (336-game strategy-by-map test, then new vs old Auto 192 games: 37% wins, points 1.23, assets 1.00). Test plan 8
  (`specs/plan8`, p8_a 8 064 games, p8_b 1 152 games) and `tools/aitest/strategy_by_map.py` are for item 295 on
  David's PC: `tools/aitest/run_plan.sh tools/aitest/specs/plan8`, then
  `python3 tools/aitest/strategy_by_map.py tools/aitest/results/p8_a_strategy_by_map --out results/p8_a-by-map.md`.
- **Set AH (AI bug fixes): done 2026-12-15, AI version 28 -> 29** (David: done with AI testing for now, raise as
  needed). 269 (bug 038): `AiAttack_SelectTargetToAttack`, `AiAttack_CanAttack`, `AiAttack_EvaluateAssault` measured
  range to a 2x2 building's upper left square, the shot goes to the nearest square (`UnitsManager_GetAttackPosition`);
  now both use the firing square. 277 (bug 058): TaskClearZone moved scouts off a square, their TaskMove
  (`CutAtTurnStop`) or TaskRetreat (`Search`) went straight back; `TaskClearZone_RecordCleared/_WasClearedFrom`
  (per turn, not saved) stop that. Both tried in the bug saves. New debug commands `[LOG id]` (any unit, weapon state)
  and `[AMMO id n]`. Identity game differs now (new AI version); 5 p232 games ran to turn 150 without trouble.
- **Set AJ (Debug and test commands, no AI change): done 2026-12-15**, items 284-293, all in the DEV-NOTES table:
  `[WHY id]`, `[CLAIMS (ON)]`, `[DANGER]`, `[TRACE id]`/`[OSC]`, `[TARGETS id]`, `[PATH id x y]`, `[AILOG ...]`,
  `[DUMP]`, `[ENDTURN n]`, `[KILL id]`, `[SPEED id n]`, `[REVEAL]`, `[SAVE n]`, `[LANES (ON)]`. Code in
  debuginspect.cpp/.hpp (debug builds), unitdump.cpp (all builds: bug reports now include `units.csv`), overlay drawing
  in game_manager.cpp, per-unit AI log capture in ailog.cpp. Use them instead of temporary SDL_Log code. `[OSC]` on
  save 049 showed the player's auto repair units 8145/10155/10317 going back over squares within a turn: trips between
  consecutive jobs, not a bug. Item 294 (done): auto repair refills earlier (a repair unit with 1 material chased free
  Infantry upgrades, cost = build cost / 4 rounded down = 0, while nearer jobs waited for material).
- **Set U (Behavior panel, sentry & Watch fixes, player-only): done** (235, 236, 255, 259 2026-12-12; 234, 273
  2026-12-14). 234: Shift + click on a mode calls `BehaviorDefaults_ApplyToAll` (units on the map only), new cursor
  `CURSOR_APPLY_ALL` in cursor.cpp (index 30, drawn from the hand at first use). 273: a press outside the panel and its
  button closes it (ignored for 250 ms after opening). Both tried in a game in the cloud screen harness.
- **Set V (Menu & setup screen polish, player-only): done** (237, 267 2026-12-12; 266, 268 2026-12-14). 266:
  Max Material caption in font 2, check box label "Maintain Max Material", new help texts. 268: the Cheating controls
  of the Options Menu (gameconfigmenu.cpp), Choose Player (chooseplayermenu.cpp) and AI Difficulty
  (aisettingsmenu.cpp) are gone; the `aidifficulty*` cheating functions and save fields are left as no-ops.
- **Set W (2x2 site rules): done** (238 2026-12-14: rule `bulldozer_pile_fix` removed, the pile fix is plain code;
  239 moved to Set Q).
- **Set X (Waypoints and series controls, player-only): done** (242 2026-12-12; 240, 241, 245 2026-12-14):
  - **240** Shift + click on a queued waypoint takes it out (`Waypoints_Toggle`), for every unit's waypoint series.
  - **241** `Cont` popup button (key N) on an engineer on a line/square/chain or a constructor with a series:
    `src/seriescont.cpp/.hpp`, picking mode like the factory rally pick (cursor, left/right click, Esc, deselect);
    appends with `PathChain_Append` / `ConstructorSeries_Append`. Built and unit-tested; not yet tried in a game.
  - **245** the selected series builder's remaining squares/sites/building-set buildings in dashed green
    (`GameManager_AddSelectedBuildSites`, `BuildingSets_GetRemainingSites`).
- **Set Y (Build hotkeys, player-only): done 2026-12-14.**
  - **243** src/buildhotkeys.cpp: Hotkey button in the build menu of engineers/constructors, then Done/Path/Square,
    then a free letter or Alt + letter; the key starts that build (`BuildMenu_StartHotkeyBuild`). Kept in settings
    (`build_hotkeys`), listed in the Key list (F9); the Keys dialog has a switch and a "Clear build hotkeys" switch
    instead of a row per key (its rows have fixed labels). Tried in a game.
  - **274** Road/Bridge picture and list icon are half road / half bridge (buildmenu.cpp). Tried in a game.
- **Set Z (Series obstacle/shoreline skipping & Road/Bridge fix, player-only): done** (247 2026-12-13, 244 parts 1-2
  2026-12-14). 244: `TerrainSkip_*` and `ConstructorBlocks_IsSiteBuildable` in constructorblocks.cpp; lines, squares,
  chains, blocks and series of roads/bridges/Road-Bridge/platforms/connectors skip squares with the team's own item
  (road and bridge count for each other) and, for platforms, land; partly covered 2x2 steps build only what is needed
  (block deploy in unitinfo.cpp); a pick with nothing to build is refused. Always on (a fix of refused orders, no
  switch). Identity game identical; not yet tried in a game.
- **Set AI (Units in the way of lines, player-only): done 2026-12-14.** 244b: lineunits.cpp/.hpp. An engineer on a
  line blocked by a unit (`LineUnits_OnEngineerBlocked` from groundpath.cpp) moves own waiting/sentry units aside, else
  skips the square (Skip, default) or waits (Wait); `LineUnits_Tick` restarts the line. Constructor series:
  `ConstructorSeries_InTheWay`, plus one retry move onto a site it did not reach. Picks ignore units
  (`LineUnits_IgnoringUnits`); engineer Square builds not covered. Settings page Controls > Builder lines
  (`line_units_in_way`, `line_move_own_units`, with chained_paths and constructor_series moved there). Not in network
  games. Tried in a game: move aside, and skip with move aside off.
- **Set AA (2x2 builder site, exit & trapped-warning bugs, player-only; all 4 bugs 246, 248, 249, 250 done 2026-12-13).**
- **Set AB (Unit targeting, transfer, countdown & SMLMINE fixes, player-only; all 4 bugs 251, 252, 253, 254 done 2026-12-13,
  committed 2026-12-14 as 69afe2c2; `UnitInfo::GetBuildList` and `GetTurnsToBuild` are const so the 251 countdown needs no const_cast).**
- **Set AC (Auto-unit job switching, stuck supply & surveyor spiral, player-only): done 2026-12-15.**
  - **256 (bug report 031)** the near debris lay in attack-history areas (#165) of two enemy scouts that had moved on:
    `AutoHistory_Revalidate` drops a known attacker's entry when it is seen out of range of its old square
    (`AttackHistory::DropMovedAttackers`). Claim switching for bulldozers, repair/upgrade units and supply trucks:
    `AutoUnits_MayTakeOver` / `AutoUnits_IsClearlyNearer` (a quarter of the owner's way, at least 2 squares), the owner
    is stopped (`AutoUnits_ClaimTakenOver`, lost-claim set checked in `AutoUnits_CheckMoveDanger` and the tasks'
    Execute). `AutoUnits_ResumeMove` re-plans these units' moves left from an earlier turn. Scouts and surveyors keep
    their area/lane claims (no switching). Tried in save 031: the bulldozer went to `60,88`.
  - **257 (bug report 049)** a far truck with no movement left held the claim on the Constructor at `121,131` while a
    truck 3 squares away sat idle; fixed by the switching. Idle trucks at half cargo or less refill. Tried in save 049.
  - **258 (bug report 040)** surveylanes.cpp `avoid_gaps` (1-2 square strips beside a band count twice against a lane)
    and `max_base_distance` (ring = `SurveyLanes_GetFrontier` + 1, widened by 3 up to four times, then free);
    taskautosurvey.cpp logs ring and gaps. Debug command `[AUTOSURVEY]`. Tried in a new game with 4 auto surveyors: a
    solid block round the base, no gap rows. Save 040 had no auto surveyor left to watch.
- **Set AD (Cycle categories & ignored units, player-only): done 2026-12-14.** 261: cycle kinds R, H, T, E, A
  (cyclebuttons.cpp, combatcycle.cpp; E/A steps can go to a square, `CycleTarget`), Tasks row "Units waiting in
  factories". 262: ignoredunits.cpp (saved), "i" button above the cycle buttons (window `WINDOW_CYCLE_IGNORE_BUTTON`),
  key `key_ignore` (I), badge `ignored_badge`. Tried in a game except E/A (no combat in the harness game).
- **244 follow-up bugs (2026-12-14, fixed):** engineer Path starting on a road, Square of bridges onto land (bug 059),
  constructor series over a 2x2 road (bug 060, the series passes over covered sites), frames of the line being drawn.
- **243 follow-up (2026-12-14, done):** number keys (alone, Shift, Alt, Ctrl) as build hotkeys; a set one is taken
  before the control groups and the unit menu buttons.
- **Set AE (Reports, message filters & lead-change alerts, player-only): done 2026-12-14.** 263: reportmenu.cpp
  `Draw` hides the filter switches before drawing another tab. 264: `MESSAGE_KIND_RADAR` (bit 16, display order in
  `MESSAGE_KIND_DISPLAY_ORDER`), enemy spotted (NotifyEvent 0) is Radar; `message_filter_kinds` marks masks written
  with 5 kinds. 265: leadalerts.cpp, lines in the Begin turn message (`GameManager_ReportNewUnitsMessage`), setting
  `lead_change_messages`; state not saved (first turn after a load only takes note). Tried in a game.
  Also renamed the Set AF setting label to "Mark bug reports" (the long one was cut off).
- **Set AF (Bug report tools, player-only): done 2026-12-14.**
  - **278** bugreportmenu.cpp, opened by the Reports button (key 1027) of the Load screen, which takes its slots and
    buttons down meanwhile (`SaveSlot::Deinit` may now run twice). List, Screen/Marked/Info/Log/Settings views,
    Folder (`SDL_OpenURL`), Mark/Delete, Load (like an autosave backup, `SaveLoadMenu_SelectSaveFile`). Pure parts in
    bugreportfolder.cpp with unit tests; report numbers are now the highest + 1. Tried in a game, Folder not tried.
  - **279** bugreport.cpp `BugReportMarking` (modal loop on the map, marks drawn on a copy of the map window,
    `marks.bmp`) and `BugReportDescriptionDialog` (5 wrapping lines); info.txt "Units of interest:", "Points of
    interest:", "Description:" last. Setting `bug_report_marking` (1). Not in network games. Tried in a game.
- **2026-12-15 (items 280-283, player-only, done):** 280 bug reports 061/062: a constructor block may go on a
  partly covered site (`UnitsManager_IssueBuildOrder`, `UnitsManager_MoveUnitAndParent`); a build started on a
  moving builder stops it first (`BuildMenu_StartBuild`, the ghost of 062 was the builder in the map hash on two
  squares after a build took over mid-step). 281: cycle steps say "x of y: kind" (`CycleTarget` category/index/count)
  and a count box sits above the "i" button (`WINDOW_CYCLE_COUNT_BOX`). 282: the cycle goes on after a "Destroyed here"
  square. 283: Quick self moves (`fast_own_end_turn`, `GameManager_IsQuickOwnEndTurn`). Also aiattack.cpp makes
  `AiPlayer_TerrainDistanceField` if a computer unit reacts before the first computer turn (a test unit placed on turn 1
  crashed the game); identity game identical.
- **Set AG (Player turret targeting & sentry badges, player-only): done 2026-12-14.**
  - **275 (bug report 055)** sentrytargets.cpp classes THREAT, SPLIT, UNIT, ARMED, MINING, FACTORY, POWER, OTHER,
    CONNECTOR for units and buildings in one list (sentryfire.cpp `GetEntries`); SPLIT = a connector cutting off at
    least 3 buildings and a fifth of the complex, one a turn per team. Unit tests; not tried against bug report 055.
  - **260** drawmap.cpp `DrawMap_HasSentryBadge`: U/B/S badge (`sentry_badge`, `color_sentry_badge` green); mark
    state is now 64-bit (ignored bit 32, sentry bits 33-35). Not looked at on screen.
