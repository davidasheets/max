# Batch: item 102, the rules in network games

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol` before editing; JSON edited as text with
`open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`, `git add`; undo any
reflow clang-format makes in code you did not otherwise touch; leave assets/*.json out of clang-format). Builds:
`build/linux-x64-debug` first (tests `build/linux-x64-debug/test/max_tests`), then `build/linux-x64-relwithdebinfo`;
start a build with `setsid nohup cmake --build ... > log 2>&1 &` and poll (a tool call times out after 10 min). Do NOT
run the GUI game, commit, push, or touch cmake/versions.cmake. New language keys: the next free ones after de74 (check
each = 0 occurrences), en-US only. Other files in the tree may be modified by the reviewer meanwhile
(tools/aitest/*, src/autoplay.cpp, docs/plans/ai-test-plan-5.md): leave them alone and do not stage them.

## Today
The rules of the Rules dialog (src/aisettingsmenu.cpp `RulesModel`: Elimination, repair upgrades, the "rules" group
`supply_busy_builders` ... `mining_spare_capacity`, auto bulldozers / repair / supply / scouting and their two options,
"Original game") are off in network games: src/repairupgrade.cpp `RepairUpgrade_Init` / `InitDefaults` only read the
settings when `!Remote_IsNetworkGame`, `Rules_IsOn` and `OriginalGame_IsOn` return false in network games, the
`*_IsAvailable()` functions lock the rows, src/elimination.cpp (`Elimination_IsOn`, ~213) skips network games, and
`Ai_IsCustomGameSetup()` (src/ai.cpp ~162) is false in network games. The reason: every peer simulates the game, so a
rule that changes what happens must be the same on all peers, and nothing sends them. The Safety rows (repair_lost_units,
safe_save) are not rules and stay as they are.

## Goal
In a network game every rule is what the host chose, on every peer, so the rules can be on in network games.

1. **Survey first** (report it): for every row of the Rules dialog, what it changes and whether it can simply run on
   every peer from the same value (it only changes the shared simulation the same way everywhere: e.g.
   mining_spare_capacity in production_manager.cpp, factory_keeps_progress, bulldozer_pile_fix, Elimination), or
   whether it makes a peer act on its own (the auto helpers give orders to the units of the local player: do those orders
   reach the other peers through the normal order packets like a player's own orders, or would they desync?). A rule of
   the second kind that cannot be made safe simply stays off in network games, as today; say which and why.
2. **Send the rules**: the host's rule settings go to the clients with the game settings (`Remote_SendNetPacket_17` /
   `Remote_ReceiveNetPacket_17` in src/remote.cpp, sent from menu.cpp ~2452 and game_manager.cpp ~4880; follow how
   start_gold / victory_limit go: read on the host from the settings, written into the settings on the client). Send
   every rule setting key of the Rules dialog (one list of keys in one place, used by both sides, so a new rule is added
   once), including `original_game` and the elimination values. Validate the values on receive like the other fields
   (0/1 switches; elimination ranges) and mark the packet malformed otherwise. Peers must have the same game version to
   connect (remote.cpp ~3649), so changing the packet layout is fine; check whether there is a protocol/packet version
   to raise and raise it if so.
3. **Use them**: in a network game the rules come from the settings as in a custom game (RepairUpgrade_Init,
   Elimination_Init and whatever else gates on `Remote_IsNetworkGame` for the Rules rows); `Rules_IsOn`,
   `OriginalGame_IsOn`, `Elimination_IsOn` no longer return false only because of a network game (only for the rules
   that stay off by step 1). Do not change `Ai_IsCustomGameSetup()` itself (it is used for computer player things),
   gate on a new helper instead if needed. A network game loaded from a save uses the rules stored in the save (all
   peers load the same save; check that the save's rules block is read in network loads).
4. **The dialog**: in the network game setup the host can open the Rules dialog and change the rules as in a custom
   game; a client sees the host's values with the rows locked (or cannot open it: pick the simpler one that the existing
   code supports, say which). In a running network game the in-game Rules dialog shows the values, locked for everyone
   (no rule change mid-game in network games). "Original game" in More preferences: the host's choice counts; on a
   client it is locked.
5. **Desync check**: if the desync audit (search `Remote_IsDesyncAuditAuthorityPresent`, desyncmenu.cpp, maphash) has a
   place that compares settings or state between peers, add the rule values to it, so a mismatch is reported instead of
   silently diverging.

## Docs
README (the Rules section: network games now use the host's rules, plus any rule that stays off and why),
help.json if the Rules help says "not in network games", language.json for new texts, changes.md (final state only:
"the rules are sent to all players of a network game ..." in the network or rules section).

## Check
Tests pass, no warnings in both builds. If the packet code can be unit-tested without a network (e.g. writing the
settings packet into a NetPacket and reading it back, test/ has no remote tests yet), add a round-trip test for the rule
fields. Say what the reviewer should test by hand with two instances.

## Report
Concisely: the survey table (rule, kind, on in network games or not, why), the packet change (fields, validation,
version), where the rules are now read in network games, the dialog behaviour for host and client, the desync check,
`git diff --cached --stat`. Leave everything staged, not committed.
