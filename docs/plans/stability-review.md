# Stability and save-corruption review

Written 2026-11-09 by the coordinating session. Scope: the save/load path (smartfile, saveload, saveloadmenu,
hash, unitinfo FileLoad), the other files the game writes (settings.json, loadouts), and the assertion setup. Each
finding has a severity, a test that proves or disproves it, and a proposed fix. Nothing is changed yet.

## Findings

### S1 HIGH: saving overwrites the old file before the new one is complete
`SmartFileWriter::Open` does `fopen(path, "wb")` on the real save file: it is truncated at once and filled while
the save runs. A crash, power loss, kill or full disk during the save leaves a cut file and the previous save in that
slot is gone. Autosaves are partly protected (`SaveLoadMenu_CreateBackup` renames the old file to `.bak` first), manual
slots, the network save (`remote.cpp:2482`) and `save.dbg` are not. There is no `fflush`/`fsync` before close.
- Test: harness game, stop with gdb inside `SaveLoad_Save` (breakpoint after the unit lists), `kill -9`, then check the
  slot: today it is cut, after the fix it must be the previous save. Second test: game home on a tiny tmpfs (e.g. 2 MB)
  so a save cannot fit: the old save must survive and the player must get a message.
- Fix: write to `<file>.tmp`, flush + `fsync` (`_commit` on Windows), close, check every step, then replace the target
  (`std::filesystem::rename` on POSIX; on Windows `MoveFileExW(..., MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`
  since MinGW `rename` may refuse an existing target). Autosave backup rotation moves to after a successful write.
  On failure delete the `.tmp` and keep the old file.

### S2 HIGH: write errors are lost and the player is not told
`SaveLoad_Save` collects `error |= !file.Write(...)` for the header only; the world hash write, every
`FileSave` (unit lists, hashes, heat maps, messages, AI) and `file.Close()` (where buffered write errors show up) are
unchecked. `SaveLoadMenu_Save` ignores the result: on failure only the "game saved" voice is skipped.
- Test: same tiny-tmpfs game as S1; today the save "succeeds" silently or leaves a cut file.
- Fix: sticky error flag in `SmartFileWriter` (any failed `fwrite` sets it), `Close()` returns false on that flag or a
  failed `fclose`, `SaveLoad_Save` returns it, `SaveLoadMenu_Save` shows "Saving failed: <slot>" (new key) and logs.
  Network game: log the failing peer; no protocol change.

### S3 HIGH: a cut save loads as a success
Short reads return 0 / leave values unchanged and nothing remembers it. A save cut after the unit lists loads with
missing units, no AI state, and (missing extensions) silently falls back to classic AI targeting and all Rules toggles
off. Combined with S1 this turns a crash during save into a quietly broken game.
- Test: unit test (max_tests) writing a small object graph and reading it back cut at every byte offset: today no
  failure is reported. Harness: a real `save1.dta` cut at 50%/90%/-1 byte, load it: today it loads.
- Fix: sticky "failed/short read" flag in `SmartFileReader`; loaders check it before returning true and return false
  (callers already go back to the main menu on false) with a "save file is damaged" message (key `61ef` or a new one).
  Extensions: "file ends exactly where the block would start" = old save (defaults, as now); "block starts but is
  cut" = damaged.

### S4 HIGH: damaged data crashes or aborts instead of failing the load
- `ReadObject`: bad object/type indices are checked only by `SDL_assert`; past it `GetRegister()[type_index - 1]`
  indexes out of range.
- `ReadObject` returns nullptr for index 0 and `dynamic_cast` can return nullptr; `SmartList_UnitInfo_FileLoad`
  dereferences it (`list.PushBack(*unit)`).
- `UnitHash`/`MapHash::FileLoad` take `hash_size` from the file, `new (std::nothrow)` can return nullptr, then it is
  used. Counts (`ReadObjectCount`) have no upper bound.
- `Read(std::string)` / `Read(std::vector)` allocate whatever 32-bit length the file says (up to 4 GB) inside
  `noexcept` functions: `bad_alloc` there is `std::terminate`, even under the `try/catch` of
  `SaveLoad_GetSaveFileInfoV71`. That reader runs for every slot when the Load/Save menu opens, so **one damaged file
  in the save folder can crash the menu itself**.
- `unit_type`, `team` and similar values from the file are used as array indices (the team is guarded in one place,
  `unit_type` is not).
- Tests (max_tests, `test/smartfile.cpp`): string length 0xFFFFFFF0 with a 10-byte file must return false without
  allocating; type index 0 and > register count must give nullptr + failed flag; object index far ahead likewise.
  Harness: put damaged files (random byte flips with a fixed seed, huge lengths patched into the header) in slots
  1-3, open the Load menu (must list them as empty/damaged, not crash), load each (message + main menu).
- Fix: the reader refuses lengths/counts larger than the bytes left in the file; `ReadObject` returns nullptr and sets
  the failed flag instead of asserting; list/hash loaders skip nulls and stop on failure; `hash_size` limited to a sane
  range; `UnitInfo::FileLoad` checks `unit_type < UNIT_END` and `team < PLAYER_TEAM_MAX` and flags failure.

### S5 MEDIUM: settings.json and loadouts are rewritten in place
`Settings::Save` (`settings.cpp:579`) and `loadout.cpp:196` write with a plain `std::ofstream` on the real file. A
crash during the write leaves a cut JSON; the next start fails to parse it and every setting (Rules toggles, AI
dialogs, team names) is back to defaults, then saved over.
- Test: start once, cut `settings.json` in half, start again: check what the game does and whether the old values are
  lost for good (expected today: defaults, file rewritten).
- Fix: same tmp + flush + replace helper as S1 (one shared `AtomicFile_Write(path, bytes)` used by all three), and on a
  parse error keep the broken file as `settings.json.broken` before writing defaults.

### S6 MEDIUM: assertions are on in release builds
`CMakeLists.txt` sets `SDL_ASSERT_LEVEL=2` for every build, so any `SDL_assert` in a player's game opens SDL's modal
Abort/Retry/Ignore box; in fullscreen that can look like a hang, and "Abort" ends the game without saving. Several
asserts sit on paths the player can reach (`SaveLoad_Save` mission team-type checks, `ReadObject`,
`UnitInfo::FileLoad` grid checks).
- Test: grep the logs of the verify-test games for "Assertion"; run the corrupt-save harness test with level 2 vs 1.
- Fix: keep level 2 but install `SDL_SetAssertionHandler` in release builds that logs the assertion once (file, line,
  condition) and returns `SDL_ASSERTION_IGNORE` (debug builds keep the dialog). The S4 checks make the load-path asserts
  real error handling first.

### S7 LOW: autosave rotation order
With S1 the old autosave is renamed to `.bak` before the new one exists; a failed autosave leaves slot 10 missing
(the `.bak` is still there). Covered by the S1 fix (rotate only after the `.tmp` is written).

### S8 LOW: network saves can differ between peers silently
Every peer saves its own copy; a peer whose save fails says nothing. After S2 the failure is shown locally; telling
the other players would need a protocol message (not proposed now).

### S9 (requested): checksum on every save file
A trailer at the very end of V71/V72 saves: magic `"MXCK"` (uint32), CRC-32 (IEEE, uint32) of every byte before the
trailer. Written last, after the extensions block.
- Compatibility: older M.A.X. Port versions stop reading after the extensions block and ignore trailing bytes, so
  they still load new saves. Saves without the trailer (older versions, the original game's V70) load exactly as now,
  only without the check. Format numbers and the network protocol are unchanged.
- Writer: `SmartFileWriter` keeps a running CRC over every byte it writes (no second pass); `SaveLoad_Save` appends the
  trailer just before the S1 flush and replace. Optional extra: re-open the `.tmp` and verify the CRC before it
  replaces the old save (catches a bad write before the good file is gone; saves are a few MB, so it is quick).
- Reader: `SmartFileReader::Open` checks the last 8 bytes; with the magic it computes the CRC of the rest and stores
  the result (`ChecksumState: none / ok / bad`). `SaveLoad_Load` refuses a `bad` file with a "save file is damaged"
  message (back to the main menu, nothing half-loaded), the Load menu shows such slots marked damaged instead of
  their title, so a bad file is never parsed for anything beyond the check.
- What it does not do: it detects damage, it does not prevent or repair it (that is S1), and it cannot catch a game
  state that was already wrong in memory when it was saved. Old saves without the trailer and hand-edited files still
  need the S3/S4 validation.
- Tests (max_tests): round trip gives `ok`; flipping any single byte gives `bad`; cutting the file gives `bad` or
  `none` (a cut that removes the trailer) and then S3 catches the short read; a file without a trailer gives `none` and
  loads. Harness: a saved game loads; the same file with one byte changed is refused with the message; a save from the
  previous build (no trailer) still loads.
- Batch: writer side in S-A, reader side and menu marking in S-B.

## Status
- 2026-11-09 Batch S-A (S1, S2, S5, S7, S9 writer side) done. S7 became: the backup is staged as
  `<save>.bak.new` (hard link, copy as fallback) and the backups rotate only after a successful save. Harness checks:
  old save loads, autosaves carry a valid trailer, new saves load, rotation correct, disk-full autosave shows the
  message and keeps save + backups + settings.json, kill -9 just before the replace keeps everything (leftover
  `.tmp`/`.bak.new` cleaned by the next save).
- 2026-11-09 Batch S-B (S3, S4, S6, S9 reader side) done by the coordinating session. Reader: data end stops before
  the trailer, checksum NONE/OK/BAD at Open, sticky failure flag, failed reads give zeros, lengths and counts larger
  than the bytes left are refused without allocating, ReadObject returns nullptr for bad indices. Loaders: checkpoints
  after the header, the units/hashes, the message logs and the end; unit type, map position, hash sizes, build lists,
  complexes, player/active team checked. Bad checksum: refused before anything is touched; the Load menu marks the
  slot DAMAGED and says why on Load. In-game load: a bad checksum leaves the running game as after Cancel, later damage
  goes back to the main menu. Release builds log assertions once instead of the SDL dialog. Harness: cut old save, cut
  new save, flipped byte, huge length in the header, 3 saves with 20 random bit flips (no checksum: they load, no
  crash), all real saves in the test home list and load as before.

## Suggested batches
- **Batch S-A (Sonnet):** S1, S2, S5, S7, S9 writer side — shared atomic-write helper, sticky writer error, failure message, settings
  and loadout through the helper, unit tests for the helper and the writer flag. Contained, no format change.
- **Batch S-B (Opus):** S3, S4, S6, S9 reader side — reader validation, loader failure paths, assertion handler, unit tests with cut
  and garbled files, harness test with damaged slots and the tiny-tmpfs/kill tests.
- Save format and network protocol stay unchanged; existing saves keep loading (tests: all saves in the verify-test
  homes load before and after).
