# Items 40-45 (requested by David 2026-11-13; 40 is done, see ROADMAP)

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
Check with David whether the button should also end the turn when the moves are done (current reading: no, it only
moves; End Turn stays separate).

Switch: `move_units_button` (PREFERENCES, default 1), new row in `ActionsModel`. Hover help, README.

## 44 Default build speed checkbox in the build menu (Plan -> Sonnet)

David: next to the Build x1, x2 and x4 buttons of the build menu (factories and constructors/engineers), a checkbox
that makes that speed the default when a build order is given.

Code: src/buildmenu.cpp (`build_rate`, buttons `build_rate_x1/x2/x4` with their turn and cost backgrounds). Today the
menu starts with the unit's last speed (`build_rate = unit->GetBuildRate()`, ~line 243) and lowers it to what the
material allows (~line 593). Ask David whether the default should replace the unit's last speed every time or only for
a unit that has not built yet (suggestion: every time, it is what "default" means).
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
