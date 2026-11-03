# Batch D: surveyor coordination (item 1)

Written 2026-11-03 by the coordinating session. Goal: several surveyors of one team (the player's automated ones and
the computer players') stop surveying the same ground. Today `TaskAutoSurvey` (player automation,
src/taskautosurvey.cpp) and `TaskSurvey` + `TaskSearchDestination` (AI, src/tasksurvey.cpp,
src/tasksearchdestination.cpp) each pick the nearest suitable square without knowing where the other surveyors are or
are going.

## Ground rules (from DEV-NOTES.md)
- Repo `/home/claude/src/max`, branch `feature/eight-teams`. Implement, build, run the unit tests, report.
  Do NOT commit, push or run the game. Never stage or touch `cmake/versions.cmake`.
- Line endings: `git ls-files --eol <file>` first. CRLF here: taskautosurvey.cpp/.hpp, tasksurvey.cpp/.hpp,
  taskabstractsearch.cpp, ai.cpp, ... -> ONLY `python3 -c "import sys; sys.path.insert(0,'/home/claude'); from crlfedit
  import edit; edit(path, [(old, new)])"` (patterns with `\n`, each `old` must match once). LF: tasksearchdestination.cpp,
  aieconomy.cpp/.hpp, aisettingsmenu.cpp, saveload.cpp, settings.cpp, new files (add them to src/CMakeLists.txt).
- language.json / help.json: TAB indented, Python `open(p, newline='')`. Free keys: **d7c6 .. d7cf** (verified free;
  check before use). README.md: binary-mode Python edits.
- Build `cmake --build build/linux-x64-debug -j2 2>&1 | grep -E "error|warning"` (2 cores, long timeout); allowed:
  2x `-Wformat-overflow` in game_manager.cpp, `-Wformat-truncation` in reportstats.cpp. Tests
  `build/linux-x64-debug/test/max_tests` (48) on the FINAL code. Then `git add`, `git clang-format -- <changed
  .cpp/.hpp>`, `git add`, CRLF files still `i/crlf`.

## Shared module: `src/surveycoordination.cpp/.hpp` (LF)

- Claims: one destination per surveyor, `std::map<uint16_t unit_id, Claim{uint16_t team; Point site;}>` keyed by
  `UnitInfo::GetId()`.
  - `void SurveyCoordination_Claim(UnitInfo* unit, Point site)` (replaces the unit's old claim),
  - `void SurveyCoordination_Release(UnitInfo* unit)`,
  - `void SurveyCoordination_Clear()` (new game; next to `Elimination_Init()`/`EconomyReport_ClearHistory()` in
    `Ai_Init()`, which runs before save extensions are loaded),
  - `std::string SurveyCoordination_SaveState()` / `bool SurveyCoordination_LoadState(const std::string&)`:
    saveload.cpp extensions `"survey_claims": [[id, team, x, y], ...]`; missing/damaged -> empty. (Saved so that a
    loaded game continues the same way; item 2 wants save/load not to change AI behaviour.)
- `bool SurveyCoordination_IsOn(uint16_t team)`: computer team -> `AiEconomy_Get(team, AI_ECONOMY_SURVEY_COORDINATION)
  != 0`; other teams -> setting `auto_survey_coordination` (PREFERENCES, default **1**). It also applies in network
  games: the automation only steers the owner's own surveyors.
- `int32_t SurveyCoordination_GetPenalty(UnitInfo* unit, Point site)`: 0 if the rule is off for the unit's team.
  Otherwise, for every OTHER surveyor of the same team (SURVEYOR in `UnitsManager_MobileLandSeaUnits`, hits > 0, not
  stored inside a transport — find how a stored unit is recognised, e.g. ORDER_IDLE with a parent / not in the map
  hash), take its position and, if it has a claim, the claimed site; for each of these points
  d = Chebyshev distance (max(|dx|,|dy|)) to `site`; penalty += max(0, SURVEY_COORDINATION_SPACING - d) with
  `SURVEY_COORDINATION_SPACING = 4` squares (a surveyor reveals the 3x3 around it, survey.cpp ~97, so 4 keeps the
  revealed areas apart). Claims whose unit no longer exists, died, changed team or is no longer a surveyor are
  dropped while looking them up (keep a helper that finds a unit by id in the mobile land/sea list).

## Using it

1. **TaskAutoSurvey::Execute** (player automation):
   - Near phase (radius == 0, the 11x11 scan for a surveyed resource square next to unsurveyed ground): choose the
     candidate with the LOWEST penalty, ties by the current rule (nearest). Keep `map.Search(position)` as the
     reachability test, only for candidates that could win.
   - Spiral phase (radius > 0): today a ring keeps the best `direction_difference`. Make the comparison key
     (penalty ascending, then direction_difference as today). Additionally, if at the end of a ring (the place where
     `direction >= 8` and `location_found`) the best candidate has penalty > 0 and the spiral may continue
     (`continue_search`), continue for at most 2 more rings looking for a penalty-0 candidate; if none, use the
     remembered penalised one. Keep the time slicing (`TickTimer_HaveTimeToThink`) working: the extra state must
     survive between calls (members).
   - Whenever it orders the move (`UnitsManager_SetNewOrder(..., ORDER_MOVE ...)` with move_to_grid set):
     `SurveyCoordination_Claim(unit, destination)`.
   - Release in `RemoveSelf()`, `RemoveUnit()` and where automation ends (`unit->auto_survey = false` paths).
2. **TaskSurvey::Execute** (AI near phase): same lowest-penalty-first choice as 1. Claim `best_site` right before the
   TaskMove is created. Release in `TaskSurvey::RemoveUnit` (or TaskAbstractSearch::RemoveUnit when the task is a
   TaskSurvey) and when the unit dies (claims of dead units are dropped lazily anyway).
3. **TaskSearchDestination** (AI far phase; also used by other search tasks, so ONLY when
   `search_task->GetType() == TaskType_TaskSurvey`): in `Search()`, a site that passes all existing tests but has
   penalty > 0 is not taken at once: remember the first such site (members: `has_fallback`, `fallback_site`) and keep
   spiralling. If a penalty-0 site is found, use it. If the search would finish without a site (the paths that end in
   `OnUnitReleased` / `FinishSearch` in `SearchNextCircle`) and there is a fallback, use the fallback: set
   `spiral_cursors[index] = fallback_site` and call `SearchTrySite()` instead of releasing the unit. Also stop
   preferring after the radius has grown by 3 beyond the radius where the fallback was found (use the fallback then)
   so a surveyor never wanders far for coordination alone.
   In `SearchTrySite()` claim `best_site` for the final `unit` (after the possible swap for a closer surveyor) right
   before the TaskMove is created.
4. Log once per choice when the penalty changed the result: `AILOG` is enough; plus for the player automation an
   `SDL_Log` is NOT wanted (no log spam).

## Settings and UI
- `auto_survey_coordination` in settings.cpp PREFERENCES, default 1. More Preferences is full: settings.json only,
  documented in README (no UI change).
- New AI economy value `AI_ECONOMY_SURVEY_COORDINATION` as the LAST enum entry before AI_ECONOMY_COUNT: key
  `ai_economy_survey_coordination`, default **0** (Balanced = the original game, which must stay equal to the
  built-in defaults), range 0..1, shown as a choice Off/On like `AI_ECONOMY_FIRST` (reuse its value texts d747/d748 if
  they are "No"/"Yes"/"Off"/"On" — check; otherwise new keys). Add it to settings.cpp (AI_ECONOMY section) and to every
  preset in `AiEconomy_Presets`: Balanced 0, Expansion 1, Industry 1, Turtle 1, Large Map 1. `IsChoice` in
  AiEconomyRows (aisettingsmenu.cpp ~174) must include it. Name d7c6 `Coordinated surveyors`, description d7c7
  `On: the surveyors of this computer player keep apart instead of surveying the same ground.`
- The AI economy dialog grows from 12 to 13 rows (with the team row). Check that `AiSettingsMenu_LargeLayout` (or the
  long-label layout the economy dialog uses) fits 13 rows above the description box and the buttons; if not, reduce
  the row step for > 12 rows or say what you did. Report the layout numbers.
- Old saves: the AI economy load fills a missing value with the default (check `AiEconomy_LoadState`) — confirm.

## README
In the auto survey / AI economy text: what coordination does (keeps 4 squares away from other surveyors and their
destinations when there is a choice, never refuses to survey), `auto_survey_coordination` (settings.json,
PREFERENCES, default on), the new AI economy row and the preset values.

## Report
Concise: what changed, deviations and why, findings (stored-unit test, dialog layout, LoadState defaults), build
warnings (none new), tests on the final code, `git diff --cached --stat`. Leave everything staged, nothing committed.
