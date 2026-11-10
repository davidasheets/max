# Batch F-C: the Fortress AI strategy (Sonnet)

Written 2026-11-10 by the coordinating session. Background: `docs/plans/fortress-strategy.md`. The coordinating
session already added (uncommitted, do not change them): the AI economy values Defense depth, Defense orders, Mines
per builder, First factory and the economy preset Fortress (`src/aieconomy.*`, language keys d89b-d8a4), and the
behaviour behind them (`taskmanagebuildings.cpp`, `taskdefenseassistant.cpp`, `task_manager.cpp`, `autoplay.cpp`). It
will also do the Fortress cases in `taskmanagebuildings.cpp` itself. Your part is the strategy entry everywhere else.

## Ground rules (DEV-NOTES.md)
- Repo `/home/claude/src/max`, branch `feature/eight-teams`. Do NOT commit. Never stage or touch `cmake/versions.cmake`.
  Do not touch the files listed above. At the end stage only your files (`git add <file>`), not everything.
- Line endings: `git ls-files --eol <file>` first. CRLF files: edit ONLY with `python3 -c "import sys;
  sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path, [(old, new)])"` (`old` must match once, use
  `\n` in the patterns). LF files: the normal Edit tool.
- `assets/language.json` and `assets/help.json` are TAB-indented with mixed line endings: edit them with Python,
  `open(p, newline='', encoding='utf-8')`, keep the line ending of the neighbouring entries, check with `json.load`.
  New language keys: `d8a5` onward. Copy changed assets to `/home/claude/run/max-port/`.
- README.md has mixed CRLF/LF lines: edit by exact replacement in Python with `newline=''`, keep each paragraph's own
  line ending.
- Build: `cmake --build build/linux-x64-debug -j2` in the background (`nohup ... &`, then poll); a foreground command
  over ~9 minutes is killed. Allowed warnings: 2x `-Wformat-overflow` game_manager.cpp, `-Wformat-truncation`
  reportstats.cpp, `-Wsign-compare` taskabstractsearch.cpp:105 and resource_allocator.cpp:207. Unit tests:
  `build/linux-x64-debug/test/max_tests` (66 pass, 1 skipped). clang-format the lines you change.

## Tasks
1. `AI_STRATEGY_FORTRESS` in `enums.hpp`, after `AI_STRATEGY_ESPIONAGE` (before `AI_STRATEGY_MAX`) so that the numbers
   of the old strategies, kept in save files, stay the same.
2. Name and description wherever the other strategies have them: `chooseplayermenu.cpp`, the AI Strategy dialog in
   `aisettingsmenu.cpp`, the log names in `aiplayer.cpp` (`strategy_strings`), `ai.cpp`, `taskdefensereserve.cpp`,
   the scripter key `"FORTRESS"` (`scripter.cpp`), help.json entries if the strategies have help text there. Name
   "Fortress", one-line description: "Mines first and without pause, two turrets of each type around every building,
   many engineers, no factory before 10 mines." Check that the choose-player screen and the dialog step through it and
   that a click on the strategy cycles past it back to Random (harness screenshots of both).
3. The random choice (`aiplayer.cpp` ~4027, the strategy scores) never picks Fortress: it is only chosen explicitly,
   so games that do not choose it play exactly as before.
4. Starting purchases (`aiplayer.cpp`, the switch with `AddUnitToTeamMissionSupplies`, ~1460): 2 surveyors, 3
   constructors, 1 scanner, then engineers with what is left (look at how DEFENSIVE loops). No tanks.
5. Unit weights for factories and upgrades (the other `switch (strategy)` places in `aiplayer.cpp`, ~1223, ~1242, ~1326,
   ~1363, ~1879, ~4358): the DEFENSIVE values, unless a place is about attacking (then the most defensive choice there).
   List in your report what you chose per place.
6. Choosing Fortress applies the Fortress AI economy preset (`AI_ECONOMY_PRESET_FORTRESS`) and the Armoured AI research
   preset to that team, as the team's own values, wherever the strategy is chosen: the choose-player screen (settings
   for the new game: `AiEconomy_SetSettingsConfig(config, team)`, the AI research equivalent) and the in-game AI Strategy
   dialog (the values of the game being played for that team; find the in-game setter used by the AI Economy dialog).
   Choosing another strategy afterwards leaves the values alone. The player can change them in the AI Economy dialog.
7. README: in the AI strategy section add Fortress (what it does, that it is never picked at random, that it sets the
   Fortress economy and Armoured research presets). In the AI economy table add the four new rows (Defense depth 1,
   Defense orders 1, Mines per builder Off, First factory Off — meanings from the language keys d89f-d8a2), in the
   preset table add the four columns and the Fortress row: surplus 0/0/0, stockpile 80%, factory divisor 4, factory
   every Off, economy first On, minimum mines 6, mine every 5 turns, maximum no limit, surveyors 2, coordinated On,
   defense depth 2, defense orders 2, mines per builder 2, first factory 10 mines; intent "builds like a human
   fortress player: mines without pause, double turret cover, no army early". The table may be split in two if it gets
   too wide.
8. Check that the AI Economy dialog still fits its 16 value rows + the team and preset rows (harness screenshot from
   the Setup screen: More..., AI..., AI Economy); if the rows are too tight to read, report it with the screenshot
   instead of redesigning the dialog.

## Report back
Files changed, what each switch place got, screenshots checked, unit tests, warnings, `git diff --cached --stat`.
