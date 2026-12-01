# Batch: evolve.py round 2 (after David's 30-round search start1)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Python tooling only (`tools/aitest/evolve.py`, its README
section, `tools/aitest/specs/evolve/*.json`, `docs/plans/ai-evolution.md`). Do NOT commit, push, or touch
cmake/versions.cmake; leave everything staged; never let clang-format touch JSON. Read evolve.py fully first.
State files of existing searches (`state.json`, STATE_VERSION) must still load: add new fields with defaults.

What the 30-round search showed (results on David's PC, summarized): the top of each round is mostly candidates with
12-36 games and SE 0.25-0.48, so lucky candidates lead; values crept up one step at a time from 0 (surplus raw/fuel
1-3, min mines 1, mines per factory 1), so magnitudes were hardly explored; many winners carry the same set of
"hitchhiker" values whose effect is unknown; the "vs Balanced" assets ratio is unstable (13.40 once: a Balanced team
nearly wiped out makes the ratio explode); 96 games a round took 4 minutes, no failures. The AI version is now 23, so a
new search must start (state.json refuses another version) but should start from start1's best candidates.

## Changes

1. **Rank by the lower edge** (David asked): option `rank_by` = `"lower"` (default for new searches) or `"mean"`;
   `lower_k` (default 1.0): the ranking key is fitness - lower_k x SE (a candidate with fewer than 2 games has SE =
   the round's typical SE, e.g. the median SE of candidates with 2+ games, not 0). Used for choosing parents, elites,
   best.json and confirm.json. Keep the "thin" rule (fewer than half the planned games ranked last). Report both the
   mean and the lower edge. CLI `--rank-by`, `--lower-k`.
2. **Keep going until it stops improving** (David asked): option `until_stable` = N rounds (CLI `--until-stable N`;
   0 = off, then `generations` as today). With it on, the search runs until the best candidate's lower edge (by the
   key above, among candidates with at least the planned games) has not improved by more than `min_improvement`
   (default 0.02) for N rounds in a row, or `generations` is reached (with until_stable on, `generations` is a cap,
   default 100). Print and report why it stopped. Resume works as today.
3. **Bigger steps** (exploration): option `mutation.jump` (default 0.3): when a range value mutates, with this chance
   it jumps to a random level of its level list (random_ai.levels / choices: the same grid the random runs used)
   instead of the percent step. A value at 0 with a step-1 range then reaches 12/25/... not only 1.
4. **A stable "vs Balanced" measure**: replace the assets ratio by the mean difference (candidate rel assets - mean
   rel assets of the Balanced teams in the same game) and the same for points; keep "ahead %". In report.md,
   history.csv and best.json.
5. **Seed from an earlier search**: a start entry `{"from_search": {"name": "start1", "top": 8}}` (or a path to a
   state.json): the top candidates of that search by the ranking key (with at least the planned games), their weights
   only (results are not carried over: another AI version may play differently). Works across AI versions; note the
   source in the round 1 report.
6. **Ablation spec** at the end (and on demand: `evolve.py --ablation NAME`): `results/evolve/NAME/ablation.json`, a
   versus_first spec whose base arm is the best candidate and whose other arms are the best candidate with ONE changed
   value put back to Balanced (one arm per changed value), 4 teams, the search's maps, 12 seeds (make_experiment must
   accept it: check the game count and print it). It shows which values carry the result. Document it.
7. **More games per round by default**: default `games_per_candidate` 16 for new searches (12 was noisy); the time
   estimate printed at the start (games per round x mean game time of the last round, or 25 s x games / jobs when
   unknown).
8. **Confirm automatically** (optional flag `--confirm`): after the search ends, make the experiment from confirm.json
   and play it with run.py (same binary, jobs), then write its plan report (plan_report.py on a folder holding that
   spec, or the per-arm table the way plan_report does it). Without the flag, print the command to run it.
9. New spec `tools/aitest/specs/evolve/start2.json`: like start1.json, plus: start = `{"from_search": {"name":
   "start1", "top": 8}}` and Balanced and mpf2 and mpf2+points chase+eco-sphere cover; `rank_by` lower;
   `until_stable` 5; `generations` 60; `games_per_candidate` 16; mutation chance 0.15, min 1, max 4, jump 0.3.
   Comment keys (`_...`) explain it. run_evolve.bat with it: `tools\aitest\run_evolve.bat
   tools/aitest/specs/evolve/start2.json` (GENERATIONS argument 0 = the spec's).

## Check
py_compile; a small cloud run (`AITEST_RUN_ROOT=/home/claude/run`, binary build/linux-x64-relwithdebinfo/max-port,
`--turns 20`, population 6, games 2, until-stable 2, generations 6) shows: ranking by the lower edge, the stop reason,
jumps in the changes, the vs Balanced differences, ablation.json accepted by make_experiment.py, `--confirm` playing
a 2-seed version (override seeds for the check) and reporting. A fake earlier search folder (copy of the zz run's
state.json under another name) seeds a new search with from_search. An old-format state.json (make one with the
current STATE_VERSION fields only) still loads. Delete the zz results afterwards. README, ai-evolution.md "How to run"
updated.

## Report
What changed (options, defaults), check outputs, `git diff --cached --stat`. Leave staged, not committed.
