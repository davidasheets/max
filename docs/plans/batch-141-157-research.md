# Batch: research screen items 141 and 157

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`; check `git ls-files --eol` before editing; language.json round-trips with
`json.dumps(d, indent='\t', ensure_ascii=False) + '\n'`; README in binary mode (CRLF); `git add`, `git clang-format`,
`git add`, never let clang-format change JSON files; undo reflows and include re-sorting in code you did not touch).
Builds: `build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and `build/linux-x64-relwithdebinfo`;
long builds with `setsid nohup cmake --build ... > log 2>&1 &` and poll. Do NOT commit, push, or touch
cmake/versions.cmake. New language keys: next free after the last used key (check language.json; debd was the last
one known), in ALL SIX languages. Every new UI element has a switch (Displays or Controls, like its siblings; the
research screen's own details switch `research_details`, item 120, sits on Displays > Panels and reports). These are
helpers for the human player: computer players unchanged, AI_VERSION stays 23 (check one autoplay game gives identical
records before and after). Network: research allocation changes must go out as the player's own allocation does (find
how the research menu's Done sends it). Docs: README (research screen section, settings rows), help.json (the research
screen's help hot spots if it has them), changes.md (final state), docs/WHATS-NEW.md (Research screen line).
**Menu rule (David):** if a settings page gets too many rows, move or split sensibly and say why.

Code: `src/researchmenu.cpp` (the allocation screen: one row per topic with left/right arrows, a slider and the
values; item 120 added turns to the next level and the cost so far under each topic, `src/researchcost.*`),
`ResearchMenu_NewTurn`, the research centres (`RESEARCH` units, their `research_topic`), what happens when a research
centre is switched on (power on: which topic does it get today? find it: probably the topic it had, or topic 0).

GUI harness: `/home/claude/run` (`./tomenu.sh`, `./load.sh N`, `./shot.sh NAME [x,y|key:K ...]`, `./cmd.sh "[CMD]"`;
`[UNIT RESEARCH 0]` places a research centre; check the test commands with `[HELP]`). Back up
`/home/claude/run/home/max-port/settings.json` and restore it at the end. A save with research centres: check the
library saves (slot 7 / 10, David's report saves in 3, 5, 6, 8, 9 are late games with many buildings).

## 141: default research topic for research centres switched on
On the research screen, the player marks one topic as the default (David: a check mark next to each topic with only one
active at a time, or a selector at the top with left/right buttons; choose what fits and looks better at 640x480 and
say why). When a research centre of the player is switched on (built and powered for the first time, or switched on
again) and it has NO topic yet, it researches the default topic. A centre that already has a topic keeps it when it is
switched off and on again (David: "this will not change options already selected for a research center when it is
turned off and back on"). No default marked = today's behaviour. Kept per team in the save (extension block) and
remembered for new games in the settings? (per game is enough; say what you chose). Switch `research_default_topic`
(default on).

## 157: Points and Turns buttons
Two toggle buttons on the research screen: **Points** (top left corner) and **Turns** (top right corner); only one can
be on at a time (pressing one turns the other off).
- Points: the research centres are spread evenly over the topics currently being researched (topics with at least one
  centre): e.g. 20 centres and Armor and Speed researched -> 10 each; a remainder goes to the topics in the screen's
  order.
- Turns: the centres are spread over the topics being researched so that they finish their current level as close to
  the same turn as possible: as many topics as possible end on the same turn, the rest within 1-2 turns of each other
  (use the same turns formula the screen and item 120 use; a small search over allocations is fine: every topic gets
  at least one centre; minimize the spread of turns-to-finish, then the latest finish).
- While a button is on, the spread is done again whenever a research centre of the team is switched on or off (or
  built/destroyed), and when a topic finishes a level (its new level has other costs). When the button is off, the
  allocation stays as it was when it was switched off and the player sets it by hand as today; changing a topic's
  allocation by hand turns both buttons off.
- The state of the buttons is per team, kept in the save.
- Write the two allocation functions as pure functions (input: per topic current allocation flag, turns formula
  inputs; output: the allocation) and unit test them, including David's examples (20 centres / Armor+Speed -> 10/10;
  the turns example: 5 centres on Attack finish in 4 turns, 10 on Speed in 5 turns, the button finds the allocation
  that brings them together).
- Switch `research_balance_buttons` (default on).
- Computer players are not affected.

## Check
Tests pass (new unit tests), no warnings in both builds, the autoplay identity check. Harness screenshots: the research
screen with the default topic control and both buttons (each state), a research centre switched on getting the
default topic, the Points spread, the Turns spread (with the turns of each topic shown, item 120 numbers), the spread
done again after switching a centre off. Restore the harness settings.

## Report
Per item: design choice (check marks or selector, where the buttons are), where the code is, settings keys and rows,
save format, network check, language keys, tests and screenshot names, anything left open, `git diff --cached
--stat`. Leave everything staged, not committed.
