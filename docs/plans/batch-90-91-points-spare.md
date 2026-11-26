# Batch: items 90 (AI plays for victory points) and 91 (AI turns spare mining into army)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol` before editing; JSON edited as text with
`open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`, `git add`; undo any
reflow clang-format makes in code you did not otherwise touch; leave assets/*.json out of clang-format). Builds:
`build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and `build/linux-x64-relwithdebinfo`; start a
build with `setsid nohup cmake --build ... > log 2>&1 &` and poll (a tool call times out after 10 min). Do NOT run the GUI
game, commit, push, or touch cmake/versions.cmake. New language keys: the next free ones after de66 (check each = 0
occurrences), en-US only.

All new values are AI economy values, Off by default (Off = exactly today's behaviour, AI_VERSION stays 16). Follow
commit 4fac448 (`git show 4fac448`, Attack margin / Attack gathering) for the plumbing, presets Off, docs (README AI
economy table and page text, language.json, changes.md AI economy section, tools/aitest/README.md). Put the new rows on
the third page of the AI economy dialog (today "Attacks", two rows); rename that page "Attacks and growth" (new key)
if the rows fit there, else add a fourth page.

## Data (plan 4 A, final records, 150 turns)
Teams with Mines per factory 2 (mpf2) mine 67 raw a turn against 40 for Balanced, yet have the same 8 factories,
build only 11% more units, keep only ~95 raw in a 380 store (25%) and have half the victory points (50 against 109,
eco-spheres 1.6 against 3.0). So the spare mining is not turned into units (the factories are the limit and the
production manager turns mining down), and points are neglected. The existing build speed "By surplus" (src/aibuildspeed.cpp)
goes x2 only above half a full store, which these teams never reach.

## 90: points
1. **Points chase** (`ai_economy_points_chase`, Off/On): once a turn, when victory points decide the game (victory
   type duration or score, not elimination) and the team has fewer points than the leader (the team with most
   `team_points`; points are public in the game) by 20% or more after turn 40, the team plays as if Eco-spheres early
   were on and the Eco-sphere share were at least 10 (read where `TaskManageBuildings::PlanNextBuildJob` reads
   `AI_ECONOMY_ECOSPHERES_EARLY` / `AI_ECONOMY_ECOSPHERE_RATIO`, ~1093: use the stronger of the configured values and
   the chase), until it is within 10% of the leader again. Log when the chase starts and stops (SDL_Log, once each).
2. **Eco-sphere cover** (`ai_economy_ecosphere_cover`, Off/On): like Mine cover (`MarkDefenseSites`,
   src/taskmanagebuildings.cpp ~1717: the squares around a mine want one gun turret more) but for eco-spheres (GREENHSE)
   and for every turret type the team builds (gun, anti air, missile; artillery when on): the squares around an
   eco-sphere want one turret of each type more than other buildings.

## 91: spare mining
3. **Build speed "By spare mining"**: a new choice of the existing Build speed value (src/aibuildspeed.cpp,
   `AiBuildSpeed_Choose`; add it after the last choice, keep the numbers of the existing ones): a factory goes x2 when
   the team's raw mining capacity exceeds its raw consumption (the production balance the `AI economy:` log line
   prints) by at least the extra raw x2 costs per turn for that unit, x4 when it exceeds by the extra x4 costs, and the
   complex keeps 50 material after the start as the other modes do; everything else as "By need". Say how you get the
   team's capacity and consumption (reuse what the AI economy log uses).
4. **Factories from spare mining** (`ai_economy_factory_spare`, Off or 6, 8, 10, 15 raw): the target number of
   factories of the main type grows by one for every this many raw of spare mining capacity a turn (capacity minus
   consumption, never below 0), added where `AiEconomy_GetFactoryBonus` is added (~1155 in PlanNextBuildJob).

## Check
Tests pass, no warnings in both builds. Run 8 games (150 turns) with the relwithdebinfo build and report per arm the
mean of mines, factories, units_built, stored_raw, team_points, ecospheres, kills_value, losses_value and the chase log
lines, and that all games finished: `/home/claude/prof/p90.json` with "turns": 150, maps ["GREEN_3", "DESERT_6"], seeds
[1, 2], "teams": 4, "layout": "rotate", game {"opponent": "expert", "start_gold": 150, "victory_limit": 300}, arms
"mpf2" ({"economy": {"preset": "Balanced", "ai_economy_mines_per_factory": 2}}) and "mpf2_all" ({"economy":
{"preset": "Balanced", "ai_economy_mines_per_factory": 2, "ai_economy_points_chase": 1, "ai_economy_ecosphere_cover":
1, "ai_economy_build_speed": <the new choice's number>, "ai_economy_factory_spare": 10}}); run with
`cd /home/claude/src/max && AITEST_HOMES=/home/claude/prof/aith_90 python3 tools/aitest/make_experiment.py
/home/claude/prof/p90.json --out /home/claude/prof/p90_exp.json && AITEST_HOMES=/home/claude/prof/aith_90 python3
tools/aitest/run.py /home/claude/prof/p90_exp.json --out /home/claude/prof/p90_out --binary
build/linux-x64-relwithdebinfo/max-port --jobs 2 < /dev/null`.

## Report
Concisely: the values (keys, choices, language keys, where read, the new build speed number), how capacity and
consumption are measured, the check results, `git diff --cached --stat`. Leave everything staged, not committed.
