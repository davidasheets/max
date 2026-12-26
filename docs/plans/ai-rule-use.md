# Computer players use the rule changes (item 366)

David, 2026-12-26: the computer players should be able to use the rule changes and abilities that this branch added.
Every one of them that the AI could use gets a second switch beside it, "AI too", which says whether the computer
players use it.
With the switch on they really use the ability, it is not only allowed.

## How it should work

- The Rules dialog shows a second switch "AI too" on the rows of the first two tables below. It is dimmed while the rule
  itself is off, and off in a new setup until a test plan shows that the AI does not get worse with it.
- The switch is a rule of the game: saved with the game, off with Original game, part of the network rules.
- Rules that hold for every team by nature (third table) get a switch only where leaving the AI out makes sense.
- One ability at a time, each with a test switch, a trial and its own arm in a test plan.

## A. New for the computer players

| Order | Rule | What the AI would do with it | What it needs | Size | Guess of the gain |
|---|---|---|---|---|---|
| 1 | Auto supply + Supply busy builders | trucks bring material to builders at work, so they can build at x2 and x4 without going back | `BuilderSupply` holds for every team, but no AI truck does it; `taskautosupply` is for human players only | M | high |
| 2 | Auto transfer (with constructor series and building sets) | builders beside a storage take what the next item costs and go on | `AutoTransfer_IsEnabledFor` leaves computer players out | S-M | medium |
| 3 | Small mining station | mines on single rich squares and in gaps where no 2x2 mine fits | `Builder_IsSmallMineAllowed` leaves computer players out; the site search and the mine count know 2x2 mines only | M | medium |
| 4 | Turrets target buildings, Units target buildings | what has shots left at the end of the turn fires at buildings in range | `SentryFire_IsHuman`; the AI must keep shots for reaction fire where enemies are near | S-M | medium |
| 5 | Auto repair, Auto upgrade, Service busy builders | repair units look for damaged and outdated units by themselves instead of waiting for a call | the AI has its own repair tasks; compare both, one must win | M | medium |
| 6 | Constructor roads, platforms and bridges | constructors lay 2x2 blocks to join complexes and to cross water | the AI lays few roads; platforms and bridges matter on island maps | M | low, medium on islands |
| 7 | Pick up builders | an air or sea transport takes a builder out of the building it finished | the AI's transport tasks | M | low, islands only |
| 8 | Auto bulldozers | bulldozers clear debris in sight and bring the material home | the AI has its own rubble tasks; compare | S | low |
| 9 | Auto scouting | idle scouts look at what was not seen for the longest time | the AI has its own scouting; compare. No more early rushes (David) | S | low |
| 10 | Surveyor coverage | surveyors drive straight lanes | the AI has Coordinated surveyors; compare | S | low |
| 11 | Auto units attack history | builders, surveyors and trucks keep out of places where they were attacked lately | the AI keeps no history | S-M | low to medium |
| 12 | Factories keep progress | a factory that changes its plan and comes back does not start the unit over | only the build menu does it | S | low |

## B. Already used by the computer players, without a switch of their own

| Rule | Today |
|---|---|
| Repair units upgrade | with the rule on, AI units go to a repair unit near them for upgrades and it fetches material. The rule is off by default |
| Coordinated surveyors | the AI has its own value for it (AI economy) |

## C. Hold for every team by nature

Use spare mining, Hit units on large sites, Line builders wait. A switch to leave the AI out would only be a handicap
for it.

## D. Nothing for the computer players

Turrets can abort attack, Building attack button, Auto transfer button (buttons for a person), Turrets back on sentry,
Auto units avoid fire and Auto abandon action (the AI weighs danger itself), the elimination, safety and recording rows.
