# Batch E: switches for the new conveniences (David's request, 2026-11-03)

Every new UI element must be possible to turn off, and the new quick actions (Fill, Empty, Repeat build) must have a
key the player chooses plus a switch that removes both the key and the popup menu button. Defaults keep today's
behaviour (everything on, keys Q / E / C).

## Ground rules (from DEV-NOTES.md)
- Repo `/home/claude/src/max`, branch `feature/eight-teams`. Implement, build, run the unit tests, report.
  Do NOT commit, push or run the game. Never stage or touch `cmake/versions.cmake`.
- Line endings: `git ls-files --eol <file>` first. CRLF (game_manager.cpp, units_manager.cpp, buildmenu.cpp,
  reportmenu.cpp, allocmenu.cpp, ...): ONLY `python3 -c "import sys; sys.path.insert(0,'/home/claude'); from crlfedit
  import edit; edit(path, [(old, new)])"` (patterns with `\n`, each `old` must match once). LF (aisettingsmenu.cpp/.hpp,
  morepreferencesmenu.cpp, settings.cpp, ...): normal Edit tool.
- language.json / help.json: TAB indented, Python `open(p, newline='')`. Use NEW keys from **d830 .. d87f** (verified
  free block; check each with `grep -c '"d83x"' assets/language.json` before use). README.md: binary-mode Python.
- Build `cmake --build build/linux-x64-debug -j2 2>&1 | grep -E "error|warning"` (2 cores, 10 min timeout). Allowed
  warnings: 2x `-Wformat-overflow` game_manager.cpp, `-Wformat-truncation` reportstats.cpp, `-Wsign-compare`
  taskabstractsearch.cpp:105 and resource_allocator.cpp:207. Tests `build/linux-x64-debug/test/max_tests` (48) on the
  FINAL code. Then `git add`, `git clang-format -- <changed .cpp/.hpp>`, `git add`; CRLF files still `i/crlf`.

## Settings (settings.cpp, section PREFERENCES, all default 1 unless noted)
| key | what it switches |
|---|---|
| `quick_fill_empty` | Fill / Empty: the keys AND the Fill/Empty popup buttons (units_manager.cpp ~687) |
| `key_fill` (81 'Q', exists), `key_empty` (69 'E', exists) | the keys; 0 = no key (the popup buttons stay) |
| `quick_repeat_build` | repeat last build: the key (game_manager.cpp ~6024, today hard-wired GNW_KB_KEY_C) |
| `key_repeat_build` (67 'C') | its key; 0 = no key |
| `square_build_button` | the Square button of the engineer build menu (buildmenu.cpp MobileBuildMenu; when off, Path goes back to 347,427 as in the original) |
| `max_material_button` | the Max Material button of the mining station allocation screen (find it: allocmenu.cpp) |
| `connector_transfer` | x-fer on connectors and other cargo-less buildings of a complex (`UnitsManager_HasComplexTransferUnit` and the transfer cursor paths that use it) |
| `unit_info_lines` | ALL extra lines added to the unit info (corner) window: building name/progress of builders, factory progress, building turns left, mining station output, eco-sphere points, bulldozer clearing line, finished builder name, debug-view lines (`GameManager_UpdateInfoDisplay`, `show_lines`, game_manager.cpp ~8340-8420). Off = the original two status lines |
| `upgrade_cost_hints` | the cost text when hovering Upgrade / Upgrade All in a building's popup (units_manager.cpp ~540-560, d777) |
| `economy_report` | the Economy tab of the Reports screen; off = the original 4 tabs at their original y (71/100/129/158), no Economy button |

Find every place each feature is created or handled and gate it; when a feature is off, behave exactly as before the
feature existed (no leftover button, no reserved space, the key does nothing). Read the settings when they are used
(cheap), so a change applies at once.

## Keys
- Replace the hard-wired `GNW_KB_KEY_C` / `GNW_KB_KEY_SHIFT_C` case with a check like `GameManager_ProcessFillEmptyKey`
  (game_manager.cpp ~5208): upper-case compare with `key_repeat_build`, only when `quick_repeat_build` is 1 and the key
  is not 0. Make sure C still does nothing else (it was free before).
- `GameManager_ProcessFillEmptyKey` returns false when `quick_fill_empty` is 0 or the key setting is 0.
- Allowed keys: letters A-Z and digits 0-9. A key may not be one the map already uses (collect them from the map key
  handling switch around game_manager.cpp ~5980-6100 — e.g. F, G and every other letter case there — and from the
  popup button shortcuts that are first letters, only if they would clash: the popup letters work only while a popup
  is open, so they do NOT block), and the three quick keys must differ from each other.

## Dialog: "Actions and displays"
- New button `Actions...` on More Preferences, on the "Keys" title line at the right, same image and size as the
  Colors button (Colors: `MorePreferences_ColorsUlx` 270, `MorePreferences_ColorsUly` 35 on the "Map Markings" line at
  y 45; the Keys title is at `MorePreferences_KeysUly` 175, so about (270, 165)). Caption d830 `Actions...`. Follow
  how the Colors button is created, registered and handled (MORE_PREFERENCES_KEY_COLORS) with a new key value.
  Help hot spot in help.json `MORE_PREFS_SETUP`.
- It opens a dialog built on the generic `AiSettingsMenu` (aisettingsmenu.cpp; see EliminationModel / AiStrategyModel
  for simple models). Title d831 `Actions and displays`. Rows (labels and descriptions as new keys, descriptions short):
  1. Fill and Empty — On/Off (`quick_fill_empty`)
  2. Fill key — key row (`key_fill`)
  3. Empty key — key row (`key_empty`)
  4. Repeat build — On/Off (`quick_repeat_build`)
  5. Repeat build key — key row (`key_repeat_build`)
  6. Square build button — On/Off
  7. Max Material button — On/Off
  8. Connector transfer — On/Off
  9. Unit info lines — On/Off
  10. Upgrade cost hints — On/Off
  11. Economy report — On/Off
  Key rows 2-3 are dimmed (IsActive false) while row 1 is Off, row 5 while row 4 is Off.
  Defaults button restores all on and Q / E / C. Done writes the settings, Cancel discards.
- KEY rows are a new row kind in the generic dialog: add `virtual bool IsKey(int32_t row) const { return false; }`
  to AiSettingsModel. Text = the key letter, or d-key `None` when 0. Clicking the value field (or Enter on the row,
  if the dialog has keyboard row selection) starts a capture: the info box shows `Press a key. Del clears it, Esc
  keeps the old one.`; the next key press sets it (A-Z, 0-9, stored as the upper-case ASCII code like key_fill
  today), Del/Backspace sets 0, Esc cancels. A key used by the map or by another quick key is refused with an info
  text naming it (`%c is already used.`), the capture stays active. The arrows of a key row do nothing (or are not
  drawn) — choose what is simplest in the existing drawing code and report it.
- 11 rows: check which layout the dialog picks (rows > 9 -> large; there is a row-height shrink for > 12) and that
  long labels fit (HasLongLabels); report the layout.

## README / help
- README: a short "Actions and displays" section listing the switches and keys with their settings.json names; update
  the Fill/Empty and repeat-build paragraphs to say the keys are set there and can be turned off.
- help.json: the new More Preferences hot spot.

## Report
Concise: per setting what is gated and where, the reserved/blocked key list you derived, the layout of the dialog,
the Actions button position, deviations and why, build warnings (none new), tests on the final code,
`git diff --cached --stat`. Leave everything staged, nothing committed.
