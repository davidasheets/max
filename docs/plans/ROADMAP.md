# M.A.X. Port feature roadmap (branch max-updates)

Status 2026-12-26: **AI version 63** (the third merge of klei1984/max, `9078eb91`). Open are the items below and the features that David picked. The 35 items that were done, or built and tested without a gain, moved to the history file on 2026-12-25; what they left unsolved is in 310, 318 and 364.

Done items, finished sets, the in-game verification log, old per-item plans and the map editor notes are in
`docs/history/roadmap-history.md`; read it only to look up something specific (an item number, a commit, why a choice
was made). New items take the next free number (369).

Read `docs/plans/DEV-NOTES.md` first for the environment, editing rules, test harness and delivery steps, and
`handoff.md` for the current state.

Routing legend:
- **Sonnet**: hand to a Sonnet subagent with a short spec (pattern already exists in the code).
- **Plan -> Sonnet**: the coordinating Opus session writes a detailed plan into `docs/plans/batch-<x>.md`, then hands
  it to Sonnet; Opus reviews the diff and tests in-game.
- **Opus**: needs investigation or judgment all the way through (AI behaviour, network, save state, exploits, art).

Menu rule (David 2026-11-30): when a new item would give a menu or dialog page too many rows, consider moving it to
another page or splitting the page; when splitting, look across all menus for the most logical new layout.

## Open work sets

Order agreed with David on 2026-12-25. Sets AM (replay and strategic view) and AN (faster building) are done. The two lists alternate: one feature set, then one
AI item. No code changes while a test plan of David's runs, so the plans go between the sets. An arrow means "first this,
then that".

**Features**

| Order | Set | Items | Why together, why here |
|---|---|---|---|
| 3 | AO. Clear answers | 340, 342, 356, 341 | small, and useful in every game |
| 4 | AP. Fog and danger | 322 -> 357, 323 | 322 and 357 work the same way; 322 has a prototype |
| 5 | AQ. Big building plans | 331 -> 336, 351 -> 350 | each step builds on the one before |
| 6 | AR. Supplies | 334 -> 344, 353 | the trucks (344) must respect the reserve (334) |
| 7 | AS. Unit orders | 355, 354, 358 | 354 and 355 belong together |
| 8 | AT. Saves and notes | 328 -> 329, 361, 360 | the card (329) shows the notes (328) |
| 9 | AU. Unit stories | 324 -> 325, 326 | the stripes need the kill count of 324 |
| 10 | AV. New games | 359, 338, 332 | only matters when a game is set up |
| 11 | AW. Looks and sound | 347, 349, 348, 327, 330 | looks and sound only, nothing in the play changes |
| 12 | AX. Later, or drop | 343, 346, 345 | 346 changes the balance and needs AI tests, 345 needs a new rule |

**AI work.** The sets P, Q, AL and AK are finished (history file). Each change of what the computer players do raises
`AI_VERSION` (David 2026-12-15: raise it as needed). No more tests to tune what Auto picks for now (David 2026-12-25, item 363 is done).

| Order | Item | What | Needs |
|---|---|---|---|
| 1 | 310 | the range race is done (default of Builder and Creeper); launcher batteries and more launchers are built as test switches (`battery`, `launchers`); left are Test Plan 39 and the creeping turrets | David runs Test Plan 39 |
| 2 | 318 | compare David's play with the computer players' | David plays recorded games; can move up at any time |
| 3 | 364 | weak spots of the Creeper | a test plan |
| 4 | 367 | the favorite attack unit (rule, off by default) is built; left is Test Plan 40 | David runs Test Plan 40 |
| 5 | 366 | the computer players use our rule changes, one after the other, each with a switch "AI too" | David picks the order; a test plan for each |
| 6 | 368 | turn based games in the automated test plans | first measure what they do to the run time |
| 7 | 126 | the big AI test (test plan 6), after all other AI work | David runs it last |

## Open items

| # | Item | Size | Route | Batch |
|---|---|---|---|---|
| 310 (built 2026-12-26, default of Builder since AI version 61, of the Creeper since 62) | The range race: gold, refineries and research into range once the player is outranged, with separate triggers for ground and air, and more missile launchers once they outrange the known towers (test switch `range_race`, `docs/plans/ai-range.md`; Test Plan 37 passed it for Builder, Test Plan 38 for the Creeper). **Still unsolved, from Test Plan 37:** Builder loses less with it but destroys no more, its launchers do not use their range to attack. The trial for it is built (2026-12-26): `launchers` for more of them and `battery` for small groups that take towers from outside their reach, both off, Test Plan 39 (768 games) decides. **Still unsolved, from item 276 (David 2026-12-14):** the player moves long-range turrets (missile launchers, artillery) closer step by step until they reach the base, and the computer player lets it happen. The siege switches (Test Plans 15 to 18) and `strike_creep` (Test Plans 24 and 25) did not help | M | Opus; David runs the plan | 309 |
| 318 (built 2026-12-25) | Game records (David 2026-12-25): every game writes what each team did per turn to a small file, on or off for each game; `tools/gamerecord/gamerecord.py` shows a game and compares the player with the computer players (`docs/game-record.md`). Next: David plays recorded games, then his build order, build speeds, loads and upgrades are compared with the computer players' and turned into test switches. The Game Records screen (Records button of the Load screen) lists the records with map, result and team numbers, and deletes them. Also recorded (David 2026-12-25, "add everything"): ways and the order of all moves, shots and jobs, ammo, directions, rubble, deposits and surveys, research turns left, and a packed save of every 10th turn. What each team saw is recorded too (David 2026-12-25: vision is an important part of the strategy). The replay of item 315 reads the same file. **Not tried yet, from item 271 (David's mines, 128 against 18 to 42 at turn 155):** spend the surplus like David, on research centers and habitats; more mines only once eco-spheres and factories are covered (`docs/plans/set-r-economy.md`) | M | Opus; David plays | none |
| 364 | Weak spots of the Creeper (from item 311): against Auto its chain has no target in half of the turns, about 3 of 8 steps end because the site gets into an enemy's reach, and on small continents it dies more often (`docs/plans/ai-range.md`, `docs/plans/ai-points-race.md`) | M | Opus; David runs the plan | 311 |
| 366 | The computer players use the rule changes and abilities of this branch (David 2026-12-26): each one that they could use gets a second switch "AI too" in the Rules dialog, and with it on they really use it. The list, the order and what each needs are in `docs/plans/ai-rule-use.md`: Auto supply for builders at work, Auto transfer, Small mining station, fire at buildings, Auto repair and upgrade, constructor blocks, and six smaller ones | L | Opus, one ability at a time; David runs the plans | none |
| 367 (built 2026-12-26, off by default) | Favorite attack unit (David 2026-12-26): a computer player can roll one unit type (tank, missile launcher, assault gun, ground attack plane, scout) that gets most of its upgrade gold and its research, and of which it builds more. Rules dialog, page Favorite Units: on or off, the chance, the share of the gold, whether the strategy names the unit, and which units can be picked (`docs/plans/ai-favorite.md`). Trial: launcher and plane a little better, tank a little worse than no favorite. Next: Test Plan 40 | M | Opus; David runs the plan | none |
| 368 | Turn based games in the automated test plans (David 2026-12-26): almost all of our plan games are simultaneous (10,730 of the 10,733 games of the saved experiment files), so the turn based mode is hardly tested. First find out what it does to the run time (the computer players move one after the other instead of all in the same phase): the same seeds in both modes, seconds per game and per turn. Then whether the results differ enough that a change must pass in both modes, and which share of the games of a plan should be turn based. `play_mode` = `turn_based` works in the experiment files already; item 126 holds a larger comparison of the two modes | S | Opus; David runs the plan | 126 |
| 126 (set up: docs/plans/ai-test-plan-6.md, specs/plan6; `sweep` and `roundtrip` spec keys, roundtrip_plan.py) | AI test plan 6: difficulty ladder, the strategies + Commander presets, turn based against simultaneous, 8 teams on large maps, a 1,000-game release crash sweep, 40 save and load round trips, the helpers team on more seeds | M | Opus; David runs it at end of Set H | Set H step 7 |

## Features picked by David (2026-12-25)

David chose these from the 236 ideas of the idea night. **The order of the work is in "Open work sets";** this table is by number, and some
may go again after more review. Sizes are guesses. "Idea" is the number in `docs/plans/ideas-2026-12-25-features.md`, which is on David's PC only. Idea 19 (war
diary) is part of item 315 (done). Routes are chosen when an item gets its turn. Prototypes: `docs/plans/ideas-2026-12-25.md`, section 3.

| # | Idea | Item | Size (S up to a day, M days, L a week or more) | Area | Goes with |
|---|---|---|---|---|---|
| 322 | 1 | **Fog memory:** enemy buildings you once saw stay on the map and the minimap as dim outlines with the turn you last saw them. Store a copy (type, square, turn), never the live unit, and drop it only when its square is seen again; one list per team for hot seat; saved in `extensions`. Hook: `UnitInfo::SpotByTeam`. A prototype exists | S minimap and frames, M dimmed sprites | Map | 357 |
| 323 | 2 | **Path danger number:** the cursor shows the damage that visible enemies could do on the way to the square ("-14, may be destroyed") and marks the first square under fire. The sums exist for a path that is ordered (`Access_AddHaltMover`, `UnitsManager_GetReactionDamage`). Visible enemies only, cached per square | S-M | Orders | - |
| 324 | 4 | **Unit service record:** the unit's screen (`UnitStats_Menu`) shows kills, damage dealt and taken and the turn it was built. Do not count kills the player could not see; saved by unit id | S | Units | 325, 346 |
| 325 | 5 | **Kill stripes:** 1 to 3 small stripes beside a unit after 3, 6 and 10 kills, looks only, with a switch. A prototype exists | S | Units | 324 |
| 326 | 6 | **Floating damage numbers:** "-6" rises from a unit that is hit. Hidden for unseen units; the same seed must give the same game with it on and off | S | Looks | - |
| 327 | 8 | **Team colors and shapes:** choose the color of each team, a color-blind set, and shape marks per team as an option. 8-bit palette, four planet palettes to check | S minimap, M sprites | Looks | - |
| 328 | 9 | **Notes on the map:** pin a short text to a square ("mine here later"). Saved in `extensions`, private per team in hot seat | S | Map | 329 |
| 329 | 10 | **"Since you were away" card** after loading a game: turn, last orders, damaged units, finished research, own notes. `turnsummary.cpp`; respects the current hot seat player | S | Saves | 328 |
| 330 | 12 | **Music picker:** choose the tracks and their order, or own files | S-M | Comfort | - |
| 331 | 16 | **Planning layer:** place ghost buildings on the map as a plan, and tell any idle builder to build the next planned one. `buildingsets.cpp` has the offsets and the remaining sites. A builder claims its site; off in network games first | M | Building | 350, 351 |
| 332 | 21 | **Clan workshop:** make an own clan with a budget of points, or roll a random one. `clans.json` lists plain bonuses per unit; saves must hold the clan and network players must have the same | M | Rules | - |
| 334 | 37 | **Material reserve:** "keep 100" for a base; automatic fills, upgrades and helpers never go below it, so every automatic user has to respect it | M | Material | 333 |
| 336 | 44 | **Tower block preview:** while a building set is placed, show the total cost, the turns at each speed, the joint gun and radar cover, and the gaps | M | Building | 337 |
| 338 | 53 | **Landing advisor:** the landing screen rates a site for building room, choke points and coast, from the visible map only, never hidden resources | M | Map | - |
| 340 | 63 | **Why not?** Next to a no-go cursor: "no shots left", "out of range by 2", "cannot hit aircraft". Each reason has its own branch in `game_manager.cpp`. Must not reveal hidden units | S | Orders | - |
| 341 | 64 | **What does my unit do?** Click an automatic unit and read its reason: "waits for material", "area is clear". The debug command [WHY] does it already (`debuginspect.cpp`); it needs plain wording in six languages | S-M | Automatic units | 344 |
| 342 | 66 | **Idle cost:** "Last turn: 3 idle builders, 2 idle factories, 14 material lost", with a trend line. Leaves out units the player ignores | S | Building | - |
| 343 | 76 | **Minefield tool:** draw an area and a pattern; the minelayer places it, reloads and returns. The computer's `taskplacemines.cpp` does the laying, but reads the AI's own map, so it needs a second source | M | Automatic units | - |
| 344 | 78 | **Auto rearm trucks** (David 2026-12-25: three choices for a supply truck): **Auto supply** = material for builders, as today; **Auto ammo** = ammunition for fighting units in an area; **Auto both**. `taskautosupply.cpp`, `taskreload.cpp`. Trucks must stay out of enemy fire; for Auto both decide what goes first | M | Automatic units | 333, 334 |
| 345 | 80 | **Air cover circle:** a fighter guards an area and meets enemy aircraft that enter it. Moving in the enemy's turn is a new rule | L | Automatic units | - |
| 346 | 94 | **Veterans for everyone:** fighting units gain small upgrades with experience, as alien units already do (`UnitInfo::GainExperience`). Helps the winner more, so keep it small, as a rule that can be switched off. Changes what the computer players' units can do: test it with them | M | Units | 324 |
| 347 | 115 | **Day and night:** the map slowly darkens and brightens with the turns, base lights glow. Looks only; `gfx.cpp` draws the tiles through a brightness table. A prototype exists | S-M | Looks | 348, 349 |
| 348 | 116 | **Weather layer:** snow, dust or rain drifts over the map, by planet. Must never use the game's dice; watch the redraw cost | M | Looks | 347 |
| 349 | 117 | **War marks:** damaged buildings smoke, tracks and craters fade over some turns. A list of its own, because smoke is a map unit today | M | Looks | 347 |
| 350 | 122 | **Job board with Auto builders:** mark building sites on the map without choosing a builder; engineers and constructors on Auto take the nearest open job, refill and go on. Pattern: `TaskAutoBulldozer` (claim, unreachable, refill) | L | Building | 331, 351 |
| 351 | 123 | **Split one plan among the selected builders:** select five constructors, place one building set or a long row, and each takes a share. Deal the queue of `BuildingSets_Begin` out to several. Building sets do not work in network games today | M | Building | 331, 350 |
| 353 | 137 | **Power priority:** rank the building types, so research goes dark before radars or factories when power runs short (today in list order, `ProductionManager`). For human players only, or it changes the computer players | M | Material | - |
| 354 | 153 | **Fire stance** per unit: hold fire, only answer fire, or fire freely, with a badge for held fire. Reaction code in `TaskManager_IsReadyToReact`, Behavior panel | M | Orders | 355 |
| 355 | 154 | **Fall back when hurt:** set a damage level at which a unit drives to the nearest depot or repair unit by itself. `TaskRetreat` and `TaskRepair` exist for the computer. Off by default | M | Automatic units | 354 |
| 356 | 158 | **Pick under an aircraft:** repeated clicks on a square go through everything on it, also units under an air transport. Must not clash with double click | S | Orders | - |
| 357 | 159 | **Remember enemy mines:** enemy mines you once saw stay marked after they leave your view, grayer with age | S | Map | 322 |
| 358 | 160 | **One shot per click:** an option to fire a single shot instead of all shots. Must not change the computer's attacks | S-M | Orders | - |
| 359 | 186 | **Own wealth numbers:** sliders for how rich ordinary ground is, how rich and how frequent the good fields are, and how strong the alien sites are. The settings exist, hidden in the debug section; give them a page of their own | S-M | Rules | - |
| 360 | 224 | **Better save list:** folders, a short note, turn, map and a small picture. Old saves have no picture | M | Saves | 361 |
| 361 | 225 | **New dice after loading:** an option in the load menu; today a reload gives the same luck on purpose, which stays the default because tests need it. The save code already has `reseed` | S | Saves | 360 |
