# Batch: turret and sentry items 144, 145, 146, 147

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`; check `git ls-files --eol` before editing; language.json round-trips with
`json.dumps(d, indent='\t', ensure_ascii=False) + '\n'`; README in binary mode (CRLF); `git add`, `git clang-format`,
`git add`, never let clang-format change JSON files; undo reflows in code you did not touch). Builds:
`build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and `build/linux-x64-relwithdebinfo`; long
builds with `setsid nohup cmake --build ... > log 2>&1 &` and poll. Do NOT commit, push, or touch cmake/versions.cmake.
New language keys: next free after the last used key (dea3 was the last), in ALL SIX languages. Docs: README (Rules
dialog table rows, a section per feature), help.json where the dialog's help lists rows, changes.md (final state, Rules
section), docs/WHATS-NEW.md (Rules / On the map).

**How a new rule is built:** follow an existing rule end to end, e.g. `target_clearing_bulldozers` (item 88) or
`transport_builders` (item 18): settings default, Rules dialog row (src/aisettingsmenu.cpp RulesModel pages, its group
and lock logic), the value kept in the game (stored switch, saves, `Rules_GetStoredSwitch`/`Rules_GetValue`),
"Original game" turns it off (item 101), network games send it with the host's rules (src/networkrules.cpp, item 102;
if the behaviour cannot be kept in sync because it acts on one machine only, the rule is off in network games: say
which), autoplay `rules` key. Every rule default OFF (original behaviour) unless said.

**Computer players:** these rules are for the human player's units only (computer turrets keep their AI); AI_VERSION
stays 22. Check that one autoplay game with every new rule on gives identical results to the same game with them off
(tools/aitest/same_result.py logic, or compare the jsonl final records).

**Menu rule (David):** when a new row would give a settings page too many rows (Rules > Units and buildings has 8,
Automation 7; check what fits at 640x480 without overlapping the help box), put it on another fitting page or split
the page; when splitting, look across the Rules pages for the most logical layout and say what you chose and why.
A second batch (constructor items) will add about five rows to Rules > Units and buildings after you: leave room or
split sensibly now.

GUI harness: `/home/claude/run` (`./tomenu.sh`, `./load.sh N`, `./shot.sh NAME [x,y|key:K ...]`, `./cmd.sh "[CMD]"`;
test commands `[UNIT TYPE team]`, `[SELECT id]`, `[LOG]`, `[HITS n]`, `[RULE NAME 0/1]`). Back up
`/home/claude/run/home/max-port/settings.json` and restore it at the end. Save slot 7 / 4 are library saves (see
`/home/claude/run/home/max-port/` and docs SAVES.md in the dev kit); put enemy units next to your turrets with
`[UNIT TYPE team]`.

## 144: turrets can abort an attack
Rule `turrets_abort_attack` (Rules > Units and buildings, "Turrets can abort attack", default off). Today a turret
that attacked an enemy unit or building without destroying it stays locked on that target until it dies (find the
mechanism: the turret's order/target after a player's attack, e.g. ORDER_MOVE_TO_ATTACK / target pointer / reaction
lock; describe it). With the rule on, a turret in that attack state gets a **Stop** popup button (find how popup
buttons are added, e.g. the Follow and Rally buttons) that ends the attack: the turret goes back to sentry if it was on
sentry before (or if `auto_sentry_turrets`, item 143, is on), else to waiting, and can be given a new target at once.
Network: the stop must go out like the player's own orders (use the same order path a click uses).

## 145: turrets target buildings
Rule `turrets_target_buildings` (Rules > Automation, "Turrets target buildings", default off). At the END of the
player's turn (when End Turn is pressed, before the computer turns), every player turret on sentry that has shots left
fires them: first at enemy units in range (as sentry/reaction fire would choose), then, if no enemy unit is in range,
at enemy buildings in range in this priority:
1. enemy turrets (and other armed buildings) that have a player unit or building in their range;
2. other enemy armed buildings;
3. factories (land, light vehicle, ship, air, training hall);
4. mining stations;
5. power (generators, power stations);
6. other buildings (storage, habitats, research, eco-spheres, ...);
7. connectors last, EXCEPT a connector whose destruction splits an enemy complex in two (a connector that is the only
   link between two parts): treat it as priority 3 (find how complexes are computed; a simple check: remove it from the
   complex and see if the rest stays connected).
Within a priority: the one this turret can destroy with its shots left first, then the most damaged, then the
nearest. Only targets the player's team can see. The shots are ordered like the player's own attack orders (same
function as a click attack), so the game shows them and network games stay in sync (or off in network games if not
possible, say which). Turrets keep their sentry state afterwards. Write the target choice as a pure function where
possible and unit test the priority order.

## 146: units target buildings
Rule `units_target_buildings` (Rules > Automation, "Units target buildings", default off): the same as 145 for the
player's mobile units on sentry that can attack ground targets (they do not move; only targets in range from where
they stand). Share the code with 145.

## 147: building attack button
Rule `building_attack_button` (Rules > Automation, "Building attack button", default off, the row disabled (locked)
unless `turrets_target_buildings` or `units_target_buildings` is on; see how dependent rows are greyed, e.g.
`show_rubble_material` depends on `mark_rubble`). When on: units and turrets that can attack ground targets get a new
popup button **BLD ATK** next to Sentry. BLD ATK puts the unit in a sentry mode that also attacks buildings at the end
of the turn (the 145/146 behaviour); the plain Sentry button then only does the original sentry (units, no buildings).
When the rule is off, 145/146 apply to every unit on plain sentry as described above. The mode is a per-unit state:
keep it in the saves (extension block, like `follow` / control groups), clear it on a new order, show it in the unit's
status text (e.g. "Sentry (buildings)"). Key for the button: none needed (mouse only), unless the popup buttons have
keys; then follow that pattern with a free key.

## Check
Tests pass (with the new unit tests), no warnings in both builds, the autoplay identity check above. Harness
screenshots: the Rules pages you changed; 144 Stop button on a turret locked on a damaged target and the turret back on
sentry; 145 a sentry turret firing at a building at end of turn with the priority (put an enemy turret and a mining
station in range, check the turret goes first); 146 a tank on sentry doing the same; 147 the BLD ATK button and the two
sentry modes behaving differently. Restore the harness settings.

## Report
Per item: the mechanism you found, where the code is, rule keys and rows (page, position), network decision, language
keys, tests and screenshot names, anything left open, `git diff --cached --stat`. Leave everything staged, not
committed.
