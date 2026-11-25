# Batch: AI economy values for a defensive mining economy, and research weights in test arms (plan 3)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol` before editing; JSON (language.json, help.json)
edited as text with `open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`,
`git add`, then `git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise
touch). Builds: `build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and
`build/linux-x64-relwithdebinfo`, in the background (2 cores, a tool call times out after 10 min), poll. Do NOT run the
GUI game, commit, push, or touch cmake/versions.cmake. New language keys: the next free ones after de41 (check each = 0
occurrences), en-US only.

David wants computer players that defend early with turrets and extra range, keep building mines, focus on material,
keep enough surveyors, and have turret range and radar scan cover all their buildings against air and ground. Most of
this exists as AI economy values (README "AI economy": Minimum mines, Mine every, Mines per factory, Material priority,
Surveyors, Coordinated surveyors, Defense depth, Defense orders, Mine cover). Add the missing pieces as three new AI
economy values, all Off by default (Off = exactly the original behaviour, so AI_VERSION stays 7), following commit
9b1f391 (`git show 9b1f391`) for the plumbing: src/aieconomy.hpp/.cpp (enum, keys, defaults, ranges, save/load, the
per-team values, presets: every preset keeps Off for the new values), src/settings.cpp (AI_ECONOMY section),
src/aisettingsmenu.cpp (rows on the "Building and defense" page after Defense orders; check the page still fits, else
say so), the per-team `AI economy:` log line if it lists values, README tables, help.json, language.json, changes.md.

## 1. Early defense (`ai_economy_early_defense`, turns, Off = 0; choices e.g. Off, 10, 20, 30, 40, 60)
Until this turn (`GameManager_TurnCounter` < value), the turret orders of `TaskDefenseAssistant::BeginTurn`
(src/taskdefenseassistant.cpp) are made with a higher priority than `TASK_PRIORITY_BUILDING_DEFENSE` (task.hpp ~143),
so builders take them before the jobs in between: use a new `TASK_PRIORITY_BUILDING_DEFENSE_EARLY` placed right after
`TASK_PRIORITY_BUILDING_POWER` (between power and habitat; check the values are free and that lower = more urgent by
reading how `ComparePriority` / the job queue orders tasks). Pass that priority to `FindDefenseSite` too. Check what
else compares against TASK_PRIORITY_BUILDING_DEFENSE (grep) so an early turret still counts as a turret everywhere
(e.g. ClearPlannedBuildings, GetUnitCount, ChangeSite, mine cover). After the turn the orders go back to the normal
priority (tasks already queued may keep theirs).

## 2. Artillery turrets (`ai_economy_artillery`, Off/On)
On: `TaskManageBuildings::Init` (src/taskmanagebuildings.cpp ~2395) also creates a `TaskDefenseAssistant(this,
ARTYTRRT)` when `Builder_IsBuildable(m_team, ARTYTRRT)`, at the same difficulty condition as the gun turret. Defense
depth and orders apply to it like the other types. Check that every place that handles the defense types handles
ARTYTRRT (FindDefenseSite, MarkDefenseSites, ClearDefenseSites, the gun/missile special case ~3021, the
`case ARTYTRRT` in aiplayer.cpp ~1208, IsSafeSite) and that artillery (ground only) does not count as anti-air cover.
Init runs when the manager is created: say how a value changed in the dialog mid-game takes effect (next manager
creation, or add the assistant at BeginTurn when the value is on and none exists: prefer the latter if simple).

## 3. Radar cover (`ai_economy_radar_cover`, Off/On)
`TaskManageBuildings::EvaluateNeedForRadar` (~1875) wants a radar for every unit of the manager with an attack (its
range not inside a radar's scan). On: also every other building of the manager (and actively built planned buildings)
must be inside a radar's scan (`IsSiteWithinRadarRange(position, 0, task)` or the equivalent with range 0; mines,
factories, power, habitats, research; connectors and roads do not count), with the same access-map weighting so a
radar goes where it covers most. So scan covers all buildings, and the turrets near them see attackers.

## 4. Research weights in test arms (tools/aitest, src/autoplay.cpp)
An autoplay team entry (src/autoplay.cpp ~212, "economy") gets an optional "research": an object of
`ai_research_*` values (attack, shots, range, armor, hits, speed, scan, cost; see README "AI research" and
src/airesearch.hpp/.cpp), applied to that team only, the way the per-team research values of the AI dialog are kept
(find how `AiResearch_Get(team, topic)` reads per-team values; use the same storage). Write the team's research values
into the result line like "economy". make_experiment.py docstring: mention "research". If per-team research values do
not exist, stop and report instead of inventing a storage.

## Docs
README AI economy table (three rows) and the presets table note (new values Off in every preset), the autoplay/aitest
docs where "economy" in an arm is described (docs/aitest*.md or tools/aitest/README if any; grep "ai_economy_" in
docs and tools), help.json (AI economy dialog text if it lists rows), changes.md (AI economy table/section, final
state only).

## Check
Tests pass, no warnings in both builds. Run one short autoplay game with the relwithdebinfo build where one team has
all three values on and research range 300 / scan 200, e.g. write a spec in /home/claude/prof/p3check.json with
"turns": 60, one map GREEN_3, one seed, "teams": 4, "layout": "rotate", arms "Balanced" and "full", and run it with
`cd /home/claude/src/max && AITEST_HOMES=/home/claude/prof/aith_b python3 tools/aitest/make_experiment.py
/home/claude/prof/p3check.json --out /home/claude/prof/p3check_exp.json && AITEST_HOMES=/home/claude/prof/aith_b
python3 tools/aitest/run.py /home/claude/prof/p3check_exp.json --out /home/claude/prof/p3check_out --binary
build/linux-x64-relwithdebinfo/max-port --jobs 1 < /dev/null`. Report from the AI log / result: the turn of the first
turret of the "full" team vs a Balanced team, its artillery turrets and radars at turn 60, and that the game finished.

## Report
Concisely: the three values (keys, choices, language keys, where read), the priority value chosen and why, what else
compares defense priority, the research arm key, check results, `git diff --cached --stat`. Leave everything staged,
not committed.
