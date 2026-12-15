# Developer notes for continuing work (cloud Cowork sessions)

These notes are for an Opus session that coordinates the remaining roadmap (`docs/plans/ROADMAP.md`) and hands well
scoped work to Sonnet subagents. They capture how the previous session worked and what went wrong.

## People and conventions
- The user is David. He plays the dev build on Windows (`D:\Games\max-port-dev`, portable install, saves and
  `stdout.txt` there; his saves `saveN.dta` are what he refers to as "save N") and keeps his clone in
  `D:\Games\max-dev` (moved there from `D:\Games\max-port 0.7.0\code` on 2026-11-13). Since 2026-12-02 the work
  branch is `max-updates` (klei1984/max master merged in, 64b8eb6); `feature/custom-maps` and the old
  `feature/eight-teams` are history. David also commits on `max-updates` himself (items 167-191 and the merge).
- Since 2026-12-05 sessions commit directly in David's clone through device_bash (`$HOME/mnt/max-dev`, delete
  permission needed for git's lock files, ask once per session with device_request_delete_permission). No bundles.
  Check `git status` and `git log -5` first: David may have committed since the last session.
- NEVER rewrite history (no amend of commits he has seen, no rebase, no reset of `max-updates`).
- Do not discuss pushing.
- A stop hook complains about uncommitted changes after every turn. The only intended uncommitted change is the local
  `cmake/versions.cmake` (dependency URLs pointing at local tarballs). Never commit that file, and do not mention it
  to David (he asked, 2026-11-17): answer the hook with a bare "No action needed." and nothing else.
- Commit format (David 2026-12-05: the same as his own commits): author `davidasheets
  <128205098+davidasheets@users.noreply.github.com>` (pass `-c user.name=... -c user.email=...`, the shell has no git
  identity), a one-line imperative subject (`Roadmap item 186: Road/Bridge auto-terrain build option ...`,
  `Fix ...`, `Add ...`, `Update ...`), optionally a blank line and `- ` bullets; no trailers. Run git with
  `TZ=America/New_York` (the shell is on UTC, his commits are -0500).
- `changes.md` (repository root) lists everything the branch adds, by topic (setup and maps, rules, unit commands,
  auto units, displays, panels, keys, settings menus, AI controls, AI behaviour, bug fixes, saving, speed, test tools,
  still open). David asked (2026-11-17) that it is kept up to date: every commit that changes what a player, the AI or
  the test tools do updates `changes.md` in the same commit (or the commit right after it). Roadmap-only commits need
  no entry. Move items from "Still open" when they are done. `changes.md` is David's basis for discussing the
  branch with klei1984: the exception to the final-state rule is section "Implemented and later removed during merges",
  which keeps features of ours removed or superseded by a klei1984 merge (David 2026-12-05). Otherwise `changes.md` describes only the final state compared with
  the original game, never the history of the branch: change an entry when its feature changes (no "once read",
  "no longer", "now"), and do not list fixes of bugs that this branch itself introduced; only bugs of the original game
  go under Bug fixes. For every bug fixed, decide by reading the code and the history (no test needed) whether it
  was in klei1984's code (the release v0.7.2, or his later main-branch code up to 2026-10-15 that this branch started
  from; `git log d0a31e5^..HEAD -- FILE` shows what the branch changed, `git merge-base --is-ancestor C v0.7.2` whether
  a commit is in the release): if it was, add its fix to `changes.md` (Bug fixes, or AI behaviour changes for AI
  stalls), marked *(after v0.7.2)* when the bug is not in the release; if this branch's own code caused it, leave it
  out and say so to David when reporting the fix.
- Bundles (only when work is done in a cloud container instead of the clone): give every bundle a new name
  (e.g. `max-port-<commit>.bundle`, the device copy can deliver an earlier upload again under a reused name), put it in
  `D:\Games\max-dev\bundles\` and check `git bundle list-heads` shows the new commit.
- AI version: `AI_VERSION` in `src/ai_version.hpp` is written into every record of an AI test game, and
  `tools/aitest/run.py` plays results of another version again (the analysis scripts leave them out). Raise it in
  every commit that changes what the computer players do in a test game (AI code, AI settings defaults, game rules the
  AI plays by, the autoplay setup); not for speed-only changes that keep the metrics identical.
  David 2026-12-05: do NOT raise it without his go-ahead (he runs tests with the current version). When a commit
  would need a raise, leave the value, say so in the report, and keep reminding him in later reports until he says
  to raise it. Raised to 26 on 2026-12-07 with his go-ahead (covers ec5178e6, c5491f90, 22d5bf7a, the Builder
  strategy aca98679/9941bf61, item 185, item 212 349c4761 and set K 15854fd0); nothing pending since.
- Item numbers (1-191 so far) are shared vocabulary with David; keep using them. Open items and plans:
  `docs/plans/ROADMAP.md`, `docs/plans/items-40-43.md` (a copy is in the claude.ai project as claude/items-40-43-plan.md).

## Bootstrapping a new cloud container
The container starts empty. Everything needed is on David's PC (the session is linked to it; folders
`D:\Games\max-dev` and `D:\Games\GoG\MAX` are normally connected; `D:\Games\max-port-dev` may need
`device_request_folder_access`). There is no shell on David's PC: only list/stage/commit of files.
1. Stage the dev kit and a bundle of `max-updates` (make one in the clone with device_bash:
   `git bundle create bundles/max-port-<commit>.bundle max-updates`) and `D:\Games\max-dev\devkit\max-devkit.tar.gz`.
2. Stage the original game data from `D:\Games\GoG\MAX`: `MAX.RES`, `COLOR.PAL` and all 24 `*.WRL`. They land in
   `/mnt/user-data/uploads/MAX/...`. The custom maps of the test saves are in the kit (`maps/`).
3. `mkdir -p /home/claude/devkit && tar xzf <staged kit> -C /home/claude/devkit` then
   `bash /home/claude/devkit/setup.sh /home/claude/devkit "<staged bundle>" /mnt/user-data/uploads/MAX`.
   It clones the repo to `/home/claude/src/max`, installs the dependency tarballs to `/home/claude/deps/tar`, copies the
   local `cmake/versions.cmake` (also kept as `/home/claude/versions.cmake.local`), marks CRLF files `-text`, configures
   the `linux-x64-debug` preset (tests on, Ninja), builds, and creates the test harness in `/home/claude/run`.
   It also installs the X11/ALSA headers SDL3 needs and the harness tools (xvfb, xdotool, imagemagick) when they are
   missing, and puts the test saves on their slots (`saves/SAVES.md`). Configure takes ~30 s; a full debug build takes
   several minutes on 16 cores but 15-20 minutes on a 2-core container (check `nproc`; run long builds in the
   background and poll, a foreground tool call times out after 10 minutes). Optional ASAN build:
   `cmake -S . -B build/asan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=address -fno-omit-frame-pointer" -DMAX_BUILD_TESTS=ON`
   (~5 min, run it in the background).
4. If the kit is missing, `devkit/fetch.sh` shows how the dependency tarballs were made (git clones of tagged
   releases); the savannah freetype URL gives 403 through the proxy, which is why local tarballs are used.

## Build, test, warnings
- `cmake --build build/linux-x64-debug -j16 2>&1 | grep -E "error|warning"`; known pre-existing warnings:
  `-Wformat-overflow` in game_manager.cpp (2), sometimes `-Wformat-truncation` in reportstats.cpp, and
  `-Wsign-compare` in taskabstractsearch.cpp:105 and resource_allocator.cpp:207 when they recompile. Nothing new.
- `build/linux-x64-debug/test/max_tests` -> all tests pass (239 after item 170).
- Memory checks (item 103): `build/asan` is a RelWithDebInfo build with `-fsanitize=address,undefined` (CMAKE_C/CXX
  flags and linker flags; a full build takes about 20 minutes on 2 cores). Run autoplay games with
  `ASAN_OPTIONS=detect_leaks=0:halt_on_error=0 UBSAN_OPTIONS=print_stacktrace=1 AITEST_KEEP_HOMES=1` and
  `--binary build/asan/max-port`; the reports are in each game's `console.txt`. Known and harmless: misaligned
  image header reads (unitinfo.cpp ~886-910, window_manager.cpp ~649, original data layout) and `&*` on a null
  SmartPointer (smartpointer.hpp:93). valgrind: a wrapper script `exec valgrind --log-file=... <binary> "$@"` as
  `--binary`, about 20x slower.
- Extra warnings (item 104): `build/warn` is a RelWithDebInfo gcc build with `-Wextra -Wswitch -Wunused-variable
  -Wreorder -Wnull-dereference -Wduplicated-cond -Wduplicated-branches -Wuninitialized -Wmaybe-uninitialized`
  (`cmake --build build/warn -j2 -- -k 0`). 2026-11-26: no real bug; duplicated branches are log-only branches and
  klei's identical COMMANDO sprite branches, -Wnull-dereference (625) are gcc false positives. clang-tidy
  `bugprone-*` on the files we added: only optional accesses checked one line before and uint16_t loop counters.
- Windows cross build (item 105): `apt-get install g++-mingw-w64-x86-64-posix`, then `cmake --preset
  cross-windowsxp-x64-relwithdebinfo -DCMAKE_INSTALL_PREFIX=/tmp/winst` (the preset's Windows install path breaks
  SDL3's configure on Linux) and `cmake --build build/cross-winxp-x64-relwithdebinfo -j2`; 2026-11-26 builds
  `max-port.exe` with no warnings.
- Before committing: `git add` then `git clang-format -- <changed .cpp/.hpp>` (never JSON/MD files).
- `git checkout -- cmake/versions.cmake` is NOT needed if you never stage it; if you do restore it, copy
  `/home/claude/versions.cmake.local` back afterwards or configure will try to download (403).

## Editing rules (important)
- About 300 source files are CRLF in the repo. Edit them only with the helper `/home/claude/crlfedit.py`:
  `from crlfedit import edit; edit(path, [(old, new)])` - patterns use `\n`, each `old` must match once, line endings
  are preserved. The Edit tool / sed corrupt them or produce whole-file diffs.
- `git clang-format` has converted CRLF files to LF before; after it, check `git ls-files --eol <file>` or
  `git show :<file> | file -` and fix.
- New source files: add to `src/CMakeLists.txt`. The repo's `* text=auto` stores new files as LF in the index; that is
  fine (existing new files like aisettingsmenu.cpp are LF).
- assets/language.json and assets/help.json are tab indented: edit with Python `open(p, newline='')`. Strings are used
  as `_(d7xx)`; the build generates the macros. The d7xx range is full (d799-d7ce taken, d7d0 and d7e0 onward exist); item 38 used **dd00-dd36** (next: dd37,
  dd95 exists). Always check a new key with `grep -c '"d7xx"' assets/language.json` (must be 0) before using it; duplicates are silently
  overwritten by the JSON loader.
- README.md has mixed line endings: edit in binary mode.
- help.json hot-spots for PREFSPIC-framed dialogs are about window coordinates + (202, 30).

## Testing in the game (Xvfb harness in /home/claude/run)
- `./tomenu.sh` starts the debug build on Xvfb :99 and waits for the main menu (uses `ref_main.png`).
  `MAXBIN=<binary>` selects another binary (ASAN build, or a gdb wrapper script).
- `./shot.sh <name> [x,y ...] [key:Name ...]` clicks game coordinates (640x480) / presses keys, then screenshots to
  `<name>.png`. Crop with `convert X.png +repage -crop WxH+X+Y -scale 300% out.png` and Read the PNG.
- Load a test save: `./load.sh <slot>` from the main menu (Load Game, slot, Load, wait). The saves, their slots and
  what each tests are in the kit's `saves/SAVES.md` (item 47): slot 7 the turn-76 8-team game on LARGE_GREEN, slot 4
  David's save 4 (item 40), slot 3 a save from before auto bulldozers. Add every bug save David gives to the kit.
  End Turn button at (425,12); Files (40,12); Preferences (120,12) -> More... (532,423) -> Rules... (345,350).
  Escape with nothing selected opens "OK to exit game?" (Cancel at 367,329) - a click that lands on OK quits.
- **Test command reference (complete list; keep it complete):** every command typed on the map in a debug build
  (`src/debugcommands.cpp`, list `commands` and `DebugCommands_Help`), plus `[AUTOHIS]` (all builds). A new command goes
  into this table, the `[HELP]` text and the Test commands line of changes.md in the same commit. Notes per item follow
  below.

  | command | what it does | item |
  |---|---|---|
  | `[HELP]` | lists the commands | 46 |
  | `[POS]` / `[POS x y]` | the grid square under the mouse, or square x,y (0-based, as the map hash and logs have it), and the units on it | 46, 230 |
  | `[GOTO x y]` | centres the view on x,y (1-based, as the game shows) | 46 |
  | `[SELECT id]` | centres on a unit and selects it if it is the player's | 46 |
  | `[LOG]` / `[LOG id]` | state of the selected unit, or of any unit of any team; armed units also get range, ammunition, shots and target | 46, 269 |
  | `[DEBRIS n]` / `[DEBRISL n]` | small / large debris worth n under the mouse | 46 |
  | `[UNIT TYPE]` / `[UNIT TYPE team]` | a unit by resource name (SPLYTRCK, CONSTRCT, ...) under the mouse, the player's team by default | 46 |
  | `[MAKE TYPE]` | like `[UNIT]`, but the unit counts as made by a factory (Behavior defaults) | 229 |
  | `[CARGO n]` / `[HITS n]` | cargo / hits of the selected unit | 46 |
  | `[AMMO id n]` | ammunition of any unit of any team | 269 |
  | `[RULES]` / `[RULE NAME 0/1]` | lists the rules / sets a rule or settings key | 46, 50 |
  | `[ENDTURN]` / `[ENDTURN n]` | ends the player's turn; with n, also the next n-1 turns, each 1.5 s after the player's turn starts (no sleeps needed in harness loops) | 48, 292 |
  | `[SURVEY x y r]` | raw/fuel/gold totals in a radius | 48 |
  | `[MARKS]` | store, capacity, net production and flags of the selected unit's complex | 48 |
  | `[FILLCOMPLEX]` | fills every store of the selected unit's complex | 48 |
  | `[CENTER id]` | centres the view on a stationary unit | 48 |
  | `[SERIES dx dy n]` | the selected constructor in its finished 2x2 block goes on with n more blocks | 230 |
  | `[RESEARCH]` | opens the Research Topics screen | 196 |
  | `[BUGREPORT]` | saves a bug report at once | 278 |
  | `[AUTOSURVEY]` | puts the selected surveyor on Auto survey | 258 |
  | `[WHY]` / `[WHY id]` | why a unit idles or does what it does: for a player auto unit its job, waits (turn, end-of-turn mover, idle delay, no movement), moves this turn, jobs passed over this turn, claim, and every job it may consider with the reason it is taken or passed over (claimed by N, out of reach, enemy fire, attack history, does not fit, outside its area); for other units the task chain; then the unit's last 12 AI log entries (kept in memory for auto units even with the log off) | 284 |
  | `[CLAIMS]` / `[CLAIMS ON/OFF]` | all auto claims (bulldozer, supply, repair, scout areas, surveyor lanes) with owner, target and steps; ON draws the player's claims on the map (yellow lines to the job, blue scout areas, green lanes) | 285 |
  | `[DANGER]` / `[DANGER x y]` / `[DANGER x y id]` | the square under the mouse or x,y (1-based): enemy units with it in range (attack, range, ammo, seen, can hit the unit), attack-history entries covering it, each computer team's damage potential there; with a unit (id, or the selected player unit) also how the unit judges it | 286 |
  | `[TRACE id]` / `[TRACE OFF]` / `[TRACE]` | every square a unit of any team reaches, with order, state and task, into stdout.txt and the AI log; the path on the map in red | 287 |
  | `[OSC]` / `[OSC CLEAR]` | units that came back to a square they had left in the same turn (this and the last turn), per unit with the count and the last way round; every unit is watched, no trace needed | 287 |
  | `[TARGETS]` / `[TARGETS id]` | an armed unit's view of targets: computer units as `AiAttack_SelectTargetToAttack` / `AiAttack_CanAttack` see the spotted units (firing square, distance² against range², valid, can attack, the pick); player units the enemies they see near their range | 288 |
  | `[PATH id x y]` | to x,y (1-based): the square can be entered, reachable as the auto units search (ignoring danger and keeping out of it), the cheapest way past units and over terrain only (steps, cost in quarters, turns), units blocking the terrain way, squares in known enemy fire | 289 |
  | `[AILOG]` / `[AILOG ON/OFF]` / `[AILOG LIMIT n]` / `[AILOG UNIT id]` / `[AILOG FIND text]` / `[AILOG ALL]` | the AI log at run time: status, on/off, entry limit (0 keeps everything in one file), only entries whose text contains the unit's display name or the text, all entries again | 290 |
  | `[DUMP]` | writes `units.csv` (one row per unit: id, type, team, square, order, state, task chain, hits, ammo, shots, speed, cargo, auto modes, claim, enemy, parent, name) to the preferences folder; every bug report has one too | 291 |
  | `[KILL id]` | any unit of any team self-destructs | 292 |
  | `[SPEED id n]` | movement points of any unit | 292 |
  | `[REVEAL]` | toggles seeing the whole map (the [MAXSPY] switch) | 292 |
  | `[SAVE n]` | saves to slot n at once (or once that is safe) | 292 |
  | `[LANES]` / `[LANES ON/OFF]` | each auto surveyor's last lane plan: base, frontier ring, ring limit, lane, new squares, gaps; ON draws the player's lanes (green) and ring limits (blue) | 293 |

  Messages: every line goes to stdout.txt as "Test command: ..."; the message box shows the first lines that fit (its
  buffer holds 800 bytes) and says how many more are in stdout.txt.
  | `[AUTOHIS]` | (all builds) toggles the attack-history display | 165 |

- Test commands (debug builds only, item 46, src/debugcommands.cpp): typed on the map like the cheat codes. With the
  harness: `./cmd.sh "[DEBRIS 20]" 300,240` (moves the mouse to game coordinates 300,240 first, types, screenshots
  `cmd.png`, prints the result line from stdout.txt). Commands: `[HELP]`; `[POS]` grid square under the mouse (0- and
  1-based) and the units on it; `[GOTO x y]` centers the view (x, y as the game shows them, 1-based); `[SELECT id]`
  centers on a unit and selects it if it is the player's; `[LOG]` the selected unit's state (also in stdout.txt);
  `[DEBRIS n]` / `[DEBRISL n]` small / large debris worth n under the mouse; `[UNIT TYPE]` / `[UNIT TYPE team]` a
  unit by its resource name (SPLYTRCK, BULLDOZR, CONSTRCT, TANK, ...; team = index, the player's by default) under the
  mouse; `[CARGO n]` / `[HITS n]` for the selected unit; `[RULES]` lists the game rules, `[RULE NAME 0|1]` sets one
  (names as their settings, e.g. AUTO_BULLDOZERS; lookup is case-insensitive, the input comes in upper case, settings
  keys of the Preferences dialog like mark_lost_production work too). Not in network games. Use these instead of
  temporary code.
  Item 230 additions: `[POS x y]` the units on a grid square (0-based, as the map hash and the logs have them);
  `[SERIES dx dy n]` the selected constructor, waiting in the 2x2 block it finished, goes on with a series of n more
  blocks of that kind, 2 squares apart in the direction dx, dy (e.g. `[SERIES 0 1 3]` downward).
  Item 48 additions: `[ENDTURN]` ends the player's turn immediately (menu-click equivalent); `[SURVEY x y r]` raw/
  fuel/gold totals in a radius; `[MARKS]` the selected unit's complex store/capacity, net production and flags;
  `[FILLCOMPLEX]` fills every store of the selected unit's complex (fills X marks / FULL badges deterministically);
  `[CENTER id]` centers the view on a stationary unit by id (no side effects, use before screenshots). Note: the map
  redraws its markers only when a zone re-renders - after scrolling or view centering re-run `[FILLCOMPLEX]` (or any
  access update) to refresh them at the new scroll.
  Item 196: `[RESEARCH]` opens the Research Topics screen of the player (any research center of the team). Harness notes
  (2026-12-08): copy assets/language.json into run/max-port/ after adding strings; SDL_Log lines reach
  home/max-port/stdout.txt only when the game exits (buffered); a Path is picked by clicking inside the tape, Shift must
  be down at that click (xdotool keydown shift, mousedown/mouseup).
  Item 50 additions: `[RULE end_turn_checklist 0|1]` / `[RULE end_turn_confirm 0|1]` set the new settings keys; note
  that only the Preferences flow (Actions dialog Done) creates/removes the checklist button and applies the confirm
  switch live, `[RULE]` changes take effect at the next load or Preferences visit.
  Item 52 additions: `[RULE auto_repair 0|1]` switches the new Auto repair rule (same group as `auto_bulldozers`); a
  spawned repair unit (mouse over an empty map square, `[UNIT REPAIR]`) gets its Auto flag via popup key 6 (key 0 for
  Auto upg when `repair_upgrades` is on), `[LOG]` shows the flags and the task; the ai_log (`log_file_debug` 1 in
  settings.json, in the `settings.DEBUG` section) shows the task's picks ("Auto repair: drive to / repair / upgrade
  ..."). Note the AI log itself slows turn ends to tens of seconds - turn off for turn-end timing tests.
  Item 53 additions: `[RULE auto_supply 0|1]` switches the new Auto supply rule; `[UNIT SPLYTRCK]` spawns a supply
  truck, its Auto flag comes via popup key 6, `[LOG]` shows the flag and the task. To test a delivery: spawn a
  constructor next to it, `[CARGO n]` a small amount on the builder, key 1 (Build) opens the Construction Menu, click
  the item row, Done, then click inside the tape - the tape sits at the builder's own square, the mouse does not move
  it. A builder is supplied when it has nothing to spare over its build reserve, so any builder at work gets topped
  up eventually. The speed rows in the menu only offer what the builder's cargo can pay for.
  Item 54 additions: `xdotool key shift+6` (or `key shift+1` on a surveyor) starts the work area picking of the
  selected auto unit, two map clicks store the corners; the popup key handlers read the shift state, not the text
  event - `input.cpp` now delivers the shifted digit codes (`GNW_KB_KEY_SHIFT_n`) on the key down and skips the
  redundant text input events (they arrive unreliably and sometimes out of order for Shift + digit). The `[LOG]`
  output shows `area [x,y to x,y]` (1-based) or `area none`. `[RULE]`-style debug for the drawing switch is not
  needed: set `auto_area_draw` in the OPTIONS section of settings.json and reload. With an area that holds nothing
  to survey the auto survey task gives up immediately (`auto_survey` false again) - that is the filter working, not
  a broken toggle.
  Item 57 additions: the overview needs TWO ended turns before it shows (the first record only stores the baseline);
  set `turn_overview` in the OPTIONS section of settings.json (or click the Actions page 2 row, value box of the
  last row) and reload. The game auto-selects a unit whenever nothing is selected (the panel picks a default), so
  the overview owns the corner while it is on: `GameManager_MenuCreateFlic` and the status rows of
  `GameManager_UpdateInfoDisplay` are guarded, the status panel below the corner keeps working. `win_print` into
  WINDOW_CORNER_FLIC needs SCREEN coordinates (all WindowManager windows share one screen-sized GNW window; local
  x,y garble the text). Dialog row coordinates: the value boxes sit at screen y 102/122/.../242 (15px tall) - a
  click at the label's height misses. The etwait turn-end waits: one kit-7 end turn takes ~80-90s, a bare sleep 50
  ends before the AI is done and the second [ENDTURN] is swallowed silently.
- Screen offset: the SDL window is 800x600 with the game's 640x480 logical screen at +80,+60; game coordinates in the
  window table are logical, so clicking a button at logical (x,y) means `xdotool mousemove (x+80) (y+60)`. Manual
  clicks without the offset land at (x-80, y-60) - the game then sees the cursor at the wrong place (often clipped to
  the top edge, which edge-scrolls the view to the top left). The harness scripts already add the offset. Keep every
  test (start, load, clicks, screenshots, log greps) in ONE `wsl.exe -- bash -c` invocation: the game dies with SIGHUP
  when its starting session exits, so follow-up sessions find it dead. Hold clicks ~0.2s (`mousedown`, sleep, `mouseup`)
  - a bare `xdotool click` can fall between the game's frames.
- Positions on screen: the map view's pixel of a square is `(grid * 64 * 65536 / Gfx_MapScalingFactor) - Gfx_MapWindowUlx
  + 180` (y: `... - Gfx_MapWindowUly + 18`); easier: `[GOTO]` then `[POS]` with the mouse on a spot.
- Other scripts: `eight.sh` (new 8-team custom game), `game.sh`, `more.sh` (end N turns), `pick.sh` (site selection).
- Copy `assets/language.json` and `assets/help.json` to `/home/claude/run/max-port/` after changing them.
- Game log: `/home/claude/run/home/max-port/stdout.txt` (SDL_Log output, "AI economy:", "AI targeting:" lines).
- Settings for the harness: `/home/claude/run/home/max-port/settings.json` (`{"settings":{SECTION:{...}}}`).
- `[MAXSPY]` typed on the map (key:bracketleft m a x s p y bracketright Return) shows all units; `all_visible` in the
  DEBUG section of settings.json removes fog. Assertion dialogs block the game; click Ignore (~327,329).
- gdb: a wrapper script `exec gdb -batch -x cmds.gdb <binary> > gdb.out 2>&1` passed as MAXBIN works well with
  conditional breakpoints and hardware watchpoints (used to find the stranded factory unit bug).
- Saves and logs from David's PC: `D:\Games\max-port-dev` (portable dev build), autosave backups `save10.bak/.baN`.
  A save on a random map needs that map from `D:\Games\max-port-dev\maps` in `/home/claude/run/home/max-port/maps`.

## Delivering work to David
1. Commit on `max-updates` in `$HOME/mnt/max-dev` (format above), one commit per item or tight group of items, with
   `changes.md` / README / ROADMAP updates in the same commit.
2. Never commit `cmake/versions.cmake` local edits, build folders, bundles or the untracked files in the clone's root.
3. Report the commit hashes from `git log`, never guessed ones.
4. Tell David to run `cmake --install` after building when language.json/help.json/settings changed (install merges
   new settings into his settings.json: MAX_INSTALL_SETTINGS=MERGE).

## Handing work to Sonnet (what worked)
- Batches of 2-4 items that touch the same code; one cold-start read per area. Sonnet runs cost ~90k-230k tokens.
- Spec template: repo path/branch; "implement, build, report; do NOT commit/push/run the game; do not touch
  cmake/versions.cmake"; the editing rules above (crlfedit, JSON, README binary, clang-format CRLF check); build and
  test commands with the allowed warnings; the next free language key; then per item: exact files/functions/line hints,
  the behaviour, edge cases, settings keys and defaults, UI placement constraints, help.json/README updates; finally
  "report concisely + `git diff --cached --stat`, leave changes staged".
- Always review the staged diff, rebuild, and check the UI in the harness yourself. Sonnet's typical misses: text that
  does not fit (wrong font height or field width), layouts it could not see, LF conversion by clang-format.
- Map editor work happens on a copy (stage `D:\Games\max-dev\mapeditor`, `git init` it locally for diffs,
  commit changed files back with device_commit_files using expectedMtimeMs). Tkinter is not available in the cloud;
  run its pytest suite with `MAX_DIR=/home/claude/run/data`.

## Codebase pointers learned
- Corner unit display: `GameManager_UpdateInfoDisplay` (game_manager.cpp) builds `status`, `building_name`,
  `building_progress`; extra lines grow the flic text height.
- Map overlays: drawmap.cpp `DrawMap_UpdateOffBuildingMarkers` (per-frame settings read, 100 ms pulse, dirty bounds),
  `DrawMap_GetMarkColor`, `DrawMap_RenderMarker`, `DrawMap_RenderUpgradeArrow`, `DrawMap_RenderRubbleMaterial`.
- More Preferences page (morepreferencesmenu.cpp) is FULL down to the buttons at y 383; new settings either go to
  settings.json only (documented in README) or need a third page / layout change.
- Popup buttons: `UnitsManager_RegisterButton(buttons, state, caption, position_digit, handler)`; the first letter
  of each caption is also a keyboard shortcut (X = x-fer, B = Build, E = enter). Map keys in use include F, G, C
  (repeat build), Q/E (fill/empty for capable units).
- AI settings: aieconomy.*, aitargeting.*, aiteams.hpp (per team sets AI_TEAM_n), aisettingsmenu.cpp (generic dialog;
  layouts Small/Large/LongLabel). AI strategy change mid-game: `AiPlayer::SetStrategy`.
- Save/load screen: saveloadmenu.cpp (9 buttons incl. AI and Autosaves), autosavemenu.cpp.
- Transfer: `GameManager_TransferCargo`, `GameManager_StartTransfer`, `GameManager_GetTransferSource`,
  `UnitInfo::ProcessTransfer`, ORDER_TRANSFER.
- Builders: buildmenu.cpp `BuildMenu_StartBuild` (shared by the menu and the C key), path builds
  `GameManager_PathBuild`, `UnitsManager_BuildNext`; finished builder waits in ORDER_BUILD/ORDER_STATE_UNIT_READY with
  the building as `GetParent()`.
- Factories: finished unit inside -> factory storage = 1 and parent = unit (UnitInfo::SpawnNewUnit);
  TaskCreateUnit::ReleaseStoredUnit brings it out before a new build.
