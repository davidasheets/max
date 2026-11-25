# Batch: AI economy values for earlier and more eco-spheres (plan 5)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol` before editing; JSON (language.json, help.json)
edited as text with `open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`,
`git add`, then `git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise
touch). Builds: `build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and
`build/linux-x64-relwithdebinfo`, in the background (2 cores, a tool call times out after 10 min; start the build with
`setsid nohup cmake --build ... > log 2>&1 &` and poll). Do NOT run the GUI game, commit, push, or touch
cmake/versions.cmake. New language keys: the next free ones after de47 (check each = 0 occurrences), en-US only.

## Why
Plans 3 and 4 (docs/plans/plan3-4-results.md): Mines per factory 2 (mpf2) ends richer than Balanced but in 150-turn
games has half the victory points (47 against 107) and half the research. Victory points come from eco-spheres
(GREENHSE). In `TaskManageBuildings` (src/taskmanagebuildings.cpp ~1085-1140) the computer plans eco-spheres only once
it has a light plant, a land plant and an air plant, at `TASK_PRIORITY_BUILDING_GREENHOUSE` (0x1600, the lowest
building tier), one first and then `greenhouse_ratio * factories / 10` (the ratio is rolled by strategy in
`AiPlayer::RollGreenhouseRatio`, src/aiplayer.cpp ~1418: 7-12, 5, 4-7 or 0 for the others), plus research centers as
many as eco-spheres.

## Two new AI economy values (Off by default = exactly the original, so AI_VERSION stays 14)
Follow commit 03c76a5 (`git show 03c76a5`, Early defense / Artillery / Radar cover) for all the plumbing: enum, keys,
ranges, defaults, presets (Off in every preset), save/load, settings.cpp AI_ECONOMY section, rows on the "Building and
defense" page of src/aisettingsmenu.cpp after Radar cover (check the page still fits: if not, put them on the Mines
page and say so), README AI economy table, language.json, changes.md (AI economy section, final state only).

1. **Eco-spheres early** (`ai_economy_ecospheres_early`, Off/On). On: the first eco-sphere (and the research center
   that goes with it) no longer waits for the air plant: it is planned once the team has a light plant and a land plant
   (the habitat condition stays as it is), and eco-spheres (the first one and the ratio ones) are planned at a new
   priority `TASK_PRIORITY_BUILDING_GREENHOUSE_EARLY` placed right before `TASK_PRIORITY_BUILDING_HEAVY_PLANT` (check
   free values and that lower = more urgent, as for 0x0B80 of Early defense; check every other place that compares
   or counts with TASK_PRIORITY_BUILDING_GREENHOUSE, e.g. GetUnitCount(GREENHSE, ...) calls, so early eco-spheres still
   count). The ratio-based ones still need the air plant unless value 2 below says otherwise.
2. **Eco-sphere share** (`ai_economy_ecosphere_ratio`, 0 = by strategy (original), else 2..15 in steps of 1): the
   `greenhouse_ratio` used in that code (eco-spheres = ratio x factories / 10) is this value instead of the rolled one
   (read it where `GetGreenhouseRatio()` is used for the eco-sphere and research center counts, do not change the
   rolled value that is saved). With a value set, the ratio-based eco-spheres also no longer wait for the air plant
   (light plant + land plant are enough). Elimination games (no eco-spheres) keep their research-center branch, using
   the same ratio.

## Docs
README (two rows, a sentence in the presets note), language.json, changes.md, tools/aitest/README.md if it lists the
economy keys.

## Check
Tests pass, no warnings in both builds. One short autoplay game with the relwithdebinfo build: spec
/home/claude/prof/p5check.json, "turns": 80, map GREEN_3, seed 1, "teams": 4, "layout": "rotate", game
{"opponent": "expert", "victory_limit": 200}, arms "Balanced" ({"economy": "Balanced"}) and "eco" ({"economy":
{"preset": "Balanced", "ai_economy_mines_per_factory": 2, "ai_economy_ecospheres_early": 1,
"ai_economy_ecosphere_ratio": 10}}); run with `cd /home/claude/src/max && AITEST_HOMES=/home/claude/prof/aith_b python3
tools/aitest/make_experiment.py /home/claude/prof/p5check.json --out /home/claude/prof/p5check_exp.json &&
AITEST_HOMES=/home/claude/prof/aith_b python3 tools/aitest/run.py /home/claude/prof/p5check_exp.json --out
/home/claude/prof/p5check_out --binary build/linux-x64-relwithdebinfo/max-port --jobs 2 < /dev/null`. Report per team
at turn 80: tag, `ecospheres`, `team_points`, `research_levels`, `mines`, `factories`, and the turn each team's first
eco-sphere appears (from the per-turn records), and that both games finished.

## Report
Concisely: the two values (keys, choices, language keys, where read), the priority chosen and why, what else compares
with the greenhouse priority, check results, `git diff --cached --stat`. Leave everything staged, not committed.
