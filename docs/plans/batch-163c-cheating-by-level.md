# Batch: item 163c, cheating "By level" (default) and independent cheating levels

Repo `/home/claude/src/max`, branch `feature/custom-maps` (items 163 / 163b are committed: 93bdf6c, 467ed4e; read
`docs/plans/batch-163-ai-level.md`, `batch-163b-game-cheating.md` and src/aidifficulty*.cpp first). Read
`docs/plans/DEV-NOTES.md` (CRLF files ONLY via `/home/claude/crlfedit.py`; language.json round-trips with
`json.dumps(d, indent='\t', ensure_ascii=False) + '\n'`; README in binary mode; `git clang-format` on .cpp/.hpp only,
never JSON; undo reflows in code you did not touch). Builds: `build/linux-x64-debug` (tests) and
`build/linux-x64-relwithdebinfo`. Do NOT commit, push, or touch cmake/versions.cmake. New language keys after the last
used one (def8), in all six languages. Docs: README, help.json, changes.md, docs/WHATS-NEW.md, tools/aitest/README.md.

## What David wants
"At the default setting on Expert, the cheat should default to following the difficulty and be set to follow the
default cheating level for Expert; it shouldn't change what computers do at the default setting."

Today the four cheats in src/aiplayer.cpp need BOTH a cheating level and (for two of them) a difficulty:
- line ~966 threat map with every enemy armed unit: level >= MASTER && cheating >= SHAMELESS;
- line ~2504 IsTargetTeam (one target team): cheating >= INSUFFERABLE;
- line ~2519 DetermineTargetTeam (classic targeting by all teams' buildings): cheating >= SHAMELESS;
- line ~2785 enemy mines and eco-spheres known: level >= EXPERT && cheating >= TOLERABLE.
The default cheating level is 3 (Insufferable).

## Build
1. A new cheating choice **"By level"** (value 4, `AI_CHEATING_BY_LEVEL` or similar), the DEFAULT everywhere: it is
   exactly today's default behaviour, i.e. cheating level Insufferable with the difficulty conditions above (so an
   Expert gets the mines/eco-spheres knowledge, one target team and classic building-count targeting; a Master or God
   also the threat map; an Average none of the level-gated ones).
2. The explicit choices **None / Tolerable / Shameless / Insufferable** become independent of the difficulty: with
   them each cheat needs only its cheating level (e.g. an Average on Shameless gets the threat map and the mines
   knowledge; an Expert on None gets no cheat at all).
3. One helper for the four sites, e.g. `AiDifficulty_HasCheat(team, required_cheating, level_needed_by_level)`, unit
   tested: By level reproduces the old conditions for every level; explicit levels ignore the difficulty.
4. Choices in all UIs: game-wide Cheating on the Options screen (item 163b, x 20-130 at the bottom left) and the AI
   Difficulty dialog "All computers": By level / None / Tolerable / Shameless / Insufferable, default By level; per
   computer team (Choose Player screen, AI Difficulty per computer): Game / By level / None / ... (default Game). The
   descriptions say what each does (By level: the original game's cheats, depending on the difficulty).
5. **Settings migration**: the old key `cheating_computer` (default 3) may be written in players' settings.json files;
   do not let a stored 3 turn into "Insufferable, independent". Use a new key (e.g. `computer_cheating`, default By
   level) for the game-wide choice and stop using `cheating_computer` (leave it in settings.cpp only if needed for
   reading; say what you did). Per-team settings (`<color>_team_computer_cheating`): keep, add the By level choice
   (check the choice numbering stays compatible: 0 = Game).
6. **Saves**: the item 163 save block `ai_difficulty` stored game and team cheating values with the old (level-gated)
   meaning. A block without a marker of the new meaning: a stored 3 (the default, and the only value the original game
   could have) becomes By level; other stored values keep their number but now mean the independent level (say so in
   changes.md under item 163's line only if useful; these saves are at most a day old). Write a marker (e.g.
   `"cheating_mode": 2`) in new saves. Older saves without the block: By level.
7. **Network**: the network rule field (item 163b, `cheating_computer` 0-3 in src/networkrules.cpp) becomes the new key
   with range 0-4; protocol version up if the packet meaning changes (it does: say the number).
8. **Autoplay**: team and game key `cheating` accept "by_level" (default) too; with no key: By level. The identity check
   must hold: one autoplay game with no cheating keys gives records identical to HEAD (467ed4e). AI_VERSION stays 23.

## Check
Tests pass, no warnings, the identity check. A short autoplay check that an Average team with `cheating: "shameless"`
behaves differently from By level (its config line / a log line shows the cheat active). Harness screenshots: the
Options screen choice showing "By level", the Choose Player per-team choice, the AI Difficulty dialog. Back up and
restore `/home/claude/run/home/max-port/settings.json` and every save file you could overwrite (copy the whole
`/home/claude/run/home/max-port/save*` set first and put it back at the end).

## Report
What changed, settings and migration, save marker, network, autoplay, language keys, screenshot names,
`git diff --cached --stat`. Leave everything staged, not committed.
