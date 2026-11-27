# Batch: dialog rows for five settings that only live in settings.json

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`; check `git ls-files --eol` before editing; JSON edited as text with `open(p, newline='')`,
tab indented, keep the file's exact formatting (it round-trips with `json.dumps(d, indent='\t', ensure_ascii=False) +
'\n'`); README in binary mode (CRLF); `git add`, `git clang-format`, `git add`; undo reflows in code you did not
touch). Builds: `build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and
`build/linux-x64-relwithdebinfo`; start with `setsid nohup cmake --build ... > log 2>&1 &` and poll. Do NOT run the GUI
game (the reviewer tests it), commit, push, or touch cmake/versions.cmake. New language keys: next free after de7c;
add en-US AND fr-FR, de-DE, it-IT, es-ES, ru-RU (every key in language.json now has all six; use the terms of the
existing keys, e.g. the labels of neighbouring rows), short labels.

See docs/plans/settings-audit.md ("Keys without UI"). Add:
1. `auto_survey_coordination` (default 1): a switch row "Coordinated surveyors" on the Rules dialog, page Automation
   (src/aisettingsmenu.cpp RulesModel pages, next to the auto rows), with a help text: your auto surveyors claim their
   targets and spread out instead of surveying the same squares; computer players use their own AI economy value. Check
   how the game reads the key (survey coordination code) and when (new game / in game): if the Rules dialog in a running
   game shows stored game state for its rows (`LoadValue`, `Rules_GetStoredSwitch`), make this row behave like the
   other rows of its kind (either it is a preference read live, then it is a plain settings row in game too, or it is
   game state, then follow the pattern). Is it locked by "Original game" (IsRowLocked)? It is a helper for human
   players like the Auto rows: treat it like them. Network: if the Auto rows are sent in the network rules list
   (src/networkrules.cpp), decide whether this one must be too (it changes only the local player's own auto surveyors'
   choices; if those orders go over the network like any order it needs no sync, say what you decided).
2. `random_map_button`, `map_editor_button`, `ai_loadout_button` (default 1): three switch rows on Controls, page
   Panel buttons (or the page where the other show/hide-button switches are), labels "Random map button", "Map editor
   buttons", "Loadouts button", help texts saying which screen's buttons they show. Check the rows fit the page's row
   limit (12 rows a page); if not, add a page the way other dialogs did.
3. `autosave_backups` (default 6, range 1-50): a number row. Prefer a row in an existing settings dialog page where
   save-related rows are (e.g. Controls or Rules > Safety next to Safe AI turn save, whichever already holds save
   preferences; say which and why) using the dialog's number row type; only if no fitting page exists, put it on the
   Autosaves screen. Check how the autosave code reads it (live or at start) and that lowering it does not delete
   existing backups unexpectedly (say what happens).
- README: the rows in the dialog tables, remove these keys from any "only in settings.json" wording; changes.md (final
  state, one line in the settings menus section); help.json if the dialogs' help lists rows; update
  docs/plans/settings-audit.md (these keys now have UI).

## Check
Tests pass, no warnings in both builds.

## Report
Concisely: where each row is (dialog, page, position), the language keys, the decisions asked for above,
`git diff --cached --stat`. Leave everything staged, not committed.
