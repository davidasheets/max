# The computer player presets: Vanguard, Apex, Sovereign and Builder

What the four evolved strategies do differently, as the code plays them at AI version 45. They are full presets: a
strategy together with its own AI economy, AI research and changes over the game. The other strategies (Defensive,
Missiles, Air ...) set only the way of playing and keep the economy and research values of the game.

## In short

| Preset | Idea | Commander | Auto picks it | Best use so far |
|---|---|---|---|---|
| **Vanguard** | Defensive, tuned: attacks only when clearly stronger, turrets at the mines, attack and scan research | no | yes | steady on every kind of map |
| **Apex** | Vanguard, with a trained network that changes the plan every 5 turns | yes | yes | victory points |
| **Sovereign** | the same as Apex with a different trained network | yes | no | none found: below average in Plan 8 |
| **Builder** | many builders first, then mines and factories without end; turrets with long range | no | no | long elimination games on big rich maps |

Vanguard, Apex and Sovereign are one family: the same start, clan, economy and research values. Only the Commander
differs. Builder is a different design. **Evolved Auto** picks one of the four or the Creeper at random when the game starts.

**Creeper** (since AI version 56) is Builder with a chain of connected towers toward the nearest known enemy mine,
whose towers up to four engineers build together. Everything below about Builder holds for it too. It is
stronger than Builder in elimination games on large maps. Auto picks it in elimination games (since AI version 58) and in
games with a turn limit of 200 or more (since AI version 60), but not on maps under 128x128 that are one continent.

Since AI version 57 Builder and Creeper have an opening of their own: more mines sooner and close to the
base, and turrets first as soon as enemies come near. Since AI version 65 their engineers start with two gun turrets at x4 and a
radar and a missile turret at x2, against early rushes.

Since AI version 59 both also race for points: in games with a turn limit or a score limit they
build the eco-spheres they need as soon as a rival is heading for more points.

Since AI version 61 Builder, and since 62 the Creeper, has the range race: while it knows an enemy weapon that reaches about as far as
its own, half of the upgrade gold and all research go into the range of missile launchers, missile turrets and anti-air turrets.

Since AI version 64 Builder also wants 12 missile launchers once it knows an enemy tower: until it has them, half of the units its plants
choose are launchers, and some of its extra vehicle plants are heavy ones, which build them.
The Creeper does not do this, it gained nothing clear from it.

With the rule Enable Favorite on (Rules dialog, off by default) a computer player of any strategy can also have one attack unit that gets
most of its gold and research and that it builds more often.

## What all four share

- They play like Defensive: more value on gun, missile and anti-aircraft turrets, dense minefields, more eco-spheres.
- Clan: 7 Knights six times in seven, else Axis Inc. (unless you choose the clan).
- Extra factories are light vehicle plants (Builder: from the fourth on every other one is a heavy one).

## Start units

A loadout that you choose for the team replaces this.

| | Vanguard, Apex, Sovereign | Builder |
|---|---|---|
| Combat units | scanner, missile launcher, tank, minelayer | none (one scout) |
| Builders | two engineers and a constructor, then more of both with the gold left | two constructors with 40 material, four engineers with 25, then more engineers |
| Surveyor | one, in games of 200 turns or more and in elimination and score games | one, always |
| Gold for upgrades at the start | a quarter to a half | up to three quarters |

With Axis Inc. the first three start without the two engineers and the constructor, Builder without the two
constructors. In games under 200 turns the first
three buy a scout and tanks with the gold left instead of builders.

## Economy values

Only the values that differ from Balanced. Some change at fixed turns: the phases of the preset.

| Value | Balanced | Vanguard | Apex, Sovereign | Builder |
|---|---|---|---|---|
| Minimum mines | 0 | 0 | 0 | 1 |
| Mines per factory | Off | 1 to turn 35, then Off | Off | 2, from turn 61 on 3 |
| Factory spare | Off | Off | Off | Off to turn 35, then 6 |
| Build speed | Original | By need to turn 75, then Original | Commander | Original, By need in turns 36-60 |
| Material priority | Off | Off | Commander | On |
| Mines per builder | Off | Off | Commander | Off |
| Defense depth | 1 | 1 | Commander | 1 |
| Coordinated surveyors | Off | Off | Off | On |
| Surplus fuel | 0 | 1 | 1 | 0 |
| Stockpile weight | 100% | 10% | 10% | 100% |
| Mine cover (a turret at every mine first) | Off | On | Commander | Off |
| Artillery turrets | Off | On | On | Off |
| Radar cover | Off | Off | Off | On |
| Give up repairs | Off | 2 | 2 | Off |
| Attack margin (strength needed to attack) | Off | 150 | 150 | 125 |
| Attack gathering | Off | 100 | 100 | Off |
| Eco-spheres early | Off | On from turn 76 | Commander | Off |

In elimination games there are no victory points to win, so the eco-sphere values stay off for all four.

The values are explained in [the manual](MANUAL.md#ai-economy).

## Research and gold upgrades

| Topic | Balanced | Vanguard | Apex, Sovereign | Builder |
|---|---|---|---|---|
| Attack | 100 | **225** | Commander | 100 |
| Shots | 100 | 100 | Commander | **125** |
| Range | 100 | 100 | Commander | **250** |
| Scan | 100 | **275** | Commander | 100 |
| Armor, Hits | 100 | 100 | Commander | 100 |
| Cost | Off | **25** | Commander | Off |
| Speed | 100 | 100 | 100 | 100 |

Gold upgrades: the first three start with the range and attack of the missile turret. Builder starts with the scan of
the radar, then range and attack of the missile and gun turrets, then the speed of its constructors, engineers and
surveyors.

## The Commander (Apex and Sovereign)

A small trained network. Every 5 turns it looks at the state of the game and sets, until the next time:

- economy: Build speed, Mines per builder, Defense depth, Mine cover, Material priority, Eco-spheres early and
  Eco-sphere cover (the last two only outside elimination games);
- production: how much it wants heavy and light land units, aircraft, ships and counter units (33% to 300%);
- research: three weights, for attack and shots, range and scan, and armor, hits and cost (50 to 200).

What it sets replaces the value of the preset, and the phases do not apply: the values above for attack and scan
research, Mine cover and the turn 35 and 75 changes count only for Vanguard. The two networks come from the same
training run: Apex is the last one (generation 40), Sovereign an earlier one (generation 23). Because it is a network,
there is no written rule for what it chooses. One setting, Eco-sphere cover, may explain much of the gain of Apex; that
was never tested.

## Material that piles up (Builder)

Builder looks 10 turns ahead. When its mines at full capacity would pile up more raw material than its buildings use, it
already plans more factories and orders more constructors and engineers, instead of waiting until the material is stored. The
other presets only react to stored material. (Since AI version 52.)

## Counter-building (Builder)

Builder counts every armed enemy unit it has seen twice when it decides what to build, so its army answers the enemy's
more strongly. In test games this is off unless the spec sets the switch `counter_build` to 1.

## Results

Plan 8 (AI version 32), one team against three Auto teams, 150 turns: share of victory points / share of assets / wins.
1.00 is an average team, 25% an even share of wins.

| Preset | Continent, standard | rich | poor | Islands, standard | rich | poor |
|---|---|---|---|---|---|---|
| Vanguard | 1.17 / 0.96 / 34% | 1.01 / 0.87 / 34% | 1.10 / 0.95 / 33% | 0.95 / 1.04 / 20% | 1.08 / 1.03 / 30% | 1.08 / 1.06 / 24% |
| Apex | 1.13 / 0.80 / 39% | 1.05 / 0.72 / 36% | 1.13 / 0.94 / 34% | 1.03 / 0.92 / 28% | 1.13 / 0.93 / 34% | 1.10 / 0.99 / 25% |
| Sovereign | 0.90 / 0.91 / 25% | 0.88 / 0.93 / 27% | 0.52 / 0.93 / 8% | 0.75 / 0.99 / 11% | 0.92 / 1.02 / 21% | 0.60 / 1.04 / 10% |
| Builder | below 0.75 points nearly everywhere | | | | | |

Plan 228 (AI version 28), one team against three Balanced teams, elimination, 144x144 maps, rich, 250 turns, all with
Axis Inc. and the Engineers Full start (48 games each):

| Preset | Assets (1.00 = average) | Highest assets | Mines at the end |
|---|---|---|---|
| Builder | 1.58 | 60% | 59 |
| Vanguard | 1.02 | 33% | 14 |
| Balanced | 0.90 | 18% | 12 |

Apex and Sovereign were not in that plan. Builder played it without counter-building. These are older AI versions; Test
Plan 23 plays Builder, Vanguard and Apex again.

## In the code

- `src/aicommander.cpp`: `AiCommander_GetStrategyProfile` (economy, research, phases, Commander).
- `src/aiplayer.cpp`: `RollTeamMissionSupplies` (start units), `SelectTeamClan`, the gold upgrades and counter-building.
- `src/aiautostrategy.cpp`: how often Auto picks each strategy on each kind of map.
- In a test spec `"profile": "vanguard"` plays the full preset; `"strategy": 12` alone plays it without its settings.
