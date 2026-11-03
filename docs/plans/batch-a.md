# Batch A: AI targeting (items 21 and 32)

Written 2026-11-03 by the coordinating session. Decisions from David (2026-11-03):
- 21: symmetric points term. A candidate ahead of the computer player by more than the threshold scores positive,
  one behind by more than the threshold scores negative (as today), inside +-threshold scores 0.
- 32: rushing only in Balanced and Free-for-all (Classic stays the original game). Rushing AIs' attacks also prefer
  the near-winner's eco-spheres in this batch.

## Ground rules (from DEV-NOTES.md)
- Repo `/home/claude/src/max`, branch `feature/eight-teams`. Implement, build, run the unit tests, report.
  Do NOT commit, push or run the game. Never stage or touch `cmake/versions.cmake`.
- Line endings: `src/aitargeting.cpp`, `src/aitargeting.hpp`, `src/aisettingsmenu.cpp`, `src/settings.cpp` are LF
  (normal Edit tool is fine). `src/taskattack.cpp` and `src/aiplayer.cpp` are CRLF: edit them ONLY with
  `python3 -c "import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path, [(old, new)])"`
  (patterns with `\n`, each `old` must match exactly once). Check any other file with `git ls-files --eol <file>`
  first.
- `assets/language.json` and `assets/help.json` are TAB indented: edit with Python `open(p, newline='')`, keep the
  tabs and existing line endings. Next free language keys: **d799, d79a, d79b, d79c** (verified unused; check with
  `grep -c '"d79x"' assets/language.json` before using any further key). Strings are used as `_(d799)`.
- README.md has mixed line endings: edit it in binary mode in Python (read bytes, replace bytes, write bytes), keep the
  CRLF/LF of the lines you touch as they are.
- Build: `cmake --build build/linux-x64-debug -j2 2>&1 | grep -E "error|warning"`. Allowed pre-existing warnings:
  `-Wformat-overflow` in game_manager.cpp (2) and `-Wformat-truncation` in reportstats.cpp. Nothing new.
  Tests: `build/linux-x64-debug/test/max_tests` (48 pass).
- Before reporting: `git add` the changed files, then `git clang-format -- <changed .cpp/.hpp>` and `git add` again.
  Then check `git ls-files --eol src/taskattack.cpp src/aiplayer.cpp` still says `i/crlf`; if clang-format converted
  them to LF, fix it (convert back to CRLF) and re-add.

## Item 21: points as a percent of the goal

Files: `src/aitargeting.hpp/.cpp`, `src/settings.cpp`, `assets/language.json`, `README.md`.

1. Replace the meaning of `AI_WEIGHT_POINTS` (keep the enum name, first entry) with "score per percent of the goal
   that the candidate leads by". New setting key `ai_targeting_lead` (save key `lead`), default **10**, range
   -200..200, step 1. Remove `ai_targeting_points` from the settings table in settings.cpp and add
   `ai_targeting_lead` (AI_TARGETING section) with default 10.
2. New weight `AI_WEIGHT_POINTS_THRESHOLD` inserted right after `AI_WEIGHT_POINTS` in the enum (so the dialog shows
   it next to Points): key `ai_targeting_lead_threshold` (save key `lead_threshold`), default **2**, range 0..50,
   step 1, unit percent. Add it to the settings table too.
3. Goal in `AiTargeting_ChooseTarget`:
   - `ini_setting_victory_type == VICTORY_TYPE_SCORE`: goal = `max(1, ini_setting_victory_limit)`.
   - otherwise (turn limit): goal = `max(1, highest team_points among all candidates and the own team)`.
   lead = candidate points - own points (as today). Work in int64 to avoid coarse integer percents:
   - if `abs(lead) * 100 < threshold * goal` -> points score 0;
   - else points score = `weights[POINTS] * lead * 100 / goal`.
   Leads behind count negative (symmetric, as decided).
4. The log line `AI targeting: team X targets team Y.` report: replace `points {:+}` with
   `lead {:+.1f}%` (lead * 100.0 / goal) and keep the raw `points {:+}` after it, e.g.
   `[team 3: score 140, lead +12.5% (+25), distance ...]`.
5. Old saves: `AiTargeting_ConfigFromJson` reads `lead`; if `lead` is missing and the old `points` key exists,
   convert: `lead = round(points * G / 100)` with G = `ini_setting_victory_limit` for score games, otherwise 100.
   Then clamp. Make sure `ini_setting_victory_type/limit` are already loaded when the extension is parsed
   (saveload.cpp ~396-422 calls `AiTargeting_LoadState`; check the order against where the options are read; if they
   are not loaded yet, do the conversion lazily or move the call, and say which in the report).
   Old settings.json files keep an unused `ai_targeting_points`; no conversion for settings (README note).
6. Strings: update d704 (name) to `Lead %` and d70c (description) to explain: score per percent of the goal (the
   victory points needed in score games, the highest score in turn-limit games) a team is ahead of the computer
   player; teams behind count negative. New d799 = name `Lead threshold %`, d79a = description: leads smaller than
   this percent of the goal count 0 (so small score differences do not decide). Keep descriptions as long as the
   existing ones at most (the dialog wraps them in a fixed box; compare with d70c..d713 lengths).

## Item 32: all-in on a near-winner

Files: `src/aitargeting.hpp/.cpp`, `src/settings.cpp`, `src/taskattack.cpp`, `assets/language.json`, `README.md`.

1. New weight `AI_WEIGHT_RUSH_TURNS` as the LAST enum entry before `AI_WEIGHT_COUNT`: key `ai_targeting_rush_turns`
   (save key `rush_turns`), default **0** (= off), range 0..50, step 1. Settings table entry too. Strings d79b
   (name `Rush turns`) and d79c (description: if a team will win by points within this many turns, the computer player
   attacks it, ignoring lock turns and switch margin; 0 = off; only in score games).
2. `static int32_t AiTargeting_FindRushTarget(uint16_t team, int32_t* turns_out)`:
   - returns -1 unless mode != Classic, `ini_setting_victory_type == VICTORY_TYPE_SCORE`, and rush turns > 0;
   - rate per candidate (AiTargeting_IsCandidate) = number of its `GREENHSE` in `UnitsManager_StationaryUnits` with
     `GetOrder() == ORDER_POWER_ON` (same as `Task_EstimateTurnsTillMissionEnd` in task.cpp; count all teams in ONE
     pass over the list);
   - turns = points >= limit ? 0 : ceil((limit - points) / rate); rate 0 -> not a rush candidate;
   - pick the smallest turns <= rush turns; ties: more points, then lower team number.
3. In `AiTargeting_ChooseTarget`, before the lock-turns check: if a rush target exists, it is returned. If it differs
   from `current_target`, reset `AiTargeting_TargetTurns[team] = 0` and log once
   `AI targeting: team %i rushes team %i (wins in %i turns).` (same team numbering as the existing log lines);
   otherwise `++AiTargeting_TargetTurns[team]`. When the rush ends (no rush target any more) the normal scoring
   resumes the same turn.
4. Keep the current rush target per team in a static array `AiTargeting_RushTarget[PLAYER_TEAM_MAX]` (-1 = none),
   set in ChooseTarget, cleared in `AiTargeting_ClearState`, saved/loaded in `AiTargeting_SaveState/LoadState` as
   `"rush"` (array like `target_turns`; missing -> all -1). Public accessor
   `[[nodiscard]] int32_t AiTargeting_GetRushTarget(uint16_t team);` in aitargeting.hpp.
5. Eco-sphere preference, `TaskAttack::AssessEnemyUnits` (src/taskattack.cpp ~1960-1980, CRLF!): today a GREENHSE or
   MININGST of `enemy_team` raises `m_base_priority` to `TASK_PRIORITY_ATTACK_PRIORITY_TARGET` when the enemy has more
   points than the AI. Extend the condition: also when `AiTargeting_GetRushTarget(m_team) == enemy_team` and the
   target is a GREENHSE (mining stations keep the old rule only). Do not change `AiAttack_GetTargetFlags`.
6. Balanced mode: confirm that `AiTargeting_GetTargetTeams` (fights the main target) makes the rushing AI fight the
   near-winner without further changes; report if not.

## Dialog, help, README
- The targeting dialog (`src/aisettingsmenu.cpp`, `AiTargetingRows`) has `AI_WEIGHT_COUNT + 1` rows; it grows from 9
  to 11 rows (+ the team row = 12, same as the AI economy dialog). Check the layout code picks a layout that fits 12
  rows the way the economy dialog does; report the layout used. Classic dims all weight rows (already so).
- `assets/help.json`: if the targeting dialog or the More Preferences "AI targeting" button has help text that lists
  the weights, update it (search for "Switch margin"/"d70b"-related text). Otherwise no help change.
- README.md "AI targeting" section: update the weights table (Lead % 10, Lead threshold % 2, Rush turns 0, in enum
  order), one paragraph on lead % (goal definition, threshold, symmetric) and one on rushing (score games only, not
  Classic, eco-sphere count as rate, attacks prefer that team's eco-spheres, log line). Note: settings.json files keep
  an unused `ai_targeting_points`; old saves convert their points weight (formula above).

## Report
Concise: what changed per item, any deviation from this plan and why, the save-load order finding (21.5), the dialog
layout finding, build warnings (should be none new), test result, then `git diff --cached --stat`. Leave everything
staged, nothing committed.
