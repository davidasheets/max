# Changes in this version of M.A.X. Port

How this version differs from the original game as found in M.A.X. Port v0.7.2 (klei1984): the current state of every
addition and fix, not a history of how they were made. Item numbers (#) are those of the roadmap,
which is not in the repository. Details of every option are in `docs/MANUAL.md`.

**Conventions kept throughout:**
- Every new piece of interface can be switched off.
- Every change to the game rules is a rule switch, saved with the game. Rules are off in campaigns where they
  would change what the scenario relies on; a network game plays by the rules the host chose.
- Defaults keep the original game wherever a choice changes how the game plays.

Contents:

1. [Game setup and maps](#1-game-setup-and-maps)
2. [Rules](#2-rules-rules-dialog)
3. [Unit commands and conveniences](#3-unit-commands-and-conveniences)
4. [Auto units](#4-auto-units)
5. [Display options and map markers](#5-display-options-and-map-markers)
6. [Panels, buttons, reports and warnings](#6-panels-buttons-reports-and-warnings)
7. [Keys](#7-keys)
8. [Settings menus](#8-settings-menus)
9. [AI controls](#9-ai-controls)
10. [AI behaviour changes](#10-ai-behaviour-changes)
11. [Bug fixes](#11-bug-fixes)
12. [Saving, loading and stability](#12-saving-loading-and-stability)
13. [Speed](#13-speed)
14. [Testing and developer tools](#14-testing-and-developer-tools)
15. [Upstream merge updates (klei1984/max)](#15-upstream-merge-updates-klei1984max)
16. [Implemented and later removed during merges](#16-implemented-and-later-removed-during-merges)
17. [Still open](#17-still-open)

---

## 1. Game setup and maps

### Maps
- **Custom maps:** WRL files in a `maps` folder, with an optional JSON file giving the title, description and world type.
  - A Custom button on the Planet Select screen opens a scrollable list with a minimap preview.
  - The chosen map is remembered (`world_custom`) and works in saved games.
  - The files are checked before they are listed.
- **Random map generator (#38):** a Generate button on the Custom Maps screen opens the Random Map screen.
  - Tile set, 10 option rows and a live preview.
  - New Map (or Space) or the random-seed die button beside the Seed field gives a new seed; the Seed field arrows step
    the seed by 1, and clicking the seed number types a value (#237).
  - Done saves `NAME.WRL` and `NAME.json` and starts the game on the map.
- **Map editor:** opened with Edit / Open on the Random Map screen, or with Edit on the Custom Maps screen.
  - Zoomable view and minimap.
  - Land, Water and Rocks brushes; Pencil, Box and Fill tools.
  - Automatic coastline.
  - Rock group strip with a size filter and Random.
  - Undo and Redo.

### Players
- **8 teams:** up to 8 teams in custom and hot seat games: one human against up to 7 computer players.
  - Teams 5-8 are yellow, orange, purple and indigo, with their own colours and End Turn buttons.
  - The choose-player screen shows numerals 5-8 in the style of 1-4.
  - Alien derelicts move to team 8, drawn in tan.
- **8-player network games (#3):** the network protocol is raised to version 0x0006.
  - Lobby and chat pages for teams 5-8.
  - The lobby says which versions cannot play together, and warns about a different build.
- **Voices of teams 5-8 (#10):** teams 5-8 play their voice lines from WAV files when present, and are silent otherwise.

### Landing site
- **Start site info (#130):** the box of the landing site screen shows under "Mining station" the size of the map and the
  squares between the mining station and the left, right, top and bottom edge (0 at an edge). It has a switch.
- **Even/odd site button (#133):** a button under Cancel cycles All, Even and Odd. Even or Odd lets only the sites through
  where the mining station lines up with the emphasised grid lines of that kind (the cursor snaps to the nearest one, other
  squares show the no-go cursor), sets Grid Lines to Even or Odd. The choice is kept, and
  it applies to every player who picks a site. It has a switch.

### Computer opponents
- **Landing distance:** the "Computer opponent distance" slider (0-100% of the map diagonal) keeps computer opponents
  away from human landing sites. "Computers apart too" also keeps them apart from each other.
- **Pick computer sites:** the player places every computer opponent after landing. The sites chosen so far are drawn
  with their exclusion zones.
- **Clan and strategy:** chosen for each computer team in custom and hot seat games. "Auto" leaves the choice to the AI.
- **Level per team (#163):** every computer team of a custom or hot seat game can have a difficulty level (Clueless to
  God) of its own, chosen in the Level field of the Choose Player screen; "Game" uses the level of the Options Menu.
  *(Per-team and game-wide computer cheating levels from #163b/#163c were subsequently removed when merging upstream
  `klei1984/max`; see section 16.)*

### Loadouts
- **Purchase loadouts:** Save and Load buttons on the Purchase Menu.
  - A loadout holds the units with their cargo, the cargo of the free units and the upgrades, as JSON files in `loadouts`.
  - A loadout is checked in full against the credits before it changes anything.
- **Computer loadouts:** a Loadouts button on the Custom Game Menu gives each computer team either a saved loadout or the
  AI's own choice.
  - Edit opens the Purchase Menu of that team's clan.
  - Warnings for over budget, unspent credits and the clan's free units.

### Ending a game
- **Elimination victory:** "Elimination only" on the Options Menu: no turn or score limit, and the last team standing wins.
  Computer players build research centres in place of eco-spheres in this mode.
- **Eliminate nearly dead teams (#11):** a team with no buildings and no builders, and at most N units for M turns in a
  row, is removed (rules `eliminate_units`, `eliminate_turns`, `eliminate_humans`).

---

## 2. Rules (Rules dialog)

All rules are kept in saves. A rule missing from an older save loads with its default and can still be changed.

| Rule | Setting | Default | What it does |
|---|---|---|---|
| Eliminate at units / For turns / Human players too | `eliminate_units`, `eliminate_turns`, `eliminate_humans` | Off, 2, No | Removes nearly dead teams (#11). |
| Repair units upgrade | `repair_upgrades` | Off | Repair units upgrade adjacent land and sea units to the researched values; the AI uses it too (#34). |
| Supply busy builders | `supply_busy_builders` | On | Transfer to and from a builder at work, keeping the material its current item needs (#4). |
| Hit units on large sites | `target_clearing_bulldozers` | On | Units working on a 2x2 site (a bulldozer clearing large debris, or a constructor building or waiting in a large building or block) can be attacked on any square of the site; range checks use the square nearest to the attacker (#239). |
| Line builders wait | `line_builders_wait` | On | An engineer building a line (Path build) waits for an engineer building a line in front of it to move on, instead of stopping its line. |
| Pick up builders | `transport_builders` | On | Air and sea transports pick up a builder waiting in its finished building (#18). |
| Auto transfer | `auto_transfer` | Off | Engineers and constructors that run short of material for the next item of a Path or Square build or a constructor series take it from the storage next to them (#149). The transfer comes after the turn's mining, so a complex that is short before the material comes in does not stop the line (#184). Not in network games. |
| Auto transfer button | `auto_transfer_button` | Off | An Auto button in the build menu switches Auto transfer for that one builder (#149a). Needs Auto transfer. |
| Constructor roads | `constructor_roads` | Off | A constructor builds roads in 2x2 blocks that cost four times one square (#152). While a finished block's constructor still waits inside, the block acts as one 2x2 building (clicking any of its four squares selects the constructor with a 2x2 frame) and leaves onto the square you pick; once it leaves, the four squares become separate roads (#183, #190, #197). A constructor series of blocks goes on by itself. |
| Constructor platforms | `constructor_platforms` | Off | A constructor builds water platforms in 2x2 blocks that cost four times one square (#153), and leaves a finished block like a road block. |
| Constructor bridges | `constructor_bridges` | Off | A constructor builds bridges in 2x2 blocks that cost four times one square, like its roads and platforms (#187). The constructor's build menu lists its blocks as "Road (2x2)", "Bridge (2x2)" and "Water Platform (2x2)". |
| Small mining station | `small_mining_station` | Off | Constructors can build a 1x1 Small Mining Station (half the cost and build turns of a Mining Station, 1/4 raw storage, 60% hits and armor, uses 1 power) that mines only the single square beneath it and shows a single storage bar for that resource (#172). |
| Use spare mining | `mining_spare_capacity` | On | A complex short of a resource uses its mines' free capacity first. The original often cut material mining by mistake. |
| Turrets can abort attack | `turrets_abort_attack` | Off | An attacking turret has a Stop button; it goes back on sentry if the attack began there (#144). Works in network games. |
| Turrets target buildings | `turrets_target_buildings` | Off | At the end of the turn a turret on sentry fires its remaining shots at targets in range in this order (#145, #275): what can fire at your units or buildings, one connector a turn that cuts a large part of an enemy complex off, other units, armed buildings, mining stations, factories, power, other buildings, connectors last. Not in network games. |
| Units target buildings | `units_target_buildings` | Off | The same for land and sea units on sentry, with the same code (#146), and for ground attack planes (#300; they have the Sentry sub-menu Units / Buildings / Both too). Not in network games. |
| Building attack button | `building_attack_button` | Off | The Sentry button of a unit or turret that can fire at buildings opens a sub-menu Units / Buildings / Both / Off: on Buildings only buildings are fired at (status "Sentry (buildings)"), on Both units first and then buildings (status "Sentry (both)") (#147, #173, #236). Needs #145 or #146. |
| Auto bulldozers / Auto repair / Auto supply / Auto scouting | `auto_bulldozers`, `auto_repair`, `auto_supply`, `auto_scouting` | On | Allow the auto units of section 4. |
| Surveyor coverage (#151) | `surveyor_coverage` | Off | Auto surveyors drive long straight lanes through unsurveyed ground, one lane 3 squares next to the other (lawn mower), instead of the nearest unsurveyed square. Works in network games too. |
| Wait to repair busy builders | `auto_repair_busy_builders` | Off | Auto repair and upgrade units also go to builders that are still building and wait for them; off, they skip busy builders and service other units (#177). |
| Enable favorite / Chance (%) / Gold share (%) / Based on strategy / five units | `ai_favorite`, `ai_favorite_chance`, `ai_favorite_gold`, `ai_favorite_by_strategy`, `ai_favorite_tank`, `_launcher`, `_assault_gun`, `_bomber`, `_scout` | Off, 50, 60, No, all Yes | Each computer player rolls whether it has a favorite attack unit and which of the allowed ones: up to the set share of its upgrade gold and most of its research go into it, and it builds more of them. The strategy can name the unit instead of the roll (Air the plane, Fast attack the scout ...) (#367). Not in network games. |
| Rules they use too: Repair units upgrade / Auto transfer / Auto supply | `ai_repair_upgrades`, `ai_auto_transfer`, `ai_auto_supply` | On, Off, Off | Tab Computers: whether the computer players use these rules as well, each only while the rule itself is on. Auto transfer: their builders take material from the complex they work next to, in the last two turns of an item. Auto supply: up to four supply trucks per team bring material to builders away from the stores (#366). Not in network games. |
| Auto units avoid fire | `auto_units_avoid_danger` | On | Auto units keep out of known enemy fire (#51). |
| Auto abandon action | `auto_units_abandon_action` | On | An auto unit in the middle of a job in enemy fire gives it up and leaves (#67). |
| Attack history / Turns in history | `auto_units_attack_history`, `auto_units_attack_history_turns` | Off, 10 (2 to 100) | Your team remembers where its units were attacked and auto units keep out of those areas for that many turns (#165). Needs Auto units avoid fire. |
| Remove lost units | `repair_lost_units` | On | Loading repairs map entries of units that no longer exist, left by older versions (#36). |
| Safe AI turn save | `safe_save` | On | A save asked for during computer turns, or while units move, waits for a calm moment. Saves are deterministic (#2). |

The Rules dialog has five tabs: Game, Builders, Auto units, Computers and Safety. It is reachable from More
Preferences and from the custom game options. In a running game it edits that game.

**Rules in network games (#102):** the rules, `original_game` included, are sent to all players of a network game with
the game settings, so every player plays by the rules the host chose (Rules button in the host's lobby Options, or the
host's settings). In a running network game the Rules dialog shows them dimmed for everyone, a client plays with the
host's rule settings and gets its own back when the game ends, and the Rules are part of the desync check. A network game loaded from a save uses
the rules stored in the save. Elimination counts the remote players' teams too, so every computer removes the same
teams.

**Original game (#101):** a check box in More Preferences (setting `original_game`, default Off, saved with the game; a
save without it loads Off; in a network game the host's choice). While it is on every row of the Rules dialog has the value of
the original game: all switches off and no elimination (the Safety rows, Remove lost units and Safe AI turn save, stay
as set). The choices in the dialog are not changed: its rows are dimmed
with their kept values and cannot be changed (Defaults is dimmed too), and they are used again when the box is
unchecked.

---

## 3. Unit commands and conveniences

Each one can be switched off in Controls.

| Feature | What it does |
|---|---|
| Fill / Empty (keys Q / E) (#26) | Builders and supply trucks fill from or empty into the complex they stand next to. Factories that are building are included. |
| Fill on arrival (#333) | An engineer or constructor that stops next to a complex with material fills itself. An Auto button in its menu switches it per unit; Controls > Building sets it to Off, Chosen units (default) or All builders. Kept in saves. Not in network games. |
| Repeat build (key C) (#37) | Starts the last building or unit of that builder type at the same speed, including Path and Square. |
| Clone key (K) (#352) | With a builder selected, point at one of your buildings (or at a builder at work) and press K: the builder gets the order for the same type at your usual speed. A message says why when it cannot. |
| Build hotkeys (#243) | A Hotkey button in the build menu of engineers and constructors sets a key (a free letter, Alt + letter, or a number key alone or with Shift, Alt or Ctrl, which then no longer works as a unit menu button or control group key) for a building with Done, Path or Square and a speed; the key starts that build with the builder selected. Roads, bridges, water platforms and Road/Bridge keys work for both builders. Kept for all games, shown in the Key list, switched off or cleared in Controls > Keys. |
| Square build (#7) | An engineer's Square button builds the item on a 2x2 square including its own square. It goes round the side that leaves the engineer a way out. With the mouse on the engineer's own square the first free one of the four squares is used, and a click on a blocked choice next to the engineer does not end the picking (#188). |
| Max Material (#27) | A button on the mining allocation screen gives the best fuel/material/gold split over all mines (free capacity to fuel last), with a Maintain Max Material check box (#266); its text and the caption of the button in light letters of a readable size ([issue 8](https://github.com/davidasheets/max/issues/8)). Changing a mine's allocation by hand clears it (#181). |
| Connector transfer (#24) | Transfer from connectors and other buildings without cargo. |
| X-fer through units ([issue 8](https://github.com/davidasheets/max/issues/8)) | X-fer, Fill and Empty reach a complex or another unit through your own units that stand in between, any number in a row, as through a connector. The units in between keep what they carry; they must carry the same kind of cargo, stand still and not be disabled. Controls > Building, on by default. Not in network games and not for computer players; the automatic transfers still need the storage next to the unit. |
| Start new buildings | Eco-spheres, research centres and gold refineries start working as soon as they are built. |
| Default build speed (#44, #58) | A check box "Keep as default speed" for the chosen speed ([issue 8](https://github.com/davidasheets/max/issues/8)), one default for builders and one for factories. Every unit pick goes back to the default speed. |
| Price of speed (#335) | The build menus say under the picture what x2 and x4 save and cost against x1: turns, material, and material per turn saved. |
| Exact cost transfer (#198) | A check box "Load exact cost" in the build menu of engineers and constructors ([issue 8](https://github.com/davidasheets/max/issues/8)): next to a complex the builder takes or gives back raw material when the build starts, so that it holds exactly the cost of the chosen speed (what goes back is cut to the complex's free room). Dimmed when it cannot. Not in network games. |
| Factory menu | Opens on the unit being built and keeps the shown unit when the build rate changes. |
| Follow (#42) | A unit follows another of your units at the offset it had, and keeps off squares on the leader's path or right in front of it. It stops when the target is gone or the follower gets another order. |
| Turrets back on sentry (#143, #255) | A gun turret, anti-aircraft turret, artillery turret or missile launcher of the player whose attack is over resets to its turret type's current Behavior panel default (Wait, Sentry units, Sentry buildings or Sentry both). On the tab Game of the Rules (#179) but kept in the player's settings, so it shows and changes the same in and out of a game; off by default; not in network games. |
| Constructor series (#150) | Controls > Building, on by default: Path and Square buttons in the build menu of a constructor build a line (ending on the mouse square, so it can start on either side of the constructor, #189) or a 4x4 block of buildings one after the other; the material comes by Auto transfer, so it needs that rule (not in network games). |
| Factory rally point (#118) | A Rally button in the popup menu of your factories (shipyard, vehicle plants, air plant, training hall): click it, then a map square. A finished unit leaves the factory by itself onto a free square next to it and moves to the rally point, or to the nearest free square within 5 squares of it (the square nearest to the factory wins, a square another unit of the factory chose this turn is skipped). A second click clears the point; a unit that finds no free square next to the factory waits as in the original. Not for computer players. A line and a small square show the point of the selected factory. Kept in saves. |
| Move Units button (#43) | "Move" in the top bar continues every unit that ran out of movement with a path left. |
| Watch and Fast buttons (#200, #201, #259) | "Watch" and "Fast" in the top bar, left of Move, switch watching the computer turns (the slowdown and centring of #139/#178, setting `watch_ai`, plus panning to show your own units' and turrets' attacks after End Turn) and the fast computer turns, also during a computer turn; while on they look like Survey or Hits when on (olive frame, light caption with a dark green shadow). Keys F11 and Insert (Controls > Keys). Move and Tasks are a little narrower to make room. Not in network games. |
| Cont (#241) | An engineer building a line or a square (or a chain of lines) and a constructor building a series have the button Cont in their menu: it picks more lines that follow the builder's work, with the building and build rate of its series, starting at the end of its last line (its last site). Shift + click keeps a line and picks the next one from its end, a click without Shift (or a right click) adds the lines picked; a click again on the last end takes that line out; Esc or Cont again cancels, End Turn adds the lines picked so far. The builder works on meanwhile. Uses the switches of Chained Path builds and Constructor series. |
| Chained Path builds (#205, #242) | Shift + click while picking the end of an engineer's Path adds the line and starts the next at its end; clicking the last end square again removes that segment, and a right click or End Turn ends the set and starts the builder with the lines marked so far (kept in saves). The lines of a constructor series chain the same way, also round corners (#205b). |
| Ignored units (#262) | The "i" button above the cycle buttons or the Ignore unit key (I) marks the selected unit or building as ignored: no cycle kind but I, not counted in the Tasks list, the End Turn prompt or wasted production. An "i" badge marks it (switch and color in Displays). Kept in the save. |
| Tasks button (#50, #67) | "Tasks" in the top bar opens a panel of unfinished things (including idle factories and, #261, units waiting in factories, placed in exit mode when selected) with counts. Three groups with headings (builders and units, buildings, problems); lines with nothing to do are faded and last ([issue 8](https://github.com/davidasheets/max/issues/8)). A line click selects the next unit of that kind, with a "k of n" box. Optional End Turn confirm. |
| Unit cycle buttons (#41, #49, #64, #174, #261) | Above Play/Pause: a category button (W waiting builders, B idle builders, S idle surveyors, D damaged, M moves left, O buildings off, N non-generators off, F idle factories, R units waiting in factories, placed in exit mode when selected, H units stored in buildings, T loaded transports, E enemies that attacked us last turn, A our units hit last turn, I ignored units) and previous/next buttons. An enemy out of sight or a destroyed unit is its square (the map is centered there). Each step says "3 of 20: Idle builders" (its place and its kind, #281), a box above the "i" button counts the units of the chosen kinds, and the step after a square goes on from that square (#282). The letter is drawn like the Play/Pause glyphs. A click on the category button opens a list of all categories beside the portrait: a click picks one, Shift + click adds or removes categories, and the arrows step through every unit of the chosen ones (kept in the settings); a right click steps back one category. The chosen lines are drawn pressed with black text (#203). |
| Queued moves (#79) | "Other units" under When they move at Start of turn: units with a path left go on by themselves when the turn begins. The default, End of turn, is the original. |
| Fast computer turns (#66, #139) | Once every human has ended the turn, the computer turns run without waiting for the frame time. The screen keeps updating. With "Slow AI in your view" (Controls > Turns, moves) the turn runs at the normal speed again while a computer unit that you can see moves or fires on your screen, from its first step (#178). "Slow & center in scan" (Controls > Turns, moves; off by default) also slows down and centres the map on an enemy unit that moves or fires anywhere in your scan range (#178); holding the mouse button on the minimap keeps the map where you point until you let go (#210). Quick self moves (Controls > Turns, moves; off by default, #283) also runs the end of your own turn fast (the attacks and moves of your units after End Turn). |
| Control groups (#75) | Ctrl + 1 to 9 stores the selected unit, or the selected group of units, as control group 1 to 9 of your team; Alt + 1 to 9 selects it (several units become a group that moves together, the first unit leads), and Alt + the same digit again centres the map on it. Destroyed units leave the group, stored units come back when they are on the map. Kept in the save files. The two keys are in Controls > Keys (None switches a function off). |
| Mouse wheel in menus (#87) | The wheel scrolls the list under the pointer like its up and down arrows: reports, build menus (unit list and factory queue), upgrades, the start-of-game Purchase menu (both lists), depot/dock/hangar/barracks, Loadout and Autosaves lists, help and text dialogs, Save and Load. In settings dialogs with pages it turns the page (down next, up previous). Over a slider (transfer, mining allocation, purchase cargo amount) one notch is one step, up for more. Controls switch "Wheel scrolls lists"; off is the original, where the wheel does nothing in menus. |
| Drag the map (#362) | Hold the middle mouse button (the wheel) and move the mouse to move the map. |
| Unit popup sub-menus (#173) | Buttons with several modes open a sub-menu in the popup: Auto of a surveyor (Normal, Area, Off), Auto of a repair unit (Repair, Upgrade, Both, Area, Off; Upgrade and Both with "Repair units upgrade") and Sentry (Units, Buildings, Both, Off, with "Building attack button"). They replace the separate Auto upg and BLD ATK buttons. The Auto button of the bulldozer, the supply truck and the scouts opens the same Normal / Area / Off sub-menu (#205), which took the place of Shift + Auto. |
| Shift waypoints (#176, #240) | Shift + click on the map adds a move destination after the last one; Shift + click on a destination already in the series takes it out again. The unit drives the legs one after the other and the chained path is drawn while it is selected. Kept in saves. Switch "Shift + click adds stops" (Controls > Turns, moves; on by default). |
| Road/Bridge (#186) | A "Road/Bridge" entry in the build menu of engineers, and "Road/Bridge (2x2)" for constructors (with Constructor roads and Constructor bridges), builds a road on each land square and a bridge on each water square, so one Path, chained Path, Square or series crosses land and water. Its picture and icon are half road, half bridge (#274). |
| Units in the way of lines (#244b) | A unit on a square of an engineer's line or a site of a constructor series does not refuse the pick. Own waiting or sentry units in the way step 1-2 squares aside, clear of the rest of the line (Move own units aside, on by default); otherwise the builder leaves the square or site out (Units in the way: Skip, the default) or waits for the unit (Wait). Both are on the Controls page Builders. Player teams only, not in network games. |
| Skip existing items (#244) | A line, square, chain, block or series of roads, bridges, Road/Bridge, water platforms or connectors skips the squares that already have the team's own item of that kind (roads and bridges count for each other) instead of refusing the order; water platforms and bridges also skip land squares, and a partly covered 2x2 step of a constructor builds only the squares still needed. A line or series may start or end on the item, a series passes over 2x2 sites that need nothing, and the squares of a line being drawn are framed. A pick with nothing to build is refused. A single 2x2 block (Done, not a series) may also be placed on a partly covered site (bug report 061). A build order given while the builder is still moving stops it first and asks for the order again, instead of leaving it stuck between two squares (bug report 062); a builder bobbing on water does not count as moving (bug report 067), nor does one that ran out of movement on its way: the build, also one by a key or of a building set, takes the place of the rest of its move. Player teams only. |
| Building sets (#191) | The Record building set key (F10) records your buildings as you select them, in order, and a second press asks for a name; sets are kept for all games (`building_sets.json`). A Sets button right of the arrows in a builder's build menu switches the list to the sets: Done, Path or Square builds the set with its first building on the builder's square and the others at their recorded places, skipping blocked ones. Jobs under way are kept in saves. The menu draws the plan of the picked set with the order of its buildings; Rotate (R) turns it by 90 degrees and Mirror (M) swaps left and right before it is placed (#337). |
| Transports pick up builders (#18) | See Rules. |
| Busy builders trade material (#4) | See Rules. |

---

## 4. Auto units

All are for human players, through an Auto button in the unit's popup menu, and each kind has a rule switch.

- **Auto survey coordination (#1):** surveyors (the player's auto survey and the AI's) claim their destinations and keep
  away from each other. Claims are kept in saves.
- **Surveyor coverage (#151):** with the rule on, auto surveyors plan lanes: a straight run of up to 40 squares whose
  3-wide band has the most unsurveyed squares, then the lane 3 squares aside, back the way they came. They keep to work
  areas and out of enemy fire and, with coordination on, out of each other's lanes (a lane is claimed as a whole).
  Lanes near the base come first and are short while the base is small, and get longer as it grows, so surveyors
  spiral outward from the base (#175). The lanes stay on the ring of the nearest unsurveyed squares round the base,
  widening a band at a time when it has nothing left for the surveyor, and a lane that would leave a 1 or 2 square strip
  unsurveyed beside it counts against itself, so there are no gaps between lanes (#258).
- **Auto bulldozers (#39):** clear the nearest debris that fits and deliver to the nearest complex.
- **Job switching (#256):** an auto bulldozer, repair unit or supply truck takes over a job another one of its kind has
  claimed when it is clearly nearer (by a quarter of the other's way, at least 2 squares) and the other is not at work
  on it yet; the other stops and picks again. Their moves left from an earlier turn are planned again at the turn's
  start, so a nearer job wins. This ends supply trucks sitting idle next to a builder that a far truck with no movement
  left had claimed (#257).
- **Auto repair (#52):** repair units repair the nearest damaged unit. With "Repair units upgrade" on, the Auto sub-menu
  chooses Repair, Upgrade or Both (#173). They refill at the nearest complex, also before driving past nearer jobs
  their cargo cannot pay when the complex is nearer or the cargo is below a quarter (#294).
- **Auto supply (#53):** supply trucks deliver material to builders whose material will not last the item they build.
  An idle truck at half cargo or less fills up at the nearest complex (#257).
- **Unreachable and busy targets (#177):** auto repair, upgrade and supply units skip a unit they cannot reach and serve
  another one, reach a builder or bulldozer on a 2x2 site from any of its four squares, and do not park on the next
  square of a builder's line, square or series when another square next to it is free. See also "Wait to
  repair busy builders" in the Rules.
- **Auto scouting (#76):** scouts, AWACs and fast boats explore the squares your team has not seen for the longest time.
  Scouts split the map between them.
- **Work areas (#54):** Area in the Auto sub-menu (#173, #205) picks a rectangle the unit works in and puts it on Auto. It is drawn while the unit is selected.
  Auto switched on again later works everywhere unless a new area was picked.
- **Enemy fire (#51):** auto units avoid known enemy fire, route around it and leave it first. Before every move they
  check again and cancel a move into fire. They give up a job in fire when "Auto abandon action" is on.
- **Attack history (#165):** with "Auto units attack history" on (off by default, needs "Auto units avoid fire"), your team
  keeps an entry for each place its units were hit, for "Attack history turns" turns (2 to 100, 10 by default; a hit of
  turn T is avoided until turn T + N starts). The area is the circle of the attacker's range round its square when you
  could see it, else the 5 x 5 squares round the unit that was hit (also for mines). Auto units pick no target in an
  area and their routes go round the areas, except the areas they stand in; a seen attacker's entry applies only to
  units it can fire at. An entry goes early when its key square was out of view and is in view again with no enemy that
  can fire there, when you saw the attacker destroyed, or when you see the attacker elsewhere, out of range of its old
  square (#256). Auto units do not run from an old area, only from real fire.
  The history is kept in saves; computer players keep none. Typing `[AUTOHIS]` on the map (all builds) outlines the
  areas of your team in the colour of the row's colour button.
- **Move at start or end of turn (#78):** one option each for scouts, surveyors, repair units, supply trucks and
  bulldozers.
  - Start of turn: they carry on with their moves as soon as the turn begins (the default).
  - End of turn: they wait and act when End Turn is pressed.
- **Unfinished moves:** an auto unit continues a move that ran out of movement points in its next turn.
- **Auto badge (#60):** units on any auto mode show a small "A".

---

## 5. Display options and map markers

All are in the Displays dialog. A row marked [colour] has a colour button.

### Map markers
- **Off buildings, Off generators** [colour]: marks buildings that are switched off. New buildings start marked off.
- **Debris** [colour], with the **Debris value**: debris is drawn as a ring with its material inside.
  - The number is centred and has a black outline.
  - The ring is open, so units on the debris show through.
- **Units on debris** stay easy to see: the value of the debris goes to the corner without its ring, and small debris has
  no stripes (before, a Blue anti-aircraft unit under the blue marks was not to be seen).
- **Flash under bulldozer**: debris with your bulldozer parked on it, not clearing, blinks.
- **Upgradeable buildings, Upgradeable units** [colour]: upgrade arrows on what can be upgraded to the researched values.
- **Idle constructors, Idle engineers, Idle surveyors** [colour each]: stripes on idle builders.
- **Grid lines**: Off, Even or Odd emphasised lines, dotted.
- **Build countdown** [colour] (#171): the turns left on a building under construction (accounting for build-rate
  step-down when cargo runs low), as a small number in the lower right of its site, and on a factory for the unit that it
  builds. On by default, red-orange, so that it is not taken for a survey number.
- **Strategic view** (#339): where a square is at most 12 pixels wide, units and buildings are symbols in the colors of
  their teams (cross, diamond, ring, arrow). Buildings without weapons keep their pictures in a thin frame with a light
  tint of the team color; below 8 pixels they are filled squares, and symbols of the same team and kind that would lie
  on each other become one with a count. Core with unit tests in `src/strategicview.cpp`, drawing in `src/drawmap.cpp`. On
  by default (`strategic_view`).
- **Survey numbers** (#134): three styles for the amounts in the survey display. Original: the markers of the original
  game. Ring (the default): a large number with a dark outline in an open ring. Corner: a thin ring and a small number on
  black in the lower right corner of the square. Ring and Corner are in the colour of the cargo (material tan, fuel
  green, gold yellow), leave the unit or building on the square visible and need squares more than 16 pixels wide.

### Status marks
- **Auto badge** [colour] (#60).
- **Sentry badge** [colour] (#260): a small U, B or UB on your units and turrets on sentry for units, buildings or both.
  On by default, green.
- **Sentry U on turrets**: the U on turrets too, that is their normal state. Off by default.
- **Draw auto area** [colour] (#54, #80).
- **Follow line** [colour] (#42, #80).
- **Rally point line** [colour] (#118): a line from the selected factory to its rally point, with a flag in a small
  square on the point. White by default (was green, the colour of the build lines).
- **Other builders' lines** (#142): while you pick a line or a square for an engineer, or the sites of a series for a
  constructor, the squares that your other engineers still have to build and the sites that your other constructors'
  series still have to build are drawn as dashed yellow frames, so that you do not overlap them. When you select a
  builder that works on a series (a Path or Square line, a constructor series, a building set), what it still has to
  build is drawn in dashed green frames, at any time (#245).
- **Line end numbers** [colour]: 1, 2, 3 ... in the upper right corner of the last square of each line that is laid out
  for a builder, and of the lines a builder still has to build when there are two or more. In the colour of the lines.
- **Unit paths**: the way of a unit as triangles (the original look, default), one straight line to its goal, or lines
  along its squares, with an arrowhead at the end and green marks where a turn ends (`path_style`).
- **Unit names**: what the Names button did. Off by default.
### Enemies
- **Mark range of selected, Mark all in range, Mark hidden in range** [colour] (#55, #56): a blinking target mark on
  your units in range of the selected enemy, of any visible enemy, or of enemies that cannot see them.
- **Under attack marks** [colour] (#114): blinking marks on the minimap where your units were hit (a cross), destroyed
  (an X) and where the attacker was when visible (a square), for the last two turns of the team, drawn over the fog.
- **Remember buildings** (#322, off by default): an enemy building that goes out of sight stays on the map, dimmed,
  with the turn it was last seen in the name line, until its place is seen again. Also on the minimap and in the
  strategic view. A copy is kept per team and saved (`fog_memory`, `src/fogmemory.cpp`).
- **Remember mines** (#357, off by default): the same for detected mines, grayer after 10 and 25 turns
  (`fog_memory_mines`).
- **Danger at the stop** (#323, off by default): with the mouse on a square, the damage that visible enemies and
  remembered turrets can do to the selected unit where its move ends this turn, as a text next to the cursor
  (`stop_danger`, `src/stopdanger.cpp`).

### Storage marks
- **Lost production X** (#48): X marks on mines whose complex loses that cargo this turn.
- **Full storage badge** [colour] (#48): a small FULL box at the lower left of stores of a full cargo, red by default.
- **Storage bars: buildings, Storage bars: units, Mining bars** [colour] (#59): fill bars along the left of storage
  buildings, mines and cargo units.
- **Bars in cargo colours** (#136): the bars take the colour of what is stored (material tan, fuel green, gold yellow);
  the colour buttons of the two Storage bars rows are dimmed while it is on.

### Panels and reports
- **Unit menus** ([issue 8](https://github.com/davidasheets/max/issues/8)), three styles (`unit_menu_style`): One color
  (the original look, default), Color groups (one column, each group of buttons in a color of its own) and
  Sub-menus (colored groups; Cargo, Join, Upgrade, Auto and Sentry open beside their button, the menu stays in view).
  In the two new styles Auto of builders is called Refill, and Sentry of units that cannot fire is called Park. The keys
  are the same in all three. Core with unit tests in `src/unitmenulayout.cpp`.
- **Unit info lines:** what a builder is building, turns left, material per turn, factory progress, mining output and
  eco-sphere points.
- **Upgrade cost hints** (#28): the cost of an upgrade shown when you point at it.
- **Turn overview** (#57): the last turn's summary in the corner window instead of the portrait.
- **Economy report** (#13): an Economy tab with history charts on the Reports screen.
- **Idle cost** (#342, on by default): the Begin turn message says how many builders and factories had nothing to do last
  turn and how much material was lost for want of room. The Economy tab shows these numbers and the fuel lost, with
  charts. Ignored units do not count.
- **Cursor reasons** (#340, on by default): when the mouse rests on a square with the no-go cursor, a text next to it says
  why: out of range (by how much), no shots left, cannot hit aircraft, the square is taken and more. It never gives away
  a unit the player does not see.
- **Automatic unit reasons** (#341, on by default): a click on a unit on auto says what it does or waits for.
- **Units under an aircraft** (#356): the name under the map gets "(+1)" when more clicks on the square reach more units.
- **Messages tab:** these settings and those of the messages below have a tab of their own in Displays.
- **Research details** (#120): the Research Topics screen shows, for the topic under the mouse, the points (research
  center turns) spent so far and those still to go to the next level, light on dark above the buttons
  ([issue 8](https://github.com/davidasheets/max/issues/8); before, small and tan under each topic).
- **Default topic** (#141): a checkbox beside each topic of the Research Topics screen marks the default topic; a research
  center that is built and switched on for the first time researches it. A center that has a topic keeps it when it is
  switched off and on again. Kept for the team in the save file.
- **Points and Turns buttons** (#157): two toggle buttons on the Research Topics screen spread the research centers evenly
  over the topics being researched (Points) or so that the topics finish their level on the same turn, or as close to it
  as possible (Turns). While one is on, the centers are spread again when a center is switched on, off or destroyed and
  when a topic finishes a level; changing the labs by hand turns it off. Kept for the team in the save file.
- **Paths button** ([issue 8](https://github.com/davidasheets/max/issues/8)), in place of Names: shows for all own units
  what was shown for the selected one only: ways and waypoints, follow lines, rally points, what builders still have to
  build and the work areas of units on auto. The key above Tab (`hotkey_paths_toggle`) switches it, or shows it while it
  is held. Core with unit tests in `src/pathlines.cpp`.
- **Remember buttons** (#132): the display buttons of the side panel (Survey, Hits, Scan, Status, Ammo, Grid, Colors,
  Range, Paths, the two minimap buttons and Lock) and the zoom level stay as you left them. A new game starts with them,
  and a save keeps them (a save from before this existed, or from the original game, keeps the buttons it stores itself). With
  the switch off a new game starts with all buttons off and a load restores what the save holds. One set for the
  machine, also in hot seat games; not in test games with computer players only.
- **Start site info** (#130): the map size and the distances to the edges on the landing site screen.
- **Reports screen** (#182, #192): opens on the tab you used last, and keeps the unit filter check boxes, in the save.
- **Message log filter** (#113, #264): the Messages tab has a switch for each kind of message (Combat, Radar, Production,
  Chat, Other; Radar holds the enemies spotted, Combat the attacks, kills and losses) and a double click on a message
  centres the map on it. Going straight from Messages to Score no longer leaves bits of the switches over the team
  lines (bug report 033, #263).
- **Lead change messages** (#265, on by default): the Begin turn message says when a computer player pulls ahead of you
  in working eco-spheres or points, or when you get ahead of all of them.
- **Message turns** (#206): a first column on the Messages tab gives the turn of each message (kept in saves).

### Warnings
- **Trapped builders** (#17, #40): warns before a building traps a builder. It also covers builders working or waiting to
  leave next to the site and engineers building on their own square.
- **Debris overflow** (#33): warns before a bulldozer collects more than it can carry.
- **End turn confirm** (#50): asks before ending a turn with unfinished tasks.
- **Crash report prompt** (#160): after a crash, the next start asks once at the main menu whether to make a bug report
  from the saved crash files, and shows where it went. On by default.

### Range circles
- **Ranges on grid lines** (#371, off by default): weapon and scan ranges follow the grid lines instead of a circle, so
  that every square inside the line is in range and every other one is not (`range_grid_lines`, Displays > Map;
  `src/rangeoutline.cpp`).
- Held keys draw the range circles of many units at once: own ground, own air and own scan, and the same three for
  enemies.
- Each circle has a colour button (#80). The enemy circles have their own default colours (dark red, purple, teal).

### Other
- The landing site label (the box with the square of the mining station).
- Survey toggle marks.
- Debug views show AI builder lines, eco-sphere points, bulldozer lines and the names of finished builders.

---

## 6. Panels, buttons, reports and warnings

- **Top bar:** Watch, Fast, Move, Tasks, Behavior and Events buttons in the End Turn style, left of End Turn; their
  captions are in the small capitals font. In a narrow window (4:3) the six share the room by the width of their
  captions, and languages with long words get shorter ones there. The tests check the layout at 15 window sizes in all
  7 languages.
- **Events panel** ([issue 8](https://github.com/davidasheets/max/issues/8), on by default): the Events button left of
  End Turn or the key Home opens a list at the right edge of the map of what happened since your last End Turn, with
  check boxes for units lost, units hit, enemies spotted, enemies firing and enemies destroyed, and the line "Turn 75
  starts" where your turn began. A click on an event centres the map on it. The list is kept in saves, one for each
  human player. Messages wrap beside the panel.
- **Top bar and Tasks panel in larger windows:** the wide buttons no longer show seams from the repeated edge of the picture.
- **Behavior button (#229):** opens a panel with a line per unit type that has modes: repair unit (Wait, Repair, Upgrade,
  Both), bulldozer, supply truck, surveyor, scout, AWAC and escort (Wait, Auto), and gun, anti aircraft, missile and
  artillery turrets (Wait, Sentry units, Sentry buildings, Sentry both; anti aircraft only Wait and Sentry units), and
  ground attack planes (#300: Wait, Sentry units, Sentry buildings, Sentry both; they start waiting as before). A
  click on a line shows the modes of the type; the one picked is the mode in which the units of the type that the
  player's factories and builders make from then on start (captured units do not). Without a choice units start as
  before (turrets on sentry against units, the others waiting). The rules that switch a mode off still win. The
  defaults are kept per player in the save, and the last ones picked start the next new game. Shift + click on a mode
  also gives it to every unit of the type the player has on the map (not those in factories, depots or transports),
  and a message says how many changed; while Shift is held over the modes the cursor reads APPLY TO ALL (#234). A click
  outside the panel closes it, as Esc does (#273). Controls switch `behavior_button`; not in network games.
- **Messages tab (#113):** a row of four switches hides kinds of messages (the choice is kept); two quick clicks on a
  message with a place close the screen and centre the map on its unit or point.
- **Economy tab (#13):** per-turn economy history, kept in saves, with charts for each total row. In debug view it cycles
  through the teams.
- **Turn overview (#57):**
  - Stores and their change per turn.
  - Units and buildings built and lost.
  - Gold spent on upgrades and research.
  - Score and the rank of the teams.
- **Save screens:** the Load/Save and Autosaves screens show the turn and date of each save.
- **Autosaves screen:** an Autosaves button on the Files screen lists the autosave and its backups (`autosave_backups`,
  default 6, set in the Rules dialog) for loading.
- **Key list (#162):** a Key list button on the More Preferences screen, and a key in a game (F9 by default, set on
  Controls > Keys), open a scrolling list of every key of the game with its current key: the fixed keys
  of the original game (map, game, units) and the keys of Controls > Keys as you set them. The Controls switch
  `key_reference` removes the button and the key.
- **Bug report key (#73):** F12 writes `bugreports/NNN/` with:
  - a screenshot;
  - the saved game;
  - the logs and the settings;
  - `units.csv`, every unit on the map with its order, task, hits, ammunition, cargo, auto modes, claim and target
    (#291);
  - an `info.txt`.

  It also works during computer turns. With Mark bug reports (#279, Rules > Safety, on by default; not
  in network games) the key first stops the game: clicks on the map mark units (yellow frame) and squares (red cross,
  Shift + click for the square under a unit), Enter goes on to a dialog for a description of up to five lines, Esc or
  Cancel drops the report. The marked units and squares (with ids, hits and orders, and what stands on the squares) and
  the description go into `info.txt`, the map with the marks into `marks.bmp`. New reports take the number after the
  highest one, so the numbers of deleted reports are not used again.
- **Bug report viewer (#278):** the Reports button of the Load screen (main menu and Files menu) lists the reports,
  newest first, with their screenshot, the marked map, `info.txt`, the end of the log and the settings; reports can be
  marked and deleted, their folder opened in the file manager, and the game of a report loaded.

---

## 7. Keys

All keys are on the tab Keys of the Controls dialog:

- **Orders, groups and others:** Fill (Q), Empty (E), Repeat build (C), Clone (K). These are letters that must not clash with map keys or popup
  letters. Store group (Ctrl) and Select group (Alt) are held with a digit 1 to 9 for the control groups. Key list (F9) opens the
  list of all keys (#162). Record building set (F10) records a building set (#191). Build hotkeys switches the build
  hotkeys (#243) and Clear build hotkeys takes them all away.
- **Range and map displays:** the held keys for own and enemy ground, air and scan ranges (Shift, Ctrl, Alt by default), the
  Survey toggle (Tab), the Events Panel key (Home) and the Bug report key (F12). Any key the map does not use can be chosen.

---

## 8. Settings menus

- **Languages (#116):** every text this port added is also in French, German, Italian, Spanish and Russian, in the terms
  of the original game.
- **More Preferences hub (#65):** buttons Rules, Displays, Controls, Key list (#162) and AI, and the Original game check box (#101).
- **One dialog style:**
  - Tabs with groups of rows in two columns, 600 pixels wide ([issue 8](https://github.com/davidasheets/max/issues/8));
    the wheel and Page Up and Page Down change the tab. `src/settingspages.cpp` has the rows, `src/settingslayout.cpp` their
    places.
  - Check boxes for switches, named choices, numbers and keys. A row that needs another one is indented below it.
  - Help text with the name of the row when you point at it.
  - Defaults puts back the open tab only, Cancel drops the changes of all tabs, Done keeps them.
  - The AI dialogs too: the AI economy shows all values at once and has a tab for each computer player.
- **Colour buttons (#65, #80):** a colour button on every row with a colour opens a 32-colour grid to the right of the
  button. Colours follow Cancel and Done.
  - The Reset color button (#81) puts back only the colours of the open tab; Defaults puts back only the values. It is only on tabs with
    colours ([issue 8](https://github.com/davidasheets/max/issues/8)).
- **Texts** ([issue 8](https://github.com/davidasheets/max/issues/8)): the switches of Rules say On and Off like those of the other dialogs (they
  said Yes and No), and the button of the bug reports on the Load screen says so
  (it was "Reports", like the reports of the units).
  - Upgradeable buildings and upgradeable units have a colour each (`color_upgradable`, `color_upgradable_units`; a settings
    file without the second takes the first for both).
- **Displays:** tabs Map, Units, Enemies, Panels and Messages.
- **Controls:** tabs Building; Turns, moves; Buttons, mouse; and Keys (Fast computer turns and Slow AI in your view #139, queued moves
  and the five auto unit move times).
- **Rows for preferences:** Coordinated surveyors (Rules > Auto units), Autosave backups (Rules > Safety, 1 to 50) and
  the Random map button, Map editor buttons, Loadouts button and Even/odd site button switches (Controls > Buttons, mouse)
  have a row.
- **Settings file:** `settings.json` is merged on install instead of overwritten.

---

## 9. AI controls

Everything is on the AI screen (AI button of More Preferences, or from the Options Menu). It can be set for all
computer players or for each one separately (`AI_TEAM_1` to `AI_TEAM_8`), and is kept in saves.

### AI targeting
- *(Retired in upstream merge)* Upstream `klei1984/max` (`0309be0c`) removed the AI target-team concept; computer players
  now treat all enemy teams as valid targets. See section 16 for details of what was removed.

### AI economy
- **Values:**
  - surplus raw / fuel / gold;
  - stockpile weight, factory divisor and factory every N turns;
  - economy first;
  - minimum mines, mine every N turns, maximum mines;
  - surveyors and coordinated surveyors;
  - defense depth and defense orders;
  - early defense (turrets first until a turn), artillery turrets, radar cover (all buildings in a radar's scan);
  - eco-spheres early (without the air plant, at a higher priority) and the eco-sphere share (eco-spheres per 10 factories);
  - give up repairs (units that wait for a repair shop without progress are let out) and stealth watch (corvettes and infantry kept at the base after stealth threats);
  - attack margin (an attack needs 125, 150 or 200% of the required damage projected to start and to go on) and attack gathering (50, 75 or 100% of the units of an attack must be near its leader before it moves on; a unit in assault range holds until then, and the attack goes on after 5 turns without it);
  - points chase (a team 20% and at least 20 points behind the victory point leader after turn 40 plans eco-spheres early at a share of at least 10, until within 10%), eco-sphere cover (every eco-sphere gets a turret of each type first) and factory spare (one more factory per 6, 8, 10 or 15 raw of spare mining capacity);
  - builders (mines per builder) and first factory;
  - mines per factory, mine cover, material priority, survey first;
  - build speed (#45), including By spare mining (factories go x2 / x4 while the mining capacity exceeds the raw use by what that costs).
- **Build speed modes:** By strategy, Original, x1 only, By need, Prefer x4, By surplus, Early rush, Military x4.
  - New custom games use By strategy; old saves and campaigns keep Original.
- **Presets:** Balanced (the original game), Expansion, Industry, Turtle, Large Map, Fortress, Early Economy.

### Other AI settings
- **AI research weights (#29):** a weight per research topic, with presets Balanced, Firepower, Long range, Armoured,
  Mobile and Cheap units. These steer the research topic and gold upgrades.
- **AI strategy:** the strategy dialog on the AI screen, and per team on the choose-player screen.
  - **Auto picks by map kind (#193):** a computer team on Auto (level Average and up) measures the map at the start:
    the share of all land in the largest land mass makes it a continent map (65% or more), an island map (45% or
    less) or a mixed map. It then picks among the strategies that did best on that kind of map in a 336-game test:
    continent maps Combined arms, Fast attack, Missiles, Vanguard, Apex; island maps Vanguard, Air, Apex, Fortress;
    mixed maps a blend (Sovereign and, on islands, Combined arms were dropped after test plan 8, AI version 32). A strategy another computer team already plays is a third as likely.
    Against three teams on the old Auto choice it took 37% of wins (even 25%) and 1.23x the points (test seeds 3 and
    4, all 24 maps). Clueless and Apprentice teams keep the old choice. (AI version 30)
  - The new Fortress strategy is picked by Auto only on island maps.
  - Evolved strategies Vanguard, Apex and Sovereign: they play like Defensive (turrets, clan, start units, build
    orders) with the evolved AI economy values (Surplus fuel, Stockpile 10, Mine cover, Artillery turrets, Give up
    repairs, Attack margin 150, Attack gathering 100), research weights (Attack 225, Scan 275, Cost 25) and economy
    phases (early until turn 35, mid until 75); Apex and Sovereign also run a built-in trained MLP commander
    (`aicommander_weights.hpp`).
  - Builder strategy (from the elim144 evolution runs): starts like the Engineers Full loadout (scout, surveyor, two
    constructors with cargo, engineers, then upgrades for radar scan, gun and missile turrets and builder speed, and
    more engineers with the gold left), with its own AI economy values, research weights (Shots 125, Range 250),
    phases (early until turn 35, mid until 60) and counter-building. `docs/ai-presets.md` compares the four presets.
  - **Creeper** (#311, first version): Builder that also pushes a chain of towers toward the nearest enemy mine it knows. Each
    missile turret stands just inside the reach of an older one, gets a radar, a gun turret and (once enemy aircraft were
    seen) an anti-air turret beside it, and is connected to the base, so that it can be upgraded. No tower starts where
    the ground around it is out of view or a known enemy reaches it.
  - Evolved Auto picks one of Vanguard, Apex, Sovereign, Builder and Creeper. Auto picks Vanguard and Apex by map
    kind (#193) and plays them with their settings, and since AI version 58 the Creeper in elimination games, but not on
    continents under 128x128 (#320); Sovereign and Builder only by choice. Since AI version 60 (#363) Auto also picks the
    Creeper in games with a turn limit of 200 or more (53% instead of 25% wins in Test Plan 36), and Apex only rarely in
    elimination games on continents from 128x128 on (0.63 of the assets of Auto there).
  - Range race of Builder and Creeper (#310, since AI versions 61 and 62, `src/airangerace.{hpp,cpp}`): while a
    known enemy tower, siege unit or bomber reaches (nearly) as far as its own weapons, the team puts up to half of its
    upgrade gold and all research into the range of missile launchers, missile turrets and anti-air turrets, mines more gold
    and refines it sooner. Once its launchers outrange the known towers it builds more of them. In test games Builder is 3 to
    4% and the Creeper about 5% stronger with it, and both lose 11 to 12% less value.
  - More missile launchers for Builder (#310, since AI version 64): once it knows an enemy tower, half of the units its
    plants choose are missile launchers until it has 12, and from the fourth extra vehicle plant on every other one is a
    heavy one, which builds them. In 200-turn test games Builder is about 9% stronger with it and destroys a third more
    turrets; against Auto the gain comes from rich resources only.
  - The first turrets at once for Builder and Creeper (#364, since AI version 65): until turn 40 the first two gun
    turrets are built at x4 and the first radar and missile turret at x2, before the other jobs of the engineers, as long
    as their load pays for it. In 200-turn test games against Auto on continents 42 instead of 67 of 256 teams were
    knocked out, and they ended about 7% stronger; they did not win clearly more games.
  - Builder and Creeper in games decided by points (#321, since AI version 59, `src/pointsrace.{hpp,cpp}`): when a rival
    is heading for more victory points, they build the eco-spheres they need to pass it, up to two at a time before the
    mines that wait for a constructor. In 200-turn test games wins went from 12% to 38% (Builder) and 19% to 42% (Creeper).
- **AI difficulty (#163):** the AI Difficulty dialog on the AI screen changes the difficulty level of the game, or of one
  computer team (or sets it back to Game), in a game being played.
  - Everything the level decides (what a computer team builds, upgrades, attacks and risks, its build speed, upgrade cost
    and mine output) uses the level of that team.
  - Computer cheating was removed in the upstream `klei1984/max` merge (`b49c5055`; see section 16).
  - The per-team levels are kept in the save file; an older save gives every team the level of the game.
  - Campaign, scenario and network games use the level of the game for every computer team and keep it locked.
  - Outside a game (More Preferences from the main menu, AI on the Options Menu) the dialog sets the `opponent` level
    that the next game starts with.
- **Per-team AI phases, switches and MLP commander (#167, #170):** autoplay and AI config support per-team Early/Mid/Late
  economy phase overrides (`phases`), the Auto strategy choice (`smart_strategy`: 0 by map kind as in a game, #193;
  1 the fixed rule combined arms, or air/sea when all land is islands; 2 the original map scores), threat-weighted counter-unit
  production (`counter_build`), and an optional pure-C++ `32 -> 24 -> 16` tanh MLP macro-commander (`AiCommander`)
  evaluating spotted game state every N turns.
- **Computer loadouts:** see section 1.

---

## 10. AI behaviour changes

**The economy**
- **Fuel:**
  - Computer players keep a fuel margin for one more generator.
  - They switch their fuel mines on first at the start of a turn.
  - They use spare mining capacity, through the rule.
- **Mines:** mines for the minimum take any rich enough site. Turrets planned in the same turn get squares of their own.
  A team waiting for its first factory still gets the plant it needs for builders.
- **Early economy:** with Material priority on, the computers use Max Material and keep the last 24 material for
  planned mines.
- **Growing the economy (#225, #271, AI version 31):** computer players of level Average and up keep 3 constructors and
  one more every 10 turns (they had 5-7 at turn 200, a human player has many more); stored material beyond 100 that
  waits unused asks for one more factory per 50; mine sites on land come before sites that need water platforms (those
  waited for tens of turns). Against three teams without it: 27-34% wins (even 25%), points share 1.04-1.13 (about 250
  test games). Building mines beyond the needs was tested and left off: with the same
  builders it cost eco-spheres and points.
- **Computer players spend their gold sooner (`TaskManageBuildings::PlanRefineries`, `src/taskmanagebuildings.cpp`):**
  gold refineries, which turn mined gold into upgrades, waited behind all factories while more gold stores were built.
  From eight mines on, the refineries that the mined and stored gold can feed are as urgent as stores. (AI version 50)
- **Nothing mined is lost in full stores (#372, `src/aistores.cpp`):** computer players lost about a tenth of the material
  and half of the early gold they mined because no store had room for it. All of them now build at x2 while their
  stores for material are more than half full and at x4 above three quarters, order stores for the material of the next
  3 turns (first in line when the next turn has no room) and for the gold of the next 6 turns, also while a gold
  refinery is on order, and build refineries at x2. With Build speed on x1 only they order the stores in time but
  build nothing faster. Test plan 45 (1,024 games): Builder teams with all rules clearly stronger; for the other
  strategies the faster building was clear, all rules together came out about the same. (AI version 66)
- **Material that piles up (Builder strategy):** raw material that would pile up within 10 turns at full mining already asks
  for factories, constructors and engineers. The other strategies wait until it is stored. (AI version 52)
- **Holding rich ground (#227, AI version 44, the check at the mine site since 46):** computer players score and proactively claim one rich land-reachable
  surveyed deposit (within 22 steps over land/coast via `AiChokepoint_BuildLandReachableMask`) once turn >= 45, core
  factories exist, >= 2 ground turrets are built, and no known enemy threat is within 16 squares of the deposit (before
  AI version 46: of the base, although the mine can be 22 or more squares away); they also give mines
  priority turret cover (and AA when enemy air share >= 0.15) and boost forward-facing land chokepoints from turn >= 30.
  In test plan 20 (352 paired games across Auto, Turtle, Air and Rush), it gained
  +283 assets (`z=+2.59`) and +6.6% wins (`z=+2.41`) with zero matchup regressions. The check at the
  site was not behind in test plans 22 and 23. Autoplay switch `hold_rich_ground=0` turns it off, `1` checks at the base.

**Units and fighting**
- **No cheating, no peeking, no single target team (upstream `klei1984/max`):** computer players no longer cheat, no
  longer lock onto a single target team, and no longer peek at unseen enemy units or facilities. Spotted units retain
  their last-seen position when leaving sight, and attack threat maps, scan upgrades, and defense reserve planning use
  spotted/last-seen information only.
- **Overhauled attacks and defense reserve (upstream `klei1984/max`):** attacks press on with units on site after a
  kill, commit more units, scale attack slots, keep idle taken units occupied, and log an attack census; defense reserve
  goals were updated and reserve units avoid wasting shots needlessly.
- **Upgrades:** the AI upgrades its units with repair units when the rule is on.
- **Pick-ups:** waiting builders are picked up by transports.
- **Attack requests:** the attack reserve keeps at most max(4, 2 x factories) open requests; in the original a factory
  that could not start its unit made tens of thousands of tasks in one turn and hung long games.
- **Builder requests:** a unit order that is dropped also drops its request for a factory, and an order that is put
  back asks again only when its earlier request is gone. In the original a damaged unit asking for a repair unit in
  every tick piled up hundreds of thousands of open requests, and every tick of the game slowed to a crawl.
- **Unloading:** a transport that finds no square to unload its passenger waits for its next turn. The original
  spiralled over the whole map with one path search per square, again and again in the same turn, which could stall a
  game for many minutes. Since the second `klei1984/max` merge the search marks the reachable squares once (upstream);
  the wait for the next turn after a failed search stays.
- **Transport matching (#95):** sea and personnel transports are only handed to transport tasks whose clients they can
  reach, check unit compatibility and total capacity (loaded + queued), claim opportunistic pickups so two transports do
  not race for the same unit, prefer delivering loaded passengers over equal-distance detours, and do not abort an
  in-progress delivery when a new client joins.
- **Damaged scouts and AWACs** *(also fixed upstream: defect 274)*: a recon unit below half of its hits is not taken as the spotter of an attack. In the
  original the computer could spend a long turn taking a damaged scout or AWAC out of repair and sending it back over
  and over (hundreds of thousands of repair tasks in one turn).

---

## 11. Bug fixes

Bugs of klei1984's M.A.X. Port that are fixed: of the release v0.7.2, or, where marked *(after v0.7.2)*, of his later
code that this branch started from (his main branch of 2026-10-15, not in a release).

> **Upstream handoff status:** The fixes in **Crashes and hangs** and **Game logic** below (excluding items already fixed upstream) were packaged and sent to klei in `klei-bug-fixes.patch` (based on `klei1984/max` `711b3deb`). Any new bug fixes that also apply to upstream `klei1984/max` are recorded separately under **New upstream bug fixes (post-`klei-bug-fixes.patch`)** below.

### Reported on GitHub

Bugs reported as [issues of this repository](https://github.com/davidasheets/max/issues) that are fixed. The ones marked
*(original bug)* are in klei1984's code too, the others came with features of this branch.

- **Crash with Watch or Fast below the Preferences** ([issue 1](https://github.com/davidasheets/max/issues/1)): the two buttons stayed active below open dialogs,
  and the Preferences window took their keys for controls of its own. They are off below a dialog now like the other
  buttons of the top bar, and the window ignores keys that are not its own.
- **Freeze after picking lines with Cont** ([issue 2](https://github.com/davidasheets/max/issues/2)): lines picked while the engineer built the first square of
  its line started at the engineer instead of at the end of the line, and at the next turn the game hung and filled the
  memory. They start at the end of the engineer's path now, and a line that is not straight is not drawn.
- **Crash after scrolling the mission goal** ([issue 3](https://github.com/davidasheets/max/issues/3)): the numbers on rubble and survey markers left their large
  font set, so the text was drawn past its window. Both restore the font, and the dialog sets its own.
- **Popup menu of another unit** ([issue 4](https://github.com/davidasheets/max/issues/4), *original bug*): the menu of a unit stayed open when another unit was
  selected by a box or in the reports, and its keys then gave the new unit orders it cannot take, which could crash. It
  closes now.
- **Crash with G or F on the landing site screen** ([issue 5](https://github.com/davidasheets/max/issues/5), *original bug*): the keys of Grid and Find used
  buttons that are not there yet; they do nothing on that screen.
- **Units with moves left** ([issue 6](https://github.com/davidasheets/max/issues/6)): the line of the Tasks panel, the kind M of the cycle buttons and the End
  Turn question also counted units that wait for orders without any moves. They count units that can still move.
- **Groups that drive to a wrong place** ([issue 9](https://github.com/davidasheets/max/issues/9), *original bug*): once the leader of a group had arrived,
  the other units got a new target at the end of the turn, counted from an old or empty target of the leader, and often
  drove to the corner of the map. Units on their way now keep their own targets, and those that have arrived stay.

Found by playing, not reported as an issue:

- **Lines of the last game in a new one**: a new game in the same session kept the chained lines of the engineers of the
  game before, and the first engineer that moved showed them and could go on with them. A new game and a load now start
  without them, without lines that were just being picked, without an open new spread of the research centers, and
  without the submarines and infiltrators computer players remembered from the last game.
- **Picking that went on after End Turn**: lines being picked with Cont stayed open in the next turn, and lines picked
  with Shift for a new Path or series were lost with the whole build. End Turn now gives the builder the lines picked so
  far, like a right click, and ends the picking; the line the mouse is on does not count.
- **Lines left on the screen after Stop**: when an engineer with chained lines was stopped, only the line it was
  building disappeared, the frames of the lines after it stayed until that part of the map was drawn again. They go at
  once now.

### Crashes and hangs
- In a small window (640x480) clicks in dialogs that do not fit over the map counted from the wrong place: on the Economy
  tab a click on the right column opened the chart of the left one. A dialog now takes its real position.
- Handing a human team to the computer (in the Preferences, or an autoplay run of a save) no longer crashes when one of
  its builders reports a finished building that is not there any more; the computer leaves that builder alone.
- *(also fixed upstream: defect 279)* The path search could loop until memory ran out (`std::bad_alloc`); the destination square is not expanded.
- A builder whose construction site is gone ends its build (logged) instead of crashing (the `SpawnNewUnit` assertion).
- A computer player ending its turn while the Files menu is open does not crash.
- An escort whose target is gone, and a unit that loses its path in the middle of a step, do not crash.
- The **fuel freeze:** storage never goes below 0 and generators without fuel go off. In the original a negative stock
  left a complex unable to run anything for the rest of the game.
- Units waiting in the attack queue are put back into it after a load, and stuck fire orders are dropped, so the end of
  a turn is not blocked forever.
- *(also fixed upstream: defect 337)* A finished factory unit stranded in its factory is brought out before the factory builds again (the assertion
  `unit->storage > 0`).
- A turn could never end when an own constructor waited in the finished 2x2 road, bridge or platform block on the way of
  a repair unit or supply truck on auto that drove to a complex for material: the way was planned through the block, which
  no unit may enter, and the unit set out again and again. Ways now go round such a block for all units, and the drive for
  material and auto surveyors no longer repeat a move that led nowhere after the turn has ended (#314).
- The game stood still for 10 seconds when an infiltrator disabled a builder that was still on its finished 2x2 site, or
  that another infiltrator had just disabled: it waited for the builder to stop, which it never did (#313).
- Three ways a computer turn could never end, found in random AI test games: an infiltrator destroyed while it
  disabled or captured a unit was told to wait afterwards, which stopped its explosion half way, and the end of the turn
  waited for it for ever; a bulldozer stopped by an infiltrator in the middle of clearing got its clearing order back
  from its task while the game waited for it to stop; a computer player ordering units to kill a target could pick a
  unit type that does no damage to it (an infiltrator) and requested such units without end until the memory was full.
- A building given an order while it was still growing (for example a mining station set up by a master builder
  that came under fire) could go back to growing on every tick, and the turn never ended.
- The production planner does not try to switch off a building that is blowing up. When a complex was short of
  power or material at the moment one of its mines exploded, it picked that mine again and again, and the turn never
  ended.
- A building that finishes growing next to a building that is blowing up joins a complex without crashing.
- *(also fixed upstream: defect 312)* A constructor stepping into its construction site when a building of another team, finished on an overlapping square
  it could not see, removes the site gives up the build instead of crashing.
- *(also fixed upstream: defects 315, 316, 320)* A computer bulldozer sent to scavenge rubble where a large pile lies over a small one could be handed the job and
  give it back many thousand times a turn (the pile it checked for danger was not the one it was sent to clear), and
  late turns of that computer player took a minute each. It now picks only piles it can clear.
- *(also fixed upstream: defect 269)* The list of computer units waiting to react to an enemy took the same unit again each time an enemy came in range
  and kept units that could not react, growing to tens of thousands of entries in long games; it was walked on every
  tick, which made late turns of long games several times slower. A unit is in it once, destroyed units leave it.
- An attack whose target is already gone does not crash when a scout or other spotter is offered to it.
- *(also fixed upstream: defect 325)* A damaged unit whose repair unit cannot reach it, or a unit out of ammunition whose supply truck or cargo ship cannot
  reach it, no longer asks for that same unit again and again for the rest of the turn (a computer turn could take
  over a minute, or never end); it tries again the next turn.
- A unit waiting to fire back whose target was lost in the same moment no longer crashes the game.
- *(also fixed upstream: defects 276, 277, 278, 283)* An infiltrator whose target is destroyed while it works on it does not crash the game; there is nothing left to
  disable or capture.
- A computer player whose end-of-turn checks keep waking its tasks ends its turn after 40 rounds of them. The
  original could keep a team busy for ever, and the game waited for it (a turn that never ended).
- A computer player waits only for its own units (moves, building, loading, transfers) before it ends its turn; combat
  still keeps every computer player awake. In the original any unit moving anywhere woke every computer player, so a
  team that was done ran its whole end of turn again in every pause of the other teams' moves; in simultaneous games
  this made late turns about twice as slow.
- A unit in a computer repair shop gets at most three repair, reload or upgrade orders a turn (an order the shop could
  not carry out, for lack of material or gold, was given again in every round of the end of the turn), and a unit a
  computer transport let out is not loaded again in the same turn (it boarded again at once and was let out at the same
  square, round after round). A transport whose transport task found no unit it could reach is not asked for by the
  team's other transport tasks again in the same turn (it went from one to the next many times a turn).
- *(also fixed upstream: defects 280, 292)* A computer builder that has already stepped off the building it finished waits for the building to finish appearing
  instead of getting a new activation job thousands of times a turn (about 2% faster computer turns).
- *(also fixed upstream: defect 250 update)* A destroyed bridge is taken out of every unit list. A bridge that was raised for a ship could be listed twice, and
  the copy left behind kept the end of the turn waiting for ever.
- *(partially fixed upstream: defects 158, 275, 286, 330)* A scout or fast boat that an attack gives back because it cannot reach the target is not taken back by the same
  attack in that turn (the computer could spend a minute taking it and giving it back). The same holds for a unit the
  attack gives back because it cannot attack the target (an infiltrator against a scout, a submarine against a gun
  turret on land), which its kill task took again at once; an attack swaps its spotter for a nearer one at most once a
  turn (two attacks swapped their spotters back and forth); and a unit sent out of the way of a building site that
  finds no path to a square is not sent to that square again in the same turn.
- *(also fixed upstream: defects 323, 334)* A computer unit that cannot find a site for a frontal attack on a target no longer starts a new frontal attack on
  that target over and over for the rest of the turn (computer turns of more than a minute); a team starts at most three
  frontal attacks on one target per turn.
- *(after v0.7.2)* A building that sinks when the water platform under it is destroyed gives back its connections
  and leaves its complex. Before, its neighbours kept a connection to it and the game crashed when one of them was
  removed later.
- *(also fixed upstream: defects 285, 288)* A computer player's attack no longer keeps targets that are already gone. Before, an attack that had taken over
  or still listed the order to destroy a vanished unit could crash when it looked at that target again.
- A building that was finished and waited for its builder keeps no connection to a neighbour that was destroyed
  meanwhile; its connections are worked out again when the builder takes it over.
- *(also fixed upstream: defect 304)* A building that is blowing up no longer counts for the power and life support of its complex, so the production
  planner does not count power plants or habitats that are about to be gone (wrong power and worker totals).
- Repairs, transfers, reports and the computer player's material orders do not crash when a building has just left
  its complex because it was destroyed.
- End-of-turn waits no longer hang on multi-unit group moves where one unit already has a path and another still needs
  a path request, on stale delayed attack targets of an eliminated team, on auto surveyors scheduling new tasks after
  the human player has ended the turn, or on loading/exiting during a turn-based end-of-turn wait.
- *(also fixed upstream: defects 277, 278)* An infiltrator whose target is destroyed while the sabotage animation is in progress expands cleanly instead of
  stalling or crashing.

### Game logic
- A bulldozer clearing large (2x2) debris collects the squares of that pile only, each pile counted once; the original
  game counted the 2x2 squares from the bulldozer's own square, which also swept up small debris next to the pile when
  the bulldozer stood on another square of it (#238; this was the rule "Bulldozer pile fix" before).
- **Large sites (#148, original bug):** a constructor building a 2x2 building and a bulldozer clearing a 2x2 pile count as standing on all four squares for every "next to" check between two units (transfer, repair, reload, Fill and Empty, the auto tasks), not only on the square they stand on.
- **Build list:** a click during the scroll animation builds the unit that was clicked.
- **Zero-health surveyor (#36):** units picked up in the middle of a move leave no stale map entries, and loading repairs
  such entries (rule Remove lost units).
- **Unit ids** *(also fixed upstream: defect 295)*: upstream `klei1984/max` moved unit ids from 16-bit per-team counters to a 32-bit global counter
  (`uint32_t`, `UnitInfo::NO_ID`); units of older saves that share an id are renumbered on load.
- **Mining shortages:** see the rule Use spare mining.
- **Clearing bulldozers:** units could not fire at a bulldozer clearing large debris from the squares of the pile
  that are in range but not the corner square, although the cursor showed an attack (rule Hit clearing bulldozers).
- **Message log** texts are freed the way they were allocated.
- **Aircraft tried to leave their hangar in every round of the end of a turn:** an aircraft without moves left cannot
  take off, and the computer player ordered it out again and again until the 40-round limit; it now waits for the next
  turn, and a unit tries to leave a building at most three times a turn.
- **A transport could count a unit it did not hold:** a unit keeps the transport that unloaded it as its parent, and a
  later shrink stored it into that transport from far away (the unit vanished from the map, and the transport counted
  one unit too many after the unit was given new orders); a unit is now only stored into a container next to it.
- **Factories started and stopped in every round of the end of a turn:** a computer factory whose unit was no longer
  needed (another unit had met the request) stopped its build, and the next request started it again a moment later,
  until the 40-round limit ended the turn; the factory now waits for the next turn after such a stop.
- **Builders with negative material:** a constructor or engineer with three turns of building left (at x1) and
  19-23 material (constructor and engineer costs) could be given an x4 turn costing 24 at the start of a turn, ending
  with negative material; the check for finishing the last x2 and x1 turns as one x4 turn compared the build rates
  instead of their costs.
- **Turn based games could hang at the end of a turn:** a computer unit leaving its building tried a square that
  looked open but had no path again after every failed move, and the game waited for that unit for ever; it now tries
  three times a turn and waits for the next turn.
- **Memory errors found with AddressSanitizer:** a computer unit deciding whether to keep a shot for reaction fire read
  past the end of its list of teams when alien units were spotted; a sea transport sent to the waypoint of a move
  that had none *(after v0.7.2; also fixed upstream: defect 290)* made the path search read outside the map (it now finds no path).

### New upstream bug fixes (post-`klei-bug-fixes.patch`, not yet sent)
- **Crash at the start of a game without sound (`SoundManager`, `src/sound_manager.cpp`):** when the sound device could
  not be started, the first move of the map view used the list of sound effects, which does not exist then. The volume
  sliders and the sound effects switch of the Preferences had the same fault. The game now plays on without sound.
- **Two targets of an attack taking a unit from each other without end (`TaskKillUnit`, `src/taskkillunit.cpp`):** a
  unit on its way to a target carries tasks of the whole attack, which rank below every target task, so two target tasks
  of one attack could take the same unit (seen with an infiltrator) from each other for the rest of the turn. A target
  task now takes the same unit at most 3 times in a turn. (AI version 48)
- **Disabled units no longer fire back (`UnitsManager_CheckDelayedReactions`, `src/units_manager.cpp`):** a unit that an
  infiltrator disabled while it waited to react to an attack got the order to fire all the same, which ended the disable
  at once and left the unit without vision until it moved (failed check in `HeatMap::Remove`). (AI version 49)
- **Units destroyed twice (`UnitsManager_ProgressExplosion`, `src/units_manager.cpp`):** a sea mine hit twice at once got
  two explosions and each destroyed it, so the loss counted twice and other units of the team lost a little vision (the
  same failed check). The second explosion only shows now. (AI version 49)
- **Builders lost in air transports (`TaskGetResource::EndTurn`, `src/taskgetresource.cpp`):** a computer player's builder
  that was to give material to another one, and that an air transport picked up at that moment, did the transfer from
  inside. That replaced the transport as its parent, so nobody let it out again and one place in the transport stayed
  taken. The other builder now looks for another source. (AI version 51)
- **Disabled buildings that worked on (`GameManager_SpawnNewUnits`, `src/game_manager.cpp`, `AiPlayer::BeginTurn`,
  `src/aiplayer.cpp`):** a factory disabled by an infiltrator kept building, and its next finished unit ended the
  disable early; now it goes on with the unit when the disable is over. Computer players switched their disabled mining
  stations, eco-spheres, research centers and communication towers on again at the start of the turn; now they wait for
  the end of the disable. In both cases the scan area of the building was not put back on the map, and its next removal
  failed the check in `HeatMap::Remove`. (AI version 47)
- **A builder let out by the wrong building (`TaskActivate::Activate`, `src/taskactivate.cpp`,
  `UnitsManager_ActivateUnit`, `src/units_manager.cpp`):** a computer player's builder that stepped off its finished
  building into a sea transport was let out by the building. It jumped back beside the building and the transport went
  on counting it, so it had one place less for the rest of the game (failed check in `GroundPath::Execute`). Now the
  transport lets it out, and no container lets out a unit that is inside another one. (AI version 47)
- **Computer turret holding fire on a 2x2 building in range (#269, `AiAttack_SelectTargetToAttack`,
  `AiAttack_CanAttack`, `AiAttack_EvaluateAssault`, `src/aiattack.cpp`):** the computer's choice of targets measured the
  range to the upper left square of a 2x2 building, while the shot itself (`AiAttack_ProcessAttack`,
  `UnitsManager_IsWithinAttackRange`) goes to its nearest square. A missile launcher that reached the near squares of a
  mining station but not its upper left one never picked it as a target and held fire. The choice now measures to the
  square the unit fires at (`UnitsManager_GetAttackPosition`), the same rule as the shot. (AI version 29)
- **Computer units moving back and forth between two squares in a turn (#277, `TaskClearZone`, `TaskMove`,
  `TaskRetreat`):** a unit the clear zone task moved off a square for another unit went straight back to it, with the
  stop of its own move cut short by danger (`TaskMove::CutAtTurnStop`) or as the nearest safe square of a retreat
  (`TaskRetreat::Search`), was moved off again, and so on until its movement points ran out (seen with scouts). The
  clear zone task records the squares it moved each unit off in the turn (`TaskClearZone_RecordCleared`, not saved),
  and the move and the retreat do not stop on them again that turn. (AI version 29)
- **Heap overflow when loading a game after a game on a larger map (`AiPlayer::Init`, access violation):**
  `AiPlayer::FileLoad` (`src/aiplayer.cpp`) allocates the computer player's `info_map` and `mine_map` with the width of
  the loaded map but did not set `dimension_x`, the count by which `AiPlayer::Init` and the destructor free them, so it
  kept the width of the map played before. Loading a game on a smaller map after one on a larger map, and then any other
  game, freed past the end of the arrays (seen as a crash at the third load). `FileLoad` now sets `dimension_x`, and the
  constructor starts it at 0.
- **Use-after-free in `TaskClearZone::SearchMap` / `EvaluateSite` (`SIGSEGV` or heap corruption):** the computer
  player's clear-zone search runs over several ticks and keeps the unit standing on each square as a raw `UnitInfo*` in
  `ZoneSquare` (`src/zone.hpp`, held in an `ObjectArray`, so no smart pointer). When that unit was destroyed and freed
  between two ticks, `Task_IsReadyToTakeOrders(zone_square->unit)` read freed memory (seen as a crash in
  `RemindAvailable::Execute` / `UnitInfo::GetTask` or `free(): corrupted unsorted chunks` later on). `ZoneSquare` now
  also keeps the unit's id and `ZoneSquare::IsUnitAlive()` (`src/zone.cpp`) checks that the id still finds the same unit
  and that it is not destroyed; `TaskClearZone::SearchMap` (`src/taskclearzone.cpp`) skips the square otherwise.
- **Use-after-free when cancelling path requests (`TaskFindPath::CancelRequest`, `PathsManager::RemoveRequest`):**
  cancelling a path request runs the task's cancel callback, which can issue a new path request for the same unit
  (for example `TaskMove::Finished` -> `TaskFrontalAttack::IssueOrders` -> `TaskMove::Search` ->
  `TaskFindPath::Init` -> `PathsManager::RemoveRequest(unit)`), so the unit's requests were removed and cancelled a
  second time inside the first cancel: the nested cancel freed the `TaskFindPath` that the outer
  `TaskFindPath::CancelRequest` (`src/taskfindpath.cpp`) still wrote to, and *(after v0.7.2)*
  `PathsManager::RemoveRequest(UnitInfo*)` (`src/paths_manager.cpp`) went on over a queue that the nested call had
  changed. Seen when an infiltrator captured a unit (`UnitInfo::ChangeTeam`). `CancelRequest` now clears its request
  and parent before the callback and keeps itself alive, `TaskPathRequest::Cancel` (`src/taskpathrequest.cpp`) takes
  its task first, and both `RemoveRequest` functions take the requests out of the queues before cancelling them (the
  same order of cancellation as before).
- **Computer turn that never ends, a frontal attack waiting for an attack that was never ordered
  (`AiAttack_EvaluateAttack`, `AiAttack_FindAttackSupport`):** `AiAttack_EvaluateAttack` returned true ("attacking")
  also when `AiAttack_ProcessAttack` could not order the attack (target out of range, no attack radius), and
  `AiAttack_FindAttackSupport` returned true ("support found, wait for it") for every unit that could attack the target
  whether it was ordered or not; the list it searches includes the waiting attacker itself. Nothing happened, and
  `TaskFrontalAttack::IssueOrders` (`src/taskfrontalattack.cpp`) appended another end-of-turn reminder for the same task,
  for ever: in a simultaneous-moves game the team never finished its turn (seen with a submarine 7 squares from its
  target, 128 evaluations a second, each going over all units). Both functions (`src/aiattack.cpp`) now count only an
  attack or support that `AiAttack_ProcessAttack` ordered; this changes the computer player's decisions where an attack
  could not be ordered.
- **Infinite loop when an infiltrator disables a mobile builder (`UnitInfo::BusyWaitOrder`):** when an infiltrator
  disabled a mobile constructor, engineer, or bulldozer in `ORDER_BUILD` / `ORDER_CLEAR`, `UnitsManager_DisableUnit`
  called `parent->BusyWaitOrder()`, which looped `while (orders != ORDER_AWAIT)` without checking whether the target
  unit was destroyed (`hits <= 0`, `ORDER_EXPLODE`, `ORDER_STATE_DESTROY`), transitioned to `ORDER_IDLE`, or stalled
  (freezing the game at 100% CPU forever). `UnitInfo::BusyWaitOrder` (`src/unitinfo.cpp`) now exits on death/idle or
  after a 10 s safety timeout, and `UnitsManager_DisableUnit` (`src/units_manager.cpp`) returns early if the target was
  destroyed during the wait instead of overwriting `ORDER_EXPLODE` with `ORDER_DISABLE`. (`50aea4fa`)
- **Infinite stealth-unit sidestep deadlock (`UnitInfo::AttemptSideStep` / `GroundPath::Execute`):** when stealth sea
  units of opposing teams (submarines / submerged personnel carriers) collided in a 2×2 square, `AttemptSideStep`
  (`src/unitinfo.cpp`) checked adjacent squares with `AccessModifier_SameClassBlocks` without
  `AccessModifier_IgnoreVisibility`, so each unit tried to sidestep onto a square occupied by another cloaked enemy;
  whenever one unit abandoned its wait after `MOVEMENT_WAIT_LIMIT` ticks, the next unit's `Paths_IsOccupied`
  immediately re-triggered `AttemptSideStep` even during `PLAY_MODE_UNKNOWN` end-of-turn wait, looping forever.
  `AttemptSideStep` now checks `AccessModifier_IgnoreVisibility | AccessModifier_SameClassBlocks` and does not start
  new sidestep moves during `PLAY_MODE_UNKNOWN`; `GroundPath::Execute` (`src/groundpath.cpp`) also no longer resets
  `movement_wait_count` on blocked re-paths and caps consecutive blocked re-paths without advancing.
- **Use-after-free crash in `TaskMove::Finished` / `RemindMoveFinished::Execute` (`SIGSEGV`):** `RemindMoveFinished::Execute`
  (`src/reminders.cpp`) held a raw `Task*` across `task->Execute(*unit)`. When `TaskMove::Finished` (`src/taskmove.cpp`)
  removed itself from `passenger` and invoked `result_callback` on `m_parent`, a callback that removed the move task from
  `TaskManager` dropped the last reference and deleted `this` mid-function, causing `SIGSEGV` on the subsequent
  `m_parent = nullptr` / `TaskManager.RemoveTask(*this)`. `RemindMoveFinished::Execute` now holds a `SmartPointer<Task>`,
  and `TaskMove::Execute`, `TaskMove::RemoveSelf`, and `TaskMove::Finished` pin `SmartPointer<TaskMove> self(this)` (with
  `Finished` clearing members before invoking `result_callback`).
- **Heap buffer overflow in `ZoneWalker` / `TaskManageBuildings::EvaluateNeedForRadar`:** when an armed building's
  upgraded `ATTRIB_RANGE` exceeded the radar's `ATTRIB_SCAN` (common with high attack-range research or upgraded missile
  turrets), `EvaluateNeedForRadar` (`src/taskmanagebuildings.cpp`) passed a negative radius `unit_scan - attack_range`
  into `ZoneWalker`. Because `ZoneWalker::InitXY` / `InitX` (`src/zonewalker.cpp`) did not clamp negative ranges or upper
  map bounds on `current.x`/`current.y`, `++access_map(walker.GetGridX(), walker.GetGridY())` wrote past the end of the
  `AccessMap` heap buffer, corrupting heap metadata and causing delayed `SIGSEGV` crashes in unrelated tasks.
  `ZoneWalker` now clamps `range >= 0` and all coordinates to `[0, MapSize - 1]`, and `EvaluateNeedForRadar` clamps the
  radius to `>= 0`. Also guarded `GameManager_LogGameStart` (`src/game_manager.cpp`) and `OrderLog_GameStart`
  (`src/order_log.cpp`) against `INVALID_ID` (`nullptr` `%s` dereference) on custom/random `.WRL` maps.
- **Map drawn over the Save/Load menu:** opened from a running game, its questions and messages (delete a report or a
  record, what to do with the replay) let the game go on underneath, and the map came through the menu. While the menu
  is open the game waits now (`GameManager_IsMapCovered`).
- **Unconfirmed filename edits on the Save/Load screen (#267):** editing or deleting a save slot's title and then clicking
  another slot without clicking Save wrote the unconfirmed text onto the deselected slot's button image (and drew it in
  the active edit highlight colour before leaving edit mode). `SaveLoadMenu_EventLoadSlotClick` (`src/saveloadmenu.cpp`)
  now reverts `TextEdit` back to the slot's saved `save_name` and exits edit mode before refreshing the slot images.
- **Null-dereference crash in `TaskKillUnit::FindClosestCombatUnit` when a post-load threat query triggers `AiPlayer::BeginTurn`
  (#272, bug reports 051/052/053):** after loading a save, `AiPlayer::need_init` is true for every computer team while
  `attack_tasks` already has empty slots; if an enemy unit/building is spotted before that computer team's own turn (e.g. a
  player constructor stepping out of a finished Mining Station), `DetermineAttack` creates a `TaskAttack` and child
  `TaskKillUnit` whose `RemindTurnStart` runs on the next tick. Inside `TaskKillUnit::FindClosestCombatUnit`
  (`src/taskkillunit.cpp`), the first `TransporterMap::Search` initializes an `AccessMap` that queries
  `AiPlayer::UpdateThreatModel` -> `if (need_init) BeginTurn()` -> `UpdatePriorityTasks`, which can evict and call
  `RemoveSelf` on the active `TaskAttack` / `TaskKillUnit` (clearing `spotted_unit = nullptr`) right before the next line
  dereferenced `spotted_unit->GetLastPosition()` (`0x10`). `TaskKillUnit` and `TaskAttack` now bail out cleanly whenever a
  nested threat/path query cancels the task.
- **Ground/sea attackers blocked from targeting an enemy unit beneath an enemy aircraft (#254, bug report 039):**
  `GameManager_GetWindowCursor` (`src/game_manager.cpp`) checked only `Access_GetEnemyUnit(..., SELECTABLE)`, which returns
  the topmost selectable enemy unit on the square (the hovering aircraft), and skipped the attack cursor whenever that top
  unit was not a valid target for the selected attacker (and in `targeting_mode` drew the damage preview against the
  aircraft instead of the attackable unit underneath). It now falls back to `Access_GetAttackTarget` so attackable
  ground/sea units or buildings beneath an enemy aircraft get the normal attack cursor and damage preview.
- **Aborted factory raw-material bookkeeping (upstream issue #80, item 185):** `Cargo_GetNetProduction` (`src/cargo.cpp`)
  no longer counts raw consumption for factories in `ORDER_BUILD` / `ORDER_STATE_BUILD_ABORT`; `UnitInfo::CancelBuilding`
  (`src/unitinfo.cpp`) skips the double-counted refund when cancelling `ORDER_STATE_BUILD_ABORT`; `GameManager_SpawnNewUnits`
  (`src/game_manager.cpp`) skips advancing aborted builds; `ProductionManager_OptimizeProduction` (`src/production_manager.cpp`)
  updates complex totals before its early return; and `TaskGetMaterials::DoTransfer` (`src/taskgetmaterials.cpp`) refuses
  non-positive transfer amounts.
- **Orders after klei's order system:** since sentry and disabled are marks of a unit at rest, builders on sentry were
  striped as idle, an Auto unit put on sentry kept its Auto mode and drove off, a building set given to a builder that
  had stopped on its way never began, and disabled builders and units lost their sets, series, lines and waypoints.
  All of these work again.
- **Done in the menu of a factory at work:** opening the menu stops the build, and when that stop still waited for a
  game tick the order system refused the build that Done starts again, so the factory stood still. The stop now ends
  before the menu opens.
- **Rows of buildings that ended after the first one:** a constructor with Auto transfer gave up its series when the
  building it had just left, still growing, was its only link to the stores, and at x4 when the building costs more
  than a full load (a Research Center: 72 of 60). It now waits the moment, and starts with a full load.
- **Leftover range circles:** a unit whose order hides its scan and weapon circles (Remove of a bulldozer, Auto) left
  them on the map, or the part of them that the unit menu had not covered. The area of the circles is now drawn again
  whenever they end or change. A bulldozer that was stopped also shows "Awaiting" at once and no longer "Building".
- **Count of the cycle buttons:** leaving the Files screen without loading a game (Return, or after a save) drew the
  panel without the number above the "i" button, and it came back only when the number changed.
- **Mission files with upper-case names (Linux):** the lists of missions, scenarios and campaigns stayed empty when the
  files of the original game had their upper-case names (`SAVE1.SCE`); only lower-case names were found.
- **"Still moving" when building:** a build order for a builder on the move (`src/buildwait.cpp`: the Build button and
  its key, Repeat last build, Clone and the build hotkeys) is held until the move is over, then the menu opens or the
  build starts. It is dropped when another unit is selected, the builder gets another destination or is lost or
  disabled, or the turn ends. A key builds only where the builder was sent; after 10 seconds of game time (240 ticks)
  the order is dropped with a message.

## 12. Saving, loading and stability

- **Safe saving:** saves are written to a temporary file that replaces the old save only when the write is complete.
  Write errors are reported, and a checksum ends every save. The autosave backups only move up after a good autosave.
- **Safe loading:** damaged or cut saves are marked DAMAGED and refused, they do not crash the game.
- **Own save numbers:** saves have the format number of klei1984/max plus 1000 (`1071`), so a number of this version and
  one of klei1984/max never mean different layouts. The number is followed by a revision of this version's own part and
  the sizes of the team and unit tables. A game with teams 1 to 4 and without Small Mining Stations has the layout of
  klei1984/max's V71 after these numbers, others have larger tables; the data only this version has is a block at the end
  of the file. Saves of klei1984/max load from V70 and from V71 with its layout of 2026-11-16 or later. This version's
  earlier saves (V71 to V74, told apart from klei1984/max's by the block at the end) load from 2026-12-02 on.
- **Saves of other versions:** a save that cannot be read has the text NOT SUPPORTED on the Load screen, where it looked
  like a free slot before, and is refused with a message before the running game is touched.
- **Builders at work when a computer player takes over a team:** a constructor that was just told to build a large
  building kept its own square as the site, which at the edge of the map wrote outside the map's memory (crash).
- **Settings and loadouts:** both are written the same safe way. An unreadable `settings.json` is kept as
  `settings.json.broken`.
- **Game replays (#318):** a file per game with what every team built, bought, researched, moved, lost and saw in each
  turn (`game_records` in the game folder, about 1.5 megabytes for 160 turns with four teams), with ways, shots and jobs
  in their order, ammo, rubble, deposits, surveys and research, to compare the player's choices with the computer
  players'. Save a replay on the tab Safety of the Rules dialog switches it for each game (`game_record`, on by
  default); a save keeps the switch, and a loaded game goes on in its file. When a save of an earlier turn is loaded, a
  dialog asks whether to overwrite the later turns, to go on in a new replay with a copy of the turns before, to go
  on without one, or not to load (`src/recordchoicemenu.cpp`). Overwrite removes the later turns as soon as the save is loaded,
  so it is not asked again for the same save until a turn was played. Restart asks the same, its
  replay began with the restarted turn before. The replay of a network game has only the own team. Replays do not change
  the game. `tools/gamerecord/gamerecord.py` reads the files (`docs/game-record.md`); test
  games make one with `"record": true`. A map that did not come with the game is packed into the replay's `.maxsaves`
  file, so the replay can be shown and played on where the map is not installed. A packed save of every 10th turn is kept with the replay (`.maxsaves`, about 1.6
  megabytes for 160 turns), to play on from there or to let the computer players do it (`gamerecord.py saves`). The Game
  Replays screen (Replays button of the Load screen, `src/gamerecordmenu.cpp`) lists the replays with the map, the
  result and the numbers of each team, and deletes them; Show all teams shows or hides the other teams, on when the game
  is over and off until then. The files, the setting and the sources keep their first name, "record"; button, screen and
  texts said Records before.
- **Replay with war diary (#315):** plays a game replay turn by turn on a simple map, from the end screen or the Game
  Replays screen: forwards and backwards at 1 to 16 turns a second, a slider with the turns of losses marked, the view
  of one team with its fog, and a diary of the main events in six languages that can be saved as an HTML page. It shows
  no more than the Game Replays screen allows. `src/gamereplay.cpp` (reading and diary, unit tests),
  `src/replaymenu.cpp` (screen). Restart plays the game on from the last turn whose start was saved with the replay
  (first and every 10th turn, white marks on the slider), for a replay opened from the Game Replays screen.
  A map that is missing, but kept with the replay, is added to the `maps`
  folder for it.
- **Control groups**, **factory rally points**, the **research default topic**, the **Points and Turns buttons** and the
  **display buttons and zoom** (#132) are kept in the save file.
- **Clean turn starts:**
  - The autosave is written at the start of a turn, after production and before the computer players move.
  - The end of a turn waits for aircraft landing or taking off and for units between squares.
  - Units in the middle of an action are kept in saves.
  - A load keeps the last autosave (it is next written when the loaded game reaches its next turn).
- **Safe AI turn save (#2):** see Rules.
- **Unit audit:** a report-only consistency check of units, the map and containers after every load and at each turn
  start.
- **Release builds:** a failed internal check is logged once and the game goes on.
- **Aircraft outside the map:** an aircraft flew to any square a save named as its waypoint, also beyond the edge of the
  map, and the next save with it was refused as damaged. Squares outside the map are no waypoints any more, an aircraft
  gets no way that leads off the map, and a save with an aircraft out there loads: it comes back to the nearest free
  square at the edge. Clicks in the game never gave such a waypoint, it was found with a save of a test build.
- **Units in building attack mode in a damaged save:** a save without the list of these units made the game read past
  the end of the data. Such a list is now empty.

---

## 13. Speed

- **Computer turns:** much faster, with the same results (#66, #72):
  - the task list knows the place of each task, so removing one searches nothing (#312);
  - the attack request explosion is capped;
  - the getters the game calls for every unit on every tick (type, order, state, visibility, complex, a task's team)
    are inline, the reaction check finds a queued unit without walking its list, and the enemy sighting event no longer
    walks every task (no task handles it): about 7% faster (#111);
  - builder types are cached;
  - settings lookups allocate nothing;
  - idle units skip their animation step.
  - unit data is looked up by type without a text search;
  - the reaction check looks only at the tasks that can react;
  - a path search checks that the destination can be reached only until it is found;
  - inert units are fast-pathed in `UnitsManager_ProcessUnitOrders` (with the `effects` setting read once per tick),
    headless autoplay skips visual redraw/animation work, hot read-only `SmartList` traversals avoid reference-count
    churn (`ForEachRaw`), and `AccessMap` uses direct indexing and inline ground-cover updates: about 15-18% faster on
    long/large AI games with identical results (#86).
  - the checks for a constructor waiting in its 2x2 block and for a unit held by an infiltrator look at short lists of
    the units that can be in that state instead of the map squares or all units, and a transport gathers the clients
    of the other transports once per search: late-game computer turns about twice as fast, with identical results
    (#195, #199).
  - the access maps keep the roads, bridges, platforms and mines each team knows of until one is built, removed,
    seen or lost from sight, the order check of every unit on every tick reads the units from a cache of each list,
    and the computer players' zone clearing checks its squares with a set: late-game computer turns about three
    times as fast as before #195, with identical results.
  - seven more walks over all tasks, buildings or aircraft are shorter or need no reference counts: about 2% less time in
    late games, with identical results (#312).
  - the task manager keeps the moves, transports, build orders and attacks in lists of their own for the searches of
    other tasks, the map look-ups walk their lists without reference counts, and a destroyed unit is passed to the
    tasks only when one of them follows it: late-game computer turns about 3.6 times as fast as before #195.
  - since the klei1984/max merge the threat model's damage views keep their changes per block of 16 rows of a
    column and are not rebuilt when nothing changed, and their columns are summed term by term: about 11% faster on a
    250-turn 144x144 game, with identical results (#233); the walk-across-danger mask of a path search is applied in one
    sweep over the map: about 15% faster in all (#233).
- **Fast computer turns:** see section 3.

| Measured | Original | This version |
|---|---|---|
| 8 teams, 100 turns (test game) | 517 s | 87 s |
| 4 teams, 100 turns | 1-7 min | 16-24 s |
| A computer turn in save 7 | about 90 s | about 8 s |

---

## 14. Testing and developer tools

- **Re-scouting test switch (#232):** computer players whose explore task has explored everything can keep sending their
  scouts to the squares they have not seen for N turns (autoplay key `rescout`, setting `ai_rescout_turns`, 0 = off as
  before); to be measured with `specs/plan232/p232_rescout.json` before it is used in games.
- **Watching enemy bases test switch (#232):** computer players whose explore task parks its scouts and AWACs at posts
  out of reach of all known enemy fire, from which they keep the known enemy bases in sight, a set number of watchers
  per base spread around it, posts a unit could not reach passed over for a while, optionally a riskier path when the
  safe one is blocked, optionally watchers that other tasks cannot take and requests for one unit at a time; units with no base to watch explore as before (autoplay key `watch`, settings `ai_watch_bases`,
  `ai_watch_spacing`, `ai_watch_risky_path`, off by default); to be measured with `specs/plan232/p232_watch2.json`.
- **Vision metrics (#232):** test games record per team and turn how much of the map it has seen (ever and in the last
  10 turns), how many of the existing enemy buildings and units a computer player's records hold, its stale records,
  the records it dropped, the damage taken from attackers it did not see, and its scouts and AWACs; `aggregate.py`
  reports them in a Vision table. They read the game and do not change it.
- **Autoplay (#66):** computer-only games without a screen, with metrics per team and turn (`MAX_AUTOPLAY`). Games are
  repeatable. Each tick has the same think budget, counted in checks; a building site search uses up a share of it as
  it uses up the time of a tick in a normal game.
  - Settings for each team: economy, research weights, strategy, clan, level, loadout, phases, test switches
    (`smart_strategy`, `counter_build`), and optional MLP `commander` policy (`cheating` is still parsed as a no-op for
    older specs).
  - Path searches run on the game thread, which is faster than handing each one to the worker thread and waiting.
  - Can start from a save, and can stop early once one team leads clearly.
  - A team entry with `human` makes that team a human player that nobody plays (#109): the helpers of a human team
    (auto survey, bulldozers, repair, upgrade, supply, scouting, work areas, Follow) are put on Auto at the start of
    each of its turns and the turn is ended like the End Turn button ends it, so test games play them. The metrics
    count the units on Auto (`auto_units`, `auto_idle`).
- **Metrics:**
  - economy: mines, capacity, mined, stored, factories, units, research, score;
  - combat (#68): kills and losses by value, damage, first attack and first hit turns, territory;
  - raid losses: mines and builders lost.
- **aitest tools (`tools/aitest`):** one command makes, runs and reports an experiment from a short spec, on Linux and on
  Windows through WSL. Many games run at once.
  - Can be stopped and resumed safely. Each experiment ends (or stops) with the number of games finished and failed;
    a plan ends (or stops) with a table of finished, failed and not yet played games per experiment and a list of the
    failed games with the kind of failure (timeout, crash with its signal, or other) and its reason
    (`tools/aitest/plan_status.py PLAN_FOLDER` shows it at any time).
  - A plan also ends with a summary report (`results/<plan>-report.md`, `tools/aitest/plan_report.py`): per arm the
    relative assets, wins, victory points and point leads, the main economy and combat counts, the difference to the
    base arm with standard errors, and how often the computer players' safety nets acted (counted per team in the
    results as `offer_limit_units` and `round_limit_turns`).
    Arms are also compared in pairs with Auto (same game, or same map, seed and slot), with the number of games an arm
    left unchanged and splits by opponent, map kind, resources and starting gold; standard errors are clustered by map
    and seed. A game variant may have its own seeds.
  - Test switches for items 271 and 225 (autoplay only): `expand_mines`, `survey_per_mines`, `mines_first`,
    `expand_queue`, `expand_low` (off by default), and `land_mines` (1), `builder_turns` (10), `stock_factories` (50),
    on by default, 0 gives the earlier rule; metric `constructors_idle`. Test plan 9
    (`tools/aitest/specs/plan9`, 1 344 games) measures them. Item 298: `fast_build` (every builder and factory at its
    fastest affordable speed unless material is short) and `surplus_turns` N (material that would pile up within N
    turns at full mining asks for factories and lets waiting jobs order several constructors and engineers), off by
    default (`surplus_turns` is 10 for the Builder strategy since AI version 52); test plan 10 (`tools/aitest/specs/plan10`, 1 344 games) measures them with the mine-growth switches.
    Item 299: `early_units` N (until turn N a team orders no combat unit while it has 4 plus one per 8 buildings,
    orders for base defense excepted) and `tower_upgrades` (gold buys range and attack of the towers the team has 2
    or more of first; 2 also radar scan), off by default; test plans 11 and 12 (`tools/aitest/specs/plan11`, 1 344
    games; `plan12`, 768 games) measure them. Set P (items 218-221, 194a) rests on an enemy army model of each
    computer team (`AiEnemyModel`: the enemy units it has spotted by class, weighted by cost, fading while out of
    sight, and the known turrets with their reach). Its switches: `adaptive_counter` (damage-efficiency
    counter-building, seeding missing counters, capping pure AA against enemies without aircraft, more AA turrets
    against heavy air) and `adaptive_upgrades` (research weights that answer the enemy, breakpoint-aware gold upgrades
    including the unit types a team fields 3 or more of, a small gold reserve on poor maps), all off by default; test
    plan 14 (`tools/aitest/specs/plan14`, 1 024 games) found none ahead of Auto. Set Q
    (items 276, 222+194b, 223+270, 224): `siege_turrets` (strike enemy turrets whose reach covers the team's buildings,
    target turret clusters from outside their reach, AA turrets first for groups with aircraft, long-range units and
    scanners for such attacks), `local_force` (an attack draws a force scaled to the strongest enemy and the known
    defense at its target, both in material; it waits up to 3 turns to outweigh a fortified target by a quarter, and
    once it does, its units attack together where they would not alone; units approach from two sides), and
    `early_repair` (damaged units go for repair at 45%, valuable ones and leaders at 55% of their hits, when the team
    has a depot, hangar, dock, barracks or repair unit for them), all off by default; test plan 15
    (`tools/aitest/specs/plan15`, 1 024 games) found no arm measurably ahead of Auto.
    Test plan 16 (`tools/aitest/specs/plan16`, 1 216 games: `SiegeRepair`, `SetQv2`, `SetPv2`, `SetPQ` against Auto,
    Turtle, Air and Rush) finished cleanly (`0` crashes) and left stock Auto as the default baseline.
    Set AL (items 301-303): a pure discrete multi-round attrition exchange evaluator
    (`src/aiexchange.{hpp,cpp}`) with local intel confidence drives `local_force=2` (exchange-value local superiority
    with >= 3 armed units and local-confidence margin, stale-target recon hold using `FindReconUnit` up to 2 turns,
    bisection-scaled attack share); off by default. After plan 17 `local_force=2` holds
    only before fortified targets. Item 304 adds `siege_turrets=2` (safe standoff firing squares via
    `AiAttack_ChooseSiteForAttacker`, holding non-outranging units and siege attacks without outranging units when a
    siege factory exists, ranked base-threatening turret strikes and counter-turret placement outside enemy turret
    reach); off by default. Item 306 adds `early_repair=2` (trip-value repair balancing threat and a missing-HP floor
    against round-trip downtime using cached repair sites, keeping the 25%/50% hard floor). Test plan 17
    (`tools/aitest/specs/plan17`, 1 216 games) and test plan 18 (`tools/aitest/specs/plan18`, 1 216 games: `ALSiege`,
    `ALRepair`, `ALCombo` against Auto, Turtle, Air and Rush) finished cleanly with no arm clearing 2 SE;
    all switches remain off by default. Set AK (item 227): `hold_rich_ground` (`1`: wider land-reachable rich-deposit claiming via `AiChokepoint_BuildLandReachableMask`, rich land deposit bonus,
    Rush-opening guard requiring turn >= 45, >= 2 ground turrets and no known enemy threat within 16 squares of the
    base, priority mine cover and forward chokepoint turret scoring from turn >= 30; `0` = off; `2` = rich claiming
    only; `3` = turrets only; `4`, the default since AI version 46 = as `1` with the enemy check at the mine site;
    `src/aichokepoint.{hpp,cpp}`). Test plans 19 to 21 (1 280 games each) confirmed
    `1` against `0`. Item 295: `smart_strategy=3` (`AiAutoStrategy_GetWeightForGame`: Plan 8-fitted map-kind weights adjusted by
    `raw_resource`, `start_gold >= 225`, and `VICTORY_TYPE_ELIMINATION`), off by default since test plan 21 found no
    gain. Test plan 22 (`tools/aitest/specs/plan22`, 4 416 games: poor, standard and rich resources, start gold 150 and
    250, against Auto, Turtle, Air and Rush) measured `hold_rich_ground` 0 and 4 and `early_repair=2`. Test plan 23
    (`tools/aitest/specs/plan23`, 1 280 games) played the candidates against full Builder, Vanguard and Apex teams, and
    `early_repair=2` on a Builder team against Auto, in elimination games on the 144x144 maps.
    `hold_rich_ground=4` passed both and is the default, `early_repair` found no use and stays off.
    Against a player behind many towers (all off by default, `src/aifortress.{hpp,cpp}`,
    `src/taskraid.{hpp,cpp}`): `raid_exposed` (small groups raid buildings no tower covers), `strike_creep` (towers that creep
    toward the base are struck at once, units hold their base in an even fight), `group_decision` (an attack group goes in
    or waits as one, by the exchange value), `siege_army` (long range units and range research instead of scouts and mobile
    AA) and `risk_budget` (after N turns without a gain part of the army accepts a worse exchange). Test plan 24
    (`tools/aitest/specs/plan24`, 480 games) played them from saved games: none did more damage to the defended base, so
    all stay off. `siege_army` also expands with heavy vehicle plants, which build those units.
    Less waste: `army_plants` (some heavy instead of only light vehicle
    plants, and a cap on scouts), `mine_platforms` (water platforms of planned mines before connectors) and
    `gold_refineries` (gold refineries as urgent as stores while gold piles up). Test plan 26
    (`tools/aitest/specs/plan26`, 1 024 games): `gold_refineries=8` made Builder teams clearly stronger and Auto teams no weaker and is the
    default since AI version 50, the other two found no use there; `army_plants=2` is the default of Builder since AI
    version 64 together with `launchers`.
    Being outranged: `refit_towers` N upgrades standing towers N or more squares behind the
    team's range as soon as their base has the material, not only from stores that are 3/4 full (2 for
    the Builder strategy since AI version 53, off for the others; test plan 29 in `tools/aitest/specs/plan29`, 512 games,
    made Builder teams clearly stronger, test plan 30 in `tools/aitest/specs/plan30`, 768 games, found them stronger against
    Auto and no weaker against Vanguard and Apex); `tower_chain` sets the chain of the Creeper (2 whole blocks, 1 missile
    turret and radar, 0 none; test plan 31 in `tools/aitest/specs/plan31`, 512 games, found it as strong as Builder, not
    stronger); `tower_crew` and `tower_speed` set how many engineers build a block together and how fast (4 at up to x4 since AI
    version 57, `tower_crew=0` as before; test plans 33 and 34 in
    `tools/aitest/specs`, 768 games each, found the Creeper stronger than Builder against Builder, Vanguard and Apex and
    equal against Auto). A crash when the Creeper sent the same scout out again is fixed (#319). Builder's opening
    (`src/openingrules.{hpp,cpp}`, `src/aiopening.{hpp,cpp}`): `opening` adds up eight rules for more
    mines sooner, near the base, with the first turrets at once and turrets first after an alarm (255 all, 0 none, 127
    without the first turrets; test plan 32 in
    `tools/aitest/specs/plan32`, 1 280 games, made Builder teams clearly stronger against Builder, Auto, Vanguard, Apex and
    scout hordes, so it is the default of Builder and Creeper since AI version 57, the first turrets since 65 after 512 games of test plan
    43). `range_race` adds up the parts of the range
    race (31 for Builder since AI version 61 and Creeper since 62, 0 for the others; test plan 37 in
    `tools/aitest/specs/plan37`, 768 games, made Builder teams stronger with half of the upgrade gold, not clearly with all of it; test plan 38, 512 games, made
    the Creeper stronger). `battery` lets small groups of missile launchers with a scout take towers from squares no known
    tower covers (off), `launchers` sets how many missile launchers a team wants (12 for Builder since AI version 64, 0 for
    the others; test plan 39 in `tools/aitest/specs/plan39`, 768 games, made Builder teams clearly stronger with 12 and
    `army_plants=2`, and no stronger with batteries on top), `favorite` gives a team a favorite attack unit over the rule (#367; test plan 40 in
    `tools/aitest/specs/plan40`). `ai_repair`, `ai_transfer` and `ai_supply` say whether a team uses the rules Repair
    units upgrade, Auto transfer and Auto supply, over the page AI Rules (#366). `builder_jobs` lets constructors and
    engineers keep the job they are driving to more often (off, #369). `full_stores` spends material faster while the
    stores fill up and orders stores for material and gold in time (all rules on since AI version 66, #372);
    `spend_x2` and `spend_x4` set how full (percent) the stores for material must be for x2 (50) and x4 (75) (#373). The metrics have the longest ranges on the ground and in the air
    (`range_siege`, `range_tower`, `range_bomber`, `range_aa_tower` ...) and the towers left behind (`towers_behind`).
  - 1 against 1 test games: `tools/aitest/make_duel.py` makes a save with two equal bases in opposite corners out of a
    normal save (game key `duel`, `src/autoplayduel.{hpp,cpp}`), test plan 25 (`tools/aitest/specs/plan25`, 280
    games) played them: no option did clearly more damage, only a team of the air style did.
  - Test specs with `saves` play several saved games with every arm, against a team that stands still or is played, and
    `saves_report.py` compares the arms by the damage done to that team. In a game that loads a save, `human` keeps the
    human player of the save, whom nobody plays. The metrics lines have new counters: `fortress`, `turrets_lost`,
    `buildings_lost`, `kills_value_by_team`.
  - `tools/aitest/strategy_by_map.py RESULTS...` (#193): how each strategy did on continent, mixed and island maps, by
    the strategy each team actually played (from the game logs), per game variant. Test plan 8
    (`tools/aitest/specs/plan8`) feeds it: every strategy against three Auto teams on all 24 maps, standard, rich and
    poor (p8_a, 8 064 games), and Auto against the original choice (p8_b, 1 152 games).
  - While games run, a progress report every minute shows each game's turn and how long that turn has taken, and
    marks a turn that runs 5 minutes or more as possibly stuck (`AITEST_PROGRESS`, `AITEST_STUCK`; 0 = off). Each `done`
    line (not `FAILED` lines) and the status block show remaining time and finish time for the current run, and under
    `run_plan.sh` also for `all runs` remaining in the plan (`AITEST_AFTER_TURNS`, `AITEST_AFTER_LABEL`,
    `AITEST_RATE_FILE` carrying the measured turn rate between specs).
  - Every game record carries an AI version (`src/ai_version.hpp`, raised whenever the computer players play
    differently in a test game). Results of another version are played again by themselves, and the reports leave
    them out. The games work in a folder on the Linux disk (`~/.cache/max-aitest`) and copy their result when they end.
  - Game variants (`variants`, e.g. the rules with `original_game` on and off; `rules` sets any rule of a game) are
    compared game by game; `repeat` plays each game more than once and `tools/aitest/same_result.py` checks that the
    copies play out the same.
  - Save and load round trips (`tools/aitest/roundtrip.py`): a game saved at a turn and loaded as a player loads it is
    compared with the same game played straight through, unit by unit right after the load and turn by turn after;
    `"roundtrip"` in a spec plays many of them in a plan with a summary report (`roundtrip_plan.py`).
  - Random AI searches (`"random_ai"` in a spec, `tools/aitest/random_ai.py`): every team draws random AI economy
    values and research weights, and the report compares each level of each value with its default over all games;
    `run_random_ai` plays new runs (the share of changed values set on the command line) in their own folders, and
    one report sums up all runs. With a list of `settings` (`tools/aitest/screening.py`) the teams are random mixes
    of these settings and switches on a base team such as Builder, every mix plays from every seat, and the report gives
    the effect of each level with the others held fixed. Test plan 27 (`tools/aitest/specs/plan27`) screens 26 settings of
    Builder this way; test plan 28 (`tools/aitest/specs/plan28`) played the one that helped, `surplus_turns` = 10, and an
    unchanged build speed in turns 36 to 60 against Builder, Auto, Vanguard and Apex: the first passed and is Builder's
    default since AI version 52, the second failed.
  - Test games never open the sound device: a slow or hung sound server (WSL) held up their start by up to minutes.
  - Genetic search of AI weights (`tools/aitest/evolve.py`, `run_evolve.sh` / `run_evolve.bat`, specs
    `specs/evolve/default.json` and `specs/evolve/v2_gauntlet_max.json`): rounds of computer-only games using paired CRN
    mirror evaluation, variance-normalized fitness (win rate, victory points, final assets, and combat ratio), L0
    parsimony penalty, Hall-of-Fame opponents, multi-regime gauntlets (`std_150`, `elim_150`, `long_250`), plus optional
    strategy, phase, and switch genes. Start sets can be presets, weight objects (including `switches` and `phases`),
    `best.json` files of earlier searches, or the best teams of earlier random AI runs. Failed games are kept with their
    exact inputs, the search resumes after a stop, and it writes a report per round, `best.json`, a `confirm.json` spec
    and `history.csv`.
  - Commander MLP training (`tools/aitest/train_commander.py`): antithetic paired-CRN OpenAI-ES + Adam trainer for the
    1,192-parameter `AiCommander` MLP across multi-regime gauntlets, with `AI_VERSION` mismatch protection, Hall-of-Fame
    opponents, optional `--init-from` policy warm-start, and `--base-arm` support.
  - Crash sweeps (`tools/aitest/make_sweep.py`, or `"sweep"` in a spec): many short games with random settings, teams,
    rules and AI economy values, to find crashes, asserts and hangs.
  - One game of an experiment can be played again on its own (`aitest game SPEC GAME_ID`), with a summary of its
    slowest turns.
  - Writes reports in Markdown and CSV.
  - Each run copies the current language, help and resource files into the test folder and stops with a clear message
    if the original game files (`MAX.RES`, `COLOR.PAL`, the 24 planets) are missing there.
  - Each run configures (also after a configure that stopped half way) and builds the release game with link time
    optimisation first, so a new version is picked up without deleting anything, and stops the plan with a message
    when the build or the test folder is not ready.
- **AI test plans:** plan 1 (10 experiments, 2,192 games) and plan 2 (5 experiments, 1,440 games, including large
  maps played until one team is left), each run with one command. A spec refuses a turn limit that is not above the
  turns played (the computer players stop building at the limit); specs can switch on the rule Eliminate nearly dead
  teams (`eliminate_units`, `eliminate_turns`) and set a timeout per game.
- **AI log in every build (#365):** `[AILOG ON]`, typed on the map like a cheat code, writes what the computer players
  decide and why into `ai_log.txt`; `[AILOG OFF]`, `LIMIT n`, `UNIT id`, `FIND text` and `ALL` control it.
  - Off at every start and not in network games. It does not change the game, and while it is off an entry is only the
    check of a flag.
  - The attack census (what the armed units do, what each attack waits for) is in it, and an entry when a unit leaves a
    target alone, retreats from danger or finds no safer square nearer to its target.
  - Test games write the log of the whole game with `"ai_log": true` in the spec.
- **Test commands (#46):** debug builds take commands typed on the map: `[HELP]`, `[POS]` / `[POS x y]`, `[GOTO x y]`,
  `[SELECT id]`, `[LOG]` / `[LOG id]` (any unit of any team, with range, ammunition, shots and target, #269),
  `[DEBRIS n]`, `[DEBRISL n]`, `[UNIT TYPE team]`, `[MAKE TYPE]` (a unit that counts as made by a factory, #229),
  `[CARGO n]`, `[HITS n]`, `[AMMO id n]` (#269), `[RULES]`, `[RULE NAME 0/1]`, `[ENDTURN]`, `[SURVEY x y r]`, `[MARKS]`,
  `[FILLCOMPLEX]`, `[CENTER id]`, `[SERIES dx dy n]` (#230), `[BUGREPORT]`, `[RESEARCH]` (#196), `[AUTOSURVEY]` (#258),
  and (#284-293) `[WHY id]`, `[CLAIMS (ON/OFF)]`, `[DANGER (x y (id))]`, `[TRACE id/OFF]`, `[OSC]`, `[TARGETS id]`,
  `[PATH id x y]`, `[DUMP]`, `[KILL id]`, `[SPEED id n]`, `[REVEAL]`,
  `[SAVE n]`, `[LANES (ON/OFF)]` and `[ENDTURN n]`.
  `[AUTOHIS]` (#165, see Attack history) and `[AILOG ...]` are in all builds. `[HELP]` lists them.
- **Test saves (#47):** a library of test saves, plus a GUI test harness under Xvfb.
- **Path searcher fuzz test:** `tools/pathfuzz`.

- **CMake without warnings:** configuring with CMake 4.5 gave a warning about the old CMake version that LZ4 asks for and
  one about the install folder of `rpk`; both are settled in `cmake/lz4.cmake`, `cmake/rpk.cmake` and `src/rpk`.
- **Releases:** a tag such as `v0.7.2-ds1` makes GitHub build, test and pack the Windows, Debian, Flatpak and SteamOS versions
  and put them on a draft release (`.github/workflows/release.yml`, `docs/RELEASING.md`). Such a build shows as
  `v0.7.2 Revision ds1`. The Windows installer (`M.A.X. Port Updates`) and the Flatpak have names of their own, so they
  install next to klei1984/max. A daily check opens an issue when klei1984/max has a release that is not merged.
- **Crash files** ask to report the crash to this repository, not to klei1984/max.
- **Shell scripts** keep their line endings when the repository is cloned on Windows, so the test scripts run in WSL.
- **Original maps in the tests:** two tests of random maps and the map editor need the 24 maps of the original game.
  They look for them in the folder of the variable `MAX_DATA`, or in `test/original-maps` (ignored by git, the maps
  must not be published), and are skipped without them.
- **Tests with the game itself (`max_game_tests`, `test/game/`):** unit tests that use the real units, lists, settings
  and saves: orders, waypoints, rules, keys, loadouts, Auto modes, the work builders go on with by themselves, sentry
  modes, waiting saves, elimination, the economy report and every state kept in a save. They also check that every text
  the sources use exists in all six languages with the same values in it, and that the default settings fit the schema.
  With the real unit values they check enemy range marks, the material a builder takes or gives back, upgrades by
  repair units, sentry fire at the end of the turn, builder pickup, constructor blocks and the loadouts of computer
  players. They run with `ctest` next to `max_tests`; the link time optimised build of the AI test games leaves them out. A
  failed assertion fails the test that ran into it instead of opening a window.

---

## 15. Upstream merge updates (klei1984/max)

Merged 84 upstream commits from `klei1984/max` (`master` through `711b3deb`, defect 306) on branch `max-updates`
(`AI_VERSION` raised from `24` to `25`):

- **AI fairness and vision:**
  - Removed computer cheating settings and behaviors (`b49c5055`).
  - Removed the AI target-team concept (`0309be0c`) and the key-facility hint (`77701426`).
  - Spotted units keep the last position where they left sight (`b74da058`), and attack threat maps use last-seen
    positions instead of live positions of unseen units (`9b029bcb`).
  - Scan upgrades and defense reserve plan against spotted enemy units only (`dd80aef1`, `a6d90f8c`).
- **AI attack and defense overhaul:**
  - Attacks press on with units on site after a kill (`434ad6d7`), commit more units (`caf9d069`), scale attack slots
    (`cca28233`), keep idle taken units occupied (`8299b0e0`), and log an attack census (`8f2e4f19`).
  - Updated defense reserve goal (`997094e1`) and stopped reserve units from losing shots needlessly (`65454f5e`).
- **Engine, performance and tooling:**
  - Switched unit ids to 32-bit `uint32_t` with global `UnitsManager_UnitIdCounter` and `UnitInfo::NO_ID`.
  - Map hash buckets scale with map size (`c26210b5`).
  - Added PNG and BMP screenshot support (`18fc323a`) and reimplemented timer mode (`82cb7918`).
  - Cached settings lookups (`45a2c52e`), offloaded logging from the main thread (`9a3fe8ec`), inlined reference
    counting (`86c469e1`), added `order_log`, skipped idle tasks during end-turn retries (`470e7c4d`), and generated
    `version_info.hpp.in` to avoid full rebuilds on git commit (`e8d217ca`).
  - Upstream defect fixes: 129, 158, 206, 250, 269, 274–292, 294–296, 300–306 and associated regression fixes.

Merged 114 more upstream commits (`master` through `e64bd96e`) on branch `klei-merge` (`AI_VERSION` raised from `27` to
`28`, save format `V74`):

- **Computers play from their records (spotted units):** attacks, target choice, escorts and defense planning use what
  the team saw of an enemy unit instead of live unit data; records keep units that died or moved out of sight until
  they are forgotten or disproved, and the area an unseen attacker fired from counts as a threat (`2c338050`,
  `78780eef`, `6e06ae6e`, `20c0ec90`, `3e3ac0a5`, `1a45e55b`, `f4860216`, `86f5fd9c`).
- **Threat model instead of threat maps** (`4bea85ed`, `fd976016`, `698c1187`, `dcfa739e`, `0f4381da`): computers
  estimate where enemies see and walk across danger when every stop is safe (`a1073bfa`, `1fa99fcd`, `b0aa2c03`).
- **Bases and reserves:** base circles per map block (`bd1bde07`), defense reserves planned by areas of influence
  (`4f09b263`), idle attack reserves gathered at rally points and committed to finish weakened teams (`af0a68c6`,
  `3e999406`), repair shops placed toward the enemy and spaced apart (`447b3eda`, `b05beaee`, `53fcf873`), escorts only
  for attacks and fighter escorts only where needed (`9a29fdb9`, `6672c3dd`, `372e6b5e`, `99b8eb08`).
- **Halt on enemy sight** is a setting of each team, simulated locally (`fdec1213`, `6a861067`, `fb4baa70`); the
  setting moved from the options into the team records of the save (`V74`, older saves load).
- **Rules:** a unit fires at the attack position of its target and nowhere else (the computer's splash-radius aiming
  of the original is gone); building sites are checked whole before an order (`02d961f1`, `0c5c52d9`).
- **Asset pipeline:** the resource table is generated from `src/assets/resources.json`, fonts are built with
  FontForge (a new build dependency), and language, help and unit scripts moved to `src/assets/scripts` (`7df7132d`).
  SteamOS and macOS build configurations; the MinGW32 build was removed.
- **Dependencies:** SDL3 3.4.20, FreeType 2.15.0, miniaudio 0.11.26, json-schema-validator 2.4.1, utf8proc 2.12.0, Lua
  5.4.9, libbacktrace `0b9b49c`.
- Upstream defect fixes: 14, 33, 34, 42, 53, 61, 145, 170, 293, 307-342 and regression fixes (#78, #79).

Merged 211 more upstream commits (`master` through `9078eb91`) on branch `klei-merge` (`AI_VERSION` raised from `62` to
`63`; klei's save number stayed 71 although his layout changed, so our saves got revision 2; older saves of this version
and saves of klei's releases (V70) load):

- **Order system:** every order goes through one gate that refuses what a unit cannot take (`25bdadee`, `c3c63694`,
  `cdcfe56e`), an order that interrupts another one comes back from a stack (`832b826d`, `3ec57373`), and sentry, power,
  disable and stopped building are flags of the unit instead of orders (`96a41f26`, `0c200183`, `5c3bf73a`, `63decbd0`).
- **Bugs of normal play fixed on the way:** klei's tickets #82, #85, #89, #91-#97, #105, #107, #109, #110 and #112, and
  the defects 107, 111, 343-409.
- **Computer attacks:** strikes that take the reaction fire into account, with cheap members drawing it first
  (`cba100f7`), units that strike together in one turn when it pays (`73075cc4`), attacks that finish off weak teams
  (`37f379c1`), look for teams they lost (`e55c7c02`), wait for a spotter only where they need one (`817c3b0c`) and give
  up targets they cannot destroy (`67d9fe2c`). Kill zone maps of where units die (`282b1c37`), ships along on land
  attacks near shores (`f891ea3e`), stealth operations of infiltrators and submarines (`7c20808a`, `1f3e2692`,
  `f387dab0`).
- **Computer economy:** all production orders ranked centrally (`4769d308`), orders started by any factory that builds
  an equal or better unit (`2c907fb6`, `4711dd4d`), builds at x2 or x4 when they are urgent (`e6f93747`), cost research
  while materials limit production (`eccf4f93`), further factories and constructors by the orders that wait
  (`d252668d`), buildings kept away from kill zones and off the ways out of factories (`904148ec`, `46bb595c`), turrets
  that upgrade themselves from Master up (`36d1f432`), a new search for survey sites (`8cf6aa36`).
- **Text:** vector fonts instead of bitmap fonts (`942e3189`), text handling by ICU instead of utf8proc (`e6626b33`),
  updated Russian and new Hungarian texts. The texts of this version have no Hungarian translation and show in English.
- **Libraries and platforms:** SDL3 3.4.22, ICU and LZ4 are new, utf8proc is gone. No more 32-bit builds and no Windows
  XP (`a4a43f8b`, `4b219108`).
- **Adapted in this version during the merge:**
  - `TaskManager::RemoveTask` keeps the task alive until it is done with it (use after free, a crash of most long games
    in the merged code).
  - The lists of infiltrators at work and of constructors in finished blocks follow the partner that the order stack
    puts back; without that a turn waited forever for an infiltrator that disabled or stole a unit.
  - Repair units and supply trucks on Auto take material by what the buildings of a complex hold, not by the balance of
    the complex, which has the yield and use of the turn in it. The original transfer gave them material that was not
    there; with klei's corrected transfer they asked for it forever.
  - The search for turret sites, the list of open building steps, the count of the orders that are paid and the end of
    game estimate do the same with far less work: the merged games took twice as long before that, and about a quarter
    longer than before the merge now, partly because the teams build more.

---

## 16. Implemented and later removed during merges

Features that were previously implemented on this fork and later removed, retired, or superseded when merging upstream
changes from `klei1984/max`:

- **Computer cheating levels and per-team cheating (#163b, #163c, `computer_cheating`):**
  - Previously added independent cheating levels (`By level`, `None`, `Tolerable`, `Shameless`, `Insufferable`) in the
    Options Menu, Choose Player screen, AI Difficulty dialog, `settings.json`, and network rules (`0x0007`).
  - **Removed** in the `max-updates` merge when adopting upstream `b49c5055` (*"Removed cheating computer settings and
    behaviors. Computers shall not cheat."*). `"computer_cheating"` was removed from `assets/settings.json` and
    `src/settings.cpp`, and all AI cheat branches were removed from `aiplayer.cpp` and `aiattack.cpp`. Legacy constants
    and save/autoplay parsers remain as no-ops so older saves, unit tests, and autoplay specs continue to load.
  - The leftover controls (the Cheating choice of the Options Menu, the Cheating field of each computer player on the
    Choose Player screen and the Cheating row of the AI Difficulty dialog) were taken out in #268.
- **AI target-team selection and targeting modes (`ai_targeting`, #32):**
  - Previously implemented Classic, Balanced, and Free-for-all targeting modes, weighted target-team scoring (lead,
    proximity, retaliation, crowding, human bias, lock turns, switch margin), and rush-target switching in
    `src/aitargeting.cpp` and `AiPlayer::GetTargetTeam()` / `DetermineTargetTeam()`.
  - **Retired** in the `max-updates` merge when adopting upstream `0309be0c` (*"Removed AI target team concept."*).
    Computer players now treat every enemy team as a valid target.
  - The leftovers without effect were taken out in 2026-12: the AI Targeting dialog, `src/aitargeting.cpp`, the
    `ai_targeting*` settings and their block in the save files. Old settings, saves and autoplay files that still have
    the values load, the values are ignored.
- **Cheat-gated live-position attack threat maps (`is_for_attacking` parameter) and known-mine peeking:**
  - Previously supported `AI_CHEAT_THREAT_MAP` and `AI_CHEAT_KNOWN_MINES` in `AiPlayer::GetThreatMap` /
    `GetDamagePotential` / `Ai_IsDangerousLocation` (4-argument overloads).
  - **Removed** in favor of upstream's non-peeking last-seen-position spotted-unit model (`b74da058`, `9b029bcb`,
    `77701426`).
- **16-bit per-team unit id allocator (`UnitsManager_AllocateUnitId`, `CTInfo::number_of_objects_created`):**
  - Previously added collision-skipping 16-bit per-team id allocation and alien top-down ids (`0xFFFF - counter`) to
    avoid id collisions with 8 teams.
  - **Superseded** by upstream's 32-bit global `UnitsManager_UnitIdCounter` and `UnitInfo::NO_ID` (the save repair
    helper `UnitsManager_RenumberDuplicateIds` was updated to allocate 32-bit ids).
- **Legacy `UnitsManager_ClearPins` helper:**
  - **Superseded** by upstream's `UnitsManager_PinAttackTargets` / `UnitsManager_EndAttack` live-attack tracking.

Removed in the second merge (`klei-merge`, upstream `e64bd96e`):

- **Defense reserves follow attackers (`TASK_PRIORITY_FOLLOW_DEFENSE`):** defense reserve units followed the attackers of
  escalated attacks near the team's buildings. **Superseded** by upstream's defense reserves by areas of influence,
  which send their units home (`4f09b263`). The stealth watch of the reserves stays, as a goal of the new planning.
- **Release of surplus defense reserve units (`DefenseManager::ReleaseSurplus`):** **removed** with the old reserve
  bookkeeping it used.
- **Threat map cache for 8 computer players, cached view of the enemy per team, vectorized threat map updates (#66,
  #72, #86):** **superseded** by upstream's threat model (`0f4381da`). Late-game speed is to be measured again.
- **Compiled small Lua scripts (`Scripter` chunk cache):** **removed**; upstream calls the script functions directly
  (`Scripter::CallFunction`).
- **Transport unload search with 24 path tries:** **superseded** by upstream's search over the reachable squares; the
  wait for the next turn after a failed search stays (`TaskDump_HasFailedThisTurn`).
- **AI splash-radius aiming:** the original computer aimed area weapons at a square next to a target out of range;
  **removed** with upstream's rule that a unit fires only at the attack position of its target.

Removed in the third merge (`klei-merge`, upstream `9078eb91`):

- **Rule Factories keep progress (`factory_keeps_progress`):** Done on the menu of a factory at work kept the unit in
  progress. **Superseded**, upstream's build menu always keeps it. The rule was taken out of the Rules dialog, the
  settings and the network rules; saves and settings that have it load, the value is ignored.
- **Survey targets of the computer players (their own spreading of surveyors, test switch `survey_ring`):**
  **superseded** by upstream's search for sites where the team can mine (`8cf6aa36`). The coordination of a player's own
  auto surveyors stays.
- **Boardwalk builder of the computer players (`BuildBoardwalks`):** **superseded** by upstream's plan that builds each
  boardwalk once (`7a7b4ba5`).
- **Prior order slot and the order values for sentry, power and disable:** **superseded** by upstream's order stack and
  state flags.
- **Builds for 32-bit Windows and Linux:** **removed** upstream.

---

## 17. Still open

- **AI roadmap sequence (Set H):** finish `Builder` Commander training & ship presets (#170) -> plan for AI turn speed (#199) -> lossless late-game mega-empire speedup (#195) -> context-aware `"Auto"` AI & map-adaptive loadouts (#193) -> raid-loss check (#121, gating #70) -> breakpoint-aware Gold upgrades & siege support (#194) -> full regression/difficulty sweep (#126).
