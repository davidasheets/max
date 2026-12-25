# Builder's opening (item 316)

David, 2026-12-24: he always starts with more builders, builds mines quickly, pays for defense with them and builds more mines;
the computer should do the same. The night of 2026-12-25 tried about 40 ways to get there in short test games
(`docs/plans/ideas-2026-12-25.md`, section 2). Seven small rules were left. They are one test switch, `opening`, off by
default: **no computer player changes until Test Plan 32 has passed, and the AI version stays 56.**

## The rules

The switch adds up the rules a team follows. 127 is all of them, 0 (default) none.

| Value | Rule | What it does |
|---:|---|---|
| 1 | Near jobs first | A free constructor or engineer weighs the way to a job against its priority (one square = 100 points; the kinds of buildings are 256 apart). Without it, it takes the most urgent job, however far away |
| 2 | Mines first | Until the team has 3 mines, and until turn 45 at most, constructors build only mines, power, stores and the first light vehicle plant. Other factories, research, habitats, repair shops and greenhouses wait |
| 4 | Cover first | See below |
| 8 | Good mines | Until turn 80 a mine that is built only to have a number of them needs a yield of 6 instead of 3. Until turn 120 the team should have one more mine every 5 turns |
| 16 | Close sites | A mine site loses 3 points per square to the nearest own building. Until now the distance did not count at all |
| 32 | More builders | One constructor more every 5 turns instead of every 10 |
| 64 | Full loads | The constructors of the start carry 60 material instead of 40, the engineers 40 instead of 25 |

**Cover first.** An early rush of scouts kills an opening that only builds mines. Until turn 100 gun and missile turrets therefore
come before everything else, at up to x4 when the material is there, while one of these is true:

- An armed enemy that the team sees was within 20 squares of one of its buildings in the last 12 turns, and it has fewer
  than 6 armed units and turrets, or fewer than two for each enemy that is near now.
- It has fewer armed units and turrets than one for every 4 turns played.

Mines first and the pace of the mines pause for that time, and constructors are ordered only every 15 turns. Allies and derelicts
raise no alarm.

What needs no game to be calculated is in `src/openingrules.cpp`, with unit tests (`test/openingrules.cpp`).
`src/aiopening.cpp` asks the game. The last alarm is part of the save file (`ai_opening`). The metrics lines of teams with rule 4 have
`cover_turns`, the turns so far in which cover came first. The rules work for every strategy with this switch, but
the full loads only for Builder and Creeper, whose start units they change.

## What the lab games said

192 games of 120 to 200 turns, Builder with all rules against today's Builder in the same seat, standard resources and 150 start
gold only:

| Opponents | Games | Assets | z |
|---|---:|---:|---:|
| Auto, 200 turns | 32 | +20% | 1.1 |
| Builder, 200 turns | 32 | +29% | 3.4 |
| Scout horde, 120 turns | 32 | +22% | 1.4 |
| Builder, 150 turns | 32 | +35% | 3.9 |
| Vanguard, 150 turns | 32 | +25% | 3.2 |
| Apex, 150 turns | 32 | +16% | 2.5 |
| **All** | **192** | **+25%** | **5.4** |

Mines +31%, army +31%, losses -13%, dead teams 17 -> 13. For the Vanguard profile the same rules are no gain (-9%), so this is Builder's opening only.

## Checks of the clean version (2026-12-25)

- Same games as in the lab: 64 of 64 are identical turn by turn, 32 of them with all rules.
- With the switch off nothing changes: 25 of 25 reference games (Auto, Vanguard, Apex, scout horde, Builder, Creeper) are identical to the last committed version.
- 339 of 341 unit tests pass, 12 of them new; the other two need the original maps and are always skipped. Windows and Linux build without warnings.
- Save and load: in 9 of 9 games the state after the load and the count of `cover_turns` are the same. The play after a load is not the same turn
  by turn, because builders get their jobs anew. That is so without the opening too (6 of 6 with the last committed version).
- 120 trial games on rich resources and with 250 start gold finished without a crash. Against Builder with 250 gold they showed -9% and
  -24% (8 games each, against the other teams of the same game). 64 more, compared with a plain Builder in the same seat at turn 150, did not
  confirm that:

| Against Builder, 250 start gold | Games | Assets | z | Mines |
|---|---:|---:|---:|---|
| Standard resources | 32 | +29% | 4.1 | 18.5 -> 25.2 |
| Rich resources | 32 | +34% | 4.8 | 20.7 -> 28.4 |

## Test Plan 32

`tools/aitest/run_plan.sh tools/aitest/specs/plan32`

1280 games, AI version 56, elimination, the eight 144x144 maps, a quarter each of standard and rich resources with 150 and 250
start gold, new seeds (1029 to 1048), every seat. One Builder against three teams of:

| Part | Opponents | Turns | Arms besides the plain Builder | Games |
|---|---|---:|---|---:|
| a | Builder | 200 | `Opening` (127), `Careful` (71) | 256 |
| b | Auto | 200 | `Opening` | 256 |
| c | Vanguard | 200 | `Opening` | 256 |
| d | Apex | 200 | `Opening` | 256 |
| e | Scout horde | 120 | `Opening` | 256 |

`Careful` leaves out good mines, close sites and more builders. In the lab it was the safe version (+10% in 224 games). It is
the way back when all rules together prove too greedy.

New against the lab: rich resources, 250 start gold, and four times as many games per opponent.

Rules set before the run, read from "Paired with Builder" (in part a the difference to the three plain Builders of the same game). The sum at
the end of the plan report also counts part e and `Careful`, so parts a to d with `opening=127` are added up apart:

1. `opening=127` becomes Builder's default (with a new AI version) when, over parts a to d together, `z` in rel is above +2 and `z` in
   alive is above -2, and in rel no single part is below -3.
2. Part e is a safety test: `z` in alive has to be above -2. If it is not, the opening does not become the default, whatever rule 1 says,
   and the cover rule is worked on first.
3. If rule 1 or 2 fails, but `Careful` has `z` above +2 in rel and above -2 in alive in part a, `Careful` gets a plan of its own against
   the other opponents.
4. Read standard and rich resources, and 150 and 250 start gold, apart. If one of the four is clearly worse (`z` below -2 in rel), the opening is made to
   depend on it instead of becoming the default everywhere.
5. Also read: mines and assets at turns 50, 100 and 200, `cover_turns`, builders lost.
6. Creeper starts from Builder's base. Whether it gets the opening too is decided after this plan and Test Plan 31.
