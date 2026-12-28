# What's new in this M.A.X. Port

A short tour for players, screen by screen. Everything new can be switched off, and one check box,
**Original game** in More Preferences, turns every new rule off at once. The full list with every detail is in
[changes.md](../changes.md); the settings are in the [manual](MANUAL.md).

## Before the game

- **Up to 8 teams.** Custom and hot seat games take up to 8 teams (yellow, orange, purple and indigo join the original
  four); network games take 8 players too.
- **Maps.** Play custom maps (Custom on the Planet Select screen), make a random map (Generate, with a live preview), or
  draw your own in the map editor (Edit): land, water and rock brushes, coastlines drawn for you, undo and redo.
- **Landing site.** The box on the site screen also shows the map size and how far the mining station is from each
  edge; a button under Cancel limits the sites to the even or odd ones that line up with the emphasised grid lines.
- **Computer opponents.** Choose each computer's clan, strategy and difficulty level (Clueless to God), keep them away
  from your landing site (Computer opponent distance), or place them yourself (Pick computer sites). In a running game
  AI Difficulty (More Preferences, AI...) changes the level of all computers or of one; before a game it sets the level
  of all. Computer players do not cheat or see units out of their sight.
- **AI rules.** Say which of the new rules the computer players use too (Rules > Computers): repair units that
  upgrade, builders that fill up at the store while they work, supply trucks that bring material to builders.
- **Loadouts.** Save and load your Purchase Menu shopping as a loadout, and give each computer player a loadout of its
  own (Loadouts on the Custom Game Menu).
- **Ending the game.** "Elimination only" plays until one team is left; nearly dead teams can be removed automatically
  (Rules > Game).

## On the map

- **Quick actions.** Fill (Q) and Empty (E) builders and supply trucks at a complex; Repeat build (C); the engineer's
  Square build; Max Material on the mining allocation screen; default build speeds for builders and factories.
- **X-fer through units.** X-fer, Fill and Empty reach a complex or another unit through your units that stand in
  between, as through a connector. The units in between keep what they carry.
- **Faster building.** The build menu says what x2 and x4 save and cost. K builds the type of the building under the mouse
  again. Builders with Auto on fill themselves when they stop next to a complex. Building sets show their plan and can be
  rotated (R) and mirrored (M) before you place them.
- **Build orders on the move.** Build, or a build key, for a builder that still moves waits until it has stopped.
- **Clear answers.** Rest the mouse on a square where the cursor says no and a short text tells why ("Out of range by 2").
  Click a unit on auto and it tells what it does or waits for. "(+1)" after a unit's name means that another click
  reaches one more unit on the square, for example a tank under an air transport.
- **Drag the map** with the middle mouse button.
- **Control groups.** Ctrl + 1-9 stores the selection, Alt + 1-9 selects it, a second Alt + number centres the map on it.
- **Follow.** A unit follows another of your units at the same distance.
- **Rally point.** Rally in a factory's menu, then a map square: the factory's finished units leave by themselves and
  go there (or to the nearest free square).
- **Constructors and engineers:** Auto transfer takes missing material from a storage next to the builder; constructors
  build a line or a 4x4 block of buildings one after the other (Path and Square) and, with their own rules, roads,
  bridges and platforms in 2x2 blocks (Rules > Builders). A builder at work on a 2x2 site can now be reached from any of its
  four squares.
- **Behavior panel.** Behavior in the top bar sets the mode new units of each type start in: Wait, Auto, Repair or Sentry.
- **Turrets back on sentry** (Rules > Game, off by default): a turret that you ordered to attack goes back to the mode
  of its type in the Behavior panel when the attack is over.
- **Turret and sentry rules** (Rules > Game, all off by default): a Stop button ends a turret's attack; turrets and
  land and sea units on sentry fire at enemy buildings in range at the end of your turn, the most dangerous first (not
  in network games); a BLD ATK button next to Sentry picks which units do it.
- **Top bar.** Move continues every unit that still has a path; Tasks lists unfinished things in three groups
  (waiting builders, idle builders and surveyors, idle factories, damaged units ...) and jumps to them; End Turn can
  ask first.
- **Events panel.** A tab at the right edge of the map (or the key Home) opens a list of what happened since your last
  End Turn: units lost and hit, enemies spotted, firing and destroyed, with a line where your turn started. Click an event
  to go there. Check boxes hide the kinds you do not want, and saves keep the list.
- **Cycle buttons.** Next to Play/Pause: pick a kind (W waiting builders, B idle builders, S idle surveyors, D damaged,
  M moves left, O and N buildings switched off, F idle factories) and step through those units.
- **Research screen.** For the topic under the mouse: the points spent so far and those to go to the next level. A
  checkbox sets the default topic of new research centers. The Points and Turns buttons spread the centers evenly over the
  topics, or so that the topics finish their level on the same turn, and keep doing it as centers come and go.
- **Mouse wheel** scrolls every list: reports, build menus, upgrades, cargo, save and load, settings, sliders.
- **Key list.** A Key list button on More Preferences, and F9 in a game, list every key with its current key, also the
  ones you changed.
- **Unit menus in three styles.** As before, in colored groups, or in colored groups with sub-menus for cargo, joining
  other units and upgrades (Displays > Units). The keys stay the same.
- **Paths button.** In place of Names: shows on the map where all your units are going, whom they follow, the rally
  points of your factories and what your builders still have to build. The key above Tab (`) switches it, or shows it
  while you hold it. Unit paths can be triangles as before, one straight line, or lines along the way (Displays, Status
  marks). The names are a switch there.
- **Numbers at the ends of build lines.** 1, 2, 3 ... mark where each line ends that you lay out for a builder.
- **Remembered display buttons.** Survey, Hits, Scan, Status, Ammo, Grid, Colors, Range, Paths, the minimap buttons and the
  zoom stay as you left them: a new game starts with them and a save keeps them.

## Units that work by themselves

An Auto button in the unit's menu (Rules > Auto units):

- **Surveyors** share the map instead of surveying the same squares; with Surveyor coverage on they mow it lane by lane.
- **Bulldozers** clear the nearest debris and bring the material home.
- **Repair units** repair (and with "Repair units upgrade", upgrade) the nearest units; **supply trucks** bring material
  to builders that will run short; **scouts, AWACs and fast boats** explore what you have not seen for longest.
- **Work areas:** Shift + Auto gives a unit a rectangle to stay in.
- Auto units keep out of known enemy fire, and each kind can move at the start or the end of your turn (Controls).
- **Attack history** (Rules > Auto units, off by default): your team remembers where its units were attacked, and auto
  units keep out of those places for a number of turns, or until you see the place again with no enemy there. Type
  `[AUTOHIS]` on the map to see the areas outlined.

## Seeing what happens

- **Map marks** (Displays): switched-off buildings, debris with its value, upgradeable buildings and units, idle
  builders, grid lines, storage and mining bars (in the colour of what is stored, if you like), an "A" on auto units,
  lost production, full stores, the turns left on building sites and factories. Survey numbers come
  in three styles: as in the original game, large in an open ring, or small in the corner of the square; the last two
  leave the unit below visible.
- **Other builders' lines:** drawing a line or a square for an engineer also shows, as dashed frames, what your other
  builders still have to build.
- **Danger marks:** your units in range of an enemy blink when an enemy is selected (or always); held keys draw the
  ground, air and scan ranges of all your units or of the enemy's.
- **Under attack marks:** the minimap blinks where your units were hit or lost since your last turn.
- **Idle cost.** The Begin turn message says how many builders and factories had nothing to do last turn and how much
  material was lost; the Economy tab has the charts.
- **Reports:** an Economy tab with charts of your economy over the game; the Messages tab can hide kinds of messages,
  and a double click on a message centres the map on it.
- **Turn overview:** the corner window can show last turn's summary (stores, units built and lost, score).
- **Warnings** before a new building traps a builder or a bulldozer picks up more debris than it carries.
- **Colours:** every mark and circle has a colour button.
- **Ranges on grid lines:** weapon and scan ranges can follow the grid lines instead of a circle, so you see exactly which
  squares are in range (Displays > Map; off by default).
- **Remember enemy buildings and mines:** what you saw stays on the map, dimmed, when it goes out of sight, with the turn
  you last saw it (Displays > Enemies; off by default).
- **Danger at the stop:** rest the mouse on a square to see how much damage the enemies you know of can do to the selected
  unit where it stops this turn (Displays > Enemies; off by default).
- **Strategic view:** zoomed far out, units are clear symbols in their team's color instead of tiny pictures (cross =
  turret, diamond = armed, ring = builder, arrow = aircraft). Buildings keep their picture in a frame of that color.
  Farther out they are squares, and a number counts units close together.

## Rules (More Preferences > Rules)

Small changes of the original rules, each a switch (on unless noted): builders at work can trade material, units at work
on a 2x2 site can be hit on any square of it, engineers building lines
wait for the one in front, transports pick up a builder waiting in its finished building, a complex uses its mines'
spare capacity, and repair units can upgrade units next to them (off by default).
In network games everyone plays by the host's rules.

## Computer players

- They plan their economy better (mines first, fuel, upgrades, rich ground, gold), and many
  loops that wasted their turns or stalled the game are gone; their turns are much faster.
  Fast computer turns slow down to the normal speed while a computer unit you can see moves on your screen (Slow AI in
  your view, Controls > Turns, moves).
- The AI screen (More Preferences > AI) sets how they run their economy (presets such as Expansion,
  Industry, Turtle, Fortress) and research, for all computers or each one.
- Builder and Creeper answer enemies that outrange them: they buy and research range until their missile launchers and
  turrets reach farther than what they have seen. Builder also brings many more missile launchers against towers.
  Both put up their first turrets and a radar at once, so an early rush no longer finds them without cover.
- Computer players no longer lose what they mine for want of room: they build stores in time and build faster while
  the stores fill up.
- **Favorite unit** (Rules > Computers, off by default): some computer players put most of their gold and
  research into one attack unit and build more of it: tank, missile launcher, assault gun, ground attack plane or scout.
  You choose how likely that is, how much of the gold it takes, which units can be picked,
  and whether the strategy names the unit (Air the plane, Fast attack the scout ...).

## Saving and safety

- Autosave keeps backups (Autosaves screen); saves asked for during computer turns wait for a calm moment; loading
  repairs damage left by older versions; F12 writes a bug report with a screenshot, the save and the logs.
  `[AILOG ON]`, typed on the map, writes down what the computer players decide and why.
- **Game replays.** Every game writes what each team did and saw per turn to a file, with a save every 10 turns, to look
  at your own play after the game (`docs/game-record.md`); Save a replay in the Rules dialog switches it for each
  game. The Replays button of the Load screen lists the games with map, result and team numbers, and deletes replays.
- **Replay with war diary.** Replay on the end screen, or on the Game Replays screen, plays a recorded game turn by turn
  on a simple map: play, pause, backwards, faster, or drag the slider to any turn. Click a team to see the game through
  its eyes. The war diary beside the map tells the story of the game, a click on a line goes to its turn, and Export
  saves it as a page for the browser. Restart plays the game on from the start of the first or of any 10th turn, to try
  another way. New replays keep a random or custom map with them, so they also play where
  the map is not installed.
- **Settings in tabs.** Rules, Displays and Controls have tabs with groups of related settings, check boxes for the switches and
  a larger help text. The keys are the last tab of Controls. Defaults and Reset color change the open tab only, Cancel
  drops the changes of all tabs. The AI economy fits on one page, with a tab for each computer player.
- **Own color for upgradeable units**, apart from that of upgradeable buildings.
- Every new text is in English, French, German, Italian, Spanish and Russian.
