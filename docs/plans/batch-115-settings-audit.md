# Batch: item 115, settings audit

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`; check `git ls-files --eol` before editing; JSON edited as text with `open(p, newline='')`,
tab indented; README in binary mode (CRLF); `git add`, `git clang-format` for any .cpp/.hpp you touch). Builds:
`build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`); start a build with `setsid nohup cmake --build
... > log 2>&1 &` and poll. Do NOT run the GUI game, commit, push, or touch cmake/versions.cmake. Do NOT edit
assets/language.json translations other than en-US (other agents are writing translations into separate files;
adding a new en-US key is fine if needed). New language keys: next free after de7c.

## Goal
Every setting a player can change is documented and reachable:
1. List every key of `src/settings.cpp` (the settings table with defaults and sections) that this port added (compare
   with `git log -p` / blame: keys added in commits by "Claude", or check the original klei keys in
   `git show v0.7.2:src/settings.cpp` if it exists, else the oldest commit of the file) and for each find:
   - where the game reads it (src), and in which dialog/page a player changes it (src/aisettingsmenu.cpp SettingsRow
     tables, src/morepreferencesmenu.cpp, optionsmenu, Keys page, Rules, Displays, Controls, AI dialogs ...), or
     that it is only in settings.json (say so);
   - whether README.md documents it (the settings tables and the feature sections);
   - whether the dialog has help text for it (help.json / the row's description key in language.json).
2. Fix the gaps: README rows/sentences for undocumented keys (in the table where their siblings are, with default and
   meaning, written in the README's style), help texts where a dialog shows help for rows and a row has none (en-US),
   and report keys that have no UI and should maybe get one (do not add UI; list them with a one-line suggestion).
   Remove README rows for keys that no longer exist.
3. Check the other direction: README mentions of setting keys (backticked names) that do not exist in settings.cpp.

## Output
- Fix docs in place (README.md, assets/help.json, en-US entries in language.json only if a description key is
  missing and the code already refers to it).
- Write `docs/plans/settings-audit.md`: a table of all port settings (key, default, where changed in the UI, README
  section, help yes/no) and the list of keys without UI with suggestions.
- Tests pass (only if you touched code).

## Report
Concisely: counts (port keys, documented before/after, with UI, without UI), what you fixed, keys without UI with your
suggestions, README mentions of nonexistent keys, `git diff --cached --stat`. Leave everything staged, not committed.
