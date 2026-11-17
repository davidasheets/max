# Batch: item 45, build speed mode of the computer players (AI economy value)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`, check every file you touch with `git ls-files --eol`; JSON edited as text with
`open(p, newline='')`, tab indented; README in binary mode, it is all CRLF; `git add`, `git clang-format`, `git add`,
then `git checkout -- assets/*.json` because clang-format touches them in the working tree only). Build in the
background (2 cores, a tool call times out after 10 min): `(cmake --build build/linux-x64-debug -j2 > /tmp/b.log 2>&1;
echo done=$? >> /tmp/b.log) &`, poll; tests `build/linux-x64-debug/test/max_tests`. Do NOT run the game, commit, push,
or touch cmake/versions.cmake. New language keys start at **ddd3** (check each with
`grep -c '"ddxx"' assets/language.json` = 0), en-US only. The plan of the item: docs/plans/items-40-43.md, section 45.

## Today
Computer players pick the build speed in two places:
- `src/taskcreateunit.cpp` ~360 (a factory builds a unit): x2 when the complex has more than 100 material
  (`materials.raw`) and the difficulty (`opponent` setting) is Average or above, else x1.
- `src/taskcreatebuilding.cpp` ~215 (a constructor/engineer builds a building): x2 at Average+ when it is a mining
  station, or the builder is nearly full (storage >= capacity - 2) and `!TaskManager_NeedToReserveRawMaterials(team)`;
  else x1. Roads (~158) always x1 (keep that).
Never x4. Speeds: x2 uses 4x the material per turn for half the turns (2x total), x4 12x per turn for a quarter of the
turns (3x total) (`Cargo_GetRawConsumptionRate`). `UnitInfo::StartBuilding` lowers a speed the material cannot pay
for; `UnitInfo::GetTurnsToBuild(type, rate, &turns)` returns the total material at a rate (it lowers the rate to what a
builder's cargo allows on the way); `BuildMenu_GetMaxPossibleBuildRate(builder_type, turns, storage)` is the fastest
rate the cargo allows. Also the logs at taskcreateunit.cpp ~71 and taskcreatebuilding.cpp ~490 say "x2" only: make
them print the real rate.

## The new value
`AI_ECONOMY_BUILD_SPEED`, appended at the END of `AiEconomyValue` (src/aieconomy.hpp, before AI_ECONOMY_COUNT), key
`ai_economy_build_speed`, range 0-7, step 1:
0 By strategy, 1 Original, 2 x1 only, 3 By need, 4 Prefer x4, 5 By surplus, 6 Early rush, 7 Military x4.
- Value table default (`default_value`) = **1 Original**: the built-in defaults, campaign/non-custom games and saves
  without the value keep today's behaviour.
- New custom and hot seat games: the settings value (section AI_ECONOMY) defaults to **0 By strategy** when the key is
  missing (find where `AiEconomy_GetSettingsConfig` reads the settings and special-case this value, or give settings.cpp
  a default for the key if that is how the other AI_ECONOMY keys get theirs; check).
- **By strategy** resolves at use time from the team's strategy (`AiPlayer_Teams[team].GetStrategy()`): Defensive By
  need, Missiles Military x4, Air Military x4, Sea Military x4, Scout horde Early rush, Tank horde Military x4, Fast
  attack Early rush, Combined arms By need, Espionage By need, Fortress By surplus, Random/not chosen yet Original. A
  mode the player picks in the dialog is kept (it is a plain value; By strategy is just one of the choices). Put the
  table in one function `AiEconomy_GetBuildSpeedMode(team)` returning the resolved mode 1-7.
- **Presets** do not touch this value: applying a preset keeps the team's current build speed, and `AiEconomy_FindPreset`
  ignores it when comparing (so a team with a preset's values and any build speed still shows that preset). The
  Fortress strategy hook in aisettingsmenu.cpp (~541, sets the Fortress preset) must keep the team's build speed too.
- Value text: the mode names (language keys); description per the dialog's hover help (one text explaining all
  modes briefly is fine if the dialog shows one description per value).
- Saved and loaded with the other AI economy values (check `AiEconomy_SaveState/LoadState`: a missing key must load as
  the table default 1 Original, not 0).

## The dialog
`AiEconomy_Pages` (aieconomy.cpp ~546) has 2 pages x 10 rows (`AI_ECONOMY_PAGE_ROWS`). Put Build speed on page 2
(factories and builders) if the AI economy dialog layout fits 11 rows there (check how rows/pages are laid out in
aisettingsmenu.cpp: the economy rows model ~183 and the generic code ~295-460; the dialog has Computer, Preset and Page
rows on top); make the page row count per page if needed (page 1 keeps 10). If 11 does not fit, add a third page
"Production" with the one row and say so. Choice rows: the value steps 0-7 with the arrows like the other values.

## The decision: src/aibuildspeed.cpp/.hpp (new, add to src/CMakeLists.txt)
`int32_t AiBuildSpeed_Choose(UnitInfo* builder, ResourceID unit_type, int32_t original_rate)` returns 1, 2 or 4.
`original_rate` is what today's code would pick (keep today's expressions at the two call sites and pass the result).
Common rules for every mode: never faster than the builder can do (`BuildMenu_GetMaxPossibleBuildRate` with the turns
of the item: `UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[team], unit_type)->GetAttribute(ATTRIB_TURNS)`;
training halls only x1 (`BuildMenu` already has that rule, reuse it); roads stay x1 (the road call site is not
changed). "Affordable at r":
- a constructor/engineer: its own cargo pays the whole item at r: `GetTurnsToBuild(type, r, &turns)` keeps r (compare
  the returned cost with r's full cost, or check `BuildMenu_GetMaxPossibleBuildRate(builder type, turns, storage) >= r`
  for the item's turns);
- a factory: the complex's stored material (`builder->GetComplex()->GetCargoInfo(materials, capacity)`, `materials.raw`)
  minus the item's total cost at r stays at or above a reserve of max(50, capacity.raw / 4).
Modes:
1. **Original**: `original_rate`.
2. **x1 only**: 1.
3. **By need**: x1 unless one of: (a) the item is a mining station or power generator / power station (MININGST,
   POWGEN, POWERSTN): x2 if affordable, x4 if the team is short (its material or fuel mined per turn is below what it
   uses; use the team economy stats `EconomyReport_GetTeamStats` or the complexes' `GetCargoMining`/net production,
   whichever exists and is cheap) and x4 is affordable; (b) a factory builds a combat unit (ATTRIB_ATTACK > 0 and not a
   builder/surveyor/supply type) while the team is behind: its `team_points` are below the best other team's, or one of
   its buildings was destroyed / damaged in the last turn if there is a cheap existing check (look in aiplayer.cpp for a
   threat or "under attack" helper; if none, score only): x2 if affordable. Never above x1 when
   `TaskManager_NeedToReserveRawMaterials(team)` is true, except for mining stations.
4. **Prefer x4**: x4 if affordable, else x2 if affordable, else x1.
5. **By surplus**: factory: complex stored raw above half its capacity x2, above three quarters x4 (each only if
   affordable); builder: the same test on the team's total stored raw vs total raw capacity (sum over the team's
   complexes), and its own cargo must pay.
6. **Early rush**: in the first 20 turns of the game (`GameManager_TurnCounter`), economy items (MININGST, POWGEN,
   POWERSTN, ADUMP, FDUMP, GOLDSM, and constructors/engineers built in factories) at the fastest affordable rate; after
   that and for everything else: By need.
7. **Military x4**: combat units from factories x4 if affordable (else x2 if affordable, else x1); everything else
   `original_rate`.
Log every choice with AILOG (team, mode, item, rate, reason in a few words).

## Docs
README: the AI economy section gets the new row (Build speed) with the eight choices, the strategy table, the default
rules (By strategy for new custom games, Original for old saves and campaigns) and that presets keep it; the AI economy
values table. Help hover text in language.json. Leave ROADMAP to the reviewer.

## Report
Concisely: what you did, where the hooks are, the dialog fit (page 2 with 11 rows or a third page), the shortage and
"behind" tests you used, anything you did differently and why, language keys used, then `git diff --cached --stat`.
Leave everything staged (git add), not committed.
