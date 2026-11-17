# Batch: item 66 parts 4 and 5: autoplay starts from a save; fast computer turns in normal games

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`, check every touched file with `git ls-files --eol`; JSON edited as text; README in binary
mode (CRLF); `git add`, `git clang-format`, `git add`, then `git checkout -- assets/*.json`; undo any reflow clang-format
makes in code you did not otherwise touch). Builds: debug `build/linux-x64-debug` (tests, the game harness) and
`build/linux-x64-relwithdebinfo` (autoplay checks); build in the background (2 cores, a tool call times out after 10
min) and poll. You MAY run autoplay games for testing (see below); do not run the GUI game, commit, push, or touch
cmake/versions.cmake. New language keys start at **ddfa** (check each = 0 occurrences), en-US only.
Context: docs/plans/settings-layout-and-fast-ai.md part 2 and its results sections; autoplay is src/autoplay.cpp.

## Part A: autoplay starts from a saved game
Experiment configs get an optional key `"load": "<path to a .dta save file>"`. With it, autoplay does not set up a new
game from the config; it loads the save and plays on from its turn, `turns` more turns (so the stop turn is the save's
turn + `turns`), writing the same metrics. All teams of the save that are human (TEAM_TYPE_PLAYER) are switched to
computer players (TEAM_TYPE_COMPUTER; find how the game sets a team's type and whether the AI player of a team needs an
init when it changes, e.g. `AiPlayer_Teams[team].Init(team)` in ai.cpp `Ai_Init`; look at how the Teams settings of the
Preferences change team types during a game, `GameManager_MenuClickPreferencesButton` reads `menu_team_player_setting`).
The per-team config entries (`economy`, `strategy`, switches) apply to the loaded game where possible: the AI economy
values go into the game values (`AiEconomy_SetTeamConfigs`) after the load, the strategy via
`AiPlayer_Teams[team].SetStrategy`. `seed` still seeds the random generator after the load.
Find how a save is loaded outside the menus: the Files menu load path (`SaveLoadMenu`, `GameManager_GameLoop` with
`GAME_STATE_10_LOAD_GAME`, `SaveLoad_Load`), and call the same in `Autoplay_Run` instead of
`GameManager_GameLoop(GAME_STATE_6_GAME_SETUP)`. The loaded game must be repeatable: run a loaded game twice and compare
the metrics (they must be identical apart from wall_ms/turn_ms, as for new games; the bench script
`/home/claude/prof/bench.sh` shows how to start an autoplay game; the harness saves are in
`/home/claude/run/home/max-port/save7.dta` (turn 76, 8 teams, one human) and `save4.dta`).
Document the key in docs/plans/settings-layout-and-fast-ai.md (the runner section) and in the docstring at the top of
tools/aitest/run.py.

## Part B: fast computer turns (normal games)
David's computer turns take 80-90 s in a big game: the game does one tick of work per frame (1/24 s;
`GameManager_ProcessTick`, game_manager.cpp ~6628: `if (Autoplay_IsOn() || !TickTimer_HaveTimeToThink(TIMER_FPS_TO_MS(24)))`
does the work only once the frame time has passed). Add a preference `fast_computer_turns` (PREFERENCES, default 1):
while every human team of the game has finished its turn (`UnitsManager_TeamInfo[team].finished_turn` for every
TEAM_TYPE_PLAYER team; in turn-based play: while the active team is a computer team) the ticks run back to back like in
autoplay (no waiting for the frame time), but the screen is still drawn and input still processed at most every
1/24 s (draw only when the frame time has passed: `GameManager_RenderMap`, `Svga_BackgroundProcess`/presenting, the
mouse), so the screen keeps updating and the game stays responsive (Escape/menus/the turn timer keep working). Units of
the computer move faster on screen as a consequence; that is accepted. Not in network games (the ticks are synchronised
there; leave `Remote_IsNetworkGame` games unchanged). Where the switch goes: Actions and displays page 2 is full; put
it on page 3 "Commands" for now (the settings redesign will move it); label "Fast computer turns", description.
Measure: autoplay is not affected (it already runs this way). Write down how you made sure the human player's own
turn is unchanged. README section and Actions table row.

## Report
Concisely per part: what you did, where, the repeatability result of a loaded game (identical or not), how the fast
turns decide when to draw, anything different and why, language keys, `git diff --cached --stat`. Leave everything
staged, not committed.
