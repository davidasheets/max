# Settings layout redesign (item 65) and fast AI test games (item 66)

Written 2026-11-16 for David to review before any code changes. Item 64 (the letters on the cycle buttons should look
like the Play/Pause glyphs) is a small follow-up and is only listed in the ROADMAP.

## Part 1: Settings layout (item 65)

### What there is today

Settings are spread over seven places that grew one item at a time:

- **More Preferences** has the map marking checkboxes (off buildings, generators, debris, debris value, upgradable
  buildings/units, idle constructors/engineers/surveyors), the Grid lines choice, two warnings, and the buttons Colors,
  Actions, Toggles, Rules and AI.
- **Actions and displays** has three pages and 28 values. It mixes:
  - quick actions (Fill/Empty, Repeat build, Square build, Max Material, connector transfer, start new buildings);
  - their keys;
  - displays (unit info lines, upgrade cost hints, enemy range marks, storage bars, auto badge, auto area, turn
    overview);
  - panel buttons (cycle buttons, checklist, Move, Follow);
  - the confirm prompt;
  - a rule-like switch (auto units avoid fire).
- **Toggles** holds the hotkeys for the range and scan displays and the survey toggle. Its name does not say that.
- **Rules** has 16 rows. It mixes real game rules with two displays (Mark lost production, Mark full storage) and two
  technical safety switches (Remove lost units, Safe AI turn save).
- **Colors** is a different dialog: other fonts, no arrows, a colour grid, and its own Page row.
- **AI** is a hub with Economy, Targeting, Research and Strategy. These are consistent and stay as they are.
- The custom game **Options** screen also sets some rules (victory and elimination).

### Principles

1. **Rules** holds everything that changes how the game plays: what units can do, what the automation does, and how a
   game is won or lost. Rules are saved with the game and locked in network games.
2. **Displays** holds everything that only changes what is drawn or written on the screen: marks, bars, badges, lines,
   panel texts, reports and warnings. It never changes play.
3. **Controls** holds new buttons and actions that do not change the rules. They only give a faster way to do something
   the game already allows: Fill/Empty, connector transfer, Move, Tasks, cycle buttons, Follow.
4. **Keys** holds every remappable key in one dialog.
5. **Colors** holds every colour, in the same dialog style as the others.
6. **AI** stays as it is.

The settings keys in settings.json stay the same, so nothing needs to be converted; only the dialogs change. Each value
appears in exactly one place.

### The dialogs

More Preferences becomes a hub with six buttons: **Rules, Displays, Controls, Keys, Colors, AI**. The map marking
checkboxes move into Displays, so every switch works the same way.

**Rules** (4 pages)

| Page | Rows |
|---|---|
| Victory | Eliminate at units, For turns, Human players too |
| Units and buildings | Repair units upgrade, Supply busy builders, Bulldozer pile fix, Pick up builders, Factories keep progress, Use spare mining |
| Automation | Auto bulldozers, Auto repair, Auto supply, Auto units avoid fire, Auto units can abandon action |
| Safety | Remove lost units, Safe AI turn save |

"Auto units avoid fire" moves here from Actions because it changes what the units do. The new "can abandon action"
switch goes next to it.

**Displays** (4 pages)

| Page | Rows |
|---|---|
| Map markers | Off buildings, Off generators, Debris, Debris value, Flash debris under bulldozer, Upgradable buildings, Upgradable units, Idle constructors, Idle engineers, Idle surveyors, Grid lines |
| Status marks | Mark range of selected, Mark all in range, Mark hidden in range, Lost production X, Full storage badge, Storage bars: buildings, Storage bars: units, Mining bars, Auto badge, Auto work area, Follow line |
| Panels and reports | Unit info lines, Upgrade cost hints, Turn overview, Economy report tab |
| Warnings | Trapped builders, Debris overflow, End turn confirm |

Lost production and Full storage move here from Rules. The follow line gets its own switch, separate from the Follow
button.

**Controls** (2 pages)

| Page | Rows |
|---|---|
| Unit actions | Fill and Empty, Repeat build, Square build button, Max Material button, Connector transfer, Start new buildings, Default build speed checkboxes, Follow button |
| Panel buttons | Cycle buttons, Tasks button, Move button |

**Keys** (2 pages)

| Page | Rows |
|---|---|
| Actions | Fill, Empty, Repeat build |
| Displays | the range and scan keys of the old Toggles dialog, Survey toggle |

**Colors** (2 pages, 12 colours)

| Page | Rows |
|---|---|
| Map markers | Off buildings, Off generators, Debris, Idle constructors, Idle engineers, Idle surveyors, Upgradable |
| Status marks | In enemy range, Hidden in range, Building storage, Unit storage, Auto badge |

### Making the dialogs consistent

All six dialogs use the dialog framework the AI and Actions dialogs already use (`AiSettingsMenu`). That gives every
dialog:

- the same title box;
- a Page row first when the dialog has pages, with the same row height on every page (the fix made for AI economy);
- labels in the same font;
- black value fields with left and right arrows;
- the yellow help text box at the bottom, filled when the mouse points at a row;
- Defaults, Cancel and Done in the same places, with Defaults resetting the whole dialog.

The framework gets two new field types:

- A **colour swatch field.** The arrows step through the 32 colours. A click on the field opens the colour grid as a
  small popup, so picking stays as quick as now.
- A **choice field with names**, generalised from Mining bars, for Grid lines and similar choices.

Every row has hover help. The README gets one section per dialog, with tables in the same order as the dialogs.

### Order of the work, after you approve

1. Add the two field types to the framework.
2. Build Displays, Controls and Keys from the existing rows, move Lost production and Full storage out of Rules, and
   rebuild Rules with its four pages.
3. Move Colors into the framework, with the grid popup.
4. Turn More Preferences into the six-button hub and update help.json and the README.
5. Test every dialog in the test harness: all pages, the arrows, Defaults, Cancel and Done, changes made during a game,
   and a network game for the locked rules.

### Questions for you

- **Follow button:** I put it in Controls, as a convenience command. Should it be a rule instead, since a following
  unit moves on its own?
- **End turn confirm:** is a Warnings row in Displays the right place, or should it go with the Tasks button in
  Controls?
- **Rules from the main menu:** should Rules also be reachable from the custom game Options screen, so a new game can
  be set up in one place?

## Part 2: Faster AI test games (item 66)

### What exists

Autoplay (`MAX_AUTOPLAY`, src/autoplay.cpp; docs/plans/8b-results.md) already plays computer-only games without any
menu or rendering:

- `GameManager_RenderMap` returns at once and no frames are shown.
- `GameManager_ProcessTick` runs every call instead of waiting for the 1/24 s frame budget.
- Sound and effects are off, and fast movement is on.
- `tools/aitest/run.py` runs experiment lists and `aggregate.py` sums them up.

Measured in the 2-core cloud container:

| Game | Time |
|---|---|
| 4 teams, 112x112 map | 1.3 s per turn on average, 3-4 s per turn late in a game with fighting; a 100-turn game takes 1-7 minutes (median about 2) |
| 8 teams, large map | 8-10 minutes for 100 turns |

The 178 games of the 8b tests took 3.7 hours.

Two things cost more than the raw speed:

- **The games are not repeatable.** The path finder runs in worker threads, and the computer players do a time-limited
  amount of work per tick, so the same configuration gives different results. A seed only fixes the map and the
  starting positions.
- **Many games are needed to see past that noise.** The 8b results needed many games per configuration, and some
  differences stayed below the noise.

### Options, biggest effect first

1. **Make autoplay repeatable.** In autoplay only:
   - run the path requests synchronously instead of in worker threads;
   - give the computer players a fixed amount of work per tick instead of a time budget;
   - check that every random number comes from the seeded generator.

   With repeatable games, an A/B test can play the same seeds with and without a change and compare game by game. That
   needs far fewer games than averaging noisy ones, likely 5-10 times fewer for the same confidence, and it also makes
   bugs reproducible.

2. **Run the batches on your PC.** The harness already runs under WSL2 (`localtest`). With 12 cores, about 10 games can
   run in parallel instead of 2: about 5 times the throughput, with no code change. I can prepare a one-command runner
   (`run_all.ps1` or a WSL script) that writes its results where I can read them.

3. **Measure first, then cut the slowest part.** A profile (`perf`) of a few standard games shows where the time goes.
   The likely costs in autoplay:
   - **Unit movement.** Units still step a few pixels per tick even with nothing drawn. Moving a whole square per tick,
     or the whole path step at once, in autoplay could save a lot in turns with much movement.
   - **Combat.** Shots and explosions still play their frames as ticks. They could resolve at once in autoplay.
   - **The time budget per tick.** The computer players stop their planning when the tick's time is up and go on in
     the next tick. A fixed work amount (point 1) also removes waiting ticks.
   - **AI planning.** Danger, heat and access maps are rebuilt often. If the profile shows them on top, they can be
     cached per turn.

4. **Smarter experiments.**
   - Start test games from saved positions (for example turn 30) to compare late-game settings without replaying the
     early turns. Autoplay would load a save instead of creating a game.
   - Stop games early when the result is clear: one team eliminated, or a large asset lead held for 20 turns.
   - Use shorter horizons (60 turns) and smaller maps for economy questions.
   - Use paired seeds and the paired analysis (`pairs.py`) as the default.

5. **Faster computer turns in normal games.** For your own games, not only tests: an option "Fast computer turns" that
   moves the computer's units you cannot see instantly and skips drawing them. A kit-7 end turn now takes 80-90 s in the
   harness, much of it moving and drawing computer units.

### Suggested order

1. Profile 3 standard autoplay games: 4 teams small map, 4 teams with fighting, 8 teams large map.
2. Make autoplay repeatable, and check that a configuration played twice gives identical results.
3. Add instant movement and combat in autoplay, then profile again.
4. Write the WSL runner for your PC.
5. Add experiment features (start from save, early stop) as the AI items need them.
6. Add the fast computer turns option for normal games.

After steps 1-3, the item 45 build speed modes, the 8b preset tuning and the 8d economy driver tests can all be run as
paired experiments.

### Results so far (2026-11-17)

Measured in the 2-core cloud container with the relwithdebinfo build. The seed-100 game is GREEN_3 with 4 Balanced
teams; the 8-team game is LARGE_GREEN with 8 Balanced teams. A tool `/home/claude/prof/bench.sh` runs one game.

| Change | Effect |
|---|---|
| `SmartList::Find` walks the raw nodes (no reference count updates per step); `TaskManager::RemoveTask` searches from the end | the task list search was 27-44% of all time in 4-team games |
| `TaskAttackReserve::AddUnit` keeps at most max(4, 2 x factories) open requests | a factory that could not start its unit was offered again and again: 36,000 tasks in one turn (turn 96 of the seed-100 game), every tick slow, the turn ended only at the 3-minute limit. This was an AI bug in normal games too |
| Autoplay is repeatable: each path request is waited for, the think budget per tick is 2000 checks instead of milliseconds, the turn time limit counts ticks (24 a second) instead of real time | the same configuration now gives identical metrics in every run (checked over 100 turns) |
| Autoplay skips the screen blits of the colour cycling | 6-10% of an 8-team game |
| Threat map cache 40 entries instead of 10 | 8 computer players pushed each other's maps out; rebuilding them was about 60% of an 8-team game |

| Game | Before | After |
|---|---|---|
| 4 teams, 40 turns | 12-86 s (varied from run to run) | 5 s |
| 4 teams, 100 turns | 1-7 min (median about 2); seed 100 hung for minutes at turn 96 | 16 s |
| 8 teams, 100 turns | 8.6 min | 3.8 min |

A normal game with the screen (save 7, debug build) still takes about 90 s for the computer turns: it works only one
tick per frame (1/24 s). The "fast computer turns" option is the step for that.

### Runner on David's PC and early stop (2026-11-17)

- `tools/aitest/run_local.sh EXPERIMENT.json [JOBS]` (WSL) or `tools\aitest\run_local.bat EXPERIMENT.json [JOBS]`
  (Windows) builds `build/linux-x64-release` when it is missing and runs the experiment with the number of cores less two
  games at once, using `localtest/run` (`AITEST_RUN_ROOT` overrides it; run.py reads it too). The results land in
  `tools/aitest/results/<name>/`, where the coordinating session can read them over the device bridge.
- Autoplay config `early_stop_lead` (for example 2.0; 0 is off) and `early_stop_turns` (default 20): the game ends when
  the team with the most asset value has at least that many times the asset value of the next team for that many turns
  in a row. The final records are written as at a normal end.
- Autoplay config `load` (2026-11-17, item 66): the path of a `.dta` save file. The game is not set up from the config:
  autoplay loads the save like the Files menu does (`SaveLoadMenu_SelectSaveFile`, then `GameManager_GameLoop(
  GAME_STATE_10_LOAD_GAME)`) and plays on from its turn for `turns` more turns (the last turn is the turn of the save
  plus `turns`), writing the same metrics. Right after the load (`Autoplay_AfterLoad`, called from `GameManager_GameSetup`)
  every human team of the save becomes a computer team, the settings of a game that nobody watches are applied again
  (the save brings its own timer and end turn time), `seed` seeds the random generator, and the entries of `teams` are
  applied to the teams of the save in order (red first): `economy` goes into the AI economy of the team (only when the
  entry has an `economy`, the other teams keep the saved economy), `strategy` is set with `AiPlayer::SetStrategy`
  (0 keeps the saved one). `world`, `play_mode`, `opponent`, the start values, `clan` and the victory type are ignored,
  the save decides (`victory_type`, `victory_limit` and `play_mode` of the metrics come from it). `teams` may be left
  out; teams of the save without an entry are labelled `saved`. A loaded game is repeatable like a new one: the same
  save, config and seed give identical metrics (apart from `wall_ms` and `turn_ms`).

