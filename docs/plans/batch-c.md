# Batch C: economy screen on the Reports screen (items 13 and 13b)

Written 2026-11-03 by the coordinating session. David asked for the table (13) and the per-turn history with charts
(13b) in one batch.

## Ground rules (from DEV-NOTES.md)
- Repo `/home/claude/src/max`, branch `feature/eight-teams`. Implement, build, run the unit tests, report.
  Do NOT commit, push or run the game. Never stage or touch `cmake/versions.cmake`.
- Line endings: check every file with `git ls-files --eol <file>` before editing. LF: normal Edit tool. CRLF
  (reportmenu.cpp/.hpp, cargo.cpp/.hpp, ctinfo.hpp, game_manager.cpp, ...): ONLY
  `python3 -c "import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path, [(old, new)])"`
  (patterns with `\n`, each `old` must match exactly once). saveload.cpp is LF.
- New source files go into `src/CMakeLists.txt` (LF is fine for new files).
- `assets/language.json` / `assets/help.json`: TAB indented, edit with Python `open(p, newline='')`. Free language
  keys: **d7aa .. d7cf** (38, verified unused; d7d0 and up are taken). README.md: binary-mode Python edits.
- Build: `cmake --build build/linux-x64-debug -j2 2>&1 | grep -E "error|warning"` (2 cores, long timeout). Allowed
  pre-existing warnings: `-Wformat-overflow` in game_manager.cpp (2), `-Wformat-truncation` in reportstats.cpp.
  Tests: `build/linux-x64-debug/test/max_tests` (48 pass) on the FINAL code.
- Before reporting: `git add`, `git clang-format -- <changed .cpp/.hpp>`, `git add` again; CRLF files must still be
  `i/crlf` (`git ls-files --eol`).

## Part 1: the numbers (new `src/economyreport.cpp/.hpp`, LF)

```
enum EconomyMetric : int32_t {
    ECONOMY_WORKERS_AVAILABLE, ECONOMY_WORKERS_USED, ECONOMY_WORKERS_NEEDED,
    ECONOMY_RAW_MINED, ECONOMY_RAW_USED, ECONOMY_RAW_MAX_MINED, ECONOMY_RAW_MAX_USED,
    ECONOMY_FUEL_MINED, ECONOMY_FUEL_USED, ECONOMY_FUEL_MAX_MINED, ECONOMY_FUEL_MAX_USED,
    ECONOMY_GOLD_MINED, ECONOMY_GOLD_USED, ECONOMY_GOLD_MAX_MINED, ECONOMY_GOLD_MAX_USED,
    ECONOMY_POWER_GENERATED, ECONOMY_POWER_USED, ECONOMY_POWER_MAX_GENERATED, ECONOMY_POWER_MAX_USED,
    ECONOMY_TURRETS, ECONOMY_COMBAT_UNITS, ECONOMY_BUILDERS, ECONOMY_SUPPORT_UNITS, ECONOMY_AIR_UNITS,
    ECONOMY_SEA_UNITS,
    ECONOMY_METRIC_COUNT
};
using EconomyStats = std::array<int32_t, ECONOMY_METRIC_COUNT>;
EconomyStats EconomyReport_GetTeamStats(uint16_t team);                  // all complexes + unit counts
EconomyStats EconomyReport_GetComplexStats(uint16_t team, Complex* complex); // counts stay 0
std::vector<Complex*> EconomyReport_GetComplexes(uint16_t team);         // team's complexes, most buildings first
```

Per building of the team in `UnitsManager_StationaryUnits` that belongs to the complex (`unit->GetComplex()`; for the
team total, all buildings with a complex). Skip buildings that are not finished yet (find how a building under
construction is marked — e.g. its order/state while a constructor builds it, see `UnitsManager_BuildingReady` — and
report it) and disabled ones (ORDER_DISABLE).
- "Now" values from `Cargo_GetNetProduction(unit)` (as the game's allocation/complex screens use it): for raw, fuel,
  gold, power and life (workers) a positive amount adds to mined/generated/available, a negative amount to used.
  Mining stations: mined raw/fuel/gold are their mining amounts (already in the net production with the difficulty
  factor); their own consumption goes to used.
- "Max used": as if every consumer were on: for each building that consumes the resource, add its consumption rate
  (`Cargo_GetRawConsumptionRate(type, unit->GetMaxAllowedBuildRate())` for factories, `Cargo_GetFuel/Power/Life/
  GoldConsumptionRate(type)` for the rest, positive rates only). Workers needed = sum of positive life consumption of
  all buildings.
- "Max mined/generated": raw/fuel/gold = sum over mining stations of `X_mining_max * difficulty_factor / 4` (the same
  factor as Cargo_GetNetProduction; each resource on its own, so the three do not add up to one mine's 16 limit —
  say so in the help text); power = sum of the negative power rates (as positive) of all generators; workers available
  max = all habitats on.
- Fuel used by generators counts as used fuel (it is a negative fuel amount in the net production).
- Unit counts (team stats only), units finished and not disabled, including units inside transports/factories that
  are finished:
  - turrets: stationary GUNTURRT, ANTIAIR, ARTYTRRT, ANTIMSSL (check the exact ResourceID names);
  - combat units: mobile units whose base attack > 0 (the same test the report's Combat filter uses,
    reportmenu.cpp ~560) — excluding builders;
  - builders: CONSTRCT and ENGINEER only;
  - support units: every other mobile unit (trucks, transports, repair, surveyor, bulldozer, mine layers, AWAC,
    scanner, ...);
  - air units: MOBILE_AIR_UNIT; sea units: MOBILE_SEA_UNIT without MOBILE_LAND_UNIT (air/sea overlap the others).
- Keep these functions free of drawing so they can be called at the end of a turn for every team.

## Part 2: the Economy tab (reportmenu.cpp, CRLF)

- Tabs: today Units 71, Casualties 100, Score 129, Messages 158 at x 509 (DPTMNUUP 90x23). Make room for a fifth:
  Units 71, Casualties 96, Score 121, Messages 146, Economy 171 (ends 194, before the "Include" label at y 206).
  `REPORT_TYPE_ECONOMY`, caption d7aa `Economy`, radio group of 5, `ReportMenu_OnClick_Economy`. The unit filter
  checkboxes stay as they are (they do not apply to this tab, like on the Score tab).
- Drawing area: `report_screen_image` (20,17, 459x448), font GNW_TEXT_FONT_5 like the other tabs; check row heights
  with `Text_GetHeight()`. Use the team colours / yellow as the other tabs do.
- Content, team `GameManager_PlayerTeam`:
  1. Header line: d7ab `Economy of %s` (team name as on the Score tab) and the turn.
  2. Team total section, columns: label | Now | Used | Max | Max used, e.g.
     ```
                      Mined  Used  Max mined  Max used
     Material            12     9         20        15
     Fuel                 6     4         12         6
     Gold                 2     0          4         0
     Power (gen.)         3     2          6         4
     Workers (avail.)    15    12         15        18
     ```
     (Power and Workers use the same four columns: generated/available, used, max generated/available, max used/
     needed.) Then the unit counts in two short columns: Turrets, Combat units, Builders, Support units, Air units,
     Sea units.
  3. One section per complex (EconomyReport_GetComplexes order): title d7ac `Complex %i: %i buildings` and the same
     five resource rows.
  Rows that do not fit scroll with the existing up/down buttons (by section or by line, whichever is simpler; the
  Units tab uses `row_indices`/`row_counts` — add a fourth index for this tab).
  A row whose Used exceeds Mined (Now) is drawn in red as a warning; Max used > Max mined in yellow is optional.
- All column texts must fit: the area is 459 px wide; measure with `Text_GetWidth` and right-align the numbers.
- Strings: labels/headers in language.json from d7ad on (Material, Fuel, Gold, Power, Workers, Mined, Used, Max mined,
  Max used, Generated, Available, Needed, Turrets, Combat units, Builders, Support units, Air units, Sea units,
  "No complexes", chart texts below). Reuse existing keys where the exact word exists (e.g. material/fuel/gold names)
  only if they are the same text.

## Part 3: history and charts (13b)

- Record: in `GameManager_UpdateScoreGraph()` (game_manager.cpp ~2185, called once per game turn at the end of the
  turn) also call `EconomyReport_RecordTurn(GameManager_TurnCounter)`: for every team in play (team_type != NONE,
  not the aliens) store `EconomyReport_GetTeamStats(team)` with the turn number in a per-team ring of the last 50
  entries (same depth as `score_graph`).
- Save: extensions JSON in saveload.cpp: `extensions["economy_history"] = EconomyReport_SaveState()`, e.g.
  `{"version":1,"metrics":<ECONOMY_METRIC_COUNT>,"teams":{"1":[[turn, v0, v1, ...], ...], ...}}`. Load in
  `SaveLoad_LoadExtensions`; missing/damaged -> empty history (old saves start recording from now on). New games:
  clear the history where the other per-game state is initialised (next to `Elimination_Init()` in `Ai_Init()`, which
  runs before the extensions are loaded on load — keep that order). Loading must tolerate a different metric count
  (ignore extra values, missing values = 0).
- Chart view: clicking a row of the TEAM TOTAL section (resource rows and unit count rows) switches the Economy tab
  to a chart of that row: x = the last 50 turns (same axes, tick numbers and scaling code as `DrawScores` — factor the
  axis drawing into a helper if that keeps DrawScores unchanged in output), one line per column of the row (e.g.
  Mined, Used, Max mined, Max used), each in its own colour with a small legend line at the top
  (d7xx `Click to go back`). Unit count rows draw one line. Clicking the drawing area again, or the Economy tab
  button, returns to the table. With fewer than 2 recorded turns show d7xx `No history yet` instead of a chart.
- Mouse clicks in the drawing area: see how the Messages tab handles clicks on its lines in `ReportMenu::Run()`
  (~line 440-500) and follow that pattern; keep the hit test on the row's y range.
- Debug view (optional, only if simple): when the debug view is on (MaxSpy or `all_visible`, never in network games),
  clicking the header line cycles through the teams in play; otherwise only the own team is shown.

## Help and README
- help.json `REPORTS_SETUP`: move the hot spots of UNITS/CASUALTY/SCORE/MESSAGES_BUTTON to the new y positions and add
  `ECONOMY_BUTTON` (509,171 to 599,194) with an en-US text explaining the table and that clicking a total row shows its
  history chart. Also mention the "max" columns meaning (as if every building were on / every mine at its maximum).
- README: short "Economy report" section near the other Reports/overlay features.

## Report
Concise: what was built, any deviation from the plan and why, the findings asked for (unfinished building marker,
row/scroll handling, debug view done or not), build warnings (none new), test result on the final code,
`git diff --cached --stat`. Leave everything staged, nothing committed.
