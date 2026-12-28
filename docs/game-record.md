# Game replays: the files

The file of a replay, called record here and in the sources, is a text file with what every team did in each turn of a
game (roadmap item 318), with packed saves of
the game next to it. It is made to look at a finished game and to compare how David plays with how the computer players
play. How to switch it on and off is in [MANUAL.md](MANUAL.md), "Game replays".

## Reading a record

`tools/gamerecord/gamerecord.py` runs with Python 3 in WSL. Without a file name it takes the newest record of the
player's games, `-2` is the one before it.

| Command | What it shows |
|---|---|
| `python3 tools/gamerecord/gamerecord.py list` | all records: map, turns, teams |
| `python3 tools/gamerecord/gamerecord.py show` | your game in the order of the turns: what you started, finished, upgraded, researched, destroyed and lost, then how you build |
| `... show FILE --team 2 --turns 1-40` | another team (1 Red, 2 Green, 3 Blue, 4 Gray, ...), only some turns; `--all-moves` adds where every unit went |
| `... compare` | a column for each team, yours first: the turn of the first of every building and unit, what each team had at turns 10, 20, 30, 50 ..., build speeds, idle builders and factories, loads, fights, upgrades |
| `... compare FILE FILE --at 20,40,60` | the teams of several games side by side, for example your game and test games |
| `... unit FILE ID` | the life of one unit; `show` gives the numbers of builders and factories |
| `... turn FILE 57` | everything that happened in one turn in its order with the time: ways, shots, jobs, finished units, upgrades, and the research at its end; `--team 1` only one team, `--ways` every step |
| `... saves FILE` | the turns with a save; `--turn 60 --out FILE.dta` unpacks one |

Test games of the computer players make a record when the spec has `"record": true` in `game`; the runner puts it next to
the results as `ID.maxrec`. With `"record_saves": true` as well the saves are kept in `ID.maxsaves`.

**Playing on from a turn of a game:** in the game, Restart in the replay of the Game Replays screen loads the last save
up to the turn shown (it is unpacked to `game_records/restart.dta`), and the player chooses what happens to the record:
it is overwritten from that turn on, or the turns before are copied to a new record, or the game is not recorded any
more. Loading a save from a turn that the record has gone past asks the same.
With the tool, `saves --turn 60 --out save9.dta` makes a normal save of the start of turn 60. In
the game folder under the name of a free slot (`save9.dta`) it shows in the Load screen; in the `load` of a test game
the computer players take over all teams, to see what they make of the same position.

What the numbers mean:

- **State at the end of a turn.** A record knows what stood where when all teams had ended their turn, not the clicks in
  between. What happened within a turn is in the list `turn` shows.
- **Turns of a job** are those at the speed chosen, if the material lasts.
- **Builders:** building, driving (the place changed), waiting with or without material (less than a quarter of the
  largest load seen counts as without), or inside a building or transport.
- **Load at the start of a job:** what the builder carried at the end of the turn before, as a share of the largest load
  a builder of that type and team carried in the game.
- **Map in sight:** the cells a team sees at the end of the turn, as a share of the whole map. "During the turn" adds
  what it saw at the start of the turn and in passing; "at some time" is all it ever saw.
- **`sights`** in `show`: the first time the team sees an enemy unit or building, with its place.
- **Lost to attackers it did not see:** the share of the lost hit points that came from units the team did not see when
  they fired first, for example because they were outside its scan range.
- **Map and deposits surveyed:** the cells a team's surveyors examined until then, as a share of the map, and how much
  of all the raw material, fuel and gold in the ground they found.
- **Times in `turn`:** seconds since the end of the turn before, at 24 game ticks a second. The computer players' units
  that nobody sees move at once, their ways take no time.

## Format 1

One JSON object per line (JSON Lines, UTF-8), only ever added to, so a crash costs at most the last line.
`src/gamerecord.cpp` collects the state, `src/turnrecord.cpp` writes the difference and reads it again, and
`src/gamerecordfolder.cpp` lists the files for the Game Replays screen (`src/gamerecordmenu.cpp`).

1. **Header** (`"maxrec": 1`): game and AI version, map and size, `map_key` (checksum of the map and, for a custom map,
   its file name, as in the saves), `map_file` and `map_type` for a map that did not come with the game (where the map
   begins in the file of the saves, and its world type: 0 snow, 1 crater, 2 green, 3 desert), rules, the teams with player name, clan, strategy and level, `team_keys` (names of
   the team numbers), `topics` (number of research topics), `topic_keys` (what is written for each topic), `units`
   (names of the unit types by number), `acts` (1: the order of things, ammo, directions and rubble are in the record)
   and `ore`: the deposits of the map for `raw`, `fuel` and `gold`, which never change (not in a network game).
2. **`{"start": T, ...}`:** the whole state when recording began, in turn T.
3. **`{"t": T, ...}`:** what changed until the end of turn T.
4. **`{"load": T, ...}`:** the game was loaded in turn T, or recording was switched on again: the whole state again. The
   lines of turn T and later that stand before it belong to an attempt that was given up.
5. **`{"end": T, ...}`:** the game was left or is over in turn T: what changed since the line before. When the game is
   over, `over` has the result: `{"won": 1 or 0, "places": [place of team 0, of team 1, ...]}`; place 0 is a team that
   was out before the end or not in the game.

The parts of a line; parts without content are left out:

| Part | Content |
|---|---|
| `new` | units that were not there before: `[id, key, value, key, value, ...]`; a value that is missing is 0 (`b` and `i`: none) |
| `mv` | units that moved: `id, x, y, id, x, y, ...` |
| `chg` | other changes: `[id, key, value, ...]` |
| `gone` | ids of units that are no longer there |
| `team` | `[team, index, value, ...]`: the numbers of `team_keys`, then for all topics each of `topic_keys`: research centers, level, turns left |
| `hit` | `[attacker id, type, team, target id, type, team, damage, destroyed, seen]`, all hits of a pair in the turn together; `seen` is 1 when the target's team saw the attacker at the first of them |
| `up` | upgrades paid for: `[team, unit type, attribute, new value]`; in the `start` line all values that differ from those of the clan |
| `saw` | `[team, unit id, x, y]`: an enemy unit that the team saw in the turn but does not see at its end, and where it was when it left the sight of the team |
| `pass` | `[team, text]`: cells the team saw in the turn, but neither at the end of the turn before nor at the end of this one |
| `svy` | `[team, text]`: cells the team surveyed since the line before; in a `start` or `load` line all it knows |
| `act` | what happened, in the order in which it began, see below |
| `save` | where the save of the start of this turn begins in the file of the saves |

Keys of a unit: `t` type, `o` team, `x` `y` place (from 0), `i` id of the unit it is inside of, `h` hits, `m` modes (1
sentry, 2 off, 4 disabled, 8 auto survey, 16 auto bulldozer, 32 auto repair, 64 auto upgrade, 128 auto supply, 256 auto
scout), `l` load (mobile units; the material in rubble), `v` mark, `b` type it builds, `r` build speed (1, 2, 4), `p`
repeat, `n` turns the job still takes at x1 (written when the job or its speed changes), `q` all it has still to build
(when it is more than one and not just the queue moving up), `R` `F` `G` mining of raw material, fuel and gold, `d`
direction (0 north, then clockwise to 7; the turret of a building), `a` ammo, `c` scan range (0 while it does not scan,
for example inside another unit), `s` the enemy teams that see it (1 Red, 2 Green, 4 Blue, 8 Gray, ... added up).

**What a team sees** at the end of a turn is not written, it follows from its units: every cell whose distance from `x`,
`y` of a unit is not larger than its `c` (dx * dx + dy * dy <= c * c; also for buildings, from their upper left cell).
Checked against the game in four test games with four teams each: the same cells at the end of every turn. Mines,
commandos and units under water can stand in that area unseen, so `s` tells which units a team really sees. The header
has `"vision": 1` when all this is in the record, and `all_visible` in `rules` is 1 when every team sees the whole map
anyway.

**The order of things** in `act`: each entry has its kind and the ticks since the end of the turn before (24 a second in
a normal game), then:

| Kind | Values |
|---|---|
| `m` | unit id, how many ticks the way took, x, y where it began, and a letter for each step: `a` north, `b` northeast and on clockwise to `h`. Without letters the unit appeared at x, y, for example out of a transport. A stop of more than two seconds, a shot or a job begins a new way |
| `f` | attacker id, target id, damage, hits the target has left |
| `j` | a unit or factory begins a job or goes on with it: its id, type it builds, speed |
| `n` | a unit or building is ready: id, type, team, x, y |
| `u` | an upgrade is paid for: team, unit type |

**The saves** are in `NAME.maxsaves` next to `NAME.maxrec`: one of the turn in which the record begins and one of the
start of every tenth turn, each packed as a `.gz` file (`src/gzip.cpp`), one after the other. They are normal saves with
the random numbers of the game, so the game goes on from them just as it did from an autosave of that turn. A network
game keeps none, a save has the other players' units in it. A record without its saves still works.

**The map** is the first `.gz` file in `NAME.maxsaves` when it did not come with the game (not in test games, which are
played on installed maps): the WRL file as it was when the game began. The Game Replays screen and the replay take it
when that map is not installed, unpacked to `game_records/replay.wrl`, and Restart adds it to the `maps` folder. It is
used only when its checksum is the one in `map_key`.

The text of `pass` and `svy` goes through the map row by row: how many cells are not marked, how many are, and so on up
to the last marked one. A number has five bits per letter, the lowest first, in the letters of Base64 (`A` 0 to `/` 63);
a letter of 32 or more says that the next one belongs to the same number. `TurnRecord_ReadRuns()` and `Sight.of_runs()`
read it. The texts of `ore` use the same letters: how many cells have nothing, the amount in the next one, and so on
(`Sight.of_amounts()`).

A change that old readers would misread needs a new number in `maxrec`.

## The replay

The replay with war diary (item 315, `src/gamereplay.cpp`) reads these files.

A record has what a replay as a slideshow of turns needs: the map (`map_key`), the names, clans and places of the teams,
where every unit and building stood at the end of each turn, the way it took, the direction it faces, its hits and what
it builds, who hit whom, the numbers of each team, and what each team saw, so it can also show the game with the fog of
one team. `TurnRecord_ReadLine()` gives the state after each line; the turns before a `load` that were given up are to
be left out as `GameRecordFolder_Read()` does.

Not in a record, and only needed for more than that:

- **Clicks and orders** that led to nothing, and the plans of the computer players.
- **The exact place between two squares** of a unit on its way, and the turning of turrets of mobile units.
- **Changes inside a turn that are no event of `act`:** stores, power, repairs, reloading and refuelling, a unit going
  into a transport. Their result is in the state at the end of the turn, and a save of the turn can play it again.
