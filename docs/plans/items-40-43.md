# Items 40-59 (requested by David 2026-11-13; 40, 46, 47 are done, see ROADMAP)

Read `docs/plans/DEV-NOTES.md` first. David's saves and dev build: `D:\Games\max-port-dev` (portable; current game on
the custom map `maps\RANDOM_DESERT_50881.WRL`, which the harness needs in `/home/claude/run/home/max-port/maps`).
Coordinates David gives are the ones the game shows (1-based); grid = shown - 1.

Design rules that apply to all of them: every new UI element can be switched off (Actions and displays dialog,
`ActionsModel` in src/aisettingsmenu.cpp, settings in `PREFERENCES`); quick actions get a player-chosen key plus that
switch; new buttons get hover help (help.json) and a README section.

## 40 False "builder will be trapped" warning (bug, Opus)

Save: `D:\Games\max-port-dev\save4.dta` ("e4"). The constructor shown at 120,123 (grid 119,122), building a 2x2
building on the squares shown as 119,123-120,124 (grid 118..119, 122..123), gets the warning that a builder nearby
will be trapped, but it would not be.

Code: `GameManager_ConfirmTrappedBuilders` (game_manager.cpp ~5167) runs two checks: `GameManager_IsBuilderTrapped`
(the selected builder itself, message d774) and `GameManager_FindBuilderTrappedBy` (a builder at work next to the
site, message d8a6). First find out which message it is and which builder it names, then which square the check
thinks is the last way out.

Suspects to check, in order:
- The constructor itself stands on a square of the new building (it builds from inside the site): it must not count
  as blocking, nor as the builder that is trapped by its own building.
- The other builder can leave through a square the check treats as blocked: ground cover (road, bridge, platform,
  connector), a square of its own finished building, diagonal moves, water for an amphibious unit, a square only
  blocked by a unit that will move (the selected constructor).
- The tape (`GameManager_TempTape`) is removed from the map hash for the second check only; for 2x2 it is an
  LRGTAPE that may also cover the builder's exit.
- Off-by-one in the 2x2 bounds (site = grid_x..grid_x+1).

Method: load save4 in the harness, a temporary log in both functions (squares tested, which blocked and why),
reproduce, fix, re-test on save4 plus a real trapped case (constructor walled in by its own building, and a builder
at work whose last exit square is taken by the new site) so both warnings still fire when they should. Add a unit
test if the square logic can be pulled out.

## 41 Buttons to cycle builders that finished and wait to leave (Plan -> Sonnet)

A constructor or engineer that finished its building waits in it (ORDER_BUILD / ORDER_STATE_UNIT_READY, the building
is `GetParent()`) until the player picks a square to leave to. Easy to forget.

- Two small buttons (previous / next) above the Play / Pause buttons next to the unit portrait. Play is
  `WINDOW_PLAY_BUTTON` at (146,123)-(164,140), Pause (146,143)-(164,161) (window_manager.cpp); the frame above Play,
  x 146-164, is free. Check the art in the harness; draw them like the other small panel buttons, and scale them with
  `WindowManager_ScaleWindow` like Play/Pause for the larger resolutions.
- A click selects the next (previous) such builder of the player in a stable order (unit id) and centers the map on
  it, like the Next button (`GameManager_SelectNextUnit`); it then shows its usual "choose a square" state.
- The buttons are dimmed (or show nothing) when no builder waits; optional: a count on or next to them.
- Hover help; a key is optional (if added: player-chosen, in Actions and displays).
- Switch: `waiting_builder_buttons` (PREFERENCES, default 1) as a new row in `ActionsModel`; off hides the buttons.
- Not tied to the game rules, works in every game.

## 42 Follow another unit (plan; Opus decides details, then Sonnet)

What David wants: a unit can be told to follow another unit. It tries to keep the same distance and position to the
followed unit; it may deviate a little to keep moving but returns to that position whenever it can. Following ends
when the followed unit dies, becomes an enemy (captured), goes into another unit (loaded into a transport, depot,
hangar, dock ...), or when the follower gets any new order.

### Player side
- Popup button "Follow" on mobile units of a human player (land, sea and air; not while building, clearing, or
  stored). It switches the cursor into a follow mode (like X-fer, `unit->cursor`); clicking one of the player's own
  mobile units picks the target, anything else or Escape cancels. Air follows air or ground; land/sea units only
  units they could in principle reach (no check beyond the normal path search).
- Offset = target square - follower square at the moment of the click (map offset, not rotated with the target's
  heading; a grid game has no stable heading). Range limit for the offset: a few squares (e.g. 6), else the offset is
  shortened to that distance along the same direction.
- Status line of the follower: "Following <unit name>". When the follower is selected a thin line to the target is
  drawn, like the bulldozer lines (item 23), switchable with the Actions toggle below.
- Switch in Actions and displays: `follow_button` (default 1) hides the popup button. Optionally a key.
- Not in network games at first (orders made locally must reach the other computers; see how auto survey behaves
  there before deciding).

### Mechanics
- State per unit: `follow_target` (unit id) and `follow_offset` (Point), kept in the save extensions (key `follow`,
  list of {unit, target, dx, dy}), like `auto_bulldozers`. Copy constructor, team change and every place that clears
  `auto_survey` / `auto_bulldozer` clears it (GameManager_SetUnitOrder, Sentry, StopRemove, StartTransfer, ...).
- A `TaskFollow` for human units, driven like `TaskAutoBulldozer` (a `UnitsManager_PerformFollow` next to
  `UnitsManager_PerformAutoBulldozer` in ProcessOrderAwait/ProcessOrderMove), moving with ORDER_MOVE +
  `move_to_grid_x/y` (TaskMove cannot drive human units, see item 39). `TaskEscort` (AI) is a useful reference for
  picking a square near a unit.
- When the follower is ready and has movement left: desired = target square + offset (clamped to the map). If the
  follower is on it, nothing to do. Else, if desired is passable for the follower and reachable (`TransporterMap`
  search as in TaskAutoBulldozer), move there; else try the squares around desired in rings of 1 and 2, nearest to
  desired first, then nearest to the follower; take the first reachable. If none, wait.
- Re-plan when the target's square changed or the follower's last move ended off the desired square; do not re-issue
  the same move every tick (TaskAutoBulldozer::OrderMove keeps the last move to avoid that); a small idle delay.
- The target moving in the same turn: the follower reacts after each move of the target (its square changes), so it
  trails one step behind; that is fine. A target moving with an order over several turns: the follower continues
  when its movement points come back.
- Stop conditions, checked before every decision: target gone or `hits <= 0`; `target->team != follower->team`;
  target stored (ORDER_IDLE / ORDER_STATE_STORE, or not in the map hash); follower stored or loaded; follower gets
  any order of the player; the follower is a builder that starts to build. On stop: clear the state, the unit goes to
  AWAIT where it is, a short message ("<unit> stops following: ...") only if the player's unit.
- A follower is never itself the target of a follow loop: following a unit that follows the follower is refused at
  the click (A follows B follows A); chains (A follows B follows C) are fine.
- Interplay: an auto surveyor / auto bulldozer told to follow loses its auto mode (any order ends it).

### Tests
Harness: follow a tank with another tank, move the target several squares (follower keeps the offset), block the
desired square (follower stands next to it, returns when free), load the target into a transport (follow stops),
let it be destroyed (stops), save/load mid-follow (continues), give the follower an order (stops).

## 43 "Move Units" button left of End Turn (Opus investigates, then Sonnet)

David: a button to the left of End Turn that makes all units with automatic moves finish their moves now, before the
player ends the turn; a switch in Actions and displays turns it off.

To find out first: which units count. Candidates: units with a remaining path from an earlier move order that did not
finish (out of movement points; the path is kept and continued at the start of the next turn, seen with the auto
bulldozer test), auto surveyors, auto bulldozers, followers (item 42). Find where those paths are resumed at the start
of a turn (GameManager_ProgressTurn ~2893 / begin turn for TEAM_TYPE_PLAYER ~2733, UnitsManager order processing) and
call the same for the player's units that still have movement points and an unfinished path, then let them move
(they move one after the other like an end turn does). The button shows in the top bar between Preferences and End
Turn (End Turn is `WINDOW_ENDTURN_BUTTON` at (390,2)-(461,22)); disabled while units are moving or nothing waits.
Decided (David 2026-11-13): the button only moves; End Turn stays separate.

Switch: `move_units_button` (PREFERENCES, default 1), new row in `ActionsModel`. Hover help, README.

## 44 Default build speed checkbox in the build menu (Plan -> Sonnet)

David: next to the Build x1, x2 and x4 buttons of the build menu (factories and constructors/engineers), a checkbox
that makes that speed the default when a build order is given.

Code: src/buildmenu.cpp (`build_rate`, buttons `build_rate_x1/x2/x4` with their turn and cost backgrounds). Today the
menu starts with the unit's last speed (`build_rate = unit->GetBuildRate()`, ~line 243) and lowers it to what the
material allows (~line 593). Decided (David 2026-11-13): the checked default replaces the unit's last speed every time (still lowered
to what the material allows, as today).
- Three small checkboxes (one per speed, only one can be checked, like radio buttons) or one checkbox per button that
  moves when another is checked; the checked one is the speed the menu starts with. Check the free space in the menu
  art in the harness first (layout differs between the factory and the builder version of the menu).
- Saved as a preference `default_build_rate` (1, 2 or 4; default 1 = original behaviour) in PREFERENCES, so it holds
  for every game. Option: one value for factories and one for builders, if David wants them separate (ask).
- The default only sets the starting speed of the menu; the player can still pick another speed for the order.
  Repeat build (key C) keeps using the speed of the last order.
- If the speed costs more material than the complex has, the menu behaves as it does today when the player picks it.
- Hover help on the checkboxes; README. A switch in Actions and displays to hide the checkboxes (design rule).

## 45 AI build speed choice in AI economy (Opus plan + tests, then Sonnet)

Today (taskcreateunit.cpp ~360, taskcreatebuilding.cpp ~215; roads ~158 always x1): computer players use x1, or x2 when
the difficulty is Average or above and: a factory's complex has more than 100 material; a builder builds a mining
station, or is nearly full of material and the team needs no material reserve
(`TaskManager_NeedToReserveRawMaterials`). Never x4. Cost: x2 = 4x material per turn for half the turns (2x total),
x4 = 12x per turn for a quarter of the turns (3x total) (`Cargo_GetRawConsumptionRate`).

New per-team AI economy value `ai_economy_build_speed` (AI screen > Economy, a choice row like the other economy rows,
in the presets, saved with the other AI economy values in the save):
- **Original**: today's rules (the default, keeps old games and presets as they are).
- **x1 only**: never faster (cheapest; for weak or "classic" computer players).
- **By need**: speed where time matters, x1 elsewhere: mining stations and power generators x2 (x4 when the team is
  short of fuel or material production and can pay), factories x2 for combat units while the team is under attack or
  behind the leader (aitargeting lead), builders x1 for everything else; never when it would eat the reserve the team
  keeps for upkeep/research.
- **Prefer x4 when affordable**: x4 if the complex (or builder) can pay the whole item at x4 and still keep the
  stockpile value (`ai_economy_stockpile`), else x2 on the same test, else x1.
Extra modes (approved by David 2026-11-13, all seven modes are wanted):
- **By surplus**: speed scales with the stored material: above the stockpile value x2, above twice it x4; turns
  idle stock (rich resource games, David's main interest) into speed without the need logic.
- **Early rush**: the first N turns (e.g. 20) builders and factories use the fastest speed they can pay for the
  economy buildings (mines, power, storage), then fall back to By need; aims at the "early and sustained growth" goal.
- **Military x4 only**: economy as Original, combat units from factories at x4 when affordable; for aggressive
  strategies.
Decided (David 2026-11-13): the mode is a per-team AI economy value. The team's AI strategy sets its initial mode
(each strategy gets a sensible default, e.g. an economy strategy By need or By surplus, an aggressive one Military x4,
Original where unsure), and the player can change it on the AI Economy screen like the other economy values; a mode the
player changed is kept (it is not reset when the strategy changes later, follow how the other per-team economy values
behave).

Notes: the speed is set when the order is given (SetBuildRate); `UnitInfo::StartBuilding` already lowers it to what
the material allows (unitinfo.cpp ~2946), so the AI must check affordability itself only to avoid starving other
builds. TaskCreateUnit/TaskCreateBuilding logs say "at x2 rate" only; extend to x4. Test with the aitest harness
(tools/aitest, like docs/plans/ai-economy-drivers.md): rich and normal resources, each mode against Original, turns
to N mines / total material produced / units built / score at turn 100, so David can see which helps growth.

## 46-54: David's order of preference (2026-11-13), do them in this order

### 46 Test commands in debug builds (DONE, see DEV-NOTES for the final list)
Text commands typed on the map like the cheat codes (`GameManager_CheatCodes` / `GameManager_ProcessCheatCodes`,
game_manager.cpp ~144 / ~3070; `[MAXSPY]` etc.), compiled only when `NDEBUG` is not defined, so release builds do not
have them. They act on the square under the mouse and print what they did. First set (what testing this session
needed as throwaway code three times):
- `[DEBRIS n]` small debris worth n at the square; `[DEBRISL n]` large debris (2x2 from the square).
- `[UNIT TYPE]` a unit of the player's team at the square (type by its resource name: SPLYTRCK, BULLDOZR, CONSTRCT ...);
  `[UNIT TYPE team]` for another team.
- `[CARGO n]` sets the cargo of the selected unit; `[RULE name 0|1]` switches a game rule in the running game.
- `[LOG]` writes the selected unit's state (id, grid, x/y, order/state, path, task, cargo, flags) to stdout.txt.
- `[POS]` shows the grid square under the mouse (0-based and 1-based) in the message box.
The text input today matches whole strings; numbers and names need a small parser (`[` ... `]`). Document them in
DEV-NOTES (not README: players do not see them). The harness scripts can then type them (`shot.sh` key: steps).

### 47 Test-save library (DONE: kit saves/ + maps/ + SAVES.md, slots 7/4/3)
`devkit/saves/` in the dev kit tarball (not the repo: saves are large and depend on custom maps), with `SAVES.md`:
file, map file needed (copied next to it), turn, teams, what it tests (e.g. save4 = item 40 false trapped warning,
constructor 1614 at grid 119,122, site 118,122; turn76-orange-assert = big 8-team game; save10 autosave = rules
state from before auto bulldozers). `setup.sh` copies them into the harness home with the maps. Each fixed bug that
came with a save adds it. DEV-NOTES gets the list and how to load a slot in the harness.

### 48 Wasted production markers (Plan -> Sonnet)
A mine that produces more of a cargo than its complex can store or use loses the rest. Two kinds of markers, drawn like
the upgrade arrow (`DrawMap_RenderUpgradeArrow`, drawmap.cpp ~875: small, black outline, kept to the dirty zone, left
out below the minimum tile size):

- **On mining stations, one X per cargo, each in its own place** (David 2026-11-13): a black X for material, a green X
  for fuel, a gold X for gold, shown only for the cargo that overflows. Places: the upper right corner is the upgrade
  arrow and the upper left corner the blinking target mark of items 55/56, so the three X marks go along the bottom
  edge: material lower left, fuel bottom middle, gold lower right (check in the harness that they do not hide the
  station's own lights/details at the common zoom levels). Condition per station and cargo: the station mines that
  cargo this turn (its allocation of it > 0) and the complex's storage for it is full, i.e. production of it is lost
  (`Complex::GetCargoInfo` for stored/capacity; the production manager and EconomyReport stats already compute
  production against use, use them for "lost per turn" so a full store that is drained every turn does not count).
- **On storage buildings, a FULL badge**: every storage building of the overflowing cargo type in that complex
  (material storage, fuel tank, gold vault; any building whose cargo type is that cargo and that only stores) gets a
  small "FULL" badge (text in a small box, colour of the cargo: black/grey for material, green for fuel, gold for
  gold), e.g. along the bottom edge of the building picture. Shown when the complex's store of that cargo is full,
  whether or not anything is lost (useful by itself).

Optional: a line in the corner unit info of the mining station ("Fuel store full, 3 lost per turn").
Redraw: recompute when cargo, allocation or storage changes and once per turn (same invalidation path as the upgrade
markers: `DrawMap_InvalidateUpgradeMarkers`), redraw the affected buildings' bounds.

Switches (David: "both toggleable in the rules"): two rows in the Rules dialog, `mark_lost_production` (the X marks)
and `mark_full_storage` (the FULL badges), default on. They only change the display, so they are rows of the settings
part of the dialog like "Remove lost units" and "Safe AI turn save" (written to the settings, not to the game, never
locked); check the dialog still fits (12 rows now, the layout shrinks the row height down to 14 rows). Colours fixed
(black/green/gold) unless David wants them in the colour picker. Hover help and README.
### 49 Item 41 buttons with categories (fold into 41)
The previous/next buttons of item 41 cycle a category chosen by the player: builders waiting to leave (default),
idle constructors/engineers, idle surveyors, damaged units, units with moves left, buildings switched off. Choose by
right-click on the buttons (small popup list) or a third tiny button; the current category shows as a letter/icon on
the buttons. Saved as a preference `cycle_category`. Implement 41 and 49 together.

### 50 End-of-turn checklist (Plan -> Sonnet, after 41/49 and 43)
A small drop-down button next to End Turn (left of the Move Units button of item 43, or merged with it) that opens a
list of what is unfinished, with a count per line: builders waiting to leave, idle builders, idle surveyors, stopped
factories / buildings off, units with moves left, damaged units, wasted production (48). Each line has a Go button
that selects and centers on the next such unit (same code as the 41/49 cycling). Optional: End Turn asks "N things
are unfinished, end turn anyway?" when a chosen category is not empty (off by default). Switches in Actions and
displays: `end_turn_checklist` (the button) and `end_turn_confirm`.

### 51 Keep auto units out of harm (Opus)
Human units ignore danger: `Ai_IsDangerousLocation` returns false for non-computer teams. A preference
`auto_units_avoid_danger` (default on) makes auto surveyors (TaskAutoSurvey), auto bulldozers (TaskAutoBulldozer) and
followers (item 42), and later auto repair/supply, skip targets and moves into squares that known enemy units or
turrets can fire at (only enemies the player has seen: use the team's own knowledge, not the AI damage maps, which
know more than the player). A unit already in danger moves out first. Needs a player-side damage potential map from
visible/remembered enemy units (heat map / spotted units); check what the AI has that can be reused per team.

### 52 Auto repair units (Plan -> Sonnet, after 51)
Auto button on repair units of human players, like auto bulldozers (TaskAutoBulldozer is the template, claims
included): wait, then drive to the nearest damaged own unit (land/sea/air on the ground) in the area (54) and repair it;
with the rule `repair_upgrades` on, also upgrade units that can be upgraded (item 34) after repairs; refill own
material from the nearest complex when empty. Units being repaired are claimed so two repair units do not go for
the same one. Rule or preference: like auto bulldozers (`auto_repair`, Rules, not network).

### 53 Auto supply trucks (Plan -> Sonnet, after 52)
Auto button on supply trucks (material) of human players: keep constructors/engineers at work in the area supplied:
when a builder's material will not last its current item (`UnitInfo::GetBuildReserve` and the build list), drive
there and transfer (the item 4 transfer to a busy builder), refill at the nearest complex; claims per builder. Fuel and
gold trucks later if wanted. Rule `auto_supply` (Rules, not network).

### 54 Area for auto units (Plan -> Sonnet, after 52/53)
When Auto is switched on (bulldozer, surveyor, repair, supply), the player can give it an area: a circle (radius
dragged from the unit) or a rectangle (dragged on the map); without one the unit works anywhere (today's behaviour).
The area is drawn while the unit is selected (like the bulldozer lines), saved with the auto state (save extensions),
and every auto task only picks targets inside it. Changing the area: the Auto popup button with Shift or a second
"Area" button. Switch to hide the area drawing in Actions and displays.

## 55 / 56 Units in enemy range blink red (display toggles, Plan -> Sonnet; shares code with 51)

- **55**: while an enemy unit is selected (the player can select enemy units to look at them), the player's units that
  this enemy can fire at blink red.
- **56**: the player's units that any known enemy unit can fire at blink red, all the time.

Range test per enemy E and own unit U: E is armed (ammo/attack > 0, `ATTRIB_RANGE`), E can attack U's kind
(air/land/sea/submerged; `Access_IsValidAttackTargetType`-style checks, e.g. no anti-air vs ground), and the distance
from E to U is within E's range (the same distance measure the game uses for firing, `Access_GetSquaredDistance` vs
range squared). Only enemies the player knows about: visible now, or (option) last seen position for 56; never the
AI's full knowledge, so it does not leak hidden units. Disabled or stored enemies do not count.

Drawing: the existing pulse markers (`DrawMap_UpdateOffBuildingMarkers` / `DrawMap_RenderMarker`, 100 ms pulse) but
as a blink (stripes or an outline on/off, on the unit's own picture like the idle builder marker,
`mark_picture_only`), so it differs from the steady red pulse of switched-off buildings; colour from the colour picker
(`color_in_range`, default red). Recompute when units move, are seen or lost, or the selection changes, not every
frame: a per-turn/per-change list of marked units for 56 (cost: enemies x own units, fine for normal games; use the
map hash around each enemy within its range for big ones). 55 only checks the one selected enemy.

Switches (display, default off for 56 since it can be busy, on for 55): `mark_in_selected_enemy_range` and
`mark_in_enemy_range`, in Actions and displays or the Toggles dialog (keys to switch them during play, like the other
display toggles), not in the full More Preferences page. Hover help, README.

The danger test is the same one item 51 needs (keep auto units out of harm); build it once (e.g. a small
`enemyrange.cpp`: for a team, which squares/units known enemies can fire at) and use it for 51, 55 and 56.

## 57 Turn overview in place of the unit portrait (Plan -> Sonnet)

David: a toggle that shows an overview of the last turn instead of the unit portrait (the animated picture in the
upper left corner, `WINDOW_CORNER_FLIC`): material earned/spent, fuel earned/spent, gold earned/spent, units built,
units lost, enemies killed, and whatever else is interesting about the last turn.

Contents (the player's team, the turn that just ended; a small font, two columns "earned / spent" where it fits):
- Material, fuel, gold: mined, used (buildings' upkeep, building and unit production, research/upgrades), and the
  change of the stores (+/-), plus "lost" if a store was full (ties in with item 48).
- Units built (count, and the types if room: "2 tanks, 1 scout"), buildings finished, units lost, buildings lost.
- Debris collected (auto bulldozers), units upgraded.
- Enemies killed: only if it turns out to be easy (David 2026-11-13: leave it out if it is hard). Check whether the
  place where a unit is destroyed already knows the attacker's team for direct fire, mines and units destroyed in
  transports; if not, skip it.
- Research: topics advanced/finished; gold spent on upgrades (`stats_gold_spent_on_upgrades` delta).
- Score and its change, rank among the teams; eco-sphere points; for a time-limit game the turns left.
- Optional second page (click the overview to flip): the same totals since the start of the game.
Sources: `EconomyReport` (per-turn history: mined/used rates, unit counts; recorded once per turn,
`EconomyReport_RecordTurn`), `CTInfo` stats (`stats_units_built`, `stats_buildings_built`, `casualties[UNIT_END]`,
`stats_gold_spent_on_upgrades`, `score_graph`). What is missing must be counted: a small per-team "turn summary"
accumulator reset at the start of the team's turn and filled by events: material actually consumed by production
(builders/factories per turn, `Cargo_GetRawConsumptionRate`), units built (where `stats_units_built` grows), losses
(where `casualties` grows), debris collected (ORDER_CLEAR completion).
The summary of the last turn is saved in the save extensions so it shows after a load.

Display: when the toggle is on, the corner shows the overview while no unit is selected (and optionally always, with a
key to flip between portrait and overview). The text must fit the corner window at 640x480 (check the font height and
width in the harness; abbreviate: "Mat +42/-30"). Redrawn at the start of the player's turn and when the selection
changes. Toggle `turn_overview` (and the key) in Actions and displays / the Toggles dialog; default off. Hot seat: each
human team sees its own. Not tied to the game rules, works in every game (network too: it is only display).

## 58 Default build speed: go back to the checked speed for every unit picked (Plan -> Sonnet; follow-up to 44)

David (2026-11-14): with a default speed checked, every time a new building or unit is picked in the list the menu
should go back to the checked speed. Today the engineer menu opens on Storage Tank, which only allows x2, so the menu
lowers `build_rate` to 2 (`MobileBuildMenu`, src/buildmenu.cpp ~736: `if (build_rate > max_build_rate) build_rate =
max_build_rate`) and it never goes up again: picking a unit that allows x4 still shows x2 although x4 is checked.
- In the unit selection (the code that recomputes `max_build_rate`, ~736 builder menu, ~1105 factory menu): when
  `build_rate_checkboxes` is on and the menu kind has a default (`default_build_rate_builder` / `_factory`), set
  `build_rate` to the default first, then apply the existing cap, and update the x1/x2/x4 button states to match.
- A speed the player clicked by hand in the menu is only for the current pick: picking another unit goes back to the
  checked default (David's rule from 44: the default always wins). Without a checked default nothing changes.
- Test in the harness: engineer menu, x4 checked, open (Storage Tank shows x2), pick a building that allows x4 -> x4.

## 59 Storage bars along the left side of storage buildings and units (Plan -> Sonnet)

David (2026-11-14): a toggle to show how full the storage is, as a vertical bar along the left side of storage
buildings, and a separate toggle for units. It looks like the existing hits bar (`DrawMap_RenderBarDisplay`, drawn
under the unit when the Hits/Ammo display buttons are on, drawmap.cpp ~1308: black frame, filled part inside), but runs
vertically along the left edge and fills from the bottom.
- **Buildings** (`storage_bar_buildings`, PREFERENCES): the bar shows the percentage of the whole complex's storage
  of that resource that is filled, so every connected storage building of one kind shows the same level: material
  storage (ADUMP) -> complex material / material capacity, fuel tanks (FDUMP) -> fuel, gold vaults (GOLDSM) -> gold
  (`Complex::GetCargoInfo(materials, capacity)`, complex.hpp). Buildings that store nothing are not marked.
- **Mining stations** (MININGST): a choice `storage_bar_mining` = material / fuel / gold / all three (three thin bars
  next to each other along the left side, material then fuel then gold), also the complex totals.
- **Units** (`storage_bar_units`, PREFERENCES, its own toggle): units with cargo (cargo trucks, fuel tankers, gold
  trucks, also builders that carry material, cargo ships) show their own storage / capacity (`unit->storage`,
  `ATTRIB_STORAGE`). Transports that carry units are left out (or count units / capacity: decide when planning).
- Colours: two new colour picker rows, Building Storage and Unit Storage (fixed colours for the three resources in the
  "all three" mining bars: decide when planning, maybe the colours of item 48: black/green/gold).
- Only the player's own units (hot seat: the active team); hidden when zoomed out too far to see a bar (like the
  target mark). Redraw: when a complex's storage changes (end of turn, transfers, production) the bars of all its
  buildings change, so mark them dirty (the pulse/marker redraw lists in DrawMap_UpdateOffBuildingMarkers are the
  model).
- Switches: the toggles and the mining choice on page 2 of Actions and displays (or a page 3 if it is full).
- **Colour window pages**: the colour list keeps growing (9 rows now, plus 2 here, plus item 48's colours), so add a
  Page selector row at the top of the Colors window that cycles through pages, like the Page row of Actions and
  displays, and split the rows into two pages (e.g. page 1 map markers: off buildings, off generators, debris, idle
  constructors/engineers/surveyors, upgradable; page 2 status: in enemy range, hidden in range, building storage, unit
  storage, later item 48). Defaults resets both pages. Help hot-spots per page (help.json COLOR_PICKER_SETUP).
- Hover help, README sections and table rows.
