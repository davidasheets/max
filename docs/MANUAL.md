# M.A.X. Port manual

What this version adds to the game, and its settings. For a quick tour see [WHATS-NEW.md](WHATS-NEW.md); the full list
of changes, bug fixes included, is in [changes.md](../changes.md).

Names in `code` are the settings in `settings.json`; most can be changed in the game. The dialogs with all rows are
[Rules](#rules-dialog), [Displays](#displays-dialog), [Controls](#controls-dialog) and [Keys](#keys), all reached
from [More Preferences](#more-preferences).

## Contents

- **[Maps and starting a game](#maps-and-starting-a-game)**: [Custom maps](#custom-maps), [Random maps](#random-maps), [Editing maps](#editing-maps), [Up to 8 teams](#up-to-8-teams), [Landing site](#landing-site), [Landing sites of computer players](#landing-sites-of-computer-players), [Loadouts](#loadouts), [Elimination victory](#elimination-victory), [Eliminating nearly dead teams](#eliminating-nearly-dead-teams)
- **[Rules](#rules)**: [Rules dialog](#rules-dialog), [Original game](#original-game), [Rules in network games](#rules-in-network-games), [Hit units on large sites](#hit-units-on-large-sites), [Line builders wait](#line-builders-wait), [Pick up builders](#pick-up-builders), [Use spare mining](#use-spare-mining), [Repair units upgrade units](#repair-units-upgrade-units), [Favorite unit of a computer player](#favorite-unit-of-a-computer-player)
- **[Building and supply](#building-and-supply)**: [Build orders while the builder moves](#build-orders-while-the-builder-moves), [Repeat the last build](#repeat-the-last-build), [Clone a building](#clone-a-building), [Build hotkeys](#build-hotkeys), [Default build speed](#default-build-speed), [Price of speed](#price-of-speed), [Exact cost transfer](#exact-cost-transfer), [Square build for engineers](#square-build-for-engineers), [Chained Path builds](#chained-path-builds), [Constructor series](#constructor-series), [Cont: more lines for a builder at work](#cont-more-lines-for-a-builder-at-work), [Units in the way of lines](#units-in-the-way-of-lines), [Lines over existing roads and shores](#lines-over-existing-roads-and-shores), [Other builders' lines](#other-builders-lines), [Building sets](#building-sets), [Road/Bridge](#roadbridge), [Constructor roads, platforms and bridges](#constructor-roads-platforms-and-bridges), [Small mining station](#small-mining-station), [Fill and Empty](#fill-and-empty), [X-fer through units](#x-fer-through-units), [Fill on arrival](#fill-on-arrival), [Auto transfer](#auto-transfer), [Material for builders at work](#material-for-builders-at-work), [Transfer from connectors, upgrade costs and Max Material](#transfer-from-connectors-upgrade-costs-and-max-material), [Factory rally points](#factory-rally-points)
- **[Units that work by themselves](#units-that-work-by-themselves)**: [Auto bulldozers](#auto-bulldozers), [Auto repair units](#auto-repair-units), [Auto supply trucks](#auto-supply-trucks), [Auto scouts](#auto-scouts), [Surveyor coverage](#surveyor-coverage), [Auto unit areas](#auto-unit-areas), [What an automatic unit does](#what-an-automatic-unit-does), [Auto units move at the start or the end of the turn](#auto-units-move-at-the-start-or-the-end-of-the-turn), [Auto units and enemy fire](#auto-units-and-enemy-fire)
- **[Commanding units](#commanding-units)**: [Behavior panel](#behavior-panel), [Unit menus](#unit-menus), [Control groups](#control-groups), [Cursor reasons](#cursor-reasons), [Units under an aircraft](#units-under-an-aircraft), [Unit cycle buttons](#unit-cycle-buttons), [Follow](#follow), [Shift waypoints](#shift-waypoints), [Queued moves](#queued-moves), [Move units button](#move-units-button), [Turrets back on sentry](#turrets-back-on-sentry), [Stop button for turrets](#stop-button-for-turrets), [Sentry fire at buildings](#sentry-fire-at-buildings), [Fast computer turns](#fast-computer-turns)
- **[Map markers and displays](#map-markers-and-displays)**: [Displays dialog](#displays-dialog), [Range circles for all units](#range-circles-for-all-units), [Mark buildings that are off and debris](#mark-buildings-that-are-off-and-debris), [Mark upgradable buildings and units, and idle builders](#mark-upgradable-buildings-and-units-and-idle-builders), [Units in enemy range blink](#units-in-enemy-range-blink), [Remembered enemy buildings and mines](#remembered-enemy-buildings-and-mines), [Danger at the stop](#danger-at-the-stop), [Under attack marks](#under-attack-marks), [Wasted production markers](#wasted-production-markers), [Storage bars](#storage-bars), [Auto badge](#auto-badge), [Sentry badge](#sentry-badge), [Build countdown](#build-countdown), [Grid line emphasis](#grid-line-emphasis), [Overlay colors](#overlay-colors), [Survey numbers](#survey-numbers), [Paths](#paths), [Survey toggle key](#survey-toggle-key), [Remember display buttons](#remember-display-buttons)
- **[Reports and warnings](#reports-and-warnings)**: [Turn overview](#turn-overview), [Economy report](#economy-report), [Idle cost](#idle-cost), [Message turns](#message-turns), [Message log filter](#message-log-filter), [Events panel](#events-panel), [Lead change messages](#lead-change-messages), [Warnings](#warnings), [End turn checklist](#end-turn-checklist), [Research details](#research-details), [Default research topic](#default-research-topic), [Points and Turns buttons](#points-and-turns-buttons)
- **[Settings and keys](#settings-and-keys)**: [More Preferences](#more-preferences), [Controls dialog](#controls-dialog), [Keys](#keys), [Key list](#key-list), [Mouse wheel in menus](#mouse-wheel-in-menus), [Drag the map with the middle button](#drag-the-map-with-the-middle-button)
- **[Computer players](#computer-players)**: [How computer players use the land and their gold](#how-computer-players-use-the-land-and-their-gold), [AI screen](#ai-screen), [AI economy](#ai-economy), [AI research](#ai-research), [AI settings for each computer player](#ai-settings-for-each-computer-player), [Level of each computer player (per-team AI difficulty)](#level-of-each-computer-player-per-team-ai-difficulty), [AI strategies in a running game](#ai-strategies-in-a-running-game)
- **[Saving and bug reports](#saving-and-bug-reports)**: [Autosaves](#autosaves), [Safe saving](#safe-saving), [Safe AI turn save](#safe-ai-turn-save), [Remove lost units](#remove-lost-units), [Bug reports](#bug-reports), [Bug report viewer](#bug-report-viewer)

## Maps and starting a game

### Custom maps

Extra maps can be played without replacing the original planets. Copy the map files (`*.WRL`) into a folder named
`maps` next to `settings.json`, next to the game executable or inside the original game data folder. The game creates
the first of these folders on start-up, and the Custom Maps screen shows its location when it finds no maps.

A JSON file with the same name as the map (`MYMAP.WRL` and `MYMAP.json`) can describe it:

```json
{
	"title": "My Map",
	"description": "Two continents separated by a narrow sea.",
	"world_type": "green"
}
```

`world_type` is `snow`, `crater`, `green` or `desert` and selects the music, the message box colors and the planet
picture. Without it the game picks the world type whose palette matches the map best. `title` and `description` may
also be objects with one text per language, e.g. `{"en-US": "Dune Sea", "de-DE": "Dünenmeer"}`.

Choose a custom map with the Custom button on the Planet Select Menu. Saved games remember the map by its file name
and a hash of its contents, so they load as long as the map is installed. Custom maps are not available in network
games yet. The game keeps the file name of the chosen custom map in `world_custom` (`OPTIONS` section of
`settings.json`, empty for an original planet) next to `world`; it writes that setting itself, there is no reason to
edit it.

### Random maps

The Generate button on the Custom Maps screen opens the Random Map screen, which makes a new map from the tiles of
the 24 original planets (the generator of the map editor, built into the game). Pick a tile set with the arrow buttons
(planets of one class with the same colors share one) and set the options: width and height (32 to 256 tiles),
symmetry (none, left/right, top/bottom or four quadrants) and how strictly it is kept, the share of land, whether the
map border is water, land or mixed, the number of islands (land under 50%) or lakes (land 50% or more), the share of
the land covered with rock groups, and the seed. The preview follows every change with the same seed; New Map (or the
space bar) rolls a new seed. Click the name to type your own. Done saves the map as `NAME.WRL` with a `NAME.json`
(title, description, world type and the generator options) in the first `maps` folder, the one next to
`settings.json`, and starts the game on it. An existing map is never replaced; the name gets a number instead. The
same tile set, options and seed always give the same map, on every platform, but not the same map as the Python
editor.

The screen remembers the options in the `RANDOM_MAP` section of settings.json: `random_map_tile_set` (the number of the
tile set, -1 for the green one), `random_map_width` and `random_map_height` (112, 32 to 256), `random_map_symmetry`
(0 none, 1 left/right, 2 top/bottom, 3 four quadrants), `random_map_strength` (0, how strictly the symmetry is kept:
0 exact to 4 vague), `random_map_land` (40, percent of land), `random_map_border` (0 water, 1 land, 2 mixed),
`random_map_blobs` (5, the number of islands or lakes, 1 to 40) and `random_map_rocks` (8, the share of the land covered
with rock groups, 0 to 40). Set `random_map_button` there to 0 (or turn off Random map button in Controls > Buttons, mouse) to hide the Generate button. When the editor has replaced an original planet, the generator reads the untouched
`NAME.WRL.orig` copy.

### Editing maps

Edit on the Random Map screen opens the Map Editor with the map in the preview; Open there brings in any custom map
first. Edit on the Custom Maps screen (under the arrows, which step through the maps) opens the selected map in the
editor directly; after Done there the Random Map screen names and saves it. The editor shows the map with a minimap (click or drag it to move), zoom arrows (8 to 64 pixels per square,
also - and +) and these tools:

- Brush: Land, Water (plain land and open water drawn like the originals' textures) or Rocks (keys L, W, K).
- Tool: Pencil (drag; size 1 to 6 with [ and ]), Box (drag a rectangle) or Fill (all connected plain land or water,
  or the area of one tile) (keys P, B, F).
- Coast: fits the coastline around what a stroke changed (key C).
- Rocks: a strip of the rock and feature groups of the tile set's original planets, filtered by size (1x1 ... 3x3,
  larger); click one and click the map. Groups go on land only (the outline turns red elsewhere). With Random on, the
  next group is picked at random after each one (R picks one now). The Land brush paints over groups.
- Undo / Redo (Ctrl+Z / Ctrl+Y); a stroke and its coastline undo together. Right drag, the mouse wheel and the arrow
  keys move the view.

Done returns the changed map to the Random Map screen, where Done saves it. An opened map is saved as a new map
named "TITLE (edited)" ("TITLE (edited 2)" for an edited copy); giving it its old title again replaces the file after asking (saved games on the old version
stop loading). Its .json keeps its other keys and gets `"edited": true`. Maps whose colours match none of the
original tile sets can be opened but not edited. Settings: `map_editor_button` (0 hides Edit and Open; the Map editor buttons row in Controls > Buttons, mouse) and the
remembered tools (`map_editor_zoom` 16, `map_editor_brush` 0, `map_editor_tool` 0, `map_editor_size` 1,
`map_editor_coast` 1, `map_editor_stamp_filter` 0 and `map_editor_stamp_random` 1) in the `RANDOM_MAP` section.

### Up to 8 teams

Custom and hot seat games can have up to 8 teams. The Choose Player screen has a Teams 5-8 button that shows a second
page for teams 5 (yellow), 6 (orange), 7 (purple) and 8 (indigo), with their numbers drawn in the style of 1 to 4. These teams can be computer players or left empty,
with the same clan and AI strategy choices as teams 1 to 4; human players stay on teams 1 to 4. One human against 7
computer opponents is the largest single-player game.

The palette of the original game has colour ramps for red, green and blue only, gray and the new colours are built from
palette entries that are the same on every planet. The game-over screen and the reports switch to narrower columns when
more than 4 teams play.

Save files have a format number. The numbers of this version are those of M.A.X. Port plus 1000 (now 1071), so the files
of the two can never be mistaken for each other. M.A.X. Port cannot load the saves of this version. This version loads:

| Saved by | Number | Loads |
|---|---|---|
| M.A.X. Port, releases up to v0.7.2, and the original game | V70 | yes |
| M.A.X. Port, development builds | V71 | those with its layout of 16 November 2026 or later |
| M.A.X. Port, later numbers | V72 and up | not until its changes are merged into this version |
| This version, builds from 2 December 2026 on | V71 to V74, 1071 | yes (V71 to V74 only for a limited time) |
| This version, builds before 2 December 2026 | V71, V72 | no |

A save that cannot be read is shown as NOT SUPPORTED on the Load screen, its slot is not free. Loading it shows a
message and leaves the running game alone. To take over a game from M.A.X. Port, copy its save file into the folder of
this version.

Network games have up to 8 players: the network lobby has a Teams 5-8 button below Scenarios that shows the jars of
the teams 5 to 8 (with their numbers in the style of 1 to 4), and the chat window has a 5-8 button that shows the
teams 5 to 8 (gray buttons, the names in the team colors); the teams chosen on both pages get the message. All
computers of a network game must run this version: the network protocol version changed, so older versions cannot
join, also not for a game with 4 players. A computer that is refused for its version gets a message naming both versions, and the host
shows the refused version on the message line of the lobby. Builds of the same version but another build revision can
still play together, the lobby warns about them because their game logic can differ and go out of sync.

The Choose Player screen keeps its choices in the `TEAMS` section of `settings.json`, for each team under the name of
its color (`red`, `green`, `blue`, `gray`, `yellow`, `orange`, `purple`, `indigo`): `<color>_team_name` (the name of a
human player, "Player 5" to "Player 8" for teams 5 to 8), `<color>_team_player` (0 empty, 1 human, 2 computer; 0 for
teams 5 to 8), `<color>_team_clan` (the clan of a human player, 0 random), `<color>_team_computer_clan` (the clan of a
computer player, 0 lets the AI choose), `<color>_team_computer_strategy` (0 lets the AI choose, then the strategies in
the order of the Choose Player screen: defensive, missiles, air, sea, scout horde, tank horde, fast attack, combined
arms, espionage, fortress, evolved auto, vanguard, apex, sovereign), `<color>_team_computer_level` (see Level of
each computer player) and `<color>_team_computer_loadout` (see Loadouts). The settings `yellow_team_strategy`,
`orange_team_strategy`, `purple_team_strategy` and `indigo_team_strategy` in the `DEBUG` section, like the ones of the
first four teams, hold a strategy name (`random` by default, or `defensive`, `missiles`, `air`, `sea`, `scout horde`,
`tank horde`, `fast attack`, `combined arms`, `espionage`, `fortress`, `evolved auto`, `vanguard`, `apex` or
`sovereign`) that overrides the choice of that computer
team, unless the map rules the strategy out.

#### Voices of teams 5 to 8

The original game speaks five lines that name a team, for teams 1 to 4 only: a team left the game (two wordings), a
team built an eco-sphere, a team has taken the lead and a team ended its turn. Teams 5 to 8 speak them when WAV files
with these names are in the game data folder (where `MAX.RES` is), the user folder or the game folder:

| Line | Files (team 5; teams 6 to 8 the same with `team6-orange`, `team7-purple`, `team8-indigo`) |
|---|---|
| left the game | `team5-yellow-left-game-1.wav`, `team5-yellow-left-game-2.wav` (one of the two at random) |
| built an eco-sphere | `team5-yellow-eco-sphere.wav` |
| has taken the lead | `team5-yellow-lead.wav` |
| ended its turn | `team5-yellow-ended-turn.wav` |

Missing files leave the line silent for that team, as before. The originals to match are F025 to F044, F098 to F113,
F118 to F130 and F279 to F282 (`.SPW` files are WAV files: 16-bit mono at 22050 Hz). Each line that plays is written
to the log as `Team voice: ...`. Which of two wordings plays does not use the game's random numbers, so network
players with and without the files stay in step.

### Landing site

While you pick your landing site at the start of a game, the box next to the map coordinates at the bottom of the screen
shows "Mining station:" and the square that the upper left corner of your starting mining station will take when you
land on the square under the mouse (shown only where a landing is possible). The game places the resources after every
team has landed, with enough material and fuel at each landing site, so the mining station always goes there.

With Start site info (`site_info`, Displays > Panels; on by default) the box has two more lines under the
label: the size of the map ("Map 112 x 112") and the number of squares between the mining station and each edge of the
map ("Left 73  Right 37  Top 111  Bottom 0"). The mining station takes two squares in each direction: Left is the number
of squares left of its left column, Right the number right of its right column, the same for Top and Bottom, so that a
mining station against an edge has 0 there and Left + Right + 2 is the width of the map. With the switch off the box
shows the label only.

The button under Cancel on the left of the screen (Even/odd site button, `start_site_parity_button`, Controls, Panel
buttons; on by default) cycles All, Even and Odd, shown on the button. With Even or Odd only the sites where the mining
station lines up with the emphasized grid lines of that kind can be landed on, so that the buildings you start with fit
the lines (see Grid line emphasis): the upper left square x, y of the station, counted from 0 as the grid is (the label
shows it from 1, so the sites of Even show odd numbers), must be even in both directions for Even and odd in both for
Odd, which puts both outer edges of the station on emphasized lines. The cursor snaps to the nearest such site (the
neighbor on the side of the mouse in the direction that is off, or the other one when that is no site) and the other
squares show the no-go cursor. Choosing Even or Odd also sets Grid Lines (`grid_emphasis`) to Even or Odd, so that the
lines the station lines up with are the emphasized ones once the Grid button is on in the game (the site screen is zoomed
too far out to show them); All leaves Grid Lines as it was and the restriction is gone. The choice is kept
in `start_site_parity` (0 All, 1 Even, 2 Odd) and applies to every player who picks a site, also in hot seat games. With
the switch off there is no button and any site can be picked. Computer players choose their sites as before.

### Landing sites of computer players

The Play Mode panel of the Options Menu of custom and hot seat games has a slider for how far from the human players'
landing sites the computer players land, as a share of the map's diagonal (`distant_opponents_percent` in the `OPTIONS`
section of `settings.json`, 0 by default: they land anywhere, as in the original game; 100: as far away as the map
allows, which is also where they land when the map has no place far enough). Click the number below the slider to type
it. The check box Computers apart too (`distant_opponents_ai`, 0) makes each computer player also keep that distance
from the computer players that landed before it. The check box Pick computer sites (`choose_computer_sites`, 0) lets
you select the starting location of every computer player yourself, one after the other, once the human players have
landed; the distance rules do not apply to the sites you pick, and Escape on the map leaves that computer player to its
own choice.

### Loadouts

In custom and hot seat games the Purchase Menu has Save and Load buttons for loadouts. Save keeps the units bought,
their cargo, the extra cargo of the free units and the upgrades bought as a JSON file in a `loadouts` folder next to
`settings.json`. Load replaces the current purchase with a saved loadout. It is rejected when it costs more than the
credits of the game, or when it contains units or upgrades the game does not offer.

The Loadouts button of the Custom Game Menu gives computer players a saved loadout instead of letting them buy for
their strategy ("AI choice", the default). A computer player with a loadout takes the extra cargo of the free units
(only if its free units are the ones the loadout was saved with), then the units in their order, then the upgrades in
their order, and leaves out everything from the first item that no longer fits its credits (a unit whose price fits
gets the cargo that is left). Unspent credits become its gold. When the dialog is closed it warns about loadouts that
cost more than the team's credits or leave credits unspent, and, for clans with other free units (Axis Inc. gets more
constructors and engineers) or a clan chosen at random, about cargo put into free units. Settings:
`<color>_team_computer_loadout` (file name in the loadouts folder, empty for AI choice) and `ai_loadout_button` (0
hides the button; the Loadouts button row in Controls > Buttons, mouse). Network games ignore the loadouts.

The Edit button of a row opens the Purchase Menu of that computer player's clan, with its loadout loaded (empty for AI
choice). A loadout saved there becomes the row's choice when the Purchase Menu is left with Done; Cancel keeps the
choice as it was, though the saved file stays. The clan must be picked first, since the free units and the upgrades
depend on it.

### Elimination victory

The Victory Condition panel of the Options Menu (custom and hot seat games) has an "Elimination only" checkbox: the
game then has no turn or score limit and ends when one team is left (or when no human player is left). Computer
players do not build eco-spheres in this mode; the share of their economy that would go into eco-spheres goes into
research centers. Clicking a duration or score option clears the checkbox. The setting is `victory_type` 2; saved
games keep it. Autoplay configs accept `"victory_type": "elimination"`.

### Eliminating nearly dead teams

A team that is nearly dead can be taken out of a custom or hot seat game, so that the game does not drag on while the
winner hunts for the last scout. At the end of every turn the game checks each team: if it has no buildings and no
constructors or engineers, and at most a given number of units, the team is one turn closer to elimination, otherwise
its count starts again. When the count reaches the number of turns the team is eliminated and all its units are
removed. Roads, bridges, platforms, connectors, slabs and mines are not buildings and do not count at all, turrets and
radars count as units rather than buildings, and units inside transports count. Computer players are always eliminated
this way, human players only when the option for them is on (they lose the game as they would for any other defeat).

The Rules... button of the Options Menu, next to the Cancel button, and of More Preferences has three
settings for it, kept in the `OPTIONS` section of `settings.json`:

- `eliminate_units`: the most units a team may have, 1 to 10. 0, the default, switches the rule off.
- `eliminate_turns`: the number of turns in a row, 1 to 10, 2 by default.
- `eliminate_humans`: 1 lets the rule eliminate human players as well, 0 (the default) only computer players.

The values and the counts are kept in the save files of the game. The rule is off in campaign, scenario and training
games. In a network game every computer counts the teams at the end of the turn, remote players included, and removes
the same ones; the values are the host's (see Rules in network games). Rules... in the Preferences of a running game
edits the rules of that game (Elimination and the three rules below it), so the next save keeps the new values; in
those games where the rules are off or fixed (a network game) the rows are dimmed. A custom game saved before a rule existed loads that rule with its
default (the default of its setting, not your own setting) and can change it like any other. A change applies from the next end of turn. The counters stay, so
a team that is already out of units for more turns than the new limit is eliminated at the next end of turn; switching
the rule off resets them.

## Rules

### Rules dialog

The Rules... button opens the rules, on five tabs: Game, Builders, Auto units, Computers and Safety. In a game the dialog edits the game being played (the rows marked
"game" below, which new games take from the settings); from the main menu or the Options Menu it edits the settings new
games start with. A rule that the game cannot have (a campaign, scenario or training game, a game saved before the rule
existed, and every rule in a running network game) is dimmed and cannot be changed. The rows without the word
"game" (those of Enemy fire, Wait to repair busy builders, Coordinated surveyors, Turrets back on sentry and most of
Safety) are preferences, not saved with the game.

| Tab | Group | Row | Setting | What it does |
|---|---|---|---|---|
| Game | Victory | Eliminate at units | `eliminate_units` (game, 0 = off) | the most units a team with no buildings and no builders may have to be eliminated, see Eliminating nearly dead teams |
| Game | Victory | For turns | `eliminate_turns` (game, 2) | the number of turns in a row |
| Game | Victory | Human players too | `eliminate_humans` (game, 0) | the rule eliminates human players as well |
| Game | Economy | Repair units upgrade | `repair_upgrades` (game, 0) | see Repair units upgrade units |
| Game | Economy | Use spare mining | `mining_spare_capacity` (game, 1) | see Use spare mining |
| Game | Combat | Turrets can abort attack | `turrets_abort_attack` (game, 0) | see Stop button for turrets (works in network games too) |
| Game | Combat | Turrets target buildings | `turrets_target_buildings` (game, 0) | see Sentry fire at buildings (not in network games) |
| Game | Combat | Units target buildings | `units_target_buildings` (game, 0) | see Sentry fire at buildings (not in network games) |
| Game | Combat | Building attack button | `building_attack_button` (game, 0) | see Sentry fire at buildings (dimmed unless one of the two rules above is on) |
| Game | Combat | Turrets back on sentry | `auto_sentry_turrets` (0) | a turret that you ordered to attack goes back on sentry when the attack is over, see Turrets back on sentry (not in network games) |
| Builders | At work | Supply busy builders | `supply_busy_builders` (game, 1) | see Material for builders at work |
| Builders | At work | Hit units on large sites | `target_clearing_bulldozers` (game, 1) | see Hit units on large sites |
| Builders | At work | Line builders wait | `line_builders_wait` (game, 1) | see Line builders wait |
| Builders | At work | Pick up builders | `transport_builders` (game, 1) | see Pick up builders |
| Builders | Material | Auto transfer | `auto_transfer` (game, 0) | engineers and constructors that run short of material take it from a storage next to them, see Auto transfer (not in network games) |
| Builders | Material | Auto transfer button | `auto_transfer_button` (game, 0) | an Auto button in the build menu switches Auto transfer for that one builder, see Auto transfer (needs Auto transfer) |
| Builders | Constructors also build | Roads | `constructor_roads` (game, 0) | constructors build roads in blocks of 2x2 squares, see Constructor roads, platforms and bridges |
| Builders | Constructors also build | Platforms | `constructor_platforms` (game, 0) | constructors build platforms in blocks of 2x2 squares, see Constructor roads, platforms and bridges |
| Builders | Constructors also build | Bridges | `constructor_bridges` (game, 0) | constructors build bridges in blocks of 2x2 squares, see Constructor roads, platforms and bridges |
| Builders | Constructors also build | Small mining station | `small_mining_station` (game, 0) | constructors can build a 1x1 Small Mining Station that mines the single square beneath it, see Small mining station |
| Auto units | Orders | Auto bulldozers | `auto_bulldozers` (game, 1) | see Auto bulldozers |
| Auto units | Orders | Auto repair | `auto_repair` (game, 1) | see Auto repair units |
| Auto units | Orders | Wait to repair busy builders | `auto_repair_busy_builders` (0) | auto repair and upgrade units also go to builders that are still building and wait for them, see Auto repair units |
| Auto units | Orders | Auto supply | `auto_supply` (game, 1) | see Auto supply trucks |
| Auto units | Orders | Auto scouting | `auto_scouting` (game, 1) | see Auto scouts |
| Auto units | Surveyors | Coordinated surveyors | `auto_survey_coordination` (1) | your auto surveyors claim their targets and spread out, see Coordinated surveyors (computer players use their AI economy value) |
| Auto units | Surveyors | Surveyor coverage | `surveyor_coverage` (game, 0) | your auto surveyors drive long straight lanes through unsurveyed ground, one lane next to the other, see Surveyor coverage (works in network games too) |
| Auto units | Enemy fire | Auto units avoid fire | `auto_units_avoid_danger` (1) | auto survey and auto bulldozers keep out of the fire of known enemies, see Auto units and enemy fire |
| Auto units | Enemy fire | Auto abandon action | `auto_units_abandon_action` (1) | an auto bulldozer in the middle of clearing debris stops and leaves when a known enemy can fire at it (needs Auto units avoid fire) |
| Auto units | Enemy fire | Attack history | `auto_units_attack_history` (0) | your team remembers where its units were attacked and auto units keep out of those places for a while, see Auto units attack history (needs Auto units avoid fire) |
| Auto units | Enemy fire | Turns in history | `auto_units_attack_history_turns` (10, 2 to 100) | how many turns an attack stays in the history (needs Attack history) |
| Computers | Rules they use too | Repair units upgrade | `ai_repair_upgrades` (game, 1) | computer players upgrade with their repair units too, see AI rules (needs the rule Repair units upgrade) |
| Computers | Rules they use too | Auto transfer | `ai_auto_transfer` (game, 0) | the builders of computer players take material from their complex while they work next to it, see AI rules (needs the rule Auto transfer) |
| Computers | Rules they use too | Auto supply | `ai_auto_supply` (game, 0) | computer players bring material to their builders with supply trucks, see AI rules (needs the rule Auto supply) |
| Computers | Favorite units | Enable favorite | `ai_favorite` (game, 0) | a computer player can have an attack unit it prefers, see Favorite unit of a computer player (not in network games) |
| Computers | Favorite units | Chance (%) | `ai_favorite_chance` (game, 50, 1 to 100) | how likely a computer player has one (needs Enable favorite) |
| Computers | Favorite units | Gold share (%) | `ai_favorite_gold` (game, 60, 1 to 100) | how much of its upgrade gold may go into the favorite (needs Enable favorite) |
| Computers | Favorite units | Based on strategy | `ai_favorite_by_strategy` (game, 0) | the strategy of a computer player names its favorite (needs Enable favorite) |
| Computers | Favorite units | Tank, Missile Launcher, Assault Gun, Ground Attack Plane, Scout | `ai_favorite_tank`, `ai_favorite_launcher`, `ai_favorite_assault_gun`, `ai_favorite_bomber`, `ai_favorite_scout` (game, 1) | which units can be the favorite (needs Enable favorite) |
| Safety | Saves | Safe AI turn save | `safe_save` (1) | see Safe AI turn save |
| Safety | Saves | Autosave backups | `autosave_backups` (6, 1 to 50) | how many older autosaves are kept as `save10.bak`, `save10.ba1`, ..., see Autosaves |
| Safety | Saves | Save a replay | `game_record` (game, 1) | a replay with what every team does in each turn, and a save every 10 turns, goes to files, see Game replays (also in network games, where it holds only your own team; Original game leaves it as it is) |
| Safety | Errors, reports | Remove lost units | `repair_lost_units` (1) | see Remove lost units |
| Safety | Errors, reports | Crash report prompt | `crash_report_prompt` (1) | after a crash, the next start asks once whether to make a bug report, see Bug reports |
| Safety | Errors, reports | Mark bug reports | `bug_report_marking` (1) | the Bug report key stops the game for marks on units and squares and a description before the report is saved, see Bug reports |

### Original game

The check box **Original game** in More Preferences (`original_game` in `OPTIONS`, 0 by default; it is saved with a
game like the rules, a save without it loads with it off, and in a network game it is the host's choice, shown greyed out) switches every rule
of the Rules dialog off at once: all the switches (Repair units upgrade to Use spare mining, the first four Combat rows, the four Auto rows, the rules computers use too,
Auto units avoid fire, Auto abandon action, Attack history, Coordinated surveyors, Surveyor coverage and Enable favorite) read as off and Eliminate at units reads as off (0), so the game plays
as the original game. The rows of the Safety tab guard against bugs and lost saves and stay as you set
them. Your choices in the Rules dialog are not changed. While the box is checked the dialog still opens, but every
other row is dimmed with the value you chose and cannot be changed, and
Defaults is dimmed too; when you uncheck the box the rows show and use your choices again. In a game the box changes
the game being played and is saved with it, from the main menu it is what new custom and hot seat games start with.
The test command `[RULE ORIGINAL_GAME 1]` switches it in a running game (debug builds).

### Rules in network games

The rules of the Rules dialog (Elimination, Repair units upgrade ... Use spare mining, the four Auto rows) and the check
box Original game are the choice of the host, for all players: every computer of a network game simulates the game, so
the host's values are sent to every player with the game settings when the game starts (one byte per rule, a packet
with a missing or out of range value is refused) and every computer reads them like a custom game does. The host sets
them with the Rules button of the Options of the network lobby (a new game, not a loaded one), and Original game in More
Preferences of the main menu before hosting; a client sees them in the Rules dialog of the in-game Preferences, dimmed
(the same in the host's game). A network game loaded from a save plays by the rules stored in the
save; a game that starts from a multi-player scenario by the rules of the host. The rules cannot be changed while a
network game is played. The rules are part of the desync check at the end of every turn, so a computer with other values
is reported as out of sync (and logs its values as `Desync: the rules of this computer`). The values of a network game
are also written to the settings of the computers that join while the game lasts; their own rule settings come back when
the network game ends. The Auto rules give the
same orders as a click, which the other computers receive like any order; the Auto units end-of-turn moves and Follow stay
off in network games. The network protocol version is 5, older versions cannot join.

### Hit units on large sites

A bulldozer clearing large (2x2) debris or a constructor working on or waiting in a large (2x2) building or block is drawn
over four squares, while the game still takes one corner square as its grid position. Units can attack it on any of the
four squares (the attack cursor shows on all of them), but the range was checked from the corner square only: a unit that
could reach the square nearest to it was told it could, and then did not fire. With "Hit units on large sites" set to On
in the Rules dialog (`target_clearing_bulldozers` in `OPTIONS`, 1 by default for new games; setting key kept for save
compatibility) every unit with a 2x2 footprint from `Access_GetUnitFootprint` (clearing bulldozers and constructors
building or waiting on a 2x2 site or block) is aimed at on the square of its 2x2 footprint nearest to the attacker, for
the orders of the player, the reaction fire of units and the computer players. Small (1x1) sites need nothing. With the
rule off only a constructor actively building a large building uses its utility tape, as in the original. Kept in the
save files; campaign and scenario games use the original rule, older custom saves start with the default.

### Line builders wait

Two engineers can build a line (Path build) one behind the other in the same direction. When the engineer in front
has finished its piece at the start of a turn, the one behind may try to step onto that square before the first has
moved on, and in the original game its line then stops. With "Line builders wait" set to On in the Rules dialog
(`line_builders_wait` in `OPTIONS`, 1 by default for new games) an engineer building a line waits for an engineer
building a line in front of it that is about to move on to its next square, and goes on when the square is free. If the
engineer in front cannot go on (no material, end of its line, blocked itself) its line ends and so does the waiting
one, as before; a wait ends after a limit in any case. With the rule off the line stops, as in the original. Kept in
the save files; campaign and scenario games use the original rule, older custom saves start with the default.

### Pick up builders

A constructor or engineer that has finished its building waits in it until you choose a square to leave to; with no
free square around the building it is trapped. With "Pick up builders" set to On in the Rules dialog
(`transport_builders` in `OPTIONS`, 1 by default) an air transport in load mode can pick it up: point at the builder or
its building, the transport flies to the builder's square, lands and loads it. A sea transport in load mode next to
the building takes the builder in the same way, the builder leaves its building onto the transport. Either way the
building starts up as if the builder had left onto a square, and the builder can be unloaded anywhere later. Builders
that still have a path of roads or other ground cover to build are not picked up. Like the other rules it is kept in
save files, is off in campaign and scenario games (older custom saves start with the default), is the host's choice in
network games, and can be changed in a running custom game from the Rules dialog of the preferences. The computer players do not use it.

### Use spare mining

When a complex runs short of material, fuel or gold, the production manager can either use the capacity its working
mines still have free or move mining over from the other kinds. The original game compared the free capacity of only
the last mine, and the wrong way round, so it often missed free capacity and cut material mining instead. With "Use
spare mining" set to On in the Rules dialog (`mining_spare_capacity` in `OPTIONS`, 1 by default) the free capacity of
all working mines is used first. It is kept in save files like the other rules.

A stock never goes below zero any more: when a complex cannot cover its needs, the missing amount is not taken from an
empty storage (it used to be booked as a negative amount that grew every turn and kept the complex shut down for the
rest of the game), and the power plants its fuel cannot pay for are switched off.

### Repair units upgrade units

With "Repair units upgrade" set to On in the Rules dialog (`repair_upgrades` in `OPTIONS`, 0 by default), a repair
unit can bring a land or sea unit next to it up to the team's latest research, as a depot would. Its popup menu gets
an Upgrade button; in that mode the repair cursor shows over units that can be upgraded, and a click upgrades the unit
for the same material a depot takes (a quarter of the unit's cost), paid from the repair unit's cargo. Buildings still
upgrade from their complex, aircraft and units inside depots, hangars and docks from those. Computer players use
nearby repair units for their upgrades too, and fetch material for them when the cargo is short. Like the other rules
it is kept in the save files and is off in campaign and scenario games; older custom saves start with the
default (off).

### AI rules

The tab Computers of the Rules dialog says which of the rules the computer players use as well. A row counts only while
its rule is on, and it is dimmed while the rule is off.

- Repair units upgrade (`ai_repair_upgrades` in `OPTIONS`, 1 by default): computer players upgrade units with their
  repair units, as described under Repair units upgrade units.
- Auto transfer (`ai_auto_transfer`, 0 by default): in the last two turns of an item, a constructor or engineer that works
  next to its complex takes up to half of the material in store, or fills up when the store is full. It can then drive
  to the next site without a stop. With "Supply busy builders" off it does not, since the builder is still at work.
- Auto supply (`ai_auto_supply`, 0 by default): a computer player keeps one supply truck for every six constructors and
  engineers, four at most. They bring material to builders that work away from the stores and keep out of known enemy fire.

The rows are kept in the save files and can be changed in a running custom game. Campaign, scenario and network games
and older saves use the defaults.

### Favorite unit of a computer player

With Enable favorite checked (Rules > Computers, `ai_favorite` in `OPTIONS`, 0 by default),
each computer player rolls at the start of the game whether it has a favorite attack unit (Chance (%), 50 by default) and
which one. Up to a set part of its upgrade gold (Gold share (%), 60 by default) goes into that unit, its research prefers
what helps the unit most, and it builds more of them, until they are half of its army. The rest of its play stays that of its strategy.

With Based on strategy checked the strategy of the computer player names the unit instead of the roll: Air and Sea
the Ground Attack Plane, Missiles the Missile Launcher, Tank horde the Tank, Scout horde and Fast attack the Scout. The
other strategies (Defensive, Combined arms, Espionage, Fortress, Vanguard, Apex, Sovereign, Builder and Creeper) prefer
no unit and roll as usual, and so does one whose unit cannot be picked. The chance counts here as well. When the
strategy of a computer player with a favorite changes during a game, its favorite changes with it.

The five rows below it say which units can be picked: Tank, Missile Launcher, Assault Gun, Ground Attack Plane
and Scout. Tanks and missile launchers are picked more often than the others. On maps of islands only the Ground Attack
Plane can be one; if it is off there, no computer player has a favorite.

The rule is kept in the save files and can be changed in a running custom game: a computer player that has not rolled
yet does so at its next turn, and one whose unit you turn off picks another one. It is off in campaign, scenario and
network games and in older saves. The game does not tell you which unit a computer player prefers.

## Building and supply

### Build orders while the builder moves

A constructor or an engineer that is still moving takes a build order too: the Build button and its key, Repeat last
build, Clone and the build hotkeys wait until the builder has finished its move. Then the build menu opens, or the build
of the key starts. A message says so when the wait is longer than a moment. The order is dropped when you select another
unit, send the builder elsewhere or end the turn, and when the builder is lost or disabled. If the builder runs out of
movement on its way, the menu opens where it stands, but a key builds nothing there and a message tells you. An order
that has waited 10 seconds is dropped with a message.

### Repeat the last build

With a constructor or an engineer selected and waiting for orders, the C key (the repeat build key, which can be
changed in Controls > Keys and turned off in Controls > Building) starts the last building or unit that was
built with that kind of builder, at the same build speed (x1, x2 or x4), as if it had been picked in the Build menu and
Done was clicked. The game remembers the last choice for each kind of builder separately, until the game is closed.
Buildings go to site selection as usual, small units are built in place, and the usual warning appears when there is not
enough material. If nothing was built yet, or the type cannot be built any more, a message says so.

### Clone a building

With a constructor or an engineer selected and waiting for orders, point at one of your buildings and press the K key
(the clone key, set in Controls > Keys): the builder gets the order for the same type at your usual speed, and you pick the site as
usual. The usual speed is the default speed of the build menu when one is checked, else the speed the builder used last.
It also works on roads, bridges and water platforms, and on a builder at work, for what it is building. The unit menu may
be open over the building. A message says why when the builder cannot build that type, when there is no building of yours
under the mouse, or when no free builder is selected. A build hotkey of your own on the same key goes first. The switch
is `quick_clone_build` (Controls > Building).

### Build hotkeys

The build menu of an engineer or a constructor has a **Hotkey** button (above the Turns and Cost titles). Press it, pick
a building and its speed (Build x1, x2 or x4), then click Done, Path or Square: nothing is built, the picture asks for
the key instead. Press a letter, Alt with a letter, or a number key alone or with Shift, Alt or Ctrl (Ctrl works with 1
to 7, the keys the game gets); a number key set this way builds instead of pressing a unit menu button or storing and
recalling a control group; letters the game uses (F, G, the first letters of the unit menu
buttons, the Fill, Empty, Repeat build and Clone keys) and Alt with F, L, P, S, Z, X, T or D are refused and the menu says so.
Del takes the key of that build away, Esc ends. One key builds one choice (building, Done/Path/Square and speed); a key
set again is moved to the new choice. Later, with an engineer or constructor selected and waiting for orders, the key
starts that build as if it had been chosen in the menu: the site is placed as usual. Roads, bridges, water platforms and
Road/Bridge are the same buildings for both builders, so a key set on one works on the other (a Path or Square of a
constructor without series builds one block). The keys are kept for all games (`build_hotkeys` in settings.json) and the
Key list shows them. On the tab Controls > Keys, **Build hotkeys** switches them off and **Clear build hotkeys** (checked, then Done)
takes them all away.

### Default build speed

The build menus have a check box "Keep as default speed". Checking it makes the chosen speed the one the menu starts
with; it is checked while the chosen speed is the default, and unchecking it goes back to the original behaviour, where
the menu starts with the speed the builder used last. The menu of constructors and engineers
and the menu of factories have a default of their own (`default_build_rate_builder` and `default_build_rate_factory` in
the `PREFERENCES` section: 0 = none, 1, 2 or 4). The default always wins over the speed used last; the material the
builder has still limits the speed as before, and the speed picked in the menu is the one the build uses. The repeat
build key (C) repeats the speed of the last build and computer players are not affected. A training hall builds at the
normal speed only. The check box and the stored defaults can be turned off together in Controls
(`build_rate_checkboxes`, 1 = on, 0 = off); the menus then work as in the original game.

### Price of speed

At the foot of the picture the build menus of builders and factories say what Build x2 and x4 save and cost against x1,
for example "X4: turns -7, cost +36 (5.1 per turn)": seven turns less, 36 material more, which is 5.1 material for each
turn saved. A speed that the item cannot be built at has no line, and neither has a training hall. The switch is
`build_speed_price` (Controls > Building).

### Exact cost transfer

The build menu of engineers and constructors has a check box "Load exact cost" for a builder next to a complex. With the
box checked the builder takes just enough raw material from the complex when the build starts (Done, Path or Square), or
gives what it holds beyond the cost back, so that it holds exactly the cost of the chosen speed (an engineer building a
gun turret starts with 8 for x1, 16 for x2, 24 for x4). The speeds that the material of the complex pays for can be
chosen as well, with their turns and costs. Nothing moves before the build starts, and Cancel leaves the material where
it is. Material given back is cut to the free room of the complex, so nothing is lost. The box is dimmed when the cost of
no speed can be loaded: no complex next to the builder, too little material in it, or costs above what the builder can
carry. It is off each time the menu opens. The switch `build_exact_transfer` (Controls > Building, 1 = on) removes the box; not in
network games.

### Square build for engineers

The build menu of an engineer has a Square button next to the Path button. It builds the selected unit on four squares
of a 2x2 square that includes the engineer's square, one square after the other, starting under the engineer, which is
handy for platforms, roads or connectors that should cover an area. In site selection the mouse position chooses which
of the four 2x2 squares around the engineer is used, and the cursor shows when one of the squares cannot take the item
(for instance because it already has one). With the mouse on the engineer's own square the first of the four 2x2
squares that is free is used (towards the lower right first). A click on a blocked choice next to the engineer is a
miss: the site selection goes on instead of ending. Buildings that take a 2x2 square of their own ignore the button. The repeat
build key (C) repeats the last build in the same way, Path and Square included. The Square button can be turned off in
Controls, Path then goes back to its original place.

### Chained Path builds

While you pick the end of a Path for an engineer, hold Shift and click inside the tape: the line is added to a chain and
the next line starts at its end (its first square is the square after that end), so the tape now follows the mouse from
there. Add as many lines as you like the same way; the click without Shift picks the end of the last line. A right click
or End Turn starts the engineer with the lines picked so far, without the one the mouse is on. The lines
picked so far are framed in green. The engineer builds the first line at once and then each next line in turn: when a
line is done it steps out of the last building onto the first square of the next line and builds that line, taking
material from a complex next to it first when Auto transfer is on. While the engineer is selected its lines still to
come are framed in green. Any order you give the engineer ends the chain, so does a blocked square or too little
material (the engineer then stops as at the end of a line). Chains are kept in saves (extension `path_chains`). The switch
`chained_paths` (Controls > Building, on by default) turns it off; not in network games. Square builds are not
chained.

The line of a constructor series (Path of a constructor, see Constructor series) is chained the same way: Shift + click
adds the sites of the line, and the next line starts with the site next to the last one, along x or y towards the mouse
(also round a corner), in the rows or columns of that site. Its sites are framed as usual, the lines picked before in
green. The click without Shift picks the last line, and the constructor builds all the sites of all the lines one after
the other as one series (kept in saves like any series).

### Constructor series

With Constructor series (`constructor_series`, Controls > Building; on by default, but it needs the rule Auto transfer
to be on, so not in network games) the build menu of a constructor has the **Path** and **Square** buttons of the engineer
for buildings and, with the rules above, road and platform blocks. After Path, the map shows the sites of the line, 2x2
each, double frames that are green where the constructor can build and red where it cannot: the line runs from the
constructor's square towards the mouse along x or y (up to 16 sites) and ends on the mouse square: the first site covers
the constructor's square from one side or the other, so moving the mouse by one square shifts the whole line by one.
After Square, the square under the mouse is a
corner of a 4x4 block that holds the constructor's square anywhere in it (up to 3 squares away along x and y; with the
mouse in the constructor's row or column the block lies towards the larger coordinates); its four sites are built one
after the other, going round, starting with the site the constructor stands on. The constructor builds the first site
as usual; when the building is done it leaves it onto the next site, next to the finished building, takes the material for the
next building from the storage next to it (Auto transfer), and starts it. The series ends when a site is not free or the
material cannot be had, and the constructor then waits in or next to its last building as after a normal build. The state of a series is kept in the
save ("constructor_series" in its extension block).

### Cont: more lines for a builder at work

An engineer building a line or a square (or a chain of lines) and a constructor building a series have the button Cont in
their menu (#241, key N). It picks more lines that follow the builder's work, with the building and the build rate of
its series: the first line starts at the end of the last line the engineer has to build (for a constructor, next to the
last site of its series), along x or y towards the mouse. The line the mouse picks is framed in green, a picked line twice;
the no-go cursor shows where no line can be picked (for a constructor, a site of the line is blocked). Shift + click keeps
the line and the next one starts at its end; a click without Shift adds the lines picked to the builder's work and ends
the picking, and a right click or End Turn does so with the lines picked so far, without the one the mouse is on. A
click again on the end of the last picked line takes it out. Esc, Cont again or
selecting another unit cancels. The builder goes on with its work meanwhile, and builds the new lines after its own. It
needs the switch of Chained Path builds (engineers) or of Constructor series (constructors); not in network games.

### Units in the way of lines

A unit standing on a square of an engineer's line (Path) or on a site of a constructor series does not keep you from
picking it (#244b), and the builder deals with it when it gets there. With Move own units aside (`line_move_own_units`,
Controls > Building, on by default) your own mobile units in the way that wait for orders or are on sentry step 1-2
squares aside, onto a square that is not on the rest of the line or series, and the builder goes on once they have gone;
builders, units with other orders and enemy units are never moved. When no unit can be moved, Units in the way
(`line_units_in_way`, Skip by default) decides: Skip leaves that square or site out and goes on with the next one
(the line or series still ends on its last square), Wait waits until the unit goes. Square builds of an engineer are not
covered: a unit on one of their squares still refuses the pick. A constructor that could not step onto its next site is
sent there once more before its series ends. Not in network games, player teams only.

### Lines over existing roads and shores

A line, square or chain of an engineer, and a block or series of a constructor, of roads, bridges, Road/Bridge, water
platforms or connectors is no longer refused when the builder stands on, or the line runs over, squares that already
have your own item of that kind (a road or bridge counts for roads, bridges and Road/Bridge): those squares are skipped.
Water platforms and bridges also skip land squares, so a Square of bridges can reach onto the shore. A Path or Square
may start where the builder stands on the item (an engineer on a road, a constructor on a 2x2 road) and may end on one;
a constructor's series passes over 2x2 sites that need nothing. While a line is drawn, its squares that will be built
are framed in green. A constructor's 2x2 step that is partly covered (or partly land) builds only the
squares still needed; its upper left square, if skipped, must hold your own road, bridge or platform. A pick in which
no square needs building is refused. Buildings and units in the way still block the line, as before. Computer players
are not affected.

### Other builders' lines

While you pick the end of a line or the corner of a square for an engineer (the Path and Square buttons of its build
menu), or the sites of a series for a constructor (Constructor series), the squares that your other builders still have to
build are drawn too: for an engineer on a line or round a square, its own square and the squares of its path that it has not
reached yet, one dashed yellow frame for each square; for a constructor with a series under way, one frame round each 2x2
site that it has not started. They are drawn only while you pick, are a dimmer variant of the yellow dashed tape (no black
frame), and go with the pick. The switch `show_other_build_lines` (Displays > Units, on by default) turns them off.

When you select a builder that works on a series, what it still has to build is drawn in dashed green frames, at any time
and whatever that switch (#245): the squares of the line or square of an engineer, the sites of a constructor series still
to come and the buildings of a building set it has not started. With the Paths button on (see Paths) they are drawn for
all your builders.

Numbers mark where each line ends: 1 in the upper right corner of the last square of the first line, 2 for the second
line, and so on. They are drawn for the lines you are laying out, and for a builder that has two or more lines left to
build, in the color of the lines (`color_build_lines`, green). Where the squares are smaller than 16 pixels there is no
room for them. Line end numbers (`build_line_numbers`, Displays > Units, on by default) turns them off.

### Building sets

A building set is a group of buildings you build often in the same layout (for example a gun turret, a missile turret,
a radar and an anti-aircraft turret). Press the Record building set key (F10 by default, Controls > Keys,
`hotkey_building_set`) on the map, select your buildings in the order they should be built, and press the key again: the
game asks for a name and keeps the set for all games (`building_sets.json` in the settings folder). In the build menu of
an engineer or constructor, a **Sets** button right of the arrows switches the list between buildings and sets. A set
chosen with Done, Path or Square is built in its recorded order: the first building on the builder's square, the
others at their recorded places from it; a building whose site is blocked is skipped and the rest go on. Sets under
way are kept in the save ("building_sets_active" in its extension block).

With a set picked, the build menu draws its plan: the buildings with their numbers in the order of building, the first
one, where the builder stands, in yellow, and the size of the whole set in squares. **Rotate** (or the R key) turns the
set by 90 degrees and **Mirror** (or the M key) swaps left and right; press them as often as you like, then place the set
as usual. The recorded set does not change. The switch `set_turn_mirror` (Controls > Building) takes the plan and the
buttons away.

### Road/Bridge

The build menu of an engineer has a **Road/Bridge** entry, and with Constructor roads and Constructor bridges on, the
build menu of a constructor a **Road/Bridge (2x2)** entry. It builds a road on each land square and a bridge on each
water square, so one Path or Square of an engineer, or one block or series of a constructor, can run from land across
water and back. The choice is kept in the save ("auto_road_bridge" in its extension block). Its picture and icon in the
build menu are half road (upper left) and half bridge (lower right).

### Constructor roads, platforms and bridges

With Constructor roads (`constructor_roads`), Constructor platforms (`constructor_platforms`) and Constructor bridges
(`constructor_bridges`), all under Constructors also build on Rules > Builders and off by default, the build menu of a constructor also
lists "Road (2x2)", "Bridge (2x2)" and "Water Platform (2x2)", and with roads and bridges both on "Road/Bridge (2x2)"
(see Road/Bridge). A
constructor builds them in blocks of 2x2 squares, the way it builds a building: the tape of the site is 2x2 and must
include the constructor's own square, and the four squares are laid at the end of the build together. A block costs four times the turns and
the material of one square (the menu shows the four-fold numbers), so the speeds x1, x2 and x4 work as for every item. A
platform block must lie on water or coast squares, as a platform of an engineer does, so the constructor stands on the
coast or on a platform. A bridge block must lie where an engineer could put each of its four bridges. Engineers keep
building single squares, lines and squares of 1x1 roads, bridges and platforms. The rules also work in network games
(they are in the rule block that the host sends; network protocol 0x0008 since Constructor bridges).

When a block is done the constructor stays in the middle of it, as after a building: while the constructor is still inside, the block acts as one 2x2 site (clicking any of its four squares selects the constructor with a 2x2 selection frame), the squares it can leave onto blink (the four squares of the block and the squares around it), and a click on one of them moves it there, turning the four squares into separate usable units. It is counted with the builders waiting to leave. In a constructor series or building set it leaves onto the next site by itself, so a line or square of blocks goes on like one of buildings.

### Small mining station

With Small mining station (`small_mining_station` on Rules > Builders, off by default; synced in network games, protocol 0x0009), a Constructor's build menu also offers a 1x1 **Small Mining Station** for hard-to-reach deposits where a 2x2 Mining Station cannot fit (Engineers cannot build it, and computer players do not use it). It costs half the material and build turns of a standard Mining Station (6 turns / 12 material at x1), provides 1/4 the raw storage (6), has 60% of the hit points and armor (34 hits, 5 armor), consumes 1 power, mines only the single square beneath it, and displays a single storage bar for the one resource it is mining when building storage bars are enabled.

### Fill and Empty

With a constructor, an engineer or a supply truck (cargo, fuel or gold) selected and waiting for orders, the Fill and
Empty keys (Q and E by default, set in Controls > Keys) and the fill and empty buttons of the popup menu move cargo between the unit and the
storage next to it, without opening the Transfer dialog. Fill takes as much of the unit's cargo type as fits from the
connected storage, Empty puts all of the cargo of the unit into it, limited by the free capacity of the storage. It is
done as a normal transfer, with the usual message and voice, and it is the same order for network games. The unit must
be next to a building of the complex, as for Transfer; a factory that is building counts too. If several separate complexes are in reach, Fill uses the one
with the most of that cargo and Empty the one with the most free capacity. The buttons only show up when there is
storage in reach. Without storage a message says so, as it does when there is nothing to move. For these units the
E key means Empty and no longer the enter button, which keeps its number key.

The keys are `key_fill` and `key_empty` in the `PREFERENCES` section of `settings.json`, as the character code of an
upper case letter (81 for Q and 69 for E), and are set in Controls > Keys, where a key can also be cleared (0).
`quick_fill_empty` (1 by default) turns both keys and the two popup buttons off together.

### X-fer through units

With X-fer through units (`transfer_proxy`, Controls > Building; on by default) your own units that stand between a unit
and its partner work like connectors: X-fer, Fill and Empty reach through them, over any number of units in a row. What
the units in between carry stays as it is, only the two ends change.

- A unit passes material on when it carries the same kind of cargo (material, fuel or gold), stands still and is not
  disabled. A builder at work passes it on when it can use X-fer itself. Units next to each other include diagonals.
- Fill and Empty use a storage next to the unit first. Only when that one has nothing to give, or no room, or there is
  none, they look for one through other units.
- X-fer also reaches another unit this way, for example a supply truck two squares away with an engineer in between.
- Fill on arrival, Auto transfer, Load exact cost and the auto units still need the storage next to the unit.

Not in network games, and not for computer players.

### Fill on arrival

An engineer or constructor can fill itself whenever it stops next to a complex with material, as if you had pressed
Fill. The **Auto** button in the menu of the unit switches it for that unit; switched on next to a complex, the unit fills
itself at once. `fill_on_arrival` (Controls > Building) says who does it: Chosen units (1, the default) are the ones you
switched on, All builders (2) are all but the ones you switched off, and Off (0) removes the button. A unit that is only
passing by, with more waypoints or a line, series or building set to go on with, does not fill, and a unit that already
stood there when the game was started or loaded waits until it has moved. The choices are kept in the save
("fill_on_arrival" in its extension block). Not in network games, and not for computer players.

### Auto transfer

With Auto transfer (`auto_transfer`, Rules > Builders; off by default) an engineer or constructor of yours that
runs short of material for the next item takes what is missing from the storage unit, generator or depot it stands next
to, with an ordinary transfer (the same as the X-fer dialog), and goes on. It applies to the next road or platform of
a Path or Square build of an engineer, and to the next building of a constructor series (see Constructor series). The builder
takes the most it can use: what the item costs at its build speed, less what it has, no more than it can hold and the
storage has. Without a storage next to it, or with an empty one, the builder stops as before. The rule is off in network games and does
not apply to computer players. With "Auto transfer button" (`auto_transfer_button`, needs Auto transfer) the build menu of an engineer or constructor
has an **Auto** button, down while the builder does it, and a builder that has it switched off stops as without the rule. The
builders that were switched off are kept in the save ("auto_transfer" in its extension block). At the start of a turn
the transfer waits until the mines have delivered the turn's material, so a complex that is short before that does not
stop a line or a series.

### Material for builders at work

A constructor or engineer that is building, or waiting in the building it finished, can still trade material: give
it material with x-fer from a truck, another builder or a storage next to it, or use its own x-fer button. It keeps
the material it needs to finish the item it is building at its build rate (the Transfer dialog shows it as "locked"
and the slider stops there); anything above that can be taken out. Later items of a path or square are not reserved,
each checks the material when it starts. When the builder itself starts the transfer, the other unit carries it out,
so the build order is not interrupted. The limit is checked again when the transfer happens. This is the rule "Supply
builders at work" in the Rules dialog of the Options Menu (`supply_busy_builders` in `OPTIONS`, 1 by default): it is
kept in the save files, and off (the original game) in campaign and scenario games and in saves from before
the rule existed.

### Transfer from connectors, upgrade costs and Max Material

Transfer (the x-fer button, or the X key) is also available for a connector and for other buildings without cargo of
their own, as long as their complex has a storage unit: the cargo is taken from or put into the matching storage of the
complex, just as if the transfer had been started from that storage. This includes factories while they build,
which keep building, and a factory at work can also be the target of another unit's transfer. Moving the mouse over Upgrade or Upgrade All in the
popup menu of a building shows what the upgrade costs and how much material the complex has. The allocation screen of
mining stations has a Max Material button that sets the mining of all mines of the complex together: exactly the fuel
the complex uses each turn (its power generators and other buildings; all the fuel the mines can reach when that is
less), then as much material as the mines can give without less fuel, then as much gold as they can give without less
fuel or material, and last more fuel with whatever capacity is still free. Fuel comes from the mines where it costs the least material, so a mine rich in both keeps mining
material when another mine can give the fuel. The Maintain Max Material check box next to the button (not in network games) keeps the
complex on Max Material: the allocation is done again whenever the fuel the complex needs changes (a power generator or
station is built, switched on or off, or lost) or its mines change (a new mine, a mine switched on or off). The setting
is kept per complex in the save file; when complexes are joined or split, the resulting complex can lose it (tick Maintain Max
Material again). Changing the
allocation of a mine by hand clears Maintain Max Material (tick it again to go back to Max Material). When End Turn finds a complex short
and switches its power plants or changes its mining, a complex on Maintain Max Material is allocated again in the same step and adjusted
until it settles, with one "Adjustments made" message for all of it (before, the next End Turn adjusted the mining a
second time with another message).

### Factory rally points

A factory of a human player (shipyard, light and heavy vehicle plant, air plant, training hall) can have a rally point: a
square of the map its finished units go to. Click Rally in the popup menu of the factory (the key R belongs to Remove in
that menu, so the button is for the mouse), then click a square of the map: every square is accepted and a message names
it. A right click or Escape cancels, so does selecting another unit. Clicking Rally again
while a point is set clears it (the button is shown pressed while a point is set or being picked). While the factory is
selected a thin line runs from it to the point and a small square with a flag marks the point (white, or the color of
`color_rally_point`). The Paths button shows the rally points of all your factories, see Paths.

When a factory with a rally point finishes a unit, the unit leaves the factory by itself, in your turn, onto a
free square next to the factory (the square nearest to the rally point; the squares around the factory, corners included,
are looked at, as for the click that places a unit), with the same order the click on that square gives. When it stands
there it gets a move order to the rally point, the same move order a click on the map gives, so in a network game the
other players receive both orders like any order of yours. If no square next to the factory is free (or an aircraft has
no moves), the unit waits inside as in the original game and the factory tries again in the next turn; you can place it
yourself at any time. The factory goes on with its build list as it does after a click.

The unit does not stop on the rally square if that is not free for it: a square is free when it is on the map, the unit
can stand on it (no water for a land unit, no land for a ship) and no unit or building blocks it (aircraft only block
aircraft, buildings do not block them). The unit then takes the nearest free square in rings around the rally point: first
the point itself, then the eight squares around it, then the next ring, up to 5 squares away. In a ring the square nearest
to the factory wins, then the upper left one, and a square that another unit of the same factory already chose in this turn
is skipped, so that a group of units fills the squares one by one instead of queueing for one. When no square is free in
5 rings the unit stays next to its factory.

Rally points are kept in saves (extension `factory_rally`, a list of factory, team and square). A point is forgotten when the
factory is destroyed or captured. Computer players have no rally points and play as before. The switch `factory_rally`
(Controls > Building) removes the Rally button and the automatic activation (points that are set stay in the save and
work again when it is switched on); `rally_line` (Displays > Units) hides the line and the square.

## Units that work by themselves

### Auto bulldozers

With "Auto bulldozers" set to On in the Rules dialog (`auto_bulldozers` in `OPTIONS`, 1 by default) the popup menu of
a bulldozer of a human player has an Auto button, like the surveyor's Auto. A bulldozer on Auto stays where it is while
there is nothing to do. When there is debris it can see and carry, it drives to the nearest piece that fits into its free
cargo space, clears it, and goes on to the next nearest that fits (the unit info window shows "Auto clearing"). An empty
bulldozer also takes debris that holds more than it can carry, the rest is lost as with a manual clear, without the
warning of Debris Overflow. When it is full, or no visible debris fits any more and it holds material, it drives to the
nearest complex that has room for raw material, transfers the material and looks for debris again. With no complex that
has room, or none it can reach, it waits where it is, stays on Auto and tries again every turn. Several bulldozers on
Auto of a team do not go for the same debris, each one claims the debris it heads for.

**Job switching (#256).** Auto bulldozers, repair units and supply trucks pass claimed jobs to whoever is clearly nearer:
a unit looking for work may take a job (debris, a unit to repair or upgrade, a builder to supply) that another unit of
the same kind has claimed, when that unit is not at work on it yet and the new one is nearer by at least a quarter of the
other's way (and at least 2 squares). The unit that lost the job stops at its next square and looks for another one.
A move of one of these units that was left over from an earlier turn is not simply continued: at the start of the turn
the unit chooses its job again, so a nearer job that came up meanwhile wins (the old job is chosen again when it is still
the nearest).

Any order you give the bulldozer (move, Sentry, Remove, Transfer) turns Auto off. The state is kept in the save files; the
rule is the host's choice in network games (the bulldozer's orders reach the other players like those of a click) and
computer players do not use it. Unlike the other rules it only helps the player, so it
can be switched in any running game but a network game from the Rules dialog of the preferences, also in campaign and
scenario games and in games saved before it existed (these start with the default, On). With the rule off, the Auto button is gone
and bulldozers that were on Auto stop at their next turn.

### Auto repair units

With "Auto repair" set to On in the Rules dialog (`auto_repair` in `OPTIONS`, 1 by default) the popup menu of a repair
unit of a human player gets an Auto button (key 6), like the surveyor's Auto survey and the bulldozer's Auto. The Auto
button opens a sub-menu: Repair, and with "Repair units upgrade" also on, Upgrade and Both; Area picks a work area (see
Auto unit areas) and Off ends Auto.
A repair unit on Auto stays where it is while there is nothing to do. When it has material it drives to the nearest
damaged own unit it can reach, a building, a land or sea unit, or an aircraft that is on the ground, and repairs it;
the unit it heads for is claimed, so several repair units on Auto do not pick the same one. With "Repair units upgrade"
on it also drives to the nearest own unit that can be upgraded and upgrades it from its cargo, for the same price as
the Upgrade button. When its cargo is empty, or the next job needs more material than it holds, it drives to the
nearest complex that has raw material, takes what it needs and goes on. It also tops up first when a nearer job waits
for material and the complex is nearer than the next job it can still pay, or its cargo is below a quarter (#294): an
upgrade costs a quarter of the unit's build cost, rounded down, so an Infantry upgrade costs nothing, and without this
rule a repair unit with 1 material drove from one free upgrade to the next while the jobs around it waited. With nothing to do, or no complex it can
reach, it waits where it is, stays on Auto and tries again every turn. The unit info window shows "Auto repairing",
"Auto upgrading" or "Auto repair+upgrade".

Any order you give the repair unit (move, Fix, Upgrade, Transfer, Sentry) turns Auto off. The state is kept in the save
files; the rule is the host's choice in network games and computer players do not use it. Like the auto bulldozer rule it
only helps the player, so it can be switched in any running game but a network game from the Rules dialog of the
preferences, also in campaign and scenario games and in games saved before it existed (these start with the default, On). With the rule off, the Auto
button is gone and repair units that were on Auto stop at their next turn.

A repair unit or supply truck on Auto that cannot reach the unit it chose (its move fails or gets stuck) marks it out of
reach and serves another unit instead of waiting. When the unit it drives to has moved since it was chosen, the move is
planned again to where that unit is now before the repair unit or supply truck sets out or goes on in a new turn. A builder or a bulldozer on a 2x2 site can be repaired, upgraded and
supplied from any square next to one of its four squares. When it waits for a builder of a line, square or series, it
does not stand on the builder's next squares if another square next to the builder is free. Builders that are still
building are skipped and other units served first, unless Wait to repair busy builders (`auto_repair_busy_builders`, Rules,
off by default) is on: then auto repair and upgrade units also go to busy builders and wait for them.

### Auto supply trucks

With "Auto supply" set to On in the Rules dialog (`auto_supply` in `OPTIONS`, 1 by default) the popup menu of a supply
truck of a human player gets an Auto button (key 6), like the surveyor's Auto survey. A truck on Auto stays where it
is while everything is supplied. A builder at work is supplied when its material will not last the item it is
building any more (the game holds back exactly what the rest of the item costs, so the truck tops the builder up
whenever it has nothing to spare): the truck drives to it, fills its free cargo space from the truck and goes on to
the next builder that needs material. Builders being supplied are claimed, so several trucks on Auto of a team do not
go for the same one. When the truck's own cargo is empty, or a delivery needs more than it holds, it drives to the
nearest complex that has raw material, takes what it needs and goes back to work. With nothing to do, or no complex
or builder it can reach, it waits where it is, stays on Auto and tries again every turn; a truck with nothing to do and
half of its cargo or less fills up at the nearest complex meanwhile, so that it is ready for the next builder (#257).
The unit info window shows "Auto supplying".

Any order you give the truck (move, Transfer, Sentry) turns Auto off. The state is kept in the save files; the rule
is the host's choice in network games and computer players do not use it. Like the other auto rules it only helps the
player, so it can be switched in any running game but a network game from the Rules dialog of the preferences, also in
campaign and scenario games and in games saved before it existed (these start with the default, On). With the rule off
the Auto button is gone and supply trucks that were on Auto stop at their next turn.

### Auto scouts

With "Auto scouting" set to On in the Rules dialog (`auto_scouting` in `OPTIONS`, 1 by default) the popup menu of a
scout, an AWAC and a fast boat (the sea unit with the largest scan, 9 like the scout) of a human player gets an Auto
button (key 1), like the surveyor's Auto survey. A scout on Auto explores on its own: it keeps driving to the part of
the map that your team has not seen for the longest time. The game keeps a last seen map for each human team, the turn
in which each square was last in the scan range of one of the team's units (the same scan coverage that makes squares
visible, read from the team's heat map); it is brought up to date at the start of every turn and whenever a scout picks
a destination. A scout picks the square it can reach that shows it the most: for each square of a grid (every 4th
square) the squares within the scan range of the scout around it count (never seen = the turns played + 10, otherwise
the turns since they were seen, 0 for squares seen this turn), divided by 1 + the distance in squares / 10, so nearby
gains win over far ones. Scouts of a team claim their destination: a scout does not pick a destination whose scan circle
overlaps the claim of another scout of the team by more than half, the claim ends when the scout arrives, is stopped or
told to do something else. When everything the scout can reach was seen this turn it waits where it is, stays on Auto
and looks again every turn. The unit info window shows "Auto scouting". A move that runs out of movement points goes
on by itself in the next turn (this holds for all auto units: auto bulldozers, repair units and supply trucks too, which
before waited for the Move Units button or End Turn).

Auto scouts keep out of enemy fire like the other auto units (see Auto units and enemy fire): they do not pick a
destination that is in fire, their routes go around the squares in fire, and a scout that spots an enemy and stands in
its fire backs off to the nearest safe square and keeps watching from there. With a work area (Auto, Area, see Auto
unit areas) a scout only picks destinations inside the area and only squares inside the area count for the gain.

The last seen map is not saved: after a load every square counts as never seen, so the scouts look at the map
afresh, which is cheap, the team's own units and buildings are seen again at once. The scouts that are on Auto are kept
in the save files (the extension `auto_scouts`). Any order you give the unit (move, attack, Sentry) turns Auto off. The
rule is the host's choice in network games and computer players do not use it. Like the other auto rules it only helps
the player, so it can be switched in any running game but a network game from the Rules dialog of the preferences, also
in campaign and scenario games and in games saved before it existed (these start with the default, On). With the rule
off the Auto button is gone and scouts that were on Auto stop at their next turn.

### Surveyor coverage

A surveyor reveals the 3 x 3 squares around it, so driving in a straight line it surveys a lane 3 squares wide. With the
rule Surveyor coverage (`surveyor_coverage` in `OPTIONS`, Rules > Auto units, off by default and off while Original
game is on, kept in saves) a surveyor on Auto survey plans lanes instead of driving to the nearest unsurveyed square:
from the squares near it (up to 12 squares away, in the 4 straight directions) it picks the straight run, up to 40
squares, of passable squares whose 3-wide band has the most squares the team has not surveyed, per square driven (the
way to the start of the lane and the lane itself, and 4 squares for the turn). It drives there, and at the end of the
lane plans again: the lane 3 squares aside, back the way it came, wins while it is mostly unsurveyed (at least 2 new
squares for each square of the lane; the lawn mower pattern), else the best lane elsewhere. A lane has at least 4 squares and 8 new squares; when no lane is worth it the
surveyor looks for the nearest unsurveyed square as before. Squares outside the work area (Auto unit areas) and squares
in known enemy fire (Auto units and enemy fire) are not driven on and not counted, the move times of Auto units apply,
and an order of yours ends Auto as always. With Coordinated surveyors on, a surveyor claims the band of its lane as a
whole; the other surveyors of the team do not drive through it or count it, until it is done with the lane or plans
another one (the claims are kept in saves). It only changes where the surveyors of the player choose to go, so it works
in network games: every player's own computer chooses the destinations of that player's surveyors and sends them as
ordinary moves. The test command `[RULE SURVEYOR_COVERAGE 1]` switches it in a running game (debug builds).

Lanes near the base come first: the planner measures from the middle of your buildings, and while the base is small
the lanes are kept short; they get longer as the base grows, so the surveyors work outward from the base in a spiral.
The spiral is kept tight (#258): the nearest unsurveyed square the surveyors can reach, counted from the middle of the
base (the larger of the two distances), marks the ring they work on, and a lane only uses squares at most one square
beyond it, so its band covers that ring. When the ring has no lane left for a surveyor (out of reach, or claimed by the
other surveyors) it looks one band (3 squares) further out, up to four times, and then anywhere near it. A lane that
would leave a strip of 1 or 2 unsurveyed squares between its band and surveyed or claimed ground counts these squares
twice against it, so the lanes lie close to the surveyed area and to each other, without gaps. The test command
`[AUTOSURVEY]` (debug builds) puts the selected surveyor on Auto survey.

### Auto unit areas

Auto units of a human player (a surveyor on Auto survey, a bulldozer on Auto, a repair unit on Auto, a supply truck
on Auto, a scout on Auto) can be restricted to a work area. The Auto button of each of them opens a sub-menu: Normal
(Auto anywhere; the repair unit has Repair, Upgrade and Both), Area and Off. Choose Area: the message box explains the
mode, the map click 1 stores one corner
of the area, click 2 stores the opposite one and the rectangle of the two corners is the work area (a unit that was
off Auto goes on Auto with it at once). While the
corners are being picked the area from the first corner to the square under the cursor is drawn on the map; a
right-click cancels the picking. While the unit is selected its area is drawn as a rectangle (yellow, like the
lines of a bulldozer, unless another color is picked with the color button of the row, `color_auto_area`); the drawing can be hidden with "Draw auto area" in the Displays dialog of the
preferences (the switch `auto_area_draw`, 1 by default) - the unit keeps working inside its area with the
drawing off. A unit without an area works anywhere, as before. An area belongs to one stretch of Auto work: when
Auto is switched off (or ended by an order) and later on again, the unit works anywhere unless a new area was picked
while it was off Auto.

The area is where the unit picks its targets, not where it drives: an auto unit still drives through anything
and refills at any complex of its team. Auto survey only surveys sites inside the area, auto bulldozers only
clear debris whose clearing squares are inside it, auto repair and auto upgrade only pick damaged and
upgradeable units inside it, auto supply only supplies builders inside it, auto scouting only picks destinations inside
it and counts only squares inside it. Targets of other kinds of work
(build, repair on order, clearing on order) are not affected, the area is the choice of the auto task alone.

Area again while the corners are being picked drops out of the picking and removes the area; Normal removes an area
that was set. (Shift + Auto, the first way to pick an area, was removed when the sub-menus came, item 205.) The area is kept in the save files (the extension `auto_areas`) and cleared when
the unit changes teams. The `[LOG]` debug command shows the area of the selected unit.

### What an automatic unit does

With Automatic unit reasons (`auto_unit_reasons`, Displays > Messages, on by default; #341) a click on a bulldozer,
repair unit, supply truck, scout or surveyor on auto says at the top of the map what it does or why it stands still: on
its way to a unit or square, moves when you end the turn, no movement points left, waits for material, waits for a store
with room, nothing to repair (or no debris left, or all builders have enough material), its jobs are out of reach or
under enemy fire, the jobs left are outside its work area, or other units take care of them.

### Auto units move at the start or the end of the turn

Each kind of auto unit of a human player has its own preference for when it moves, under When they move on the tab Turns, moves of the
Controls dialog (the settings `auto_move_time_scouts`, `auto_move_time_surveyors`, `auto_move_time_repair`,
`auto_move_time_supply` and `auto_move_time_bulldozers` in `PREFERENCES`, 0 = Start of turn by default, 1 = End of turn).
A repair unit counts for repair on Auto repair and Auto upgrade alike.

* Start of turn: the unit goes on with a move that ran out of movement points in the last turn as soon as its turn
  starts (surveyors too, which before waited for End Turn like units of the player), and it picks a job and drives to it
  as soon as it waits for orders, as before.
* End of turn: during the turn the unit stays where it is. It picks no new job and orders no move, and a move left from
  the last turn is not continued at the start of the turn. When you press End Turn, before the turn ends, every auto
  unit of your team with End of turn and movement points left lets its task pick its job and order its move, and the end
  of the turn waits until these moves are done like it waits for other moving units; a move left from an earlier turn
  goes on at the end of the turn too. In turn-based games this happens in your turn, in simultaneous games when you press
  End Turn. A surveyor looks for its site at that moment (the search of a big map can take a moment).
* A job of several turns goes on: a bulldozer that clears debris, a repair, an upgrade or a delivery in progress, and a
  job at the unit it already stands at (a supply truck next to a builder it drove to) are not affected, the option is
  only about moves and picking new jobs.
* Leaving enemy fire (see Auto units and enemy fire) and the check of a planned move for fire act at once, whatever the
  option: an auto unit with End of turn that stands in fire still backs off at once.
* The Move Units button and Done on a unit still move auto units with a move left at once, and the option has no effect
  in network games (the units move at once there).

### Auto units and enemy fire

Auto survey, auto bulldozers and the other auto units (also auto scouts) keep out of the fire of enemy units that the player can see now (enemies that are
hidden never count). A unit counts as in fire where an enemy of another team that is alive, armed, not disabled and not
stored in a transport or depot can attack it within its range, for a building on any of its four squares. With
Auto units avoid fire on (`auto_units_avoid_danger`, 1 = on, 0 = off, on by default) an auto unit does not pick a target
that is in fire, the route of every move it makes goes around the squares in fire, and an auto unit that stands in fire
moves out first, to the nearest square it can reach that is out of fire, and then goes on with its job; if no such
square is in reach it stays where it is. A move for which no safe route exists fails like any blocked move and the unit
tries another target. Auto units also check again before they set out: a target or a square chosen earlier, and a move left from an earlier
turn (the path of a unit that ran out of movement, or a move that is about to start), is dropped when its end square, or
the debris or the unit to work on, is in fire now; the unit then waits and picks another job. The unit log (`AILOG`)
notes when an auto bulldozer skips debris, an auto unit skips a target or cancels a move, or leaves enemy fire. With Auto abandon action (`auto_units_abandon_action`, 1 = on, 0 = off, on by default, only acts while Auto units avoid fire
is on too) an auto bulldozer that is in the middle of clearing debris (a clearing of several turns) and stands in fire gives
the clearing up the way the Stop button does, drops its claim on the debris, which it does not pick again this turn, and
then leaves the fire as above; with it off the bulldozer finishes the clearing first. Repairing, upgrading, reloading and
transferring end within the order that does them, the unit is waiting again at once and leaves then. Off, auto units go wherever their targets are, as in the original game. Both switches are on Rules > Auto
units; they are preferences, not rules saved with the game, and apply to human players only.

#### Auto units attack history

An enemy that fired and then drew back into the fog is no longer in sight, so the rules above do not see it, and the
auto units walk into its fire again. With Auto units attack history on (`auto_units_attack_history`, 0 = off, off by
default, needs Auto units avoid fire; switch Original game on and it is off) your team keeps a history of where its
units were attacked, and auto units keep out of those places until the history forgets them. It is a preference of the
player (it is not saved in the rules of the game and changes only your own auto units; computer players keep no history).

- **What is recorded.** Every time an enemy hits one of your units (a unit with several targets in the blast of a shot
  makes one entry for the attacker, not one per unit). If you could see the attacker, the area is the circle of its
  attack range round the square it stood on (the shape the route finder uses for known enemy fire, dx^2 + dy^2 <= range^2,
  with the range it had then) and the entry knows its unit type. If you could not see it, or it is a land or sea mine (other
  mines may lie beside it), the area is the 5 x 5 squares round the unit that was hit (for a building its upper left
  square). A second hit by the same seen attacker from the same square, or a second hit by an unseen attacker within 2
  squares of the key square of an earlier unseen entry, only renews that entry (it keeps its area); an attacker that
  moves makes a new entry on each square it fires from. At most 128 entries are kept for a team, the oldest go first.
- **How long.** Attack history turns (`auto_units_attack_history_turns`, 10 by default, 2 to 100) turns. An attack of
  turn T is avoided for the rest of turn T and in the turns after it, and is forgotten when turn T + N starts (with 2:
  the rest of this turn and the whole next turn; in a turn based game the turn number is the number of the round, so
  an attack that happens during the enemies' moves of round T counts for round T too). A renewal starts the time again.
  Lowering the number takes effect at the start of the next turn, switching the history off drops it at once.
- **Forgotten early.** An area that you see again with nobody there is forgotten before its time runs out. "Seen again"
  means that the key square (the square of the attacker, or of the unit that was hit) was out of your view at some check
  since the hit and is in view now, and no enemy you can see that could fire at the units the entry applies to has the key
  square in its range. This holds for both kinds of entry: the unit that was hit still stands on its square, and an
  attacker that stepped back into the fog while its old square stays in view has not gone away. The entries of an
  attacker that you saw being destroyed go at once. An attacker that is still in view and in range of the key square keeps its entry (the real enemy fire
  covers your units while you see it, and the entry is still there when it slips into the fog). An attacker that you see
  somewhere else, out of range of the square it fired from, has moved on: its entry goes at once, and the real fire of it
  where it is now keeps your units away instead (#256). The checks run every
  tick when what your team sees changed, and at least every quarter of a second, and at the start of your turn.
- **What auto units do.** They do not pick a target (survey square, debris, a unit to repair or supply, a scouting
  square) in the area of an entry, a building on any of its four squares, and the route of every move goes round the
  areas of the history exactly as it goes round the range of seen enemies, except the areas the unit itself stands in (it may drive out of or
  through the area it stands in). An entry of a seen attacker applies only to units its weapon can fire at (an anti-aircraft
  entry does not keep a ground unit out; an entry of an unseen attacker applies to every unit). A unit that stands in an old area does not run
  away from it, only real fire from enemies you see makes a unit leave.
  Like the enemy fire of the section above the history only guides moves of auto units; every other unit and every order you give
  yourself ignores it.
- **Saved games** keep the history (the `attack_history` block of the save file extensions); a save of an older
  version has none. In a network game every player's auto units decide on that player's computer, from what that computer has recorded for that
  player's team (every computer sees the same hits, and only the human player of the computer keeps a history); in a hot
  seat game every human team has a history of its own.
- **The display `[AUTOHIS]`**: type `[AUTOHIS]` on the map (the same way the cheat codes are typed; upper or lower case, in
  every build, not a cheat, also in network games) to show the areas the auto units of the player's team avoid: each entry is
  outlined in purple, an entry of a seen attacker has an X on the
  square of the attacker. A message tells how many areas there are; type it again to switch the display off. It is off at the start
  of every game and is not saved. The game log (`stdout.txt`) lists the entries when the display is switched on
  (team, key square, range or 5x5, seen or unseen attacker, turn, whether the square has been out of view), and notes
  each new entry, each entry that is forgotten early or by time.

## Commanding units

### Behavior panel

The Behavior button of the top bar (`behavior_button`, on by default, Controls > Buttons, mouse) opens a panel with a line
for each unit type that has modes. The mode you pick is the one that units of the type start in when your factories and
builders make them from then on:

| Units | Modes |
|---|---|
| Repair unit | Wait, Repair, Upgrade, Both |
| Bulldozer, supply truck, surveyor, scout, AWAC, escort | Wait, Auto |
| Gun, missile and artillery turrets, ground attack planes | Wait, Sentry units, Sentry buildings, Sentry both |
| Anti-aircraft turret | Wait, Sentry units |

A click on a line shows the modes of the type. Shift + click on a mode also gives it to every unit of the type you have on
the map (not those in factories, depots or transports), and a message says how many changed. A click outside the panel or
Esc closes it.

Without a choice units start as in the original game: turrets on sentry against units, the others waiting. Captured units
keep their own mode, and a rule that switches a mode off (Rules > Auto units and Rules > Game) still wins. The choices are
kept for each player in the save, and the last ones start the next new game (`behavior_defaults`). The panel is not
available in network games.

### Unit menus

A click on the selected unit opens its menu. Unit menus (More Preferences, Displays > Units) sets how it
looks:

- **One color** (default): one column of red buttons, as in the original game.
- **Color groups**: one column in which the buttons of a group stand together in a color of their own: red for work
  (Build, Attack, Repair), blue for cargo, yellow for moving and joining other units, violet for upgrades, gray for the
  state of the unit (Sentry, Done, Remove).
- **Sub-menus**: the same colors, but buttons that belong together are behind one button with an arrow. A click on it
  opens them beside the menu, a second click closes them.

| Button | Opens |
|---|---|
| Cargo | Fill, X-fer, Empty, Refill |
| Join | Enter, Follow |
| Upgrade | Upgrade, Upgrade All |
| Auto, Sentry | their choices, as before |

Only what the unit can do is listed, and a single button is shown in the menu itself. Load stays in the menu.

Two buttons have a clearer name in the two new styles: Auto of engineers and constructors (load material on arrival) is
**Refill**, and Sentry of units that cannot fire is **Park**: the unit stays where it is and is left out when you go
through the units that still have something to do.

The keys of the buttons are the same in all three styles, also for buttons in a sub-menu that is not open.

### Control groups

Ctrl + 1 to 9 stores the selection as control group 1 to 9, Alt + 1 to 9 selects that group. The selection is the selected
unit, or all units of the selected group of units (the units that Shift + click joins and that move together); a single
building is a group of one. Storing replaces what the group held before, and with nothing selected it empties the group
(a unit of another team that is selected is not stored and changes nothing). A message in the message line says what was
stored. Alt + digit selects the units of the group: one unit is selected as if it was clicked, several units become a
group of units with the first unit of the group as the leader, so a move order moves them together (at most 10 units, only
units that can be grouped, as with Shift + click; the others stay in the group). Pressing Alt + digit again while the group
is the selection centers the map on the leader. Units that are destroyed or have come under another team leave the group; a
unit stored inside a transport or building stays in it and is selected again when it is on the map. An empty group says so
and changes nothing. Plain digits keep pressing the buttons of the popup menu.

Each team has its own groups, so in a hot seat game every player has the groups of their own. The groups are saved with the
game and work in network games too (the selection is local; selecting several units sets their orders to await the same
way Shift + click does, which is what the other players are told). The keys are the Store group and Select group rows on
Controls > Keys (`hotkey_group_store` and `hotkey_group_select` in the `HOTKEYS` section, Ctrl and
Alt by default). Any key that works while held can be chosen, and None switches the function off. In debug builds Ctrl +
1 to 7 no longer switch the tactical overlay modes while the Store group key is Ctrl.

### Cursor reasons

With Reasons at the cursor (`cursor_reasons`, Displays > Messages, on by default; #340) a short text appears next to the
no-go cursor when the mouse rests on a square for a moment:

- **Firing:** out of range (and by how many squares), no shots left this turn, no ammunition, has no weapon, cannot hit
  aircraft, submarines, ships or ground targets.
- **Moving:** cannot cross water, cannot leave the water, blocked terrain, the square is taken, busy clearing debris,
  disabled, nothing to enter here.
- **Placing:** only next to the builder, only in a straight line, cannot build here, only onto a free square next to it.

The text uses only what you can see: a unit hidden from you never changes it.

### Units under an aircraft

Repeated clicks on a square go through all units on it: yours first, also those under an aircraft, then the units of
others that you can see. A click on the selected unit opens its menu first, the next click goes on. When there is more
than one, the name at the bottom of the screen says how many more: "Air Transport 1 (+1)" (#356).

### Unit cycle buttons

Three small buttons right of the unit picture, above the Play button, select units without looking for them on the map.
The lower two are arrows: the upper arrow selects the previous and the lower arrow the next unit of a kind, in the order
of the unit numbers and starting over at the end. The unit is selected as if it was clicked and the map is centered on
it. If no unit of the kind exists, a message says so and nothing changes. The button above the arrows shows the kind with
a letter:

| Letter | Units |
|---|---|
| W | constructors and engineers that finished their building and wait in it to be told where to leave (the default) |
| B | idle constructors and engineers (waiting for orders, not on sentry) |
| S | idle surveyors (not on auto survey) |
| D | damaged units and buildings |
| M | units with moves left that wait for orders (the Next button also stops at waiting units without moves) |
| O | buildings that are switched off (including a research center, eco-sphere or stopped factory that waits for Start) |
| N | buildings that are switched off and are not power generators or power stations (generators are often off on purpose) |
| F | idle factories: shipyards, light and heavy vehicle plants, air plants and training halls that are not building, are not holding a finished unit and are neither switched off nor disabled (a factory that was stopped counts, and so does a new one that the builder has not left yet) |
| R | factories holding a finished unit that waits to leave (ready to click an open square around the factory) |
| H | depots, hangars, docks and barracks that hold units |
| T | transports that carry units |
| E | enemies that attacked you since the start of your last turn, as far as you saw them when they fired: one in sight is selected, one out of sight is its square when it fired (the map is centered there and a message gives the square) |
| A | your units and buildings hit since the start of your last turn; one that was destroyed is the square where it was destroyed |
| I | units and buildings you marked as ignored |

**Ignored units:** the small **i** button above the letter button (or the Ignore unit key, I by default, on the Controls
dialog) marks the selected unit or building as ignored, and takes the mark away again. An ignored unit is in no kind but
I, so the arrows, the Tasks list and the End Turn prompt pass it over; wasted production of an ignored mining station is
not counted either. A small i badge (Displays, `ignored_badge`, with a color) marks it on the map. The marks are kept in
the save. The E and A kinds start empty after a load.

A click on the letter button opens a list of all kinds beside the unit picture: a click on a line chooses that kind,
Shift + click adds a kind to the chosen ones or takes it out, and the arrows then step through the units of all chosen
kinds together. The chosen lines are drawn pressed with black text. Every step says where it is and why the unit is in
the list, as "3 of 20: Idle builders" (the number changes as units join or leave the chosen kinds; a square adds "Destroyed
here" or "Enemy last seen here" with its place), and a small box above the i button shows how many units and squares
the chosen kinds have now (#281). A step to a square leaves the selection as it was; the next step goes on from that
square (#282). A click with the right mouse button on the letter button chooses the previous kind (W, B, S, D, M, O,
N, F, R, H, T, E, A, I). A message names the kind and says how many units it has now. The choice is kept in the `cycle_category` and
`cycle_category_mask` settings of the `PREFERENCES` section. The buttons work for the human player whose turn it is, in every
kind of game. They can be turned off in Controls > Buttons, mouse (`cycle_buttons`, 1 = on, 0 = off).

### Follow

A mobile unit (land, sea or air) of a human player can follow one of your other mobile units. Click Follow in the popup
menu of the unit (the key F belongs to Find on the map, so the button is for the mouse), then click the unit to follow:
over a unit that can be followed the cursor is the friend cursor, elsewhere the no-go cursor. A click elsewhere, a right
click or Escape cancels. The unit keeps the offset to the followed unit that it had at the click, in squares, not turned
with the followed unit; an offset of more than 6 squares is shortened to 6 along the same direction. Whenever the unit is
ready and has movement left it drives to the square followed unit + offset. When that square is taken or cannot be reached
the unit stands on the nearest free square around it (up to two squares away) and goes to the right square when it can.
While the followed unit makes a move, also a queued move that goes on at the end of the turn, the follower sets out at
the same time for the square at the end of that move + offset; otherwise it reacts after the followed unit has moved. A unit that follows says
"Following" and the name of the followed unit in its status line, and while it is selected a thin line (yellow, or the color of `color_follow_line`) runs from it
to the followed unit. A chain (A follows B follows C) works; a click on a unit that follows the follower already (A follows
B, B is to follow A) is refused with a message. A follower does not avoid enemy fire, it escorts into it on purpose.

Following ends when the followed unit is destroyed, captured or stored (loaded into a transport, depot, hangar or dock),
when the follower is stored or starts to build or clear, when the follower gets any order of the player (move, attack,
transfer, reload, repair, sentry, ...) and when Follow is clicked again on a unit that follows (the button is shown
pressed). Auto survey, auto bulldozer, auto repair, auto supply and auto scouting end when the unit is told to follow. When following
ends by itself a message says why ("Tank 12 stops following: the followed unit is gone."). Followers are kept in saves (the
extension `follow`). Following is not available in network games. The switch `follow_button` (Controls > Building) turns off the Follow
button and `follow_line` (Displays > Units) the line; units that already follow keep following.

### Shift waypoints

With Shift + click adds stops (`shift_waypoints`, Controls > Turns, moves, on by default), Shift + click on the map gives the
selected unit one more move destination after the ones it has; Shift + click on one of its destinations takes it out
again (#240). The unit drives the legs one after the other, and while it is selected the chained path is drawn. The waypoints are kept in the save ("waypoints" in its extension block); any
other order ends them.

### Queued moves

A unit you sent further than its movement points reach keeps the rest of its path. In the original game it goes on with
it when you press End Turn (before the turn ends, the turn waits for it), with the Move button of the top bar, or with
Done in its popup menu. With Other units (under When they move) set to Start of turn (Controls > Turns, moves, `queued_moves_time` 0 in
`PREFERENCES`, 1 = End of turn by default) these units go on as soon as your turn begins, once per turn, when nothing
is moving or firing yet; a unit you stop or give another order during the turn keeps that order. Units on Auto have
their own options (next section). Not in network games, and not right after loading a game (the next turn does it).

### Move units button

The Move units button (`move_units_button`, on by default, not in network games) adds a button labelled Move, made like the End Turn button too, left of the
Tasks button of the End turn checklist. A unit that ran out of movement keeps its path and waits; the button makes all your units
that wait with a path and have movement points again continue it now, the way Done does for the selected unit. Units
that are in a group move are left alone. A message tells how many units continue, or that none has a move left to
finish. It only moves: End Turn stays separate and ends the turn as before. While units are still moving the click does
nothing but show the message "Units are still moving." The switch is in Controls > Turns, moves and applies at
once.

### Turrets back on sentry

With Turrets back on sentry (`auto_sentry_turrets`, Rules > Game; off by default) a gun turret, anti-aircraft
turret, artillery turret or missile launcher of yours that you ordered to attack takes up the mode of its type in the
Behavior panel by itself when the attack is over: Wait, Sentry units, Sentry buildings or Sentry both (see Behavior
panel). If you chose no mode for the type it goes on sentry against units. It does not apply to computer players, and it
is not used in network games, where the end of an attack is simulated on every computer.

### Stop button for turrets

With Turrets can abort attack (`turrets_abort_attack`, Rules > Game; off by default) a turret of yours that is
attacking a target it has not destroyed has a **Stop** button (key 7) in its menu. The turret normally stays locked on
its target until that is destroyed or out of sight. Stop ends the attack: the turret goes back on sentry if the attack
began from sentry (or if Turrets back on sentry is set), else it waits for orders and can attack something else at once.
The rule works in network games too, the stop is sent like the order that started the attack.

### Sentry fire at buildings

Turrets target buildings (`turrets_target_buildings`) and Units target buildings (`units_target_buildings`), both off
by default, make your units on sentry fire at enemy buildings. Sentry normally reacts only to enemy units; with these
rules, when you end the turn each of your turrets (first rule) or land and sea units and ground attack planes (second
rule, planes since #300) on sentry that has
shots and ammo left fires them, at an enemy unit in range first, otherwise at an enemy building in range that you can
see. Units and buildings in range are taken in one order (#275): first whatever can fire at your units or buildings
(units and armed buildings alike), then a connector or platform whose loss cuts a large part of an enemy complex off
(at least 3 of its buildings and a fifth of them; one such connector a turn for all your units together), then other
enemy units, other armed buildings, mining stations, factories, power (generators, stations and communication towers),
other buildings, connectors and platforms last. Within a class a target that the shots can destroy goes before one they
cannot, then the most damaged one, the nearest, the lowest id. A unit on sentry for buildings only (Building attack
button) still leaves units out.
Units that stand where they are: only targets in range from the unit's square count, nothing moves. Units shoot in the
order of their ids, a unit that destroyed its target goes on with the next one (at most 8 targets a turn), and the unit
is back on sentry at the end. Air units, mines, commandos and anti-aircraft turrets do not take part. Computer players
keep their AI and do not use these rules. The rules are not used in network games, where the end of an attack is
simulated on every computer.

With Building attack button (`building_attack_button`, off by default, needs one of the two rules above) units and
turrets that can attack ground targets open a sub-menu with their Sentry button: Units (the plain sentry of the
original game), Buildings, Both, and Off. Only the units that you put on sentry with Buildings or Both fire at buildings
at the end of the turn, their status reads "Sentry (buildings)". The mode is
saved with the game ("sentry_buildings" in the extension block of the save). Without the button, every unit of the
chosen kind on sentry takes part.

### Fast computer turns

The game does one step of work per frame (1/24 s), so the computer turns of a big game with many computer players can
take more than a minute. With Fast computer turns (`fast_computer_turns`, on by default, Controls > Turns, moves)
the steps run back to back, without waiting for the frame time, while no human player has anything to do: in games with
simultaneous moves from the moment every human team has ended its turn (End Turn button or turn timer) until the next
turn starts, in turn based games while a computer player is on turn. The screen is still drawn and the mouse and keys
are still handled once per frame (24 times a second), so the game stays responsive (Escape, the menus and the turn
timer work), but the units of the computer players move faster on the screen. The turn of a human player is never
affected, and neither are network games, where the steps are synchronised. Switched off, the computer turns run at the
old speed.

With Quick self moves (`fast_own_end_turn`, off by default, Controls > Turns, moves; dimmed while Fast computer turns is off,
#283) the end of your own turn runs fast too: the attacks and moves your units still make after End Turn (sentry fire,
queued moves, auto units). With Watch on they are no longer slowed down to be watched; the map still follows them.

With Slow AI in your view (`slow_ai_in_view`, on by default, Controls > Turns, moves; dimmed while Fast computer turns is off)
the turn waits for the frame time again, as with the switch off, while a unit of a computer player that your team can
see is moving or firing inside the map view of your screen (a step of a move, also of the moves to a unit or to attack,
aircraft included; a unit that fires). You watch that move at the speed of the game; as soon as no such unit is left the
turn runs fast again (the answer is kept for 200 ms, so the gap between two steps of a unit does not speed the turn up
for a moment). It catches a unit from the first step of its move. It is the view of your team and your screen (in a hot seat game of the player
who is on turn), so moves in the fog or off the screen stay fast. Many visible computer units keep the turn slow for as
long as any of them moves. With simultaneous moves it applies while the computer units move after you pressed End Turn
(you can scroll away from them to speed the turn up), in turn based games during the turn of a computer player. The
option Fast movement of the game (`fast_movement`) is separate: it makes the units themselves faster and applies in
both modes. Network games always run at the normal speed.

With Slow & center in scan (`slow_ai_in_scan`, off by default, Controls > Turns, moves, under Fast computer turns) the turn
also slows down while an enemy unit moves or fires anywhere inside your team's scan range, and the map is centred on it,
also when it is off the screen. While you hold the left mouse button down on the minimap, the map stays where you
point and is not centred on the computer units; following them starts again when you let go, and the turn goes on as
before.

Watch computer turns (`watch_ai`, on by default, Controls > Turns, moves) switches the two rows above on and off together,
without changing them: off, the computer turns run fast all the way through. The Watch and Fast buttons of the top bar,
left of Move (`ai_turn_buttons`, Controls > Turns, moves, on by default, not in network games), switch Watch computer
turns and Fast computer turns, also in the middle of a computer turn: they act at once. While its switch is on a button
looks like the display buttons (Survey, Hits) when they are on, with a green frame and a light caption with a green
shadow, and a message says the new state. The keys `hotkey_watch_ai` (F11) and
`hotkey_fast_ai` (Insert), set in Controls > Keys, do the same. To make room the Move and Tasks buttons are a
little narrower.

## Map markers and displays

### Displays dialog

The Displays... button opens the displays, on five tabs: Map, Units, Enemies, Panels and Messages. Each row with a color has the color button described under
More Preferences;
the colors are palette indices from 0 to 255 in the `PREFERENCES` section of `settings.json` (see Overlay colors).

| Tab | Group | Row | Setting | What it does |
|---|---|---|---|---|
| Map | Buildings | Off Buildings [color] | `mark_off_buildings` (0) | pulsing stripes on buildings that are off, see Mark buildings that are off and debris |
| Map | Buildings | Off Generators [color] | `mark_off_generators` (0) | the same for power generators |
| Map | Buildings | Upgradeable Buildings [color] | `mark_upgradable_buildings` (0) | an arrow on buildings that can be upgraded, see Mark upgradable buildings and units, and idle builders |
| Map | Buildings | Build countdown [color] | `build_countdown` (1) | the turns a building under construction, or the unit that a factory builds, still needs, in the lower right corner, see Build countdown |
| Map | Debris | Debris [color] | `mark_rubble` (0) | stripes on debris that holds material |
| Map | Debris | Debris Value | `show_rubble_material` (0) | the material of each piece of debris (needs Debris) |
| Map | Debris | Flash under bulldozer | `flash_rubble_bulldozer` (1) | marked debris that a bulldozer stands on without clearing flashes (needs Debris) |
| Map | Stores | Wasted production badge | `mark_lost_production` (1) | an X per cargo that a mining station loses, see Wasted production markers |
| Map | Stores | Full storage badge [color] | `mark_full_storage` (1) | a FULL badge on storage buildings of a complex with a full store |
| Map | Stores | Storage bars: buildings [color] | `storage_bar_buildings` (0) | a bar along the left edge of storages and mining stations, see Storage bars (the color button is dimmed while Bars in cargo colors is on) |
| Map | Stores | Mining bars | `storage_bar_mining` (3) | what the bar of a mining station shows: Material, Fuel, Gold or All three (needs Storage bars: buildings) |
| Map | Stores | Storage bars: units [color] | `storage_bar_units` (0) | a bar on units that carry cargo (the color button is dimmed while Bars in cargo colors is on) |
| Map | Stores | Bars in cargo colors | `storage_bar_cargo_colors` (0) | the bars take the color of what is stored instead of the colors of the two Storage bars rows, see Storage bars |
| Map | Map | Grid Lines | `grid_emphasis` (0) | the grid lines that are emphasized while the Grid button is on: Off, Even, Odd, see Grid line emphasis |
| Map | Map | Survey numbers | `clear_survey_numbers` (1) | the style of the amounts in the survey display: Original, Ring or Corner, see Survey numbers |
| Map | Map | Ranges on grid lines | `range_grid_lines` (0) | weapon and scan ranges as outlines along the grid lines instead of circles, see Range circles for all units |
| Map | Map | Strategic view | `strategic_view` (1) | zoomed far out, units are symbols instead of tiny pictures, see Strategic view |
| Map | Map | Unit names | `show_unit_names` (0) | the names of units and buildings on the map, what the Names button did |
| Units | Idle or upgradeable | Idle Constructors [color] | `mark_idle_constructors` (0) | stripes on constructors that wait for orders |
| Units | Idle or upgradeable | Idle Engineers [color] | `mark_idle_engineers` (0) | the same for engineers |
| Units | Idle or upgradeable | Idle Surveyors [color] | `mark_idle_surveyors` (0) | the same for surveyors that are not on auto survey |
| Units | Idle or upgradeable | Upgradeable Units [color] | `mark_upgradable_units` (0) | an arrow on units that can be upgraded, with a color of its own |
| Units | Letters on units | Auto badge [color] | `auto_badge` (1) | a small A on your units that are on auto, see Auto badge |
| Units | Letters on units | Ignored badge [color] | `ignored_badge` (1) | a small i on units and buildings you marked as ignored, see Unit cycle buttons |
| Units | Letters on units | Sentry badge [color] | `sentry_badge` (1) | a small U, B or UB on your units and turrets on sentry, see Sentry badge |
| Units | Letters on units | Sentry U on turrets | `sentry_badge_turret_u` (0) | the U on turrets that fire at units only too (needs Sentry badge) |
| Units | Lines and paths | Unit paths | `path_style` (0) | how the way of a moving unit is drawn: Triangles, Straight line or Lines, see Paths |
| Units | Lines and paths | Follow line [color] | `follow_line` (1) | the thin line from the selected follower to the unit it follows, yellow unless another color is picked (`color_follow_line`), see Follow (not in network games) |
| Units | Lines and paths | Rally point line [color] | `rally_line` (1) | the thin line and the small square with a flag that show the rally point of the selected factory, white unless another color is picked (`color_rally_point`), see Factory rally points |
| Units | Lines and paths | Draw auto area [color] | `auto_area_draw` (1) | the rectangle of the work area of the selected auto unit, yellow unless another color is picked (`color_auto_area`), see Auto unit areas |
| Units | Lines and paths | Other builders' lines | `show_other_build_lines` (1) | the dashed frames of what your other builders still have to build, shown while you pick a line or a square for an engineer or the sites of a constructor series, see Other builders' lines |
| Units | Lines and paths | Line end numbers [color] | `build_line_numbers` (1) | 1, 2, 3 ... at the ends of the lines you lay out for a builder, see Other builders' lines; the color (`color_build_lines`, green) is also that of the lines |
| Units | Units menu display | Unit menus | `unit_menu_style` (0) | the menu of a selected unit: One color (0), Color groups (1) or Sub-menus (2), see Unit menus |
| Units | Units menu display | Unit info lines | `unit_info_lines` (1) | the extra lines of the unit info window, only the two status lines of the original are left when off |
| Units | Units menu display | Upgrade cost hints | `upgrade_cost_hints` (1) | the cost shown over Upgrade and Upgrade All in the popup menu |
| Enemies | In range of enemies | Mark for selected enemy [color] | `mark_in_selected_enemy_range` (1) | your units that the selected enemy unit can fire at get a blinking target mark, see Units in enemy range blink |
| Enemies | In range of enemies | Mark all in range [color] | `mark_in_enemy_range` (0) | your units that any enemy you can see can fire at get the mark (the color of the row above) |
| Enemies | In range of enemies | Mark hidden in range [color] | `mark_hidden_in_enemy_range` (0) | your units in range of an enemy that has not spotted them get the mark in its own color |
| Enemies | In range of enemies | Danger at the stop | `stop_danger` (0) | how much damage known enemies can do to the selected unit where its move ends this turn, see Danger at the stop |
| Enemies | What you remember | Remember buildings | `fog_memory` (0) | enemy buildings that go out of your sight stay on the map, dimmed, see Remembered enemy buildings and mines |
| Enemies | What you remember | Remember mines | `fog_memory_mines` (0) | the same for enemy mines that you detected |
| Enemies | What you remember | Under attack marks [color] | `minimap_attack_markers` (1) | blinking marks on the minimap where your units were hit, red unless another color is picked (`color_attack_markers`), see Under attack marks |
| Panels | Research | Research details | `research_details` (1) | the points spent so far and those still to go for the topic under the mouse on the Research Topics screen, see Research details |
| Panels | Research | Default topic | `research_default_topic` (1) | the checkbox of each topic on the Research Topics screen that sets the default topic of new research centers, see Default research topic |
| Panels | Research | Points/Turns buttons | `research_balance_buttons` (1) | the Points and Turns buttons of the Research Topics screen that spread the research centers over the topics, see Points and Turns buttons |
| Panels | Reports | Turn overview | `turn_overview` (0) | a summary of the last turn in the corner window, see Turn overview |
| Panels | Reports | Economy report | `economy_report` (1) | the Economy tab of the Reports screen (the numbers are still recorded), see Economy report |
| Panels | Reports | Start site info | `site_info` (1) | the size of the map and the distances to its edges under the mining station label of the landing site screen, see Landing site |
| Panels | Display buttons | Remember buttons | `remember_display_buttons` (1) | the display buttons of the panel and the zoom stay as you left them for the next game and in the save file, see Remember display buttons |
| Messages | Hints | Reasons at the cursor | `cursor_reasons` (1) | a short text next to the no-go cursor tells why, see Cursor reasons |
| Messages | Hints | Automatic unit reasons | `auto_unit_reasons` (1) | a click on a unit on auto tells what it does or waits for, see What an automatic unit does |
| Messages | Hints | Idle message | `idle_cost_message` (1) | a line in the Begin turn message: idle builders, idle factories and lost material of the last turn, see Idle cost |
| Messages | Hints | Lead change messages | `lead_change_messages` (1) | a line in the Begin turn message when a computer player pulls ahead of you in eco-spheres or points, or you get ahead of all of them, see Lead change messages |
| Messages | Message log | Message log filter | `message_filter` (1) | a switch for each kind of message on the Messages tab of the Reports screen and a double click that centers the map, see Message log filter (the kinds shown are kept in `message_filter_mask`) |
| Messages | Message log | Message turns | `message_turn_column` (1) | a first column with the turn of each message on the Messages tab of the Reports screen, see Message turns |
| Messages | Message log | Events panel | `events_panel` (1) | the Events button left of End Turn, which opens a list of what happened since your last End Turn, see Events panel |
| Messages | Warnings | Trapped builder | `warn_trapped_builder` (1) | see Warnings |
| Messages | Warnings | Debris Overflow | `warn_debris_overflow` (1) | see Warnings |
| Messages | Warnings | End turn confirm | `end_turn_confirm` (0) | End Turn asks how many things are unfinished and whether to end the turn anyway, see End turn checklist |

### Range circles for all units

A key held on the map shows range circles for many units at once. Each kind of circle has its own key on the tab
Keys of the Controls dialog of More Preferences:

| Circles | Default key |
|---|---|
| Own ground ranges: weapons of your units that hit ground and sea targets | Shift |
| Own air ranges: weapons of your units that hit aircraft | Shift |
| Own scan ranges | none |
| Enemy ground ranges, of the enemy units you can see | Ctrl |
| Enemy air ranges | Ctrl |
| Enemy scan ranges | Alt |

Each of the six kinds of circle has its own color, with a color button on its row there (the same grid of
32 colors as in the Displays dialog, see Overlay colors; click the key field to change the key, the button right of it to
change the color). Your own circles keep the colors of the original game: weapon ranges are red for ground weapons and
orange for anti-aircraft weapons, scan ranges are yellow (`color_range_own_ground` 1, `color_range_own_air` 5,
`color_range_own_scan` 4). The circles of the enemy units have colors of their own, so that they can be told apart from
yours: deep red for ground weapons (`color_range_enemy_ground` 43), purple for anti-aircraft weapons
(`color_range_enemy_air` 45) and teal blue for scan ranges (`color_range_enemy_scan` 51); these three stay visible on
green, desert, snow and crater terrain. The Range and Scan buttons of the unit panel draw the circles of the selected
unit in the colors of your own circles (the colors of the enemy circles for an enemy unit, and for the units selected
with Lock), so what a button shows matches what the key shows. Click a key on
the tab and press the new one; Defaults puts back all keys of the tab, Reset color the six circle colors; Backspace sets none, Escape keeps the old key. Shift, Ctrl and Alt (either of
the pair) and other keys show their circles while held; Caps Lock, Num Lock and Scroll Lock while they are on.
Letters, digits, arrows, the keypad (but for / and *), Enter, Escape, Space, Backspace, `=`, `[`, `/`, F1 to F8, F10
and the system keys are taken by the game or the operating system and cannot be chosen. Several circles can share a
key. The keys are in the `HOTKEYS` section of `settings.json` as SDL scancodes, 0 for none.

With Ranges on grid lines (`range_grid_lines`, Displays > Map, off by default; #371) all these ranges, those of the
Range and Scan buttons too, are drawn along the grid lines instead of as a circle. The outline follows the rule of the game:
a square is in range when the distance between it and the square of the unit is not more than the range, so every square
inside the line is in range and every other one is not. The game measures the scan range of a large building from its upper
left square, so its outline is not centred on the building. A building of four squares can be hit when one of its squares is
inside the line. The rings of the start site keep their shape.

### Mark buildings that are off and debris

The Displays dialog of More Preferences (the tab Map) has two switches for this. With Off Buildings on, every building of the player that is
switched off, and every factory that was stopped, is covered by pulsing red stripes. Power generators and power
stations have their own Off Generators switch, since a base often keeps spare ones off on purpose. Both are off
by default, which keeps the original look. The settings are `mark_off_buildings` and `mark_off_generators` in the
`PREFERENCES` section of `settings.json`.

A Debris switch does the same in blue for debris that still holds material, so that it is easy to see where a
bulldozer can scavenge. The setting is `mark_rubble`. With it, Debris Value shows how much material each piece of
debris holds, in blue with a dark outline inside an open blue ring on its upper left square, the size of a big survey marker,
when zoomed in as far as the survey display shows its numbers. A survey marker with a value on the same square wins
while the survey display is on; the empty circle that the survey display puts on surveyed squares without resources is
replaced by the debris circle. Debris Value is dimmed while Debris is off; its setting is
`show_rubble_material`.

A unit that you see on a piece of debris stays easy to recognize: the value moves to the lower right corner, without the
ring, and small debris loses its stripes while the unit stands there.

Debris that a bulldozer of the player stands on without clearing it flashes: every other moment its stripes
disappear and its Debris Value circle turns solid with a black number, so a bulldozer that was parked on debris and
never told to clear it is easy to spot. It stops as soon as the bulldozer starts clearing or drives off. It needs
Debris to be on and is on by default; the Flash under bulldozer row of Displays (`flash_rubble_bulldozer`) turns it off.

A building that waits to be started counts as off, just as it does in its menu: a new eco-sphere or research center
that is not on, a mining station or generator that was switched off and a factory that was stopped.

### Mark upgradable buildings and units, and idle builders

Upgradeable Buildings and Upgradeable Units put a small arrow with a black outline in the upper right
corner of the square of every building, or every mobile unit, of the player that can be upgraded to the values that are
researched or bought. The arrows are left out where a square is smaller than 16 pixels, and units that are stored in a
transport or depot are not marked. The arrows are green, and each of the two rows has a color button of
its own (`color_upgradable`, `color_upgradable_units`). The settings are `mark_upgradable_buildings` and `mark_upgradable_units`.

Idle Constructors and Idle Engineers cover constructors, or engineers, that are on the map and wait for orders, with no
path, by pulsing stripes on the unit itself (not on the whole square and not on its shadow): yellow on constructors,
orange on engineers. Builders on sentry are not marked, since a parked builder is on purpose. The settings are
`mark_idle_constructors` and `mark_idle_engineers`; a settings file that still has the old `mark_idle_builders` gives
its value to both. Idle Surveyors (`mark_idle_surveyors`) does the same for surveyors that wait for orders and are not
on auto survey, in purple.

### Units in enemy range blink

Three rows of the tab Enemies of the Displays dialog put a small blinking target mark (a red circle with a vertical and a
horizontal line through it, black outline) in the upper left corner of your units while an enemy can fire at them, like the
upgrade arrow in the upper right corner; it blinks twice as fast as the other markers. It is left out when zoomed out
too far for it to be recognized.
Mark for selected enemy (`mark_in_selected_enemy_range`, on by default) marks the units of the player that the enemy
unit that is selected now can fire at; you can click an enemy unit you can see to select it, and the marks go when you
select something else. Mark all in range (`mark_in_enemy_range`, off by default) marks all units of the player that any
enemy unit you can see can fire at, all the time. The color button of the two rows (In Enemy Range, `color_in_range`,
red by default) sets their color. Only your own units are marked and enemies you cannot see never cause a mark; in hot seat games the
marks are those of the player whose turn it is.
Mark hidden in range (`mark_hidden_in_enemy_range`, off by default) marks, all the time, the units of the player that
an enemy unit you can see could fire at but that none of those enemies has spotted: a stealthy unit (submarine,
infiltrator) that was not detected, or a unit within the range of an enemy but beyond what its team can scan. The enemy
cannot fire at them until it spots them. These marks have their own color, set by the color button of its row
(Hidden In Range, `color_hidden_in_range`, light blue by default), which wins over the color of the other two marks.

### Remembered enemy buildings and mines

With Remember buildings (`fog_memory`, Displays > Enemies, off by default; #322) an enemy building that goes out of your
sight stays on the map, dimmed, in the color of its team. With the mouse on it the name line tells when you last saw it:
"Gun Turret, seen turn 42". On the minimap it is one dark dot, in the strategic view its symbol or frame is in a dark color. With
the Range button on, the mouse on a remembered turret draws the range it had when you saw it.

It is what you saw, not what is there now: a building that was destroyed, moved or upgraded out of your sight stays as
it was until you see one of its squares again. Then the map shows what is really there. Vehicles, roads, slabs and
building sites are not remembered, and a remembered building cannot be selected or fired at.

Remember mines (`fog_memory_mines`, Displays > Enemies, off by default; #357) does the same for enemy mines that you
detected; they get grayer after 10 turns and once more after 25. Your units drive around a mine that you detected once
with the switch off as well.

Every player at this computer has a list of their own, kept in the save file. The lists are also kept while the switches
are off, so switching on in the middle of a game shows everything since the game was started or, for a game saved with
an older version, since it was loaded. Nothing is drawn while the whole map is visible.

### Danger at the stop

With Danger at the stop (`stop_danger`, Displays > Enemies, off by default; #323) select a unit and rest the mouse on a
square it can go to. When enemies you know of can fire at it there, a text next to the cursor tells how much damage they
can do:

- "Known fire: up to -14 of 24 hits": the unit gets there this turn and may lose 14 of its 24 hits.
- "Known fire: up to -30, may be destroyed".
- "Stops at [41,65]: up to -14 of 24 hits": it needs more turns; the text is about the square where it stops this turn,
  which gets a yellow frame.

No text means that no enemy you know of reaches the square. Only the stop counts, because units that pass an enemy are
not fired at on the way. Counted are the enemies you can see, with the shots they have left, and the turrets you saw
before (also with Remember buildings off), with all shots of a turn.

It cannot tell more than you know: enemies you cannot see are not in it, and neither is what the enemy does in its own
turn, when it can move closer and fires with new shots. An enemy that comes into sight on the way can stop the unit
earlier. An enemy may also be out of ammunition, so the number is the worst case. With several units selected it is
about the one you clicked. There is no text for an infiltrator, or a unit under water, that no enemy has detected.

### Under attack marks

With Under attack marks on in the Displays dialog (`minimap_attack_markers`, on by default, Enemies) the minimap shows where your units were hit by an enemy: a cross on the square of a unit that was hit, an X on the last square of a unit that was destroyed and a hollow square on the square of the attacker when you could see it. The marks are red (or the color of the color button of the row, `color_attack_markers`), blink like the other blinking marks of the map and are drawn over the fog of war; they are 3 squares wide on the minimap, and a click on the minimap centers the map there as always. A team keeps the points of the turn before its current turn and of the current turn (that is, everything since the start of its last turn, what the enemies did while you waited in a turn based game too); at the start of its turn the older ones go. At most 32 points are kept for a team, points of the same kind within 3 squares of each other are one point (the newest), and the oldest point goes first when there are more. Every human player sees only the marks of his own team (hot seat), the marks are not saved (a loaded game starts without them) and nothing is sent in network games.

### Wasted production markers

A mining station that mines more of a cargo than its complex can store or use loses the rest. With Lost
production X (`mark_lost_production`, on by default) such a station gets one X mark at the bottom edge of its picture
per cargo that overflows, each in its own place: a black X for material (lower left), a green X for fuel (bottom
middle) and a gold X for gold (lower right). The marks only show for cargo that is lost this turn, so a full store
that is drained every turn does not mark the stations that fill it.

With Full storage badge (`mark_full_storage`, on by default) every storage building of a complex whose store of one
cargo is full gets a small black box with the word FULL in the lower left corner of its square. Its color is Full
storage badge (`color_full_storage`, red by default). Unlike the X marks the badge shows whenever the store is full,
whether or not anything is lost this turn, so you can see at a glance which stores of a complex are backed up. Both
switches only change the display; they are in the Displays > Map with the other marks of the stores.

### Storage bars

With Storage bars: buildings (`storage_bar_buildings`, off by default) the material storages, fuel tanks, gold vaults and
mining stations of your team get a thin vertical bar along the left edge of their picture, filling from the bottom: a
black frame with the filled part inside, like the hits bar. For a material storage, a fuel tank or a gold vault the bar
shows the store of that cargo of the whole complex against the capacity of the complex, so every connected building of
a kind shows the same level; a complex without capacity of that cargo gets no bar. The bar is in the color Building
Storage, set by the color button of its row (`color_storage_buildings`, blue by default).

A mining station shows the bar of the cargo that Mining bars (`storage_bar_mining`) picks: Material, Fuel or Gold, in
the Building Storage color, or All three (the default), three thin bars side by side for material, fuel and gold, left
to right, in fixed colors (grey for material, green for fuel, gold for gold) that
do not follow the color button. In the Displays dialog the Mining bars row steps through the four choices; in
`settings.json` the values are 0 to 3.

With Storage bars: units (`storage_bar_units`, off by default) mobile units of your team that carry material, fuel or
gold get a bar of the same look that shows their cargo against their capacity: cargo trucks, fuel tankers, gold trucks,
constructors, engineers, repair units and supply trucks. Transports of units are left out, and so are units that are
inside another unit. The color is Unit Storage, set by the color button of its row (`color_storage_units`, lavender by default).

With Bars in cargo colors (`storage_bar_cargo_colors`, off by default, right under the two Storage bars rows) the bars of
buildings and units take the color of what is stored, instead of the colors of those rows: material tan, fuel green, gold
yellow, the fixed colors that the bars of mining stations that show all three already use. While it is on the color buttons
of the two Storage bars rows are dimmed and do nothing (their colors are kept for when it is off again).

Everything else that is drawn at the left edge of a picture moves right by the width of the bars (and one pixel of
space): the target mark of units in enemy range, the X mark of lost material on mining stations and the auto badge. The
bars are drawn on the unit's own picture only and are left out where a square is smaller than 16 pixels (zoomed far
out). Both switches only change the display.

### Auto badge

With Auto badge (`auto_badge`, on by default) your units that are on auto (auto survey, bulldozer, repair, upgrade or
supply) get a small letter A with a black outline at the bottom left of their picture, to the right of the storage bar
when the unit has one, so that you can tell at a glance which units look after themselves. The letter is a bitmap that
grows with the zoom, it is left out where a square is smaller than 16 pixels. The color is Auto Badge, set by the color button of its
row (`color_auto_badge`, white by default). The switch is in the Displays > Units.

### Sentry badge

With Sentry badge (`sentry_badge`, on by default, Displays > Units) your units and turrets on sentry that can
fire get a small letter at the bottom left of their picture, next to the Auto and ignored badges (#260): U when they
fire at units only (the plain sentry), B for buildings only and UB for both (Building attack button). The letter has the
size of the turns left on factories. For turrets U is the normal state, so there it is left out unless Sentry U on
turrets (`sentry_badge_turret_u`, off by default) is on; a turret that is not on sentry has no letter either. The color is
Sentry Badge (`color_sentry_badge`, green by default). Like the Auto badge it is left out where a square is smaller
than 16 pixels.

### Build countdown

With Build countdown (`build_countdown`, Displays, on by default), a building under construction shows the turns it
still needs as a small number in the lower right corner of its site (2x2 tapes and the squares engineers build on).
A factory of yours (vehicle plants, air plant, shipyard, training hall) shows the turns until the unit that it builds is
ready in the same place. The number of a stopped build stays as it is until the build goes on, and a finished unit that
waits in its factory has none. It is left out where a square is smaller than 16 pixels. The color is Build countdown
(`color_build_countdown`, red-orange by default, so that it is not taken for a survey number).

### Strategic view

With Strategic view (`strategic_view`, Displays, on by default) the map shows units and buildings as symbols in the
colors of their teams when it is zoomed so far out that a square is at most 12 pixels wide:

| Symbol | Unit |
|---|---|
| picture in a thin frame | building, see below |
| dark square with a cross | turret or another armed building |
| diamond | armed land or sea unit |
| ring | constructor or engineer |
| arrow | aircraft |
| small square | unarmed unit, e.g. a scanner, truck or surveyor |

A building without weapons keeps its picture, with a frame and a light tint in the color of its team, so that you can
tell factories, stores and mining stations apart. Buildings side by side share one line. Where a square is less than 8
pixels wide there is no room for the picture: such a building is a filled square, with a dark dot for a mining station.

Where a square is less than 8 pixels wide, units of the same team and kind whose symbols would lie on each other become
one symbol with their number. Only units that you can see are drawn and counted. Roads, slabs, rubble and mines stay as
they are, connectors are left out. The marks, badges and displays of the units (hits, ammo, names and so on) are not
drawn on symbols; the frame of the selected unit is. Clicks and orders work as always.

### Grid line emphasis

While the Grid button is on, the Grid Lines row of the Displays dialog of More Preferences (the tab Map) switches between Off, Even and Odd. Even draws
the grid line at the left of every column with an even map x, and the line at the top of every row with an even map y,
in a darker shade of the grid color, and two pixels thick when a square is at least 32 pixels wide. Odd does the same
for the odd columns and rows. The other lines are dotted then, so that the two kinds are easy to tell apart. The
pattern follows the map coordinates, so it stays put while scrolling. The setting
is `grid_emphasis` in the `PREFERENCES` section of `settings.json`: 0 for off, 1 for even and 2 for odd. The landing site
screen has a button that restricts the sites to the ones that line up with these lines, see Landing site.

### Overlay colors

Every overlay has a color button on its row in the Displays dialog (the rows marked [color] in its table): Off Buildings,
Off Generators, Debris, Idle Constructors, Idle Engineers, Idle Surveyors, Upgradeable Buildings, Upgradeable Units,
Mark for selected enemy and Mark all in range (one color, In Enemy Range), Mark hidden in range (Hidden In
Range), Storage bars: buildings (Building Storage), Storage bars: units (Unit Storage), Auto badge, Draw auto area, Follow
line and the other rows marked [color], and the six circle rows of Controls > Keys (the own and enemy ground, air and scan ranges). The button shows the color of its row. Click it and a grid of the 32 colors opens next to the row, with a white
frame on the color in use; click a color to give it to the row, Esc or a click anywhere else closes the grid. Reset color
puts back all the colors of the open tab, Cancel keeps them as they were and Done keeps the new ones and saves the settings, the map
shows them right away. Debris is the color of the stripes on debris and also of the ring and number of the debris
material.

The settings are palette indices from 0 to 255 in the `PREFERENCES` section of `settings.json`, which can also be
edited by hand to use any color of the palette:

| Setting | Default | Overlay |
|---|---|---|
| `color_off_buildings` | 1 (red) | stripes on buildings that are off |
| `color_off_generators` | 1 (red) | stripes on power generators that are off |
| `color_debris` | 3 (blue) | stripes on debris, ring and number of the debris material |
| `color_idle_builders` | 4 (yellow) | stripes on idle constructors |
| `color_idle_engineers` | 5 (orange) | stripes on idle engineers |
| `color_idle_surveyors` | 45 (purple) | stripes on idle surveyors |
| `color_upgradable` | 2 (green) | arrow on upgradable buildings |
| `color_upgradable_units` | 2 (green) | arrow on upgradable units (a settings file from before this color takes that of `color_upgradable`) |
| `color_in_range` | 1 (red) | the blinking target mark on your units that an enemy can fire at |
| `color_hidden_in_range` | 48 (light blue) | the blinking target mark on your units in enemy range that no such enemy has spotted |
| `color_storage_buildings` | 3 (blue) | the storage bars of buildings (the single bar of a storage building or mining station) |
| `color_storage_units` | 241 (lavender) | the storage bars of units |
| `color_auto_badge` | 44 (white) | the A on auto units |
| `color_auto_area` | 4 (yellow) | the rectangle of the work area of an auto unit |
| `color_follow_line` | 4 (yellow) | the line from a follower to the unit it follows |
| `color_rally_point` | 44 (white) | the line from a factory to its rally point, the square around the point and its flag |
| `color_build_lines` | 2 (green) | the frames of what your builders still have to build, and the numbers at the ends of the lines |
| `color_attack_markers` | 1 (red) | the marks of the minimap where your units were hit |
| `color_range_own_ground` | 1 (red) | the weapon range circles against ground and sea targets of your units |
| `color_range_own_air` | 5 (orange) | the weapon range circles against aircraft of your units |
| `color_range_own_scan` | 4 (yellow) | the scan circles of your units |
| `color_range_enemy_ground` | 43 (deep red) | the same for the enemy units you can see |
| `color_range_enemy_air` | 45 (purple) | |
| `color_range_enemy_scan` | 51 (teal blue) | |
| `color_full_storage` | 1 (red) | the FULL box of full stores |
| `color_build_countdown` | 7 (red-orange) | the turns left on building sites and factories |

The 32 colors of the grid are all from the part of the palette that is the same on every planet: the planets replace
the entries 64 to 159 and color cycle parts of 9 to 31 and 96 to 127, so the entries 0 to 8, 32 to 63 and 160 to 255
are fixed. An index that is typed into `settings.json` from the other ranges looks different on each planet.

### Survey numbers

The numbers of the survey display (the amount of material, fuel or gold on a surveyed square) are small and part of the
marker picture in the original game. Survey numbers (`clear_survey_numbers`, Displays > Map) offers three styles:

| Style | Value | What a square with resources shows |
|---|---|---|
| Original | 0 | the markers of the original game |
| Ring | 1 (default) | a large number with a dark outline in an open ring in the middle of the square |
| Corner | 2 | a thin ring in the middle, and a small number on black in the lower right corner, in the size of the turns left on factories (see Build countdown) |

Ring and Corner are drawn in the color of the cargo: material tan, fuel green, gold yellow (the colors of the bars of
mining stations, see Storage bars), and the unit or building on the square stays visible. Where a building site or a
factory shows its turns left in the same corner, the number of the Corner style stands above them. The squares that are
surveyed and hold nothing keep the empty circle of the original markers. Where the squares are 16 pixels wide or less
(zoomed out) there is no room for a number, and the small markers of the original game are drawn in every style.

### Paths

The Paths button of the panel on the left (where the Names button was; the names are now a switch, Unit names on
Displays > Map) shows on the map what your own units and builders are going to do:

- the way of every unit that has a move order, and its waypoints;
- a dashed line from each follower to the unit it follows (yellow);
- a line from each factory to its rally point, with a flag in a small square (white);
- dashed frames for what your builders still have to build (green);
- the work areas of units on auto.

What the selected unit is going to do is drawn whether the button is on or not. Follow line, Rally point line and Draw
auto area on Displays > Units still turn their part off, also for the button. Units of other players are never
shown. Lines are one pixel wide at every zoom; flags, arrowheads and small squares keep a size that can be seen.

The paths toggle key (the key above Tab, ` on US keyboards, set in Controls > Keys) switches the
button. Held longer than half a second, it shows (or hides) the paths only while you hold it.

Unit paths (`path_style`, Displays > Units) chooses how the way of a unit is drawn, for the selected one too:

| Choice | `path_style` | |
|---|---|---|
| Triangles | 0 (default) | the triangles of the original game, one on each square; a green one is where the unit stops at the end of a turn |
| Straight line | 1 | one line from the unit to the end of its way, with an arrowhead |
| Lines | 2 | lines along the squares of the way, with an arrowhead at the end and a green triangle where the unit stops at the end of a turn |

### Survey toggle key

While the survey toggle key is on (Tab by default, set in Controls > Keys), the survey display shows the opposite
of what it would otherwise: it is hidden while a surveyor is selected or the Survey button is on, and shown when neither
is. The Survey button itself keeps its state but shows yellow hash marks at both ends while the key is on; turning the
key off returns the display and the button to normal. The survey display that a selected surveyor turns on goes off
again as soon as the surveyor is deselected.

### Remember display buttons

The display buttons of the panel on the left (Survey, Hits, Scan, Status, Ammo, Grid, Colors, Range, Paths, the 2x and TNT
buttons of the minimap, and Lock) and the zoom level of the map stay as you left them (`remember_display_buttons`, on by
default, Displays > Panels):

- When you change a button or the zoom the new state goes to the settings (`display_buttons`, the buttons that are on as bits
  of a number, and `display_zoom`, in the `PREFERENCES` section of `settings.json`); the file is written a second after
  the last change and when the game ends, so turning the wheel does not write it many times a second.
- A new game starts with the remembered buttons and zoom. In a hot seat game every human team starts with them and the
  teams then keep their own, as in the original game.
- A save keeps the buttons and the zoom of the player in the extension `display_buttons` of the save file, and loading it
  brings them back. A save without that extension (one from before this existed, or from the original game) keeps the buttons it
  stores itself, as the original game does.
- What you see when a game starts or a save is loaded is what the next game starts with.

Switched off, a new game starts with every button off, and a load restores what the save holds (the original game saved
the buttons but Lock), as before. Network games use the local settings only, nothing is sent to the other players. Test games
with computer players only (autoplay) neither read nor write the remembered states.

## Reports and warnings

### Turn overview

With "Turn overview" switched on in the Displays dialog of the preferences (the switch `turn_overview`,
off by default) the corner window shows a summary of the last turn instead of the unit portrait, as long as a
turn has ended: the stores of gold, material and fuel with the change of the turn, the units and buildings
built, the units and buildings lost (red when there were losses), the gold spent on upgrades, the research
topics finished and underway, the score with its change and the rank among the teams. A click on the
overview flips it to the totals since the first recorded turn ("Since turn N"), another click flips it back.
The summary is kept in the save files (the extension `turn_summaries`); older saves start with nothing to
show until the next turn has ended. The gold/material/fuel lines show one net value per store (what was
mined less what was spent); enemies killed are not shown for now.

### Economy report

The Reports screen has a fifth tab, Economy (it can be turned off with Economy report in the Displays dialog). It shows the economy of your team: first for all buildings together, then
for each complex (a group of connected buildings, the one with the most buildings first). The rows are Material, Fuel,
Gold, Power and Workers, with four columns: what is made now (mined, generated or available), what is used now, Max
mined (what could be made if every mine worked at its maximum, every generator and habitat was on) and Max used (what
would be used if every building was on). The three mined resources have their own maximum each, they do not add up to
the limit of one mine. A row in red uses more than is made now, a yellow Max pair means the buildings could use more
than all mines or generators could make. Below the team total are the counts of turrets, combat units, builders,
support units, air units and sea units (units that are disabled or not finished are not counted), the idle builders and
idle factories, and the material and fuel that the last turn lost, see Idle cost. The arrow buttons
scroll when there are more complexes than fit the screen.

The game records these numbers of every team at the end of each turn, 50 turns like the score graph, and saves them with
the game (saves from older versions start recording when they are loaded). Click a row of the team total to see a
chart of its last 50 turns, with one line for each column (a unit count has one line). Click the chart or the Economy
tab again to return to the table. In the debug view (MaxSpy or all visible, never in network games) a click on the first line of
the table switches to the economy of the next team.

The Reports screen opens on the tab you used last, and the unit filter check boxes (air, land, sea, stationary,
production, combat, damaged, stealthy) keep their state; both are kept in the save ("report_menu" in its extension
block).

### Idle cost

What a turn left unused (#342):

- **Idle builders:** constructors and engineers that wait for orders, the ones the Idle Constructors and Idle Engineers
  marks show. Builders on sentry do not count.
- **Idle factories:** factories that build nothing, the F kind of the cycle buttons.
- **Material lost** and **Fuel lost:** what was mined but found no room in any store of its complex.

Units and buildings marked as ignored do not count. With Idle message (`idle_cost_message`, Displays > Messages, on
by default) the "Begin turn" message adds a line about the turn that ended: "Last turn: idle builders 3, idle factories
2, material lost 14." Parts that are 0 are left out, and there is no line after a turn without any. The Economy tab shows
all four numbers, and a click on one opens its chart of the last 50 turns; the numbers are recorded from this version on.

### Message turns

With Message turns (`message_turn_column`, Displays > Messages, on by default) the Messages tab of the Reports
screen has a first column with the turn of each message. The turns are kept in saves (extension `message_turns`);
messages of saves made before it have none.

### Message log filter

The Messages tab of the Reports screen lists the last 50 messages of your team. With Message log filter on in the Displays dialog (`message_filter`, on by default, the tab Messages) a row of five switches above the list (Combat, Radar, Production, Chat, Other) hides the kinds of message that are switched off; the switches are the same as those of the unit lists, a click turns a kind on or off and the list is built again (the selected message stays selected while its kind is shown). The kinds are told apart by what the message is about:

| Kind | Messages |
| --- | --- |
| Combat | a unit under attack, destroyed, captured or disabled, "... at [12,34] reacting to enemy ... at [20,8].", an enemy unit that you destroyed, and the attempts to capture or disable your units |
| Radar | an enemy unit that comes into radar or scan range ("Enemy ... in radar range", #264) |
| Production | the build time estimates of a builder and "Number of turns to clear site", and "Factories in complex n re-started" |
| Chat | the chat texts of the other players and your own |
| Other | everything else that has a place, like a transport that is full |

The kind is not in the saved game: a message that is loaded from a save is told apart by what the entry holds. Chat and factory messages keep their kind, an enemy unit that is still there makes a Radar message, a unit that is gone a Combat message, and the other messages with a place (the build time estimates of a builder, an own unit that is under attack) are Other until the game is played on. The kinds that are shown are kept in `message_filter_mask` (a bit for each kind: Combat 1, Production 2, Chat 4, Other 8, Radar 16; 31 shows all) and are the same in every game; a mask written before the Radar switch (`message_filter_kinds` 4) shows radar messages when it shows combat ones.

Two quick clicks on a message that has a place (the unit it is about, or a point) close the Reports screen and center the map on the unit if it is alive and you can see it, else on the point; a message without a place does nothing more than the click always did. A single click selects a message, a second, slower click on the selected message (or Done with a message selected) closes the screen and selects its unit as before. With the switch off the Messages tab is the one of the original game.

### Events panel

With Events panel (`events_panel`, Displays > Messages, on by default) the Events button of the top bar, left of End
Turn, or the key Home (`hotkey_events_panel`, Controls > Keys) opens a list over the right side of the map with what
happened since your last End Turn. The button is lit while the list is open; the button, the key or the bar at the top of
the list closes it. The game remembers whether it is open.

| Check box | Events |
| --- | --- |
| Units lost | your units and buildings that were destroyed or captured, with the units they carried |
| Units hit | your units and buildings that were hit or disabled |
| Enemies spotted | enemy units that came into radar or scan range, as in the "Enemy ... in radar range" messages; enemy buildings are not listed |
| Enemies firing | the enemy units that hit yours, only those you could see when they did |
| Enemies destroyed | the enemy units and buildings that you destroyed, only those you could see; what they carried is not listed |

The check boxes show or hide the five kinds, each with its number of events (`events_panel_hidden`). The newest event is at
the top. The line "Turn 75 starts" stands where your turn began: below it is what happened while the others had their turn,
above it what happened in your own turn. A unit has one line for each kind before and after that line, with "2x" when it
happened twice, and the colored square is the team of an enemy. A click on an event centers the map on the square where it
happened last. The list grows with the events; the two arrows below it and the mouse wheel scroll it.

The list starts anew when you end your turn. It is kept in saves (extension `turn_events`), a game saved before the panel
existed starts with an empty list. In a hot seat game each player has their own list.

### Lead change messages

With Lead change messages (`lead_change_messages`, Displays > Messages, on by default; #265) the "Begin turn"
message of your turn adds a line when the lead passes between you and the computer players, counted as the Score tab of
the Reports screen counts it: working eco-spheres, and points. "Green Team takes the lead in eco-spheres: 11 against
your 10." when the best computer player pulls ahead of you, "You take the lead in score: 120 against 115 (Green Team)."
when you get ahead of every computer player. A tie is not a change of lead, and the computer players are compared with
you only, not with each other. The first turn of a game, and the first after a load, only takes note of who leads.

### Warnings

Trapped Builders asks before a constructor, or an engineer building a structure that is not a road, bridge or
other ground cover, starts a building if the builder would have no free square to leave to once the building is
finished. Squares with terrain the builder cannot enter, or with buildings, count as blocked, units do not since they can
move away. You can build anyway or cancel the placement (with Pick up builders on, an air or sea transport can still fetch the builder). The same warning comes when the new building would take the last free square of
another constructor or engineer of yours that is building next to it (or waits on a finished building), so that one
could no longer leave. The setting is `warn_trapped_builder`, on by default (Displays > Messages).

Debris Overflow asks before a bulldozer starts to clear debris if the bulldozer cannot carry all of the material
in it. The material that does not fit is lost. You can clear anyway or leave the bulldozer as it is. An empty bulldozer
is not asked: emptying it first would not make room for more. The setting is
`warn_debris_overflow`, on by default (the same tab).

### End turn checklist

The End turn checklist (`end_turn_checklist`, the Tasks button row of Controls, on by default) adds a Tasks button left of End Turn, made like the End Turn button (the same picture, the caption in the same font), with the Move button left of it. Clicking it
opens a drop-down panel under the button with one line per kind of unfinished thing, each with a count, in three groups:

- **Builders and units:** builders waiting to leave, idle builders, idle surveyors, units waiting in factories, units with
  moves left.
- **Buildings:** idle factories (the F kind of the cycle buttons), buildings switched off. Those that are not power
  generators or power stations are the N kind of the cycle buttons.
- **Problems:** damaged units and wasted production (mining stations that lose cargo this turn, see Wasted production
  markers).

Lines with nothing to do are faded and come last in their group. The order is made when the panel opens, so no line moves
while you click through them. Each line is made like the Tasks button (the End Turn pictures) with the name on
the left and the count on the right; the lines touch and the panel is as wide as its longest line. A click on a line
selects and centers on the next unit of that kind and the panel stays open, so the next click goes on to the next unit
and you can step through them. Right of the panel, at the height of the line you clicked last, a small black box shows
which unit of that line is selected ("3 of 9", the order of the unit ids, the one the cycle buttons use); it shows only
while the selected unit belongs to that line. ESC or another click on the Tasks button closes the panel, and it also
closes when the turn ends or a menu or dialog opens.

With End turn confirm (`end_turn_confirm`, Displays > Messages, off by default) the End Turn button first opens a prompt that tells how many
things are unfinished and asks whether to end the turn anyway; OK ends it, Cancel keeps the turn. The count is the sum
of the checklist lines (idle factories are a hint and are not counted). The panel itself does not require the confirm switch.

### Research details

The Research Topics screen (the Research button of a research center) shows, in a line above its buttons, the numbers of
the topic under the mouse: the points spent on it so far and the points still to go to the next level. A point is one turn
of one research center. The game does not store what was
spent, so the number is computed: the cost of every finished level, as the game works it out when it starts a level
(from the level and the research factor of the topic in the rules), plus the progress in the level in progress (its cost
less the turns that are left). A level that was not started has its whole cost left. The turns to the next level at the
allocation of labs set with the sliders is still the number in the Turns column. The numbers do not change with the sliders. The switch `research_details` (Displays > Panels) gives back the screen of the original game.

### Default research topic

A research center that is built and switched on for the first time has no topic yet (in the original game it researches the
first one, Attack). On the Research Topics screen every topic has a checkbox at the right of the Turns column; checking one
makes it the default topic, and the topic is named in the strip under its row ("Default topic"). Only one topic is the default,
unchecking it removes the default. A research center of yours that is switched on for the first time then researches the
default topic. A center that has a topic keeps it when it is switched off (by hand or because the complex runs out of power
or workers) and switched on again, and so does every center of a game saved before the default existed. With no default
checked the centers behave as in the original game. The choice is stored for the team with the Done button (Cancel forgets
it) and in the save file, and a new game starts without a default. The switch `research_default_topic` (Displays, Panels,
reports) removes the checkboxes and the default. Computer players and the other players of a network game are not affected;
in a network game the allocation goes to the other players as the one of the Done button does.

### Points and Turns buttons

Two toggle buttons in the top corners of the Research Topics screen spread the research centers over the topics that are being
researched (the topics that have at least one lab); only one of them is on at a time and pressing the one that is on turns it
off.

- **Points** (top left) spreads the centers evenly: 20 centers on Armor and Speed make 10 and 10, and a remainder goes to the
  topics that come first on the screen.
- **Turns** (top right) spreads them so that the topics finish their next level on the same turn, or as close together as
  possible: the allocation with the smallest difference between the first and the last topic to finish, and among those the one
  whose last topic finishes first. The turns are the numbers of the Turns column: the turns still needed for the level in
  progress (To go) divided by the labs, rounded up. If 5 labs on Attack need 4 turns and 10 on Speed need 5, Turns moves labs
  until the two finish together. Every topic keeps at least one center, so with fewer centers than topics nothing is spread.

The screen shows the new numbers at once, they count with Done. While a button is on (its state is kept for the team and in the
save file, and a new game starts with both off) the spread is done again, with no screen open, whenever a research center is
switched on, switched off or destroyed, and when a topic finishes a level (the next level has other costs; this spread
waits until you open the Research Topics screen or end the turn, so that the centers keep their "research complete" text
until then); a center that is
switched on without a topic gets the default topic if there is one, else it joins the topic with most centers, and is then
spread with the others. Changing the labs of a topic by hand (arrows or slider) turns both buttons off and the allocation stays
as it is. The switch `research_balance_buttons` (Displays > Panels) removes the buttons and stops the automatic
spread. Computer players and the other players of a network game are not affected; in a network game the new allocation goes to
the other players as the one of the Done button does.

## Settings and keys

### More Preferences

The More... button of the Preferences (in a game) and of the Setup screen (in the main menu) opens a second page with
the additions of M.A.X. Port: a hub with the buttons Rules..., Displays..., Controls..., Key list and AI..., and the
check box Original game (see Original game). Every setting of this port is in exactly one of the dialogs:

- **Rules** has everything that changes how the game plays: how a game is won or lost, what units and buildings can do
  and what the automation does. The rules of a game are saved with it; in a network game they are the host's and locked.
- **Displays** has everything that only changes what is drawn or written on the screen: marks, bars, badges, lines,
  panel texts, reports and warnings, with the colors of the marks. It never changes play.
- **Controls** has the buttons and quick actions that only give a faster way to do something the game already allows, when
  units move, and every key that can be changed (the tab Keys).
- **AI** is the AI screen with the AI Economy, AI Research, AI Strategy and AI Difficulty dialogs; the
  strategies need a game being played with computer players, the difficulty outside a game has the level of all
  computers. AI... is greyed out in network games, Rules... shows the host's rules there.

Pointing at a button describes it at the bottom. Done closes the page; the dialogs keep their own changes. The Rules
dialog can also be opened from the Options Menu of a custom game.

The dialogs are made alike, the AI dialogs too. The tabs at the top switch between groups of settings that belong
together; the open tab is black. The mouse wheel over the dialog and Page Up and Page Down go to the next tab and back. On
a tab the rows stand in groups with a heading, in one or two columns. A switch is a check box, a click on its name
counts too. A choice with names has a left and a right arrow and a black field, a number as well (click the field to type
it), and a key has only the field (click it, then press the key). A row that needs another one stands below it, a little
to the right, and is dimmed while that one is off. Pointing at a row describes it in the black box at the bottom.

A row that has a color has a small color button at its end that shows the color; a click on it opens a grid of 32 colors to
the right of the button (below the row when the screen has no room there; the color in use has a white frame), a click on
one of them gives it to the row, Esc or a click anywhere else closes the grid.

Defaults puts back the rows of the open tab but not the colors. A tab with color buttons also has a Reset color button,
which puts back the colors of the open tab and nothing else. Cancel drops the changes of all tabs, Done keeps them and
saves the settings. The values are kept in the `PREFERENCES` section of `settings.json` (the rules in `OPTIONS`), where
they can be edited too (1 = on, 0 = off); a switch that is off takes the feature out completely (no button, no reserved
space, the key does nothing) and the game then behaves as it did before the feature existed.

### Controls dialog

The Controls... button opens the buttons and quick actions, on four tabs: Building; Turns, moves; Buttons, mouse; and Keys.
They only give a faster way to do something the game already allows. Under When they move on the tab Turns, moves you choose when
queued moves go on and when the auto units move (see Auto units move at the start or the end of the turn, and Queued
moves). The rows of the tab Keys are listed under Keys.

| Tab | Group | Row | Setting | What it does |
|---|---|---|---|---|
| Building | Build menu | Square build button | `square_build_button` (1) | the Square button of the engineer build menu (Path returns to its original place) |
| Building | Build menu | Default build speed | `build_rate_checkboxes` (1) | the Keep as default speed check box in the build menus, and the default speeds it sets (`default_build_rate_builder`, `default_build_rate_factory`), see Default build speed |
| Building | Build menu | Exact cost transfer | `build_exact_transfer` (1) | the Load exact cost check box in the build menu of engineers and constructors: the builder takes or gives back material so that it starts with exactly the cost, see Exact cost transfer |
| Building | Build menu | Price of speed | `build_speed_price` (1) | the lines in the build menus that say what x2 and x4 save and cost against x1, see Price of speed |
| Building | Build menu | Rotate building sets | `set_turn_mirror` (1) | the plan of the picked building set with its Rotate and Mirror buttons and keys, see Building sets |
| Building | Material | Max Material button | `max_material_button` (1) | the Max Material button of the allocation screen of mining stations |
| Building | Material | Connector transfer | `connector_transfer` (1) | transfer from connectors and other buildings without cargo |
| Building | Material | X-fer through units | `transfer_proxy` (1) | X-fer, Fill and Empty through your units that stand in between, see X-fer through units (not in network games) |
| Building | Material | Fill on arrival | `fill_on_arrival` (1 Chosen units) | builders that stop next to a storage fill themselves: Off (0), Chosen units (1) or All builders (2), see Fill on arrival (not in network games) |
| Building | Quick orders | Fill and Empty | `quick_fill_empty` (1) | the Fill and Empty keys and the fill and empty buttons of the popup menu, see Fill and Empty |
| Building | Quick orders | Repeat build | `quick_repeat_build` (1) | the key that repeats the last build, see Repeat the last build |
| Building | Quick orders | Clone building | `quick_clone_build` (1) | the key that builds the type of the building under the mouse again, see Clone a building |
| Building | Quick orders | Follow button | `follow_button` (1) | a Follow button in the popup menu of mobile units, see Follow (not in network games) |
| Building | Quick orders | Factory rally point | `factory_rally` (1) | a Rally button in the popup menu of your factories, and finished units that leave the factory by themselves and go to its rally point, see Factory rally points |
| Building | Quick orders | Auto-start new buildings | `start_new_buildings` (1) | new eco-spheres, research centers and gold refineries start working as soon as they are built, as if Start was pressed (the production check switches them off when the complex cannot run them); off they wait for Start as in the original game |
| Building | Lines | Chained paths | `chained_paths` (1) | Shift + click while picking the end of an engineer's Path or the line of a constructor series adds the line and starts the next at its end, see Chained Path builds |
| Building | Lines | Constructor series | `constructor_series` (1) | Path and Square buttons in the build menu of a constructor, for a line or a 4x4 block of buildings, see Constructor series (needs Auto transfer, so not in network games) |
| Building | Lines | Units in the way | `line_units_in_way` (0 Skip) | what an engineer on a line or a constructor series does at a square or site where a unit stands: Skip leaves it out, Wait waits for the unit to go, see Units in the way of lines |
| Building | Lines | Move own units aside | `line_move_own_units` (1) | your own waiting or sentry units in the way step 1-2 squares aside, clear of the rest of the line, see Units in the way of lines |
| Turns, moves | Computer turns | Fast computer turns | `fast_computer_turns` (1) | the computer players' turns do not wait for the clock once every human player has ended the turn, see Fast computer turns (not in network games) |
| Turns, moves | Computer turns | Quick self moves | `fast_own_end_turn` (0) | with Fast on, the attacks and moves of your units after End Turn run fast too, see Fast computer turns |
| Turns, moves | Computer turns | Watch computer turns | `watch_ai` (1) | switches Slow AI in your view and Slow & center in scan on and off together, as the Watch button and its key do, see Fast computer turns |
| Turns, moves | Computer turns | Slow AI in your view | `slow_ai_in_view` (1) | while Fast computer turns run, a computer unit that moves or fires where you can see it on your screen makes the game run at the normal speed again, see Fast computer turns (dimmed unless Fast computer turns is on) |
| Turns, moves | Computer turns | Slow & center in scan | `slow_ai_in_scan` (0) | while Fast computer turns run, an enemy unit that moves or fires inside your scan range slows the turn down and the map is centred on it, see Fast computer turns |
| Turns, moves | Computer turns | Watch and Fast buttons | `ai_turn_buttons` (1) | the Watch and Fast buttons left of Move that switch Watch computer turns and Fast computer turns, also during a computer turn, see Fast computer turns (not in network games) |
| Turns, moves | Moves | Move units button | `move_units_button` (1) | the Move button that makes units with a move to finish move now, see Move units button |
| Turns, moves | Moves | Shift + click adds stops | `shift_waypoints` (1) | Shift + click adds a move destination after the last one, see Shift waypoints |
| Turns, moves | When they move | Scouts | `auto_move_time_scouts` (0) | Start of turn (0) or End of turn (1) for scouts, AWACs and fast boats on Auto, see Auto units move at the start or the end of the turn |
| Turns, moves | When they move | Surveyors | `auto_move_time_surveyors` (0) | the same for surveyors on Auto survey |
| Turns, moves | When they move | Repair units | `auto_move_time_repair` (0) | the same for repair units on Auto repair or Auto upgrade |
| Turns, moves | When they move | Supply trucks | `auto_move_time_supply` (0) | the same for supply trucks on Auto |
| Turns, moves | When they move | Bulldozers | `auto_move_time_bulldozers` (0) | the same for bulldozers on Auto |
| Turns, moves | When they move | Other units | `queued_moves_time` (1) | Start of turn (0) or End of turn (1, as in the original game) for the queued moves of your units that are not on Auto, see Queued moves |
| Buttons, mouse | Top bar | Previous/Next buttons | `cycle_buttons` (1) | the three buttons next to the unit picture that select the units of a kind one after the other, see Unit cycle buttons |
| Buttons, mouse | Top bar | Tasks button | `end_turn_checklist` (1) | the drop-down button left of End Turn that lists what is unfinished, see End turn checklist |
| Buttons, mouse | Top bar | Behavior button | `behavior_button` (1) | the Behavior button that sets the mode new units of each type start in, see Behavior panel (not in network games) |
| Buttons, mouse | Mouse and keys | Wheel scrolls lists | `wheel_scrolls_lists` (1) | the mouse wheel scrolls the lists, texts and tabs of the menus, see Mouse wheel in menus |
| Buttons, mouse | Mouse and keys | Drag the map | `map_middle_drag` (1) | hold the middle mouse button (the wheel) over the map and move the mouse to move the map, see Drag the map with the middle button |
| Buttons, mouse | Mouse and keys | Key list | `key_reference` (1) | the Key list button of More Preferences and the key that opens the list of all keys in a game (`hotkey_key_list`, on the tab Keys), see Key list |
| Buttons, mouse | New game screens | Random map button | `random_map_button` (1) | the Generate button of the Custom Maps screen, see Random maps |
| Buttons, mouse | New game screens | Map editor buttons | `map_editor_button` (1) | the Edit and Open buttons of the Custom Maps screen (and the click on the preview), see Editing maps |
| Buttons, mouse | New game screens | Loadouts button | `ai_loadout_button` (1) | the Loadouts button of the Choose Player screen, see Loadouts |
| Buttons, mouse | New game screens | Even/odd site button | `start_site_parity_button` (1) | the button under Cancel of the landing site screen that limits the sites to even or odd ones (the choice is `start_site_parity`, 0 to 2), see Landing site |

### Keys

The tab Keys of the Controls dialog has every key that can be changed.

| Group | Row | Setting | Default | What it does |
|---|---|---|---|---|
| Orders | Fill | `key_fill` | Q | the key of Fill, 0 = no key, the popup button stays |
| Orders | Empty | `key_empty` | E | the key of Empty, 0 = no key, the popup button stays |
| Orders | Repeat build | `key_repeat_build` | C | the key of Repeat build, 0 = no key |
| Orders | Clone | `key_clone_build` | K | the key of Clone building, 0 = no key, see Clone a building |
| Orders | Ignore unit | `key_ignore` | I | marks the selected unit or building as ignored, see Unit cycle buttons |
| Control groups | Store group | `hotkey_group_store` | Ctrl | the key held with a digit 1 to 9 to store the selection as a control group, None switches storing off, see Control groups |
| Control groups | Select group | `hotkey_group_select` | Alt | the key held with a digit 1 to 9 to select a control group, None switches it off |
| Build hotkeys | Build hotkeys | `build_hotkeys_on` | On | the Hotkey button of the build menus and the keys set with it, see Build hotkeys |
| Build hotkeys | Clear build hotkeys | `build_hotkeys_clear` | Off | On, the dialog closed with Done: all build hotkeys are taken away |
| Range and map displays | Own Ground Ranges [color] | `hotkey_own_ground_range` | Shift | see Range circles for all units; the rows marked [color] have a color button for their circles |
| Range and map displays | Own Air Ranges [color] | `hotkey_own_air_range` | Shift |  |
| Range and map displays | Own Scan Ranges [color] | `hotkey_own_scan_range` | none |  |
| Range and map displays | Enemy Ground Ranges [color] | `hotkey_enemy_ground_range` | Ctrl |  |
| Range and map displays | Enemy Air Ranges [color] | `hotkey_enemy_air_range` | Ctrl |  |
| Range and map displays | Enemy Scan Ranges [color] | `hotkey_enemy_scan_range` | Alt |  |
| Range and map displays | Survey Toggle | `hotkey_survey_toggle` | Tab | see Survey toggle key |
| Range and map displays | Paths Toggle | `hotkey_paths_toggle` | ` (above Tab) | see Paths |
| Range and map displays | Events Panel | `hotkey_events_panel` | Home | opens and closes the list of events, see Events panel |
| Other | Watch computer turns | `hotkey_watch_ai` | F11 | switches Watch computer turns, as the Watch button does |
| Other | Fast computer turns | `hotkey_fast_ai` | Insert | switches Fast computer turns, as the Fast button does |
| Other | Record building set | `hotkey_building_set` | F10 | starts and ends the recording of a building set, see Building sets |
| Other | Key list | `hotkey_key_list` | F9 | opens the list of all keys in a game, see Key list; dimmed while the switch `key_reference` in Controls is off |
| Other | Bug report | `hotkey_bug_report` | F12 | see Bug reports |

The keys of the Orders group are letters or digits, the two group keys are held with a digit. Click the field and press the new key, Del clears the key and Esc keeps the
old one. The letter keys (the settings hold the character code of the upper case letter, 81 for Q)
must differ from each other and cannot be a key the game already uses: F and G on the map, the digits and the
first letters of the popup buttons (such as A, B, D, L, M, P, R, S, U and X in English), which work while a unit is
selected. The default keys Q, E, C and K are always allowed. A key row is dimmed while its switch in Controls is off. The
keys of the range displays and the colors of their circles are described under Range circles for all units.

### Key list

A scrolling list of every key of the game with its current key, in the groups Map, Game, Units and Displays: the fixed keys
of the original game (arrows, zoom, Find, Grid, the saved views F5 to F8 with Alt to store them, the spotted enemy F1, Enter
for End Turn, Alt+F, S, L, P and X, Shift+/ for help, the letter or digit of the buttons of a unit's menu) and the keys of the tab Controls > Keys, as you set them (a key that
is not set shows None, so does a quick key whose switch in Controls is off). The list opens from the Key list button of More
Preferences (left of AI), and in a game, on your turn, with the key `hotkey_key_list` (F9, Controls > Keys,
or None to switch it off). The mouse wheel, the arrow buttons, the arrow, Page Up, Page Down, Home and End keys scroll
it; Done, Enter or Esc close it. The keys are read from the settings each time it opens. The switch `key_reference`
(Controls > Buttons, mouse, on by default) removes the button and the key.

### Mouse wheel in menus

With Wheel scrolls lists (`wheel_scrolls_lists`, on by default, Controls > Buttons, mouse) the mouse wheel works in the
menus when the pointer is over the list, the text or the slider. Wheel up is the up arrow (or more), wheel down the
down arrow (or less), and one notch is one click on that arrow:

- Lists scroll like their arrow buttons: the Reports (the message log moves like the Up and Down keys), the build
  menus (the unit list and the build queue of a factory, the one under the pointer), the Upgrades menu, the Purchase
  menu of the start of a game (the unit types and the units bought, the one under the pointer), the depot, dock,
  hangar and barracks, the Loadout list and the Autosaves list (a row at a time in the Autosaves, a page in the
  Loadout list), the help text and the text dialogs, and the Save and Load screens (a page of slots).
- Dialogs with tabs (Rules, Displays, Controls, AI economy and AI research): wheel down is the next
  tab and wheel up the previous one, they stop at the last and the first tab.
- Sliders, with the pointer on the slider or its arrow buttons: the amount in the transfer menu, each of the three
  allocations in the mining allocation menu and the cargo amount of a unit in the Purchase menu change by one step
  for each notch, wheel up for more.

Switched off, the wheel does nothing in the menus, as in the original game. The wheel zoom of the map does not change,
and a turn of the wheel in a menu never zooms the map after the menu closes.

### Drag the map with the middle button

Hold the middle mouse button (press the wheel) over the map and move the mouse: the map goes along, at every zoom, until
you let go. The selected unit stays selected. The switch is `map_middle_drag` (Controls > Buttons, mouse).

## Computer players

### How computer players use the land and their gold

These need no setting and are on in every game:

* **Rich ground:** from turn 45 a computer player with its first factories and two turrets claims a rich deposit it can
  reach over land, if no known enemy threatens the site, and gives its mines turrets first.
* **Gold:** from eight mines on, gold refineries for the gold it mines and stores are as urgent as new stores, so the gold
  is spent on upgrades sooner.

All changes to their behavior are in [changes.md](../changes.md#10-ai-behaviour-changes).

### AI screen

The AI... button of More Preferences, and of the Options Menu of custom and hot seat games, opens the AI screen with the
dialogs described in this chapter: AI Economy, AI Research, AI Strategy and AI Difficulty.

Computer players treat every enemy team as a possible target, human or computer. The former AI Targeting dialog had no
effect any more and was removed; its old values in `settings.json` and in saves are ignored.

### AI economy

The computer players of the original game build a mine only when their mines produce less than their buildings use,
and only once no other building job is waiting. They also build mines only on ground they have surveyed, with a single
surveyor, and add factories of their main type slowly. The AI Economy button of the AI screen (AI... in More Preferences) changes that, for
the game being played or, opened from the Setup screen of the main menu, for new games:

| Setting | Default | Meaning |
|---|---|---|
| Raw / Fuel / Gold surplus | 0 | production per turn the computer aims for beyond what its buildings use |
| Stockpile weight | 100% | how much of the stored materials count against the need for mines, less builds mines sooner |
| Eco-spheres early | Off | On: the computer plans its first eco-sphere and the research center that goes with it as soon as it has a light and a land vehicle plant, without waiting for the air plant, and plans all its eco-spheres with a higher priority (after power, habitats, radars and turrets, before the heavy plants, research centers and expansion) instead of last; Off is the original game |
| Eco-sphere share | By strategy | eco-spheres for every 10 factories, 2 to 15 (with the elimination victory, the research centers that take their place); By strategy is the original game, which rolls 7 to 12, 5, 4 to 7 or none by strategy; with a value the eco-spheres of the share also no longer wait for the air plant |
| Give up repairs | Off | 2 to 10: a computer unit that has waited this many turns inside a hangar, depot, dock or barracks without its hits, ammunition or upgrade changing (the shop has no material or gold) is let out, and for 10 turns gets no new repair, reload or upgrade order; Off is the original game |
| Stealth watch | Off | On: after an enemy submarine or commando was seen within 20 squares of a building of the computer, or a commando disabled or stole one of its units, it keeps up to 2 corvettes (sea threat) or infantry (land threat, commandos if infantry cannot be built) in its defense reserve for 20 turns, if it already has a shipyard or training hall; units left over are released when the threat is gone; Off is the original game |
| Attack margin | Off | 125%, 150% or 200%: an attack waits in its first stage until the damage its units are projected to deal is this share of the damage the target and the defenders near it need (Off is 100%), and keeps this margin to go on to each next stage; an attack that has started is only called off when the projected damage falls below 100%; Off is the original game |
| Attack gathering | Off | 50%, 75% or 100%: before an attack moves on to its next stage at least this share of the units of its kill tasks (mobile units) must be within 8 squares of its leader, and a unit that gets into assault range earlier holds and does not switch the whole attack to the search and attack stages before that share is there; an attack that has not reached the share 5 turns after it started gathering goes on without it; Off is the original game |
| Points chase | Off | On: once a turn, when victory points decide the game (duration or score victory) and the computer has 20% or more fewer points than the leader (the team with the most), and at least 20 points fewer, after turn 40, it plans its eco-spheres as with Eco-spheres early and an Eco-sphere share of at least 10 (the stronger of these and its own values), until it is within 10% of the leader again; the start and end are written to the log (`points chase starts` / `stops`); Off is the original game |
| Eco-sphere cover | Off | On: like Mine cover, but the squares around every eco-sphere want one turret of each type the computer builds (gun, anti aircraft, missile, artillery when on) more than other buildings, so an eco-sphere gets its turrets first; Off is the original game |
| Factory spare | Off | 6, 8, 10 or 15 raw: the target number of factories of the main type grows by one for every this many raw per turn of spare mining capacity (the capacity of all mines at their maximum minus the raw its buildings use now, as in the Economy report, never below 0); Off is the original game |
| Factory divisor | 3 | factories of the main type grow with all factories divided by this, 2 grows faster |
| Factory every | Off | adds one factory of the main type to the target every this many turns |
| Economy first | Off | looks for mines before the other building jobs instead of after them |
| Minimum mines | 0 | mines kept at least, where the computer knows good sites |
| Mine every | Off | raises the minimum mines by one every this many turns |
| Maximum mines | No limit | no more mines than this |
| Surveyors | 1 | surveyors the computer keeps searching for resources, more than 1 are ordered from its light vehicle plants with the weight of exploration until they arrive |
| Coordinated surveyors | Off | On keeps the surveyors of this computer player apart, see Coordinated surveyors below |
| Defense depth | 1 | defensive turrets of each type (gun, anti aircraft, missile) the computer wants in range of every building; 1 is the original game |
| Defense orders | 1 | turret orders of each type the computer gives per turn; 1 is the original game |
| Early defense | Off | until this turn (10 to 60 in steps of 10) the turret orders of the computer have a higher priority than all building jobs after power stations (habitats, radars, mines for replacement, factories, research), so its builders take them first; later they have the normal priority; Off is the original game |
| Artillery turrets | Off | On: the computer also builds artillery turrets (ground only, no cover against aircraft) with the defense depth and orders of the other turrets, from Apprentice up like gun turrets; a change in a game takes effect on the next turn; Off is the original game |
| Radar cover | Off | On: every building of the computer (mines, factories, power, habitats, research, ...), not only its turrets, wants to be inside the scan of a radar, and radars go where they cover most buildings (connectors and roads do not count); Off is the original game |
| Mines per builder | Off | keeps one builder (constructor or engineer) for this many mines, more builders are ordered while the team has fewer, and planned mines that wait for a constructor neither fill the job queue of the constructors nor stop a constructor from being ordered (up to 6); Off is the original game |
| First factory | Off | no new factory until the team has this many mines, the factories it starts with stay, its first light vehicle plant (surveyors, scouts) is always allowed and its first heavy vehicle plant when it has no constructor or more mines wait than it has constructors; Off is the original game |
| Mines per factory | Off | mines kept at least for every factory the computer has, so the economy grows with its production |
| Mine cover | Off | On: every mine gets a gun turret before other buildings get a second one |
| Material priority | Off | On: mine sites are ranked with material counted double, the mines of each complex are allocated like Max Material whenever the fuel need or the mines change (with one power generator's fuel more than the buildings burn), and while planned mines wait for a constructor, factories and their production leave the last 24 material in stock for the next mine; a constructor is ordered for every waiting mine (up to 6 constructors) when Mines per builder is set |
| Survey first | Off | On: the computer builds anything but mines, turrets, radar, connectors and roads only where it has surveyed the site and the squares around it, and keeps squares of 4 or more resources free (8 in the original rule); its surveyors survey the ground within 14 squares of the base before going farther |
| Build speed | By strategy | how fast the computer builds with its factories and builders, see Build speed below; Original is the old rule, the choice of old saves and campaigns |

The dialog shows all values on one page in four groups: Mines, Attacks and growth, Builders and factories, and Defense, below
the Preset row. The tabs choose whose values they are, see AI settings for each computer player.
A mine for the minimum may also lie up to 14 squares from the computer's buildings instead of 10.

A mine for the minimum mines (Minimum mines, Mine every, Mines per factory) takes any surveyed site with 3 or more
resources in its area, also squares with 2 or more where the original rule wants 8 and 10 in the area (human players
build such mines too: they add storage and a little of everything; the best sites still come first), instead of only
sites of the material the computer is short of: the gold it always holds back for a communication tower allowed only gold sites before, so the minimum was
seldom reached. Turrets of different types planned in the same turn no longer pick the same square (one was built and
the others waited there for good); this applies to every computer player.

Every default is the original game, except that new custom and hot seat games start with Build speed on By strategy
(`ai_economy_build_speed` 0 in the `AI_ECONOMY` section of `settings.json`; the built-in value, used by the campaign,
other games and saves without the value, is 1 Original). New custom and hot seat games take the values from the
`AI_ECONOMY` section of `settings.json`, other games use the defaults. The values of a game are kept in its save files, games saved by older
versions use the defaults. Once a turn each computer player writes a line starting with `AI economy:` to the log
with its mines, factories, surveyors, mining capacity, the balance of production against needs (negative is short)
and why it did or did not plan a mine.

Whatever the values, computer players of level Average and up keep at least 3 constructors and one more for every 10
turns of the game, add a factory of their main type for every 50 material stored beyond 100 that they leave unused, and
put mines on land before sites that need water platforms.

In `settings.json` the rows are the settings `ai_economy_` plus `surplus_raw`, `surplus_fuel` and `surplus_gold` (the
surpluses), `stockpile` (Stockpile weight), `factory_divisor`, `factory_turns` (Factory every), `first` (Economy first),
`min_mines`, `mine_turns` (Mine every), `max_mines`, `surveyors`, `survey_coordination`, `defense_depth`,
`defense_orders`, `builders` (Mines per builder), `first_factory`, `mines_per_factory`, `mine_cover`,
`material_priority`, `survey_first`, `build_speed`, `early_defense`, `artillery` (Artillery turrets), `radar_cover`,
`ecospheres_early`, `ecosphere_ratio` (Eco-sphere share), `repair_giveup` (Give up repairs), `stealth_watch`,
`attack_margin`, `attack_gather` (Attack gathering), `points_chase`, `ecosphere_cover` and `factory_spare`.

#### Coordinated surveyors

Several surveyors of one team used to survey the same ground, each going for the nearest square without knowing where
the others are. With coordination on, a surveyor looking for its next square prefers one at least 4 squares away from
every other surveyor of its team and from the square each of them is heading for (a surveyor reveals the 3 x 3 squares
around it, 4 keeps the revealed areas apart). It is only a preference: when every square it could survey is near
another surveyor, or no better one turns up within a few more rings of the search, the surveyor takes the best of
those squares anyway. Coordination never stops a surveyor from surveying. It applies to the surveyors of the computer
players (the Coordinated surveyors row above, Off in the original game) and to the surveyors on automatic survey of
the human players (a surveyor in a transport is not counted). The latter is the `auto_survey_coordination` setting
(the Coordinated surveyors row of Rules > Auto units, `PREFERENCES` section of `settings.json`, 1 by
default and 0 for the original behavior). It is a preference, not saved with the game, read whenever a surveyor picks
its next square (so it changes in a running game at once), and off while Original game is on; nothing is sent in network
games, it only changes where your own surveyors go. The claimed squares of the surveyors are kept in the save files. A choice that coordination changed
is written to the log of the computer players.

#### Build speed

The original computer players build at x2 when the difficulty is Average or above and material is plentiful (a factory's
complex holds more than 100 material; a constructor or engineer builds a mining station or is nearly full and the
team needs no reserve), else at x1, never at x4. x2 uses 4 times the material per turn for half the turns (2 times in
all), x4 12 times per turn for a quarter of the turns (3 times in all). The Build speed row picks the rule:

| Choice | Meaning |
|---|---|
| By strategy | the choice follows the strategy of the team (table below), resolved when a build starts |
| Original | the rules above |
| x1 only | never faster, the cheapest |
| By need | x1, except mining stations and power generators / stations: x2, x4 when the team mines less material or fuel per turn than it uses; combat units from factories x2 while another team has more victory points; x1 for everything else while the team needs a material reserve (mining stations excepted) |
| Prefer x4 | x4 when the builder or the complex can pay the whole item, else x2 on the same test, else x1 |
| By surplus | a factory goes x2 when its complex holds more than half of its raw material capacity and x4 above three quarters; a constructor or engineer uses the same test on all complexes of the team and its own cargo must pay |
| Early rush | in the first 20 turns the fastest speed that can be paid for mining stations, power generators and stations, storage and the constructors and engineers factories build; everything else and later turns By need |
| Military x4 | combat units from factories x4, else x2, else x1, whatever can be paid for; everything else as Original |
| By spare mining | a factory (not a training hall) goes x4 when the raw mining capacity of the team (all mines at their maximum) exceeds the raw its buildings use now by at least the extra raw x4 costs a turn over x1, else x2 when it exceeds by the extra x2 costs (the same Economy report numbers as Factory spare), and its complex keeps 50 material after the start; x1 while the team reserves raw material; everything else as By need |

"Can pay" means that a constructor or engineer has the material in its own cargo, and that the complex of a factory
keeps at least 50 material (a quarter of its capacity when that is more) after the item. A builder never goes faster
than it can (training halls build at x1 only), roads are always x1, and in every choice but Original the difficulty
does not matter. The choice of every build is written to the AI log (`Build speed: team ...`) and the status of a
building or unit shows its speed (`at x4 rate`). By strategy gives:

| Strategy | Build speed |
|---|---|
| Defensive, Combined arms, Espionage, Vanguard, Apex, Sovereign, Builder, Creeper | By need |
| Missiles, Air, Sea, Tank horde | Military x4 |
| Scout horde, Fast attack | Early rush |
| Fortress | By surplus |
| Random (not chosen yet) | Original |

Whatever the choice, except with x1 only, computer players keep what they mine from getting lost in full stores (#372):
they build stores for material and gold as fast as the builder can and gold refineries at x2, and everything at x2 while
their stores for material are more than half full and at x4 above three quarters. They also order these stores in time,
for the material of the next 3 turns and the gold of the next 6, with x1 only as well.

A choice made in the dialog is kept when the strategy changes later. Presets do not change the build speed: applying
one keeps the build speed of the team, and a team with the values of a preset and any build speed still shows that
preset (so does choosing the Fortress strategy for a team).

#### AI economy presets

The Preset row of the dialog, the first one, applies a set of values for a style of play to all
computer players or to the computer player whose tab is open, which gets values of its own. The arrows
(or a click on the field) step to the previous or next preset, and the information line describes it. The field shows
Custom while the values match no preset; from Custom the right arrow applies the first preset and the left arrow the
last one. Like Defaults, a preset only sets the values in the dialog, Done keeps them. The presets are provisional: their values are first guesses that are to be tuned with test
games.

| Preset | Raw / Fuel / Gold surplus | Stockpile | Factory divisor | Factory every | Economy first | Minimum mines | Mine every | Maximum mines | Surveyors | Coordinated surveyors | Intent |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Balanced | 0 / 0 / 0 | 100% | 3 | Off | Off | 0 | Off | No limit | 1 | Off | the defaults, the original game |
| Expansion | 0 / 0 / 0 | 70% | 3 | Off | On | 4 | 30 turns | No limit | 2 | On | claims resources early with more mines and surveyors |
| Industry | 3 / 2 / 0 | 100% | 2 | 40 turns | Off | 2 | 60 turns | No limit | 1 | On | more factories, with a surplus to feed them |
| Turtle | 4 / 4 / 0 | 150% | 4 | Off | Off | 0 | Off | 12 | 1 | On | a slow and safe economy with a big reserve and few mines |
| Large Map | 0 / 0 / 0 | 80% | 3 | Off | On | 6 | 25 turns | No limit | 3 | On | many surveyors and early, growing mines for big maps |
| Fortress | 0 / 0 / 0 | 80% | 4 | Off | On | 6 | 5 turns | No limit | 2 | On | builds like a human fortress player: mines without pause, double turret cover, no army early |
| Early Economy | 0 / 0 / 0 | 80% | 3 | Off | On | 3 | 8 turns | No limit | 2 | On | more mines from the start while keeping a turret at every mine |

The same presets for the rows added later:

| Preset | Defense depth | Defense orders | Mines per builder | First factory | Mines per factory | Mine cover | Material priority | Survey first |
|---|---|---|---|---|---|---|---|---|
| Balanced | 1 | 1 | Off | Off | Off | Off | Off | Off |
| Expansion | 1 | 1 | 3 | Off | 2 | On | On | Off |
| Industry | 1 | 1 | Off | Off | Off | Off | Off | Off |
| Turtle | 1 | 1 | Off | Off | Off | Off | Off | Off |
| Large Map | 1 | 1 | 3 | Off | 2 | On | On | Off |
| Fortress | 2 | 2 | 2 | 4 mines | Off | Off | On | Off |
| Early Economy | 1 | 1 | 3 | Off | 2 | On | On | Off |

Every preset keeps Early defense, Artillery turrets, Radar cover, Eco-spheres early, the Eco-sphere share, Give up repairs, Stealth watch, Attack margin, Attack gathering, Points chase, Eco-sphere cover and Factory spare Off (by strategy), the original game.

### AI research

Each computer player researches in the research centres and buys upgrades with gold. The AI Research button of the AI
screen (AI... in More Preferences) gives it a weight for each research topic: Attack, Shots, Range, Armor, Hits, Speed,
Scan and Cost. The weights are a relative preference in percent, in steps of 25 from Off to 300%: 100% is the
behaviour of the original game, more favors the topic, less avoids it, and Off never picks it. They steer both the
choice of the research topic and which gold upgrade the computer player buys. Cost is Off by default because the
original computer player never researches it; every other topic is 100%, so the defaults are the original game.

| Preset | Attack | Shots | Range | Armor | Hits | Speed | Scan | Cost | Intent |
|---|---|---|---|---|---|---|---|---|---|
| Balanced | 100% | 100% | 100% | 100% | 100% | 100% | 100% | Off | the defaults, the original game |
| Firepower | 200% | 150% | 100% | 75% | 75% | 50% | 75% | Off | units that hit hard |
| Long range | 100% | 75% | 250% | 75% | 75% | 75% | 200% | Off | units that outrange and outsee the enemy |
| Armoured | 75% | 75% | 75% | 250% | 200% | 50% | 75% | Off | units that take a beating |
| Mobile | 100% | 100% | 75% | 75% | 75% | 250% | 150% | Off | units that move fast |
| Cheap units | 100% | 100% | 100% | 75% | 75% | 75% | 75% | 200% | researches cost, the only preset that does |

The dialog has the Computer row and the Preset row like the AI economy dialog (see above); the presets are
provisional and are to be tuned with test games. In `settings.json` the weights are the `ai_research_attack`,
`ai_research_shots`, `ai_research_range`, `ai_research_armor`, `ai_research_hits`, `ai_research_speed`,
`ai_research_scan` and `ai_research_cost` settings of the `AI_RESEARCH` section; single computer players have copies in
the `AI_TEAM_<number>` sections with the `team<number>_` prefix (see below). New custom and hot seat games take the
weights from the settings, all other games (campaign, scenario, network and games saved by older versions) use the
defaults (a network game has no computer players). The weights of a game are kept in its save files.

How they work: a research topic is chosen by the turns it takes, rated as the original computer player rates them
(range counts half, speed double), divided by its weight; a gold upgrade by its cost divided by its weight. A topic
above 100% is also bought for the other values of the unit types the computer player builds, not only for the value
its plans name, so a Long range player buys range for its tanks (gold cannot buy cost). When the weights change
the research topic the log says `AI research: team N researches topic X instead of Y`; with weights other than the
defaults each gold upgrade is logged as `AI research: team N upgrades topic X of unit type Y for Z gold` (topics
0 to 7 are attack, shots, range, armor, hits, speed, scan and cost).

### AI settings for each computer player

The AI dialogs (economy and research) have a tab All with the values every computer player uses, and a tab for each
single computer player with its color, number and name (in a game only those playing, on the setup screens all eight
teams; when the names do not fit, the tabs show the colors and the numbers). A computer
player without values of its own shows those of all computers dimmed; changing any of them gives it a copy of its
own, and Defaults on its tab gives it back the values of all computers. A computer player can so play with its own
economy and research weights.

In `settings.json` the values of single teams live in the sections `AI_TEAM_1` to `AI_TEAM_8`, under the names of
the shared settings with a `team<number>_` prefix, and `team<number>_ai_economy_custom` and `team<number>_ai_research_custom` switch them on. Save files keep them next to the values of all computers, which
older versions of the game still read.

### Level of each computer player (per-team AI difficulty)

A game has one computer level (Clueless, Apprentice, Average, Expert, Master, God: the Computer Opponent box of the
Options Menu, kept in the save). Each computer player can have a level of its own instead; "Game" means the level of the
game, which is the default, so games that choose nothing play exactly as before. Everything that depends on the
difficulty follows the team that it is about: what a computer player builds, upgrades and attacks, what its units risk,
how fast its factories build and what its upgrades cost, and how much its mines produce (Master x1.25, God x1.5).
Computer players do not cheat: they do not see units that are out of their sight.

- **Choose Player screen** (custom and hot seat games, also teams 5 to 8): every computer player has a Level field left
  of its team number. A click steps through Game and the levels. The names that do not fit the field are written in the
  small font. The choices are kept in the `TEAMS` section of `settings.json` as `<color>_team_computer_level` (0 Game,
  1 Clueless ... 6 God).
- **Outside a game** the AI Difficulty button of the AI screen (More Preferences from the main menu, AI... on the
  Options Menu) has the Level of all computers only: the setting `opponent` that the next game starts with, the same as
  the Computer Opponent choice of the Options Menu.
- **In a running game** the AI Difficulty button of the AI screen (More Preferences, AI...) lists All computers (the
  level of the game) and every computer player, each with its level; that of one team can go back to Game. Done applies the changes from the next computer turn, Revert goes back to the values the
  dialog was opened with. Campaign, scenario and network games keep their values: the rows are shown dimmed.
- **Save files** keep the level of the game and of every team that has its own in the `ai_difficulty` block of the save
  file extensions; the cheating values that earlier versions stored there are read and ignored. The difficulty list of
  the save file header also holds the level of each team; older versions of the game ignore it.
- **Network games** use the level of the game for every computer player (the game state must be the same on every
  computer), so the fields are not shown on the Choose Player screen and the rows of the dialog are locked.

### AI strategies in a running game

In games against computer players the AI Strategy button of the AI screen (More Preferences, AI..., not in network
games) lists every computer
player with its team colour, its clan and its AI strategy; the arrows (or a click on the strategy) pick another one of
the 16 strategies (Defensive, Missiles, Air, Sea, Scout horde, Tank horde, Fast attack, Combined arms, Espionage,
Fortress, Evolved Auto, Vanguard, Apex, Sovereign, Builder and Creeper), Revert goes back to the strategies the dialog was opened with and Done applies the changes. The
clan of a team cannot change in a game. A new strategy applies at once: the computer player keeps its units and plans,
but from then on builds, upgrades and lays mines for the new strategy (its weights for the units to build, the
greenhouse ratio and the minefield density are drawn again). The strategy is part of the save file, so a game saved
afterwards keeps it.

The Fortress strategy builds like a human fortress player: mines first and without pause, two turrets of each type
(gun, anti aircraft, missile) around every building, many engineers, and no factory before 4 mines. It starts with 2
surveyors, 3 constructors, a scanner and engineers, and no tanks. A computer player on Auto
picks it only on island maps. Choosing it also sets the Fortress preset of the AI economy and the
Armoured preset of the AI research as the values of that team (in the AI Strategy dialog the values of the running
game, in the Choose Player screen the values new games start with). Choosing another strategy afterwards leaves those values
alone, and the AI Economy and AI Research dialogs can change them.

The evolved strategies Vanguard, Apex and Sovereign come from the AI evolution and commander training runs
(tools/aitest). They build and defend like Defensive and set the team's AI economy values (Surplus fuel, Stockpile 10,
Mine cover, Artillery turrets, Give up repairs, Attack margin 150, Attack gathering 100), research weights (Attack 225,
Scan 275, Cost 25) and economy phases (early until turn 35, mid until turn 75). Apex and Sovereign also steer
economy, research and production every few turns with a built-in trained commander network. Evolved Auto picks one of
the three, Builder or Creeper when the game starts. [ai-presets.md](ai-presets.md) compares the four in detail.

Builder and Creeper answer enemies that outrange them: as soon as one of them has seen an enemy tower, siege unit or bomber that reaches about as far as
its own weapons, it puts half of its upgrade gold and all of its research into range until it is ahead again, and mines more
gold for it. When its missile launchers outrange the towers it knows, it builds more of them.
Both start with cover against early rushes: their engineers build two gun turrets at x4 and a radar and a missile turret at x2 before anything else.
Builder goes further against towers: as soon as it knows an enemy tower it wants 12 missile launchers and builds more heavy vehicle plants for them.

The Creeper builds up like Builder and then pushes a chain of towers toward the nearest enemy mine it knows (without one, the nearest enemy building). Each new missile
turret stands just inside the reach of an older one, gets a radar, a gun turret and (once enemy aircraft were seen) an
anti-air turret beside it, and is connected to the base with connectors, so that it can be upgraded. Up to four engineers
build these towers at the same time, at up to x4, so that they soon cover each other. The chain only goes
where the ground is in view and out of reach of known enemies, and stops when the material is short. It needs a way
over land; without one the Creeper plays like Builder. It is at its best in elimination games and in games with a turn limit of 200 or more.
In games decided by points (turn limit or score) Builder and Creeper count the points of all teams, and when another team
is heading for more, they build more eco-spheres before other things.

A computer player left on Auto (from level Average up) picks its strategy by the kind of map: the share of all land in
the largest land mass makes the map a continent map (65% or more), an island map (45% or less) or a mixed map, and the
team picks at random among the strategies that did best on that kind of map in the AI tests: on continent maps Combined
arms, Fast attack, Missiles, Vanguard or Apex, on island maps Vanguard, Air, Apex or Fortress,
on mixed maps a blend of both. In games with Elimination as the victory condition or a turn limit of 200 or more the Creeper is one of them too, except on
continent maps under 128 x 128 squares. In Elimination games on larger continent maps Apex is picked only rarely. A strategy that another computer player already plays is a third as likely. The game
log names the map kind ("Auto, map kind continent"). Clueless and Apprentice computer players keep the original choice
by map scores. A strategy you choose for a team is always played as before, unless the map rules it out.

## Saving and bug reports

### Autosaves

The game saves slot 10 (`save10.dta` for custom games, `save10.hot` for hot seat games) at the start of every turn when
the Auto Save preference is on. The autosave it replaces is kept as `save10.bak`, the one before as `save10.ba1`, then
`save10.ba2` and so on. The Autosave backups row of Rules > Safety (`autosave_backups` in the `PREFERENCES`
section of `settings.json`) says how many backups are kept; it defaults to 6, as in earlier versions, and ranges from 1
to 50. It is read at every autosave. Lowering it deletes the older backups at the next autosave, not before.

### Safe saving

Saves are written to a temporary file (`save1.dta.tmp`) and only replace the old save once the whole file is written and
flushed to disk. When saving fails, for example because the disk is full, the game shows a message and the previous save
in that slot is kept. The autosave backups only move up one place after the new autosave is complete; a failed autosave
leaves the autosave and its backups as they were. Saves end with a checksum; older versions of the port ignore it. A
save whose checksum does not match, or that is cut short or holds values that cannot be right, is not loaded: the Load
menu marks it DAMAGED, and loading it shows a message instead (from a running game, a file the checksum already shows as
damaged leaves the game as it was; damage found later in the file returns to the main menu, as the game was already
cleared for the load). Saves of older versions have no checksum and are loaded as before, with the other checks. The
settings.json file and the loadouts are written the same way, and a settings.json that cannot be read is kept as
`settings.json.broken` before anything else is written.

Release builds write a failed internal check ("Assertion failed: ...") once to the log and go on, instead of stopping
the game with a dialog box; debug builds still show the dialog.

The Autosaves button of the Files screen (in a game and from the main menu, not in network games) lists the autosave
and its backups, newest first, with the name, the turn and the date of each file. Click a row, or move the selection with
the arrow and Page keys, and press Load to play from that file; the arrow buttons scroll a longer list. The backups
cannot be saved over from this screen.

Each slot of the Load and Save screens shows the turn of the save and the date and time the file was written
("T12 2026-11-10 09:11") above its name, where the original game showed the file name. The turn is read from the save
itself; the Autosaves list uses it too (for files whose name does not end with the turn). Saves of the original game
show the date only.

### Safe AI turn save

A game saved while the computer players are taking their turn, or while units are moving or fighting, catches them half
way: a unit between two squares, a computer player half through its plans. With "Safe AI turn save" set to On in the
Rules dialog (`safe_save` in `OPTIONS`, 1 by default) such a save waits: the game says it will save as soon as the
computer players are done, and writes the save at the start of your next turn (in simultaneous moves when the computer
players have ended their turn and no unit is busy: moving, firing, landing, loading or unloading, entering or leaving a
building, or waiting for its path). It waits as long as that takes; after five seconds the log names the unit it waits
for. Asking for another save replaces the waiting one; opening the save menu while a save waits offers to cancel it;
loading or starting a game drops it. Quick saves wait the same way.

Autosaves are written at the start of a turn, after the turn's production and before anyone moves; in single player and
hot seat games also before the computer players begin their turn, so a load of the autosave starts the turn exactly like
the game that went on (network games keep the original order). The end of a turn waits for air units that are landing,
taking off, loading or unloading and for units between two squares, so these are never caught by the autosave. Loading a
game does not write an autosave: the autosave and its backups keep the game played before the load until the loaded game
reaches its next turn (network games still write one right after a load, their desync recovery uses it).

With the rule on the random numbers also continue alike: the game goes on after a save with the random numbers a load of
that save starts with, and the seed follows from the game (not the clock), so reloading a save replays the same dice.
The computer players rebuild their plans when a game is loaded, so a loaded game can still play differently from the
game that went on. Unlike the other rules it also works in campaign games: it applies to every game you save or load
except network games (which keep their shared seed) and is not kept in the save file.

Saves keep units that are in the middle of an action as they are, whatever the rule says: a unit saved between two
squares or on its way along a path carries on after the load, a bulldozer keeps clearing. Only a path the game was still
looking for is not saved; that unit stops and waits for a new order. Saves of older versions stop every moving unit on
its square when loaded, as the original game did. A unit waiting for its turn to fire when the game was saved fires
after the load. Every unit has an id of its own: with 8 teams the alien derelicts used to get the ids of team 1's units,
which mixed the two up in saves and network games; a load of such a save gives the alien units new ids (the log names
them).

After every load and at the start of every turn the game checks that the units, the map and the containers agree (units
on their squares, nothing left on a square it has left, transports and depots counting the units inside them, no unit
still busy when a turn starts) and writes the result to the log as "UnitAudit" lines. It only reports; nothing is
changed.

### Remove lost units

The game keeps a list of the units on each map square. A unit in the middle of a step is listed on its square and on
the next one. Save files did not keep which units were in the middle of a step, so a game saved while a unit (an
auto-surveying surveyor, for instance) was half way into its next square kept an entry of that unit on the square after
loading; older versions also forgot the second entry when a moving unit was picked up by an air transport or stored in a
building. Such a square keeps an entry of a unit that has left it or was destroyed later: a surveyor with no hits left that cannot be removed. This version clears
that entry when a unit is picked up or stored and keeps the in-transit state in the save files. With "Remove lost
units" set to On in the Rules dialog (`repair_lost_units` in `OPTIONS`, 1 by default) loading a game also removes
entries of units that are no longer in the game and entries on squares where a unit is not. This setting applies to
every game you load (it is not kept in the save file) and not to network games; each removal is written to the log
as `Map hash: removed ...`.

### Game replays

With Save a replay (Rules > Safety, `game_record`, on by default) the game writes a replay of itself: what
every team does, turn by turn: what each builder and factory builds and at which speed, where the units go and what they carry,
stores and income, the research centers' topics, the upgrades paid for, who hit and destroyed whom, and what each team
saw: the area it scans, the enemies it sees or lost sight of, and whether it saw who fired at it. Also in the replay:
the way of every unit, the order of all moves, shots and jobs, ammo, rubble, the deposits of the map and what each team
surveyed, and the turns left for research. Replays are made to look at a finished game and to compare your choices
with those of the computer players. Saving one does not change how the game plays.

Every game has a file of its own, `game_records/DATE_TIME.maxrec` in the game folder (the folder of `settings.json`),
which grows by a few KB each turn: about 1.5 megabytes for 160 turns with four teams. Next to it `DATE_TIME.maxsaves`
keeps a packed save of the first and of every 10th turn, about 1.6 megabytes for 160 turns, so a game can be played on
from there (Restart in the replay, below). A map that did not come with the game, such as a random map or one from the
map editor, is packed into it as well (about 0.5 megabytes more), so the replay works without the map installed, also
on another computer: copy both files. Replays begun with an older version do not have the map. Delete the files
whenever you like, on the Game Replays screen or in the file manager; a game whose replay is gone begins a new one.
Save files do not grow, they only hold the name of the replay.

The switch belongs to the game, so each game can have a replay or not:

- Rules... before a game (main menu, Options Menu) sets what new games start with.
- Rules... in the Preferences of a running game switches the game you are playing. Switched on in the middle of a game,
  the replay starts with the state of that turn; switched off, the turns until you switch it on again are missing.
- A save keeps the switch of its game. A game saved before this existed takes the setting.

A game that is loaded goes on in the same file. When you load a save from a turn that the replay has already gone past,
the game asks what should happen to the replay:

- **Overwrite the replay:** it goes on from the turn of the save, its later turns are lost.
- **Create a new replay:** the turns before the save are copied to a new replay, which goes on from there. The old one
  stays as it is. This is what is marked at first.
- **Turn off the replay:** the game goes on without one, the old replay stays as it is. Save a replay (Rules in the
  Preferences) switches it on again, with a new replay.
- **Cancel:** the game is not loaded.

Overwrite removes the later turns as soon as the save is loaded, so the same save does not ask again until you have
played on from it. The other choices change files when the first turn after the load ends, and so does Overwrite when you
restart from a replay. There is no question when no finished turn would be lost, in network games, and when the game
has no replay or its file is gone. A replay that was loaded into with an older version can hold turns that were given
up; the reader leaves them out.

The files hold what all teams do, also what you could not see in the game, so look at the
replay of a running game only if you want to know. The replay of a network game has only your own team, without the
deposits of the map and without saves.

The Replays button at the top right of the Load screen (main menu Load Game, and the Files menu in a game; not in network
games) opens the Game Replays screen. The list on the left shows date and time each game began, its last turn and its
map, the newest first; a click selects a replay, the arrow keys, Page Up and Page Down move through the list, the mouse
wheel scrolls it. On the right are:

- the map with the units and buildings at the end of the replay, in the colors of their teams;
- map size, the turns in the replay, whether you won, lost or left the game, the game version and the size of the replay
  with its saves;
- each team with its clan, units, buildings, the enemy units and buildings it destroyed, and its own that were lost. A
  computer player goes by its strategy. Roads, connectors and mines do not count.

Show all teams at the bottom right of the map (a click, or the A key) shows or hides the other teams. It is on for a
game that is over and off for one that is not, so a look at the list gives nothing away: the numbers of hidden teams are
"-" and the map has only your own units (none when several human players share the computer). Each time you select a
replay it starts that way again. The replay of a network game has only your own team, so there is nothing to show.

A click on the small box of a row (or Mark, or Space) marks the replay; Delete deletes the marked replays with their
saves, or the selected one when none is marked, after a question. Folder opens the folder of the replays, Return (or
Esc) goes back to the Load screen. Help explains the parts of the screen.

### Replay of a game

A replay plays a game again turn by turn on a simple map, with a war diary beside it. It opens with the Replay button
on the end screen of a game, and with the Replay button (or the R key) on the Game Replays screen for the
selected replay. It uses the whole window, so a larger window has a larger map. Watching changes nothing in the game
or the replay.

- **The map** shows units as small and buildings as larger marks in the colors of their teams, as they stood at the end
  of the turn. A white cross is a unit or building destroyed in the turn, a yellow frame the place of the diary line of
  the turn.
- **The teams** with their units, buildings, points (in a game for points), the enemies they destroyed and what they
  lost up to this turn; a small window leaves out some columns. A click on a team shows only what that team saw, the
  rest is dark, and the diary has only what it could know; a second click shows everything again.
- **The war diary** tells the game in short lines: the first shots, the first unit of each armed kind, heavy losses,
  lost mining stations, captures, a new leader in points, teams that are out and the winner. A click on a line goes to
  its turn.
- **The slider** goes to any turn, red marks are turns with losses. The buttons below go to the first turn, play
  backwards, one turn back, play or pause, one turn on, to the last turn, and change the speed (1 to 16 turns a second).
- **Export** writes the diary as `DATE_TIME.html` next to the replay, to read or share it in a browser. Delete on the
  Game Replays screen deletes it too.
- **Restart** (when the replay was opened from the Game Replays screen) plays the game on from a turn of the replay. The
  start of the first and of every 10th turn is saved with the replay; white marks at the lower edge of the slider show
  these turns, and the button takes the last one up to the turn shown. The game loads like a saved game, and you choose
  what happens to the replay as for a save of an earlier turn (see Game replays): overwrite it from there, go on in a new
  one that has the turns before, or go on without one. A map that is not
  installed, but kept with the replay, is added to your `maps` folder; the question says so, and a map of yours with the
  same file name stays as it is. Without either the game cannot be restarted. In a running game Restart leaves that game
  like loading a save does, so save it first. Replays of network games have no saves, so there is no Restart.

| Key | Does |
|---|---|
| Space | play or pause |
| R | play backwards |
| Left, Right | one turn back or on |
| Page Up, Page Down | 10 turns back or on |
| Home, End | first or last turn |
| + and - | faster or slower |
| E | export the diary |
| S | restart from the last saved turn up to the turn shown |
| ? | help |
| Esc | back |

A replay shows no more than the Game Replays screen: for a game that is not over only your own team's view, unless Show
all teams is checked there, and for a network game only your own team. The button is off when nothing may be shown, e.g.
for a running game with several human players at one computer.

### Reader for game replays

`tools/gamerecord/gamerecord.py` (Python 3) shows a replay turn by turn, see `docs/game-record.md`. It shows all teams,
also of a game that is not over.

### Bug reports

One key press collects what is needed to reproduce a bug. The key is F12 by default (the Bug report row of
Controls > Keys, `hotkey_bug_report`, None switches it off); it acts once for every press, not while it is held,
and works during a game on the map, also while the computer players play (then without `game.dta`: press it again in
your turn for a save).
With Mark bug reports (`bug_report_marking`, Rules > Safety, on by default; not in network games) the
key first stops the game, and a yellow note at the top of the map says what to do: a click on a unit marks it (yellow
frame, a 2x2 building as a whole), a click on an empty square marks the square (red cross), Shift + click marks the
square under a unit, and a click again takes a mark off. Enter goes on to a dialog for a description (five lines that
wrap as you type, Enter to the next line, it may stay empty); OK saves the report, Esc or Cancel in either step drops it.
With the switch off the key saves the report at once, as before.

The game creates a new numbered folder `bugreports/001`, `002` and so on in the game folder (the folder of
`settings.json`), always the number after the highest one, and a message box tells where it is:

| File | What it holds |
|---|---|
| `screen.bmp` | the screen as you see it, taken before the message box appears |
| `marks.bmp` | the map with the marked units and squares, when there are marks |
| `game.dta` | the game, saved the way the Files menu saves it, also while units are busy (not in network games) |
| `stdout.txt`, `ai_log.txt`, `ai_log.prev.txt` | copies of the logs, when they exist |
| `settings.json` | a copy of the settings |
| `units.csv` | every unit on the map, one row each: id, type, team, square, order and state, task, hits, ammunition, shots, speed, cargo, auto modes, claim of an auto unit, target, builder or transport, name (#291); opens in a spreadsheet |
| `info.txt` | game version, date and time, turn, map, play mode, the teams (human or computer, difficulty), the selected unit, the mouse position on the map in grid squares, the marked units ("Units of interest": type, name, id, team, square, hits, order) and squares ("Points of interest", with what stands there), and at the end the line "Description:" with the description |

The Bug reports button of the Load screen (from the main menu or the Files menu) opens the bug report viewer, see Bug
report viewer. To load the saved game on another computer, copy `game.dta` into the save folder (the game folder) as
`save10.dta` (or another free slot; `info.txt` names the file name for the kind of game, such as `.hot` for hot seat
games) and load it from the Load menu. A game on a custom map needs that map in its `maps` folder. To send a bug report, write what went
wrong at the end of `info.txt` (after "Description:") and send the whole folder (zipped), or at least `screen.bmp`,
`game.dta` and `info.txt`. Debug builds also have the test command `[BUGREPORT]`, which saves a report at once.

After a crash, the next start of the game asks once at the main menu whether to make a bug report from the saved crash
files; Yes makes a numbered folder like the key does, with the crash file and the logs, and shows where it is. The
question can be switched off (Crash report prompt, `crash_report_prompt`, Rules > Safety, on by default).

### AI log

The AI log writes down what the computer players decide and why: their tasks, their attacks (state, target, damage they
have and need), which tasks hold their units, and the units that leave a target alone. It is in every build and off at
every start of the game. Type on the map, the way the cheat codes are typed (upper or lower case):

| Command | What it does |
|---|---|
| `[AILOG ON]` | starts the log; a message shows the file |
| `[AILOG OFF]` | stops it |
| `[AILOG]` | shows whether it is on, with its limit and filter |
| `[AILOG FIND text]` | writes only entries that contain the text |
| `[AILOG UNIT id]` | writes only entries that name this unit |
| `[AILOG ALL]` | writes all entries again |
| `[AILOG LIMIT n]` | entries per file, 65535 at first; 0 keeps everything in one file |

The file is `ai_log.txt` in the game folder (the folder of `settings.json`), with a line for each new turn. When it is full
or the log starts again, the old file becomes `ai_log.prev.txt` and an older one of that name goes. The log stays on until
you switch it off or leave the game program, also when you load another game. It does not change how the computer players
play, and while it is off it costs no time that can be measured. Bug reports take both files along. It tells what your
opponents plan, so it cannot be used in network games.

### Bug report viewer

The Bug reports button at the top right of the Load screen (main menu Load Game, and the Files menu in a game; not in
network games) opens a screen with the bug reports of the game folder (#278). The list on the left shows each report's
number, turn ("crash" for a report made from a crash) and date, the newest first; a click selects a report, the arrow
keys, Page Up and Page Down move through the list, the mouse wheel scrolls it. The view on the right shows what the
selected report holds, chosen with the row under it: Screen (`screen.bmp`), Marked (`marks.bmp`), Info (`info.txt`),
Log (the end of `stdout.txt`) and Settings (`settings.json`); in a text the mouse wheel scrolls and a click on the upper
or lower half turns a page. Folder opens the report's folder in the file manager of the system. Under the row a summary
gives the number, turn, date and map, how many units and squares were marked, whether there is a game file, and the
first line of the description.

A click on the small box of a row (or Mark, or Space) marks the report; Delete deletes the marked reports, or the
selected one when none is marked, with all their files, after a question. Load (or Enter) loads the game saved with the
selected report, as the game was when the report was made; Cancel (or Esc) goes back to the Load screen. Help explains
the parts of the screen.
