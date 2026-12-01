# Batch: item 163b, the game's cheating level as a top-level choice

Repo `/home/claude/src/max`, branch `feature/custom-maps` (item 163 is committed: 93bdf6c; read
`docs/plans/batch-163-ai-level.md` and src/aidifficulty*.cpp first). Read `docs/plans/DEV-NOTES.md` (CRLF files ONLY
via `/home/claude/crlfedit.py`; language.json round-trips with `json.dumps(d, indent='\t', ensure_ascii=False) + '\n'`;
README in binary mode; `git clang-format` on .cpp/.hpp only, never JSON; undo reflows in code you did not touch).
Builds: `build/linux-x64-debug` (tests) and `build/linux-x64-relwithdebinfo`. Do NOT commit, push, or touch
cmake/versions.cmake. New language keys after def7, in all six languages. Docs: README, help.json, changes.md,
docs/WHATS-NEW.md. AI_VERSION stays 23 (defaults unchanged: identity check of one autoplay game).

David: "make the cheating controllable at the top level, across all AIs, independent from difficulty level if it is
not set per AI". Today the game's cheating level (what every computer team set to "Game" uses) comes from the setting
`cheating_computer` (default 3, Insufferable), which has no control before a game; only the in-game AI Difficulty
dialog ("All computers") changes it.

## Build
1. **Game setup screen**: where the player chooses the game's computer level before a custom or hot seat game (the
   Options / game config menu with the opponent level, src/gameconfigmenu.cpp `ini_opponent`, and the in-game options
   if it shows it), add a separate **Cheating** choice for all computers: None / Tolerable / Shameless / Insufferable,
   stored in `cheating_computer`, independent of the level choice. Fit it into the screen at 640x480 next to the
   computer level group in the screen's style (radio buttons like the level group, or a cycling button); if there is no
   room, say where you put it (menu rule: look across the screen). It is the default of every computer team whose
   Choose Player Cheating is "Game".
2. **AI Difficulty dialog outside a game** (More Preferences > AI > AI Difficulty from the main menu): the "All
   computers" Level and Cheating rows edit the settings `opponent` and `cheating_computer` (they are the next game's
   values); per-computer rows are not shown or locked there (no game). Check what it does today and fix it if the
   values are lost.
3. **Network games**: the computer players' cheating level must be the same on every machine (if computer players are
   simulated on every machine, a local setting that differs would desync): send the host's `cheating_computer` with
   the game setup (the host's rules, src/networkrules.cpp, item 102, or the setup packet that carries `opponent`;
   protocol version if needed) and use it on the clients for that game, restoring the client's own setting afterwards
   (like item 110). Say what you found about where computer players run in network games.
4. The game's value is still kept in the save (item 163's `game_cheating`), and the in-game AI Difficulty "All
   computers" row keeps changing it.

## Check
Tests pass, no warnings, the identity check. Harness screenshots: the game setup screen with the Cheating choice, a
new game using it (bug report / [LOG] or the AI Difficulty dialog shows the game cheating), the main-menu AI
Difficulty dialog. Back up and restore `/home/claude/run/home/max-port/settings.json` and any save you overwrite.

## Report
Where the control is, settings, network decision, language keys, screenshot names, `git diff --cached --stat`. Leave
everything staged, not committed.
