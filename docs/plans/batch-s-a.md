# Batch S-A: safe writing of saves and settings (stability review S1, S2, S5, S7, S9 writer side)

Written 2026-11-09 by the coordinating session; background in `docs/plans/stability-review.md`. Sonnet implements,
builds, runs the unit tests and reports. The coordinating session reviews, runs the harness tests, commits.

## Ground rules (from DEV-NOTES.md)
- Repo `/home/claude/src/max`, branch `feature/eight-teams`. Do NOT commit, push or run the game. Never stage or touch
  `cmake/versions.cmake`.
- Line endings: `git ls-files --eol <file>` first. CRLF files here: `src/smartfile.cpp`, `src/smartfile.hpp`,
  `src/saveloadmenu.cpp`, `src/remote.cpp` — edit ONLY with `python3 -c "import sys; sys.path.insert(0,'/home/claude');
  from crlfedit import edit; edit(path, [(old, new)])"` (patterns with `\n`, each `old` must match once). LF files
  (`saveload.cpp`, `settings.cpp`, `loadout.cpp`, `test/*`, CMakeLists): normal Edit tool. New files LF, added to
  `src/CMakeLists.txt` (and to `test/CMakeLists.txt` where the tests need them).
- language.json: TAB indented, Python `open(p, newline='')`. New keys from **d896 .. d89f** (verified free; check
  each). README.md: binary-mode Python.
- Build `cmake --build build/linux-x64-debug -j2 2>&1 | grep -E "error|warning"` in the background (nohup, poll; a
  foreground build over ~9 min is killed). Allowed warnings: 2x `-Wformat-overflow` game_manager.cpp,
  `-Wformat-truncation` reportstats.cpp, `-Wsign-compare` taskabstractsearch.cpp:105 and resource_allocator.cpp:207.
  Tests `build/linux-x64-debug/test/max_tests` (48 today, more after this batch) on the FINAL code, also in the
  background. Then `git add`, `git clang-format -- <changed .cpp/.hpp>`, `git add`; CRLF files must stay `i/crlf`.
- No save format number change, no network protocol change. Existing saves must keep loading.
- The Windows build (MSYS2 MinGW gcc/clang) cannot be compiled here: keep `_WIN32` code small, standard Win32 API only,
  and point it out in the report so it gets a careful read.

## 1. `src/crc32.cpp/.hpp` (new, LF, no game dependencies)
- `uint32_t Crc32_Update(uint32_t crc, const void* data, size_t size) noexcept` — CRC-32/IEEE (reflected polynomial
  0xEDB88320, table built once, constexpr or static). Convention: start with `Crc32_Init()` (0xFFFFFFFF), finish with
  `Crc32_Final(crc)` (xor 0xFFFFFFFF). `Crc32_Compute(data, size)` convenience.
- Unit test: `"123456789"` gives `0xCBF43926`; updating in two pieces gives the same as one piece.

## 2. `src/atomicfile.cpp/.hpp` (new, LF, no game dependencies apart from the standard library / Win32)
- `std::filesystem::path AtomicFile_TempPath(const std::filesystem::path& target)` → `target` + `".tmp"` (append, so
  `save1.dta` → `save1.dta.tmp`).
- `bool AtomicFile_Sync(FILE* file) noexcept` — `fflush`, then `fsync(fileno(file))` (POSIX) / `_commit(_fileno(file))`
  (`_WIN32`). False on any failure.
- `bool AtomicFile_Replace(const path& from, const path& to, std::string& error) noexcept` — POSIX
  `std::filesystem::rename` (replaces atomically); `_WIN32` `MoveFileExW(from.c_str(), to.c_str(),
  MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)` (do not rely on MinGW `rename`, it can refuse an existing
  target). On failure fill `error`, return false.
- `bool AtomicFile_WriteText(const path& target, const std::string& text, std::string& error)` — creates the parent
  folder, writes `text` to the temp path with `fopen(..., "wb")`, checks `fwrite`, `AtomicFile_Sync`, `fclose`, then
  `AtomicFile_Replace`. On any failure removes the temp file and leaves `target` untouched.
- Unit tests (in a new `test/atomicfile.cpp`, temp folder from `std::filesystem::temp_directory_path()`):
  write new file; replace an existing file (content is the new one, no `.tmp` left); failure case: target folder is a
  read-only dir or the target path is an existing directory → returns false, the old file (where there is one)
  unchanged, no `.tmp` left.

## 3. `SmartFileWriter` (smartfile.hpp/.cpp, CRLF)
- `Open(path)`: remembers `target_path = path`, opens `AtomicFile_TempPath(path)` with `"wb"`; resets
  `m_failed = false` and the running CRC. `filepath` (used by `Delete()`) is the temp path.
- `Write(buffer, size)`: if `file == nullptr` or `fwrite` fails → `m_failed = true`, return false; else update the
  running CRC with the bytes. Every other Write goes through it, so the flag is sticky for all of them.
- `[[nodiscard]] bool HasFailed() const noexcept`, `[[nodiscard]] uint32_t GetChecksum() const noexcept` (finalised
  CRC of every byte written so far).
- `bool WriteChecksumTrailer() noexcept`: takes the current checksum, then writes `SmartFile_ChecksumMagic`
  (`0x4B43584DuL`, the bytes `"MXCK"` in the file, define it in smartfile.hpp next to the format enum with a comment)
  and the checksum (uint32). The CRC covers every byte before the magic. Remembers that a trailer was written.
- `bool Commit() noexcept`: `AtomicFile_Sync` (failure → `m_failed`), close; if a trailer was written, re-open the temp
  file read-only, recompute the CRC of all bytes except the last 8 and compare with the trailer (mismatch or read error
  → failed; log it); if not failed, `AtomicFile_Replace(temp, target_path)`; on any failure remove the temp file and
  log (`SDL_Log` is fine here, smartfile already logs). Returns success. Clears the object index list like `Close()`.
- `Close()` keeps its current meaning for existing callers = `Commit()` (return its result), so the existing
  test/smartfile.cpp round trip keeps working. The destructor must NOT commit a file that was neither committed nor
  closed: it abandons it (closes and removes the temp file). Check the existing test still passes; if it relied on
  the destructor, change the test to call `Close()`.
- `Delete()` removes the temp file (it never touches the target).
- Unit tests in `test/smartfile.cpp`: (a) round trip through Open/Write/Close still reads back (existing test);
  (b) after `Close()` no `.tmp` exists and the target has the content; (c) writer destroyed without Close → target
  unchanged (pre-existing content kept), no `.tmp`; (d) checksum trailer: last 8 bytes are `"MXCK"` + CRC of the rest
  (compute with `Crc32_Compute` over the file bytes); (e) `Write` on a writer whose `Open` failed (path in a missing
  folder) returns false and `HasFailed()` is true, `Close()` returns false, target unchanged.

## 4. `SaveLoad_Save` (saveload.cpp, LF)
- The unchecked `file.Write(world)` gets `error |= !`. The rest (FileSave calls) is covered by the sticky flag.
- After the extensions block: `error |= !file.WriteChecksumTrailer();` then
  `result = !error && !file.HasFailed() && file.Commit();` (no `file.Close()` before). Comment that older versions
  stop reading before the trailer and that the reader side comes in Batch S-B.
- Nothing else in the save content changes.

## 5. Autosave backups (saveloadmenu.cpp `SaveLoadMenu_CreateBackup`, CRLF) — S7
- Today the current save is RENAMED to `.bak` before the new one is written, so a failed autosave leaves the slot
  empty. Change the last step to `std::filesystem::copy_file(save_path, backup_path, overwrite_existing)` (the rotation
  of older `.ba1..` files stays as it is). The slot keeps its file until the new save replaces it atomically.

## 6. Failure message (saveloadmenu.cpp `SaveLoadMenu_Save`) — S2
- When `SaveLoad_Save` returns false: `SDL_Log` the full path, and show a message to the player, new key **d896**
  "Saving the game failed. The previous save in this slot is kept." — modeless in game
  (`MESSAGE_BOX_WARNING, MESSAGE_BOX_MODELESS`, see how game_manager.cpp shows warnings) so an autosave or network save
  failing does not block the turn. Keep the text on one line of the message box if possible (short).
- The deterministic re-seed (`Remote_RngSeed = rng_seed` etc.) still only happens on success (as now).

## 7. settings.json and loadouts — S5
- `Settings::Save()` (settings.cpp ~579): build the text as now, write it with `AtomicFile_WriteText`; log the error on
  failure, return false.
- `Settings::Load()` / `LoadScript`: when the file exists but fails to parse (the `json::parse_error` /
  `std::exception` paths), copy it to `settings.json.broken` (overwrite) before anything can write defaults over it,
  and `SDL_Log` that it was kept. Find where the defaults get saved after a failed load and make sure the copy happens
  first.
- `loadout.cpp` (~196): write with `AtomicFile_WriteText`, keep the existing `error` string behaviour.

## 8. Docs
- README: a short paragraph in the saving section (find where autosave/backups are described): saves are written to a
  temporary file and only replace the old save once complete; a failed save shows a message and keeps the old one;
  saves end with a checksum (older versions of the port ignore it; checking it on load comes with the next update —
  write "is checked when loading" only if Batch S-B is merged, so for now say "is written for checking"); settings.json
  is written the same way and a damaged one is kept as `settings.json.broken`.

## Report
Concise: files, keys used, how Close/Commit/destructor behave now, the `_WIN32` code verbatim, test list with results
(count on the final code), build warnings (none new), `git diff --cached --stat`. Leave everything staged, nothing
committed.
