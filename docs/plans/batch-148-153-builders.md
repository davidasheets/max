# Batch: builder items 148, 149, 149a, 150, 152, 153

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`; check `git ls-files --eol` before editing; language.json round-trips with
`json.dumps(d, indent='\t', ensure_ascii=False) + '\n'`; README in binary mode (CRLF); `git add`, `git clang-format`,
`git add`, never let clang-format change JSON files; undo reflows and include re-sorting in code you did not touch).
Builds: `build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and `build/linux-x64-relwithdebinfo`;
long builds with `setsid nohup cmake --build ... > log 2>&1 &` and poll. Do NOT commit, push, or touch
cmake/versions.cmake. New language keys: next free after the last used key (check language.json; deb0/deb1 were in
use), in ALL SIX languages. Docs: README (Rules / Controls table rows, a section per feature), help.json where the
dialog's help lists rows, changes.md (final state, matching sections), docs/WHATS-NEW.md.

**How a new rule is built:** follow an existing rule end to end, e.g. `line_builders_wait` (item 89) or
`transport_builders` (item 18) or the newest ones (`turrets_target_buildings`, items 144-147, commit 2d9cd5e: look at
how they were wired, it is the freshest example): settings default, Rules dialog row (src/aisettingsmenu.cpp RulesModel
pages; the new **Builders** page `dea5` is where builder rules go), dependent rows greyed (`needs`), the value kept in
the game (stored switch, saves, `Rules_GetStoredSwitch`/`Rules_GetValue`), "Original game" turns it off (item 101),
network games send it with the host's rules (src/networkrules.cpp, item 102) or the rule is off in network games when
the behaviour cannot be kept in sync (say which), autoplay `rules` key. Every rule default OFF unless said.

**Computer players:** 148 is a bug fix (no rule, see below) and may touch code the AI uses: if any computer behaviour can
change, raise AI_VERSION (src/ai_version.hpp) to 23 and say why; otherwise it stays 22. The other rules are for human
players only unless said (computer builders unchanged); check one autoplay game with every new rule on gives identical
records to the same game with them off.

**Menu rule (David):** Rules > Builders has 5 rows now; this batch adds about 5. Check what fits at 640x480 without
overlapping the help box; if it gets too full, split it sensibly (e.g. "Builders" and "Construction") and say why.

GUI harness: `/home/claude/run` (`./tomenu.sh`, `./load.sh N`, `./shot.sh NAME [x,y|key:K ...]`, `./cmd.sh "[CMD]"`;
test commands `[UNIT TYPE team]`, `[SELECT id]`, `[LOG]`, `[CARGO n]`, `[DEBRIS n]`, `[RULE NAME 0/1]`). Back up
`/home/claude/run/home/max-port/settings.json` and restore it at the end. Library saves in slots 1, 2, 4, 7, 10 (see the
dev kit SAVES.md); slots 3, 5, 6, 8, 9 hold David's bug-report saves (map RANDOM_GREEN_70386 installed).

## 148: busy 2x2 builders and bulldozers reachable from all four squares (bug fix)
A constructor building a 2x2 building, or a bulldozer clearing a 2x2 debris pile, is drawn over the 2x2 area but stands
on one square (the one it came from); other units can only reach it (repair, upgrade, refuel/reload, X-fer material,
supply truck transfer, load into a transport, the auto units of items 52/53, a repair unit's upgrade from item 34 ...)
from next to that one square. Items 40 and 88 fixed parts of this (trapped-builder warning, targeting a clearing
bulldozer). Audit every "is the unit next to / at the square" check used for acting on another unit
(Task_IsAdjacent, Access_IsAdjacent..., the cursor checks in game_manager `GameManager_GetUnitCursor`/actions, transfer
menu, repair/upgrade/reload checks in unitinfo/units_manager, auto repair/supply targets, AI tasks that service builders)
and make a busy 2x2 builder or a bulldozer clearing large debris count as occupying all four squares: anything next to
any of the four squares (or on? no, they cannot stand on it) can reach it, and the cursor shows the action when the
mouse is on any of the four squares. Write one helper (e.g. `UnitInfo::GetFootprint()` / `Access_IsNextToUnit(a, b)`)
and use it everywhere, so new code keeps it (David asked that this stays so for future access). A Rules flag is NOT
needed (it only lets the player do what the drawing suggests), but if computer players' tasks change, AI_VERSION 23.
List every place you changed. Test in the harness: a constructor building a 2x2 (any library save, or `[UNIT CONSTRCT
0]` and start a building), a repair unit / supply truck / engineer next to the far corner square: repair, X-fer, auto
supply work; a bulldozer clearing `[DEBRIS n]` large debris, same.

## 149: auto transfer
Rule `auto_transfer` (Rules > Builders, "Auto transfer", default off). An engineer (or constructor, see 150) building a
line or square (Path / Square build) that has run out of material for the next item, when it stands next to a complex
(connected building of its team with material), takes just enough material for the next item (cost of the next item at
its build rate, as `GetBuildReserve` / `GetTurnsToBuild` compute; not more, capped by its cargo space) and goes on.
When disabled, the builder stops as today. If the complex next to it lacks the material, it stops and waits for orders
(as today). Use the same transfer function the X-fer menu uses (so the economy reports and network orders are right);
network: if the transfer goes out as the player's own order it can work in network games, else off there (say which).
Find where a line builder checks material for the next item and stops (item 7/89 code).

## 149a: auto transfer per unit
Rule `auto_transfer_button` (Rules > Builders, "Auto transfer button", default off, greyed unless `auto_transfer` is
on). When on, the constructor/engineer build menu gets a small toggle button above the x1/x2/x4 buttons and the
turns/cost display (check what fits; the build rate checkboxes of item 44 are there too) that switches auto transfer
on/off for this unit only (default for a unit: on). Kept per unit in the saves (extension block). Without the button
rule, every builder auto-transfers when `auto_transfer` is on.

## 150: constructor series
Switch `constructor_series` (Controls > Unit actions, "Constructor series", default on), effective only when the
`auto_transfer` rule is on: constructors get the Path (line) and Square buttons in their build menu (engineers have
them, items 7/89) for their buildings. The line/square shows the sequence of 2x2 areas it will cover while choosing;
a line that is blocked anywhere (a square not buildable for that building) is invalid and cannot be picked (show it in
the no-go colour). Once started, the constructor builds the first building; when it is done the constructor leaves it
onto the next site (like a constructor that finished a building moves out), takes the material for the next building
from the complex the finished building is connected to (149's transfer; if it cannot, it stops and waits), and starts
the next building at the same build rate (x1/x2/x4) as the first. If the next site is blocked when it gets there, it
stops and waits for orders. Repeat build (C, item 37) and Square build of engineers must keep working. Computer
constructors unchanged.

## 152: constructor roads
Rule `constructor_roads` (Rules > Builders, "Constructor roads", default off): constructors can build roads as a 2x2
block of four road squares, cost 4x the engineer's road cost, in the constructor's build menu (a 2x2 "road" entry;
find how engineer roads are built: ROAD unit, 1x1, and how build menus list unit types). The four squares become four
ordinary ROAD units when done (so everything else, e.g. bulldozers and movement, treats them as roads). Turns: as for
the engineer's road times the constructor's build rules (say what you chose). Works with constructor series (150).

## 153: constructor platforms
Rule `constructor_platforms` (Rules > Builders, "Constructor platforms", default off): the same for water platforms
(WTRPLTFM) on water squares: a 2x2 block of four platforms, cost 4x the engineer's platform cost.

## Check
Tests pass, no warnings in both builds, the autoplay identity check (and AI_VERSION decision). Unit tests where logic
can be pure (2x2 footprint adjacency, series site list and blocked check, transfer amount). Harness screenshots for
each item: 148 the far-square access, 149 an engineer line going on after a transfer, 149a the button, 150 a
constructor series of habitats (or storage units) with the 2x2 preview and the second building started after an auto
transfer, 152/153 a 2x2 road / platform block, the Rules and Controls pages you changed. Restore the harness settings.

## Report
Per item: what you found, where the code is, rule keys and rows (page, position), network decision, AI_VERSION
decision, language keys, tests and screenshot names, anything left open, `git diff --cached --stat`. Leave everything
staged, not committed.
