# Batch: items 113 (message log filter) and 114 ("under attack" markers on the minimap)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol` before editing; JSON (language.json, help.json)
edited as text with `open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`,
`git add`; undo any reflow clang-format makes in code you did not otherwise touch; leave assets/*.json out of
clang-format). Builds: `build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and
`build/linux-x64-relwithdebinfo`; start a build with `setsid nohup cmake --build ... > log 2>&1 &` and poll (a tool call
times out after 10 min). Do NOT run the GUI game (the reviewer tests it), commit, push, or touch cmake/versions.cmake.
New language keys: the next free ones after de74 (check each = 0 occurrences in assets/language.json and src), en-US
only. Every new UI element gets a switch (setting, default on, in the dialog where its kind of switches are: look at how
the other display/marker switches of this port are added, e.g. `turn_overview`, the Displays dialog in
src/aisettingsmenu.cpp and settings.cpp, README Displays table). Not a rule: no Rules flag, no network concerns beyond
"nothing is sent".

## 113: message log filter
The message log is the Messages tab of the Reports screen (src/reportmenu.cpp: `InitMessages` ~863 fills
`message_lines` from `MessageManager_TeamMessageLog[GameManager_PlayerTeam]`, `DrawMessages` ~1205; entries are
`MessageLogEntry`, src/message_manager.hpp: text, icon `id`, unit, point, `is_alert_message`; `Select()` shows the text
and, for alerts, selects the unit or centres the map on the point).
- **Kinds:** survey first how messages are created (`MessageManager_AddMessage`, `MessageManager_DrawMessage` with a
  unit/point, the alert ones) and pick a small set of kinds that can be told apart at display time WITHOUT changing the
  save format: e.g. Combat (alerts: attacked, destroyed, enemy spotted), Production (unit/building finished, factory or
  builder events), Research and upgrades, Other. Derive the kind from what the entry already holds (icon id, alert flag,
  unit type); if a reliable split needs one more field, keep it in memory only and fall back to a derived kind for
  entries loaded from a save. Say which messages go where.
- **Filter control:** on the Messages tab, a row of small toggle buttons (one per kind, all on at first) in the style of
  the tab's existing buttons; a hidden kind's lines are left out of `message_lines` (rebuild it on a toggle, keep the
  selection if still shown). The choice is kept in a setting (bit mask) so it survives screens and games.
- **Go to:** every entry that has a position (alert or not, unit or point) can be centred on: double click a line (or
  the existing selection plus a "Go to" button: choose what fits the screen's existing controls) closes the Reports
  screen and centres the map on the entry's unit if it is alive and visible to the player, else on its point; entries
  without a position do nothing. Keep `Select()`'s current behaviour for the existing click.
- Switch: `message_filter` (default on): off = the Messages tab exactly as today (no buttons, all lines).

## 114: "under attack" markers on the minimap
- Record, per team, the squares where its units were hit by an enemy since the start of that team's last turn: hook the
  place where damage is applied (src/unitinfo.cpp ~1640 calls `Autoplay_RecordDamage(enemy->team, team, damage)`; use
  the same spot or the attack resolution there), store the target's square (and the attacker's square if known and
  visible to the team) with the turn. Keep at most ~32 recent points per team, merge points within 3 squares. Clear a
  team's list when its next turn starts (turn based: when it becomes the active team; simultaneous: at the turn
  start). Not saved; nothing sent over the network.
- Draw them on the minimap of the human player (GameManager_RenderMinimap / the minimap fog code, src/game_manager.cpp
  ~544 and the drawing it calls): a small marker (e.g. a 3x3 cross or square) in a clear colour (red / a colour button
  if the Displays dialog has a colour section, like `color_follow_line`, item 80), blinking with the existing blink
  timer used by other blinking markers if there is one, drawn over the fog. Also draw markers for units destroyed (in a
  second colour or the same) at their last square.
- Clicking a marker is not needed (the minimap click already centres the map).
- Switch: `minimap_attack_markers` (default on), in the Displays dialog next to the other map markings; off = no
  recording side effects visible, nothing drawn.
- Hot seat: each human team sees only its own markers (use `GameManager_PlayerTeam` at draw time).

## Docs
README (Displays table rows, a short paragraph for each feature, the Messages tab description), help.json if the
Reports/Displays help lists items, language.json, changes.md (final state only, in the panels/reports and display
sections).

## Check
Tests pass, no warnings in both builds. Unit tests where logic can be kept free of the GUI: the kind classification
(given icon/alert/unit type -> kind) and the marker list (merge within 3 squares, cap, clear on turn start) if you put
them in small functions/files (preferred).

## Report
Concisely: the kinds and how each message is classified (with examples), the filter UI and where it is drawn, the go-to
action, how attacks are recorded and cleared, how markers are drawn (colour, size, blink), settings keys and language
keys, what the reviewer should test in the game, `git diff --cached --stat`. Leave everything staged, not committed.
