# Batch G: research priorities for each computer player (item 29)

Written 2026-11-03 by the coordinating session. Split: **Part 1 Sonnet** (settings module, save/load, dialog, AI
screen button, docs) — a copy of the AI economy pattern. **Part 2 Opus** (the coordinating session, after Part 1 is
reviewed): the AI hooks that use the weights in research and gold upgrades, plus in-game test runs. Part 1 must not
change AI behaviour: until Part 2 lands nothing reads the weights.

## How the AI chooses today (for orientation, Part 2 changes it)
- Research: `AiPlayer::DetermineResearchProjects()` (aiplayer.cpp ~311), once per turn: for ATTACK..SCAN (COST is
  never researched) it takes `turns_to_complete`, halves it for RANGE, multiplies SHOTS by `5 - level % 5`, doubles
  SPEED, and puts every powered research centre on the topic with the lowest number (ties: the earlier topic).
- Gold upgrades: `ChooseUpgrade()` (~4500) picks the cheapest `TeamUnits_GetUpgradeCost` among the build orders
  (`BuildOrder{primary_attribute, unit_type}` from the strategy weight tables), generic orders must be half the cost;
  `ChooseInitialUpgrades()` / the per-turn loop (~2718) buy while gold lasts; `UpgradeUnitType()` applies it.

## Ground rules (from DEV-NOTES.md)
- Repo `/home/claude/src/max`, branch `feature/eight-teams`. Implement, build, run the unit tests, report.
  Do NOT commit, push or run the game. Never stage or touch `cmake/versions.cmake`.
- Line endings: `git ls-files --eol <file>` first. CRLF: ONLY `python3 -c "import sys; sys.path.insert(0,'/home/claude');
  from crlfedit import edit; edit(path, [(old, new)])"` (patterns with `\n`, each `old` must match once). LF: normal
  Edit tool. New files LF, add them to `src/CMakeLists.txt`.
- language.json / help.json: TAB indented, Python `open(p, newline='')`. New keys from **d878 .. d894** (verified free;
  check each). README.md: binary-mode Python.
- Build `cmake --build build/linux-x64-debug -j2 2>&1 | grep -E "error|warning"` (2 cores, 10 min timeout). Allowed
  warnings: 2x `-Wformat-overflow` game_manager.cpp, `-Wformat-truncation` reportstats.cpp, `-Wsign-compare`
  taskabstractsearch.cpp:105 and resource_allocator.cpp:207. Tests `build/linux-x64-debug/test/max_tests` (48) on the
  FINAL code. Then `git add`, `git clang-format -- <changed .cpp/.hpp>`, `git add`; CRLF files still `i/crlf`.

## Part 1 (Sonnet)

### Module `src/airesearch.cpp/.hpp` (LF) — mirror `src/aieconomy.cpp/.hpp` closely
- Values: one weight per research topic, indexed by `RESEARCH_TOPIC_ATTACK .. RESEARCH_TOPIC_COST`
  (`AI_RESEARCH_COUNT = RESEARCH_TOPIC_COUNT`, 8). Percent, 100 = as the original game, 0 = never.
  Range 0..300, step 25. Defaults: 100 for ATTACK..SCAN, **0 for COST** (the original AI never researches cost; Part 2
  keeps that equal). Settings keys `ai_research_attack`, `_shots`, `_range`, `_armor`, `_hits`, `_speed`, `_scan`,
  `_cost` in a new section `AI_RESEARCH` (settings.cpp), and the per-team copies exactly the way AI economy does them
  (`AI_TEAM_<n>` sections, `team<n>_` prefix, `team<n>_ai_research_custom`; find how aieconomy.cpp/settings.cpp do it
  and do the same).
- API like AiEconomy: `AiResearchConfig` (array + `operator==`), `AiResearchTeamConfigs`, `AiResearch_GetValueInfo`,
  `_GetValueName` (topic names: reuse the game's research topic names if they exist as language keys — check
  researchmenu.cpp — else new keys), `_GetValueDescription`, `_GetValueText` ("Off" for 0, "100%" style otherwise),
  `_Clamp`, `_GetDefaultConfig`, presets, settings get/set (all + teams), game get/set (all + teams),
  `AiResearch_Get(team, topic)`, `AiResearch_Init()` / `_InitDefaults()`, `AiResearch_SaveState()` /
  `AiResearch_LoadState()`.
- Which games use the settings: the same rule as AI economy (new custom and hot seat games read settings.json, every
  other game — campaign, scenario, network, older saves — uses the defaults). Call `AiResearch_Init()` where
  `AiEconomy_Init()` is called, in the same order relative to loading.
- Save: saveload.cpp extensions `"ai_research"` next to `"ai_economy"` (save and load; missing/damaged -> defaults,
  extra or missing topics tolerated).
- Presets (provisional values, item 8b tunes them later). Balanced MUST equal the defaults.

  | preset | atk | shots | range | armor | hits | speed | scan | cost |
  |---|---|---|---|---|---|---|---|---|
  | Balanced | 100 | 100 | 100 | 100 | 100 | 100 | 100 | 0 |
  | Firepower | 200 | 150 | 100 | 75 | 75 | 50 | 75 | 0 |
  | Long range | 100 | 75 | 250 | 75 | 75 | 75 | 200 | 0 |
  | Armoured | 75 | 75 | 75 | 250 | 200 | 50 | 75 | 0 |
  | Mobile | 100 | 100 | 75 | 75 | 75 | 250 | 150 | 0 |
  | Cheap units | 100 | 100 | 100 | 75 | 75 | 75 | 75 | 200 |

  Names and one-line descriptions as new keys.

### Dialog
- `AiResearchRows` in aisettingsmenu.cpp like `AiEconomyRows` (8 value rows, none are choices), used through
  `AiTeamSettingsModel<AiResearchRows>` so it gets the Computer row and the Preset row (Batch F) for free. Title
  "AI research" (new key). `AiResearchMenu_Menu(configs, in_game)` / `AiResearchMenu_Edit(in_game)` exactly like the
  economy ones. Row descriptions: short, e.g. "How much this computer player prefers attack, in research and gold
  upgrades. 100% is the original game, Off never." (one shared text + per-topic name is fine).
- AI screen (`AiPreferencesMenu_Menu`): a fourth button `AI Research` between AI Targeting and AI Strategy, with a
  hover description. Check the HELPFRAM window still fits four stacked buttons above the info box and Done; move the
  info box/Done down or shrink the gap if needed, report the positions.
- The Options Menu AI... button uses the same screen, so it gets the new button too. Options Menu Cancel must also
  restore the research settings (save/restore like `AiEconomy_GetSettingsTeamConfigs` there).

### Log
- Once per turn per computer player, only when its weights differ from the defaults, nothing else: not needed in
  Part 1 (Part 2 logs the choice).

### README / help
- README: section "AI research" after "AI economy presets": what the weights mean (relative preference, 100% = the
  original, Off = never, Cost is Off by default because the original AI never researches it), the presets table, the
  settings names, the per-team copies (extend the "AI settings for each computer player" paragraph: three dialogs now),
  the game-type rule, and that the values are kept in saves. Say the weights steer research and gold upgrades
  (Part 2 makes that true; write it now).
- help.json: the AI screen help if Batch F gave it one (it did not — then nothing), and the Options Menu AI... text if
  it lists the dialogs.

### Report
Concise: files, keys used, presets, the AI screen layout, how per-team settings are stored, confirmation that nothing
in aiplayer.cpp reads the weights yet, build warnings (none new), tests on the final code, `git diff --cached --stat`.
Leave everything staged, nothing committed.

## Part 2 (Opus, after reviewing and committing Part 1)

1. **Research choice** (`DetermineResearchProjects`): score = modified turns (the original factors) * 100 / weight;
   weight 0 skips the topic; loop over ATTACK..COST (COST only when its weight > 0). Integer math chosen so that with
   all weights 100 and COST 0 the chosen topic is bit-for-bit the original (same order, same strict `<`, no rounding
   change: compare `turns_a * w_b < turns_b * w_a` instead of dividing). If every weight is 0, fall back to the
   original choice. Log `AI research: team N topic X` when the weights changed the result.
2. **Gold upgrades** (`ChooseUpgrade`): rank candidates by cost * 100 / weight(primary_attribute) (cross-multiplied
   as above), skip weight 0, keep `upgrade_cost` the real cost for spending; keep the factor-2 rule for generic orders.
   With all weights 100 the choice is unchanged.
3. **Favoured topics on other values**: today only each build order's `primary_attribute` can be upgraded, so a
   "Long range" player whose orders all say ATTACK would never buy range. For a topic with weight > 100, also offer
   `BuildOrder{topic, unit_type}` for every ordered unit type that has that attribute (> 0, e.g. range only for units
   that attack; never COST, gold cannot buy it), ranked the same way. Weights <= 100 add nothing, so Balanced is
   unchanged.
4. **Checks**: unit tests; a gdb or log comparison that a Balanced game picks the same research topics and upgrades
   as before for several turns (same seed, Safe AI turn save on so a save replays the same random numbers); a test
   game with a Long range and an Armoured computer showing the logged choices follow the weights; network games use
   the defaults (no desync: both sides compute the same).
5. Docs: README line on the log; ROADMAP status; deliver as usual.
