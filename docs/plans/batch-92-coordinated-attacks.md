# Batch: item 92, coordinated attacks (two AI economy values, Off by default)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol` before editing; JSON edited as text with
`open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`, `git add`; undo any
reflow clang-format makes in code you did not otherwise touch; leave assets/*.json out of clang-format). Builds:
`build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and `build/linux-x64-relwithdebinfo`; start a
build with `setsid nohup cmake --build ... > log 2>&1 &` and poll (a tool call times out after 10 min). Do NOT run the GUI
game, commit, push, or touch cmake/versions.cmake. New language keys: the next free ones after de61 (check each = 0
occurrences), en-US only.

## Why
In every test plan the computer players' kills and losses are about equal: attacks trade evenly instead of winning
clearly. How an attack works today (src/taskattack.cpp): `EvaluateAttackReadiness` (~1930) waits in
`ATTACK_STATE_WAIT` until the projected damage of the units gathered by the kill tasks reaches the required damage
(the hits of the target and of the defenders in range: `GetRequiredDamage`, src/taskkillunit.cpp ~48), then goes
through GATHER_FORCES and the advance stages, moving on a stage when the leader reached the attack zone and
`IsAttackUnderControl` (~1573, the same damage test) holds; any single unit that gets in assault range switches the
whole attack to NORMAL_SEARCH/ATTACK at once.

## Two new AI economy values (Off = exactly today's behaviour, so AI_VERSION stays 16)
Follow commit 7e0f694 (`git show 7e0f694`, Give up repairs / Stealth watch) for the plumbing: enum, keys, ranges,
defaults, presets (Off in every preset), save/load, settings.cpp AI_ECONOMY section, rows in src/aisettingsmenu.cpp
(the Mines page is full and so is Building and defense: add a third page "Attacks" to the AI economy dialog if the page
mechanism allows it simply (the Page row exists), else say what you did), README AI economy table, language.json,
changes.md (AI economy section, final state only), tools/aitest/README.md if it lists keys.

1. **Attack margin** (`ai_economy_attack_margin`, Off or 125, 150, 200 %): the attack needs this much projected damage
   against the required damage before it leaves WAIT, and keeps it to go on to the next stage: scale the required
   damage in `EvaluateAttackReadiness` and `IsAttackUnderControl` by the value / 100 (Off = 100). The "halt attack,
   too many losses" check uses the plain required damage (100%) so an attack that already started is not called off by
   the margin alone.
2. **Attack gathering** (`ai_economy_attack_gather`, Off or 50, 75, 100 %): before the attack moves from
   GATHER_FORCES (and each later advance stage before NORMAL_SEARCH) to the next stage, at least this share of the units
   of its kill tasks (`secondary_targets[*].GetUnits()`, mobile units only) must be within 8 squares of the leader
   (`Access_GetApproximateDistance`), in addition to today's conditions. While gathering is on, a unit getting in assault
   range moves the whole attack to NORMAL_SEARCH only when the same share holds; until then that unit holds (no new move
   order towards the target; check what `MoveUnits` / `MoveCombatUnit` do for a unit in assault range and keep it simple:
   say what you did). Units that cannot reach the gathering (e.g. no path) must not hold the attack for ever: if the
   share is not reached within 5 turns of entering GATHER_FORCES, go on as today (log it).
- Log one AILOG line per decision changed by the values (they are only in debug builds' AI log; also count in two
  static per-team counters exposed like `Ai_GetRoundLimitCount` in src/ai.hpp: attacks held by the margin, attacks
  held by gathering) and add them to the autoplay per-turn record (src/autoplay.cpp, next to `round_limit_turns`) as
  `attacks_held_margin` and `attacks_held_gather` (cumulative per team).

## Check
Tests pass, no warnings in both builds. Run 8 games (150 turns) with the relwithdebinfo build and report per arm the
mean of mines, factories, team_points, kills_value, losses_value, units_combat, attacks_held_margin,
attacks_held_gather, and that all games finished: `/home/claude/prof/p92.json` with "turns": 150, maps ["GREEN_3",
"CRATER_3"], seeds [1, 2], "teams": 4, "layout": "rotate", game {"opponent": "expert", "start_gold": 150,
"victory_limit": 300}, arms "Balanced" ({"economy": "Balanced"}) and "coord" ({"economy": {"preset": "Balanced",
"ai_economy_attack_margin": 150, "ai_economy_attack_gather": 75}}); run with `cd /home/claude/src/max &&
AITEST_HOMES=/home/claude/prof/aith_92 python3 tools/aitest/make_experiment.py /home/claude/prof/p92.json --out
/home/claude/prof/p92_exp.json && AITEST_HOMES=/home/claude/prof/aith_92 python3 tools/aitest/run.py
/home/claude/prof/p92_exp.json --out /home/claude/prof/p92_out --binary build/linux-x64-relwithdebinfo/max-port --jobs 2
< /dev/null`.

## Report
Concisely: the two values (keys, choices, language keys, where read, page), what happens to a unit in assault range
while gathering, the 5-turn escape, the check results, `git diff --cached --stat`. Leave everything staged, not
committed.
