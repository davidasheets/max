# Batch: item 163, AI level and cheating per computer player

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`; check `git ls-files --eol` before editing; language.json round-trips with
`json.dumps(d, indent='\t', ensure_ascii=False) + '\n'` (find where the keys live in the top-level dict); README in
binary mode (CRLF); `git add`, `git clang-format`, `git add`, never let clang-format change JSON files; undo reflows and
include re-sorting in code you did not touch). Builds: `build/linux-x64-debug` (tests
`build/linux-x64-debug/test/max_tests`) and `build/linux-x64-relwithdebinfo`; long builds with
`setsid nohup cmake --build ... > log 2>&1 &` and poll. Do NOT commit, push, or touch cmake/versions.cmake. New
language keys: next free after the last used key (dee7 was the last), in ALL SIX languages (use the original game's
terms for the levels: the strings of the Options menu `options_menu_opponent_strings`). Docs: README, help.json where
the screens' help lists buttons/rows, changes.md (final state), docs/WHATS-NEW.md, tools/aitest/README.md (new team keys).
**Menu rule (David):** if a screen or settings page gets too crowded, place things sensibly and say why.

## What exists
- The difficulty is one game-wide setting `opponent` (OPPONENT_TYPE_CLUELESS .. OPPONENT_TYPE_GOD), chosen in the
  Options menu before the game, stored in the save header (src/saveload.cpp), and read live in 77 places in about 28
  files (`ResourceManager_GetSettings()->GetNumericValue("opponent")`: aiplayer, aiattack, task*, cargo.cpp (mining
  bonus of Master/God computers), economyreport.cpp, buildmenu.cpp, teamunits.cpp, defense_manager.cpp, unitinfo.cpp,
  ...). The in-game Options menu shows it read-only.
- The cheating level is one setting `cheating_computer` (COMPUTER_CHEATING_LEVEL_NONE .. INSUFFERABLE, default 3,
  settings SETUP section, not in any dialog, not in saves), read in 4 places in src/aiplayer.cpp.
- The Choose Player screen (src/chooseplayermenu.cpp) has per team rows with Clan and, for computer teams, strategy
  selection (items 9 / 29 era); the AI screen (src/aisettingsmenu.cpp, More Preferences > AI) has Economy / Targeting /
  Strategy pages for all computers or each one, also in a running game.

## Build
1. **A per-team source of truth**, e.g. src/aidifficulty.cpp/.hpp: `AiDifficulty_GetLevel(team)` and
   `AiDifficulty_GetCheating(team)`. Each computer team has a level and a cheating value; "Game" (default) means: the
   game's `opponent` / `cheating_computer`. Set at game start from the Choose Player choices (settings per team, like
   the strategy/clan settings `menu_team_*`), changeable in a running game, kept in the save (extension block
   `ai_difficulty`); an older save gives every team the game's values (header `opponent`, and the current
   `cheating_computer`), and from then on the save keeps the cheating level too (so a game no longer changes when the
   settings file changes).
2. **Replace every read** of `opponent` / `cheating_computer` that decides what a computer team does or gets with the
   per-team getter, using the team the code works for (the AI player's team, the unit's team for the mining bonus,
   the attacking team ...). Go through all 77 + 4 places and list them in the report with the team used; places that
   are not about one computer team (menus, save header, the scripter registry, bug report / crash context, human
   players) keep the game value or show per-team values where it makes sense (the registry's `<Team>Difficulty`:
   per team). Careful with checks that compare a human's situation (e.g. "the opponent level" used for the human
   player's side, if any): say what you did.
3. **Choose Player screen**: for each computer team a Level selector and a Cheating selector next to its clan/strategy
   controls (cycling buttons or a small popup, whatever fits at 640x480; levels Game / Clueless / Apprentice / Average /
   Expert / Master / God; cheating Game / None / Tolerable / Shameless / Insufferable). Custom and hot seat games;
   campaign/scenario missions keep the mission's values (check how missions set `opponent`).
4. **In a running game**: on the AI screen, new rows Level and Cheating on the page that holds per-computer settings
   (with the "all computers / one computer" choice the AI screen already has); a change applies from the next computer
   turn and goes into the next save. Network games: the host decides (computer players run on the host): either the
   per-team values go in the game setup the host sends (src/networkrules.cpp or the setup packet; protocol version if
   needed) and are locked during the game, or per-team values are off in network games (all teams use the game level)
   — choose the simpler safe one and say which.
5. **Options menu**: the game's level stays where it is (the default for "Game"); in a running game it can be changed
   too (it is read live) for single player games, not in network games; say what you did.
6. **Autoplay / tests**: team entry keys `opponent` and `cheating` (names or numbers), and a game key `cheating`
   (all teams); `opponent` at game level stays as it is. make_experiment arms can then set them; plan_report needs no
   change. Document in tools/aitest/README.md.
7. Computer players play the same when every team has the game's values: **AI_VERSION stays 23**; check one autoplay
   game gives identical records before and after (same_result logic), and one game with per-team values (e.g. one God
   team, three Expert teams) shows the God team mining more (the bonus) in its records.

## Check
Tests pass (unit tests for the getter's fallbacks and the save/load of the block if it can be pure), no warnings in
both builds, the identity check. Harness screenshots: the Choose Player screen with per-team level and cheating set,
the AI screen rows in a running game, a save/load keeping them. Back up and restore
`/home/claude/run/home/max-port/settings.json` and any save you overwrite.

## Report
The list of changed read sites (file, function, team used), UI places, save format, network decision, autoplay keys,
language keys, screenshot names, anything left open, `git diff --cached --stat`. Leave everything staged, not
committed.
