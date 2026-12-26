# A favorite attack unit (item 367)

David, 2026-12-26: with some probability a computer player picks a favorite attack unit, puts most of its gold and research
into that unit's upgrades and builds more of them. Good choices are the missile launcher, the scout, the tank, the bomber
(Ground Attack Plane) and maybe the assault gun. It is a rule of the Rules dialog, off by default, where the player also
chooses which of the five can be picked.

## Why

In 24 recorded games of 200 turns Builder spent about 450, 2,200 and 5,000 gold on upgrades by turn 100, 150 and 200, spread
over 17 unit types. The type with the most upgrades got a quarter of it. One type that gets most of the gold is clearly
better than an enemy of the same turn, and every opponent plays a little differently.

## The rule

| Setting (`OPTIONS`) | Default | Row on the page Favorite Units |
|---|---|---|
| `ai_favorite` | 0 | Enable Favorite |
| `ai_favorite_chance` | 50 | Chance (%), 1 to 100 |
| `ai_favorite_gold` | 60 | Gold share (%), 1 to 100: the most of its upgrade gold that goes into the favorite |
| `ai_favorite_by_strategy` | 0 | Based on strategy |
| `ai_favorite_tank`, `_launcher`, `_assault_gun`, `_bomber`, `_scout` | 1 | the five units |

- Each computer player rolls at its first turn with the rule on. The start units are bought before, as without a favorite.
- The weights are tank 30, missile launcher 25, and 15 each for assault gun, plane and scout. On maps of islands only the
  plane can be picked.
- Based on strategy: Air and Sea name the plane, Missiles the launcher, Tank horde the tank, Scout horde and Fast attack
  the scout. All other strategies roll, among them the five that Auto and Evolved Auto play most, and so does a strategy
  whose unit cannot be picked. By strategy and not by clan, since the evolved strategies play 7 Knights six times in
  seven and nearly every team would get the same unit.
- Kept in the save files (`ai_favorite`). Off in campaign, scenario and network games, with Original game and in older saves; it can be
  switched on in a running custom game. When a unit is taken from the list, the teams that had it roll another one.
- It goes on top of any strategy, and only computer players have it. The game log says which team has which unit.

## What a team with a favorite does

| What | How |
|---|---|
| Gold | up to 60% of all upgrade gold (the row Gold share) goes into the favorite, the rest is spent as before. The next value is the one that gives the most for its price: attack, shots, armor and hits by the fights with a tank, a scout, a gun turret and a missile turret that get better with the turns; range counts twice for launchers and one and a half times for assault guns |
| Range race | gets a quarter of the gold instead of half, and leaves the launcher out when it is the favorite |
| Research | the three topics that help the favorite most have three times the weight, range too while the range race is on (instead of range alone) |
| Building | where a plant or a task chooses among units, the favorite counts three times, and at least as much as all others together, while less than half of the value of the army are favorites |
| Plants | one more plant of its kind for every two extra plants, unless the strategy builds that kind anyway |
| Refits | units of the favorite go for their upgrade at once, though the next one is always being saved for |

Code: `src/favoriterules.{hpp,cpp}` (rules, tested in `test/favoriterules.cpp`), `src/aifavorite.{hpp,cpp}` (rule, rolls, save),
`AiPlayer::ChooseFavoriteUpgrade()`, `AiPlayer::AddFavoriteWeight()`, `TaskManageBuildings::GetFavoritePlant()`.

For test games: the switch `favorite` for a team goes over the rule (`1` tank, `2` launcher, `3` assault gun, `4` plane, `5` scout,
`6` one of them by the roll, `0` none), or `"rules": {"ai_favorite": 1}` for the whole game. The metrics have `favorite`,
`favorite_gold` and `favorite_units`.

## Trial (2026-12-26)

40 games on the 144x144 maps, two of four Builder teams with a favorite, compared with the same seats of the same games
without one, at turn 180 (16 seats for each unit; the error is that of 8 games):

| Favorite | Units of the type | Gold in it | Share of all assets, points | Kills (value) | Losses (value) | Towers destroyed |
|---|---|---|---|---|---|---|
| Tank | 38 | 1,821 of 3,467 | -4.8 (error 2.3) | 1,436 -> 1,244 | 1,260 -> 1,418 | 5 -> 3 |
| Missile launcher | 22 | 2,001 of 3,828 | +4.1 (3.3) | 1,416 -> 1,771 | 1,591 -> 1,506 | 6 -> 12 |
| Assault gun | 23 | 1,917 of 3,683 | -2.4 (4.0) | 1,436 -> 1,131 | 1,260 -> 1,416 | 5 -> 4 |
| Plane | 12 | 2,008 of 3,801 | +2.1 (4.8) | 1,416 -> 2,001 | 1,591 -> 1,994 | 6 -> 10 |
| Scout | 75 | 2,321 of 4,254 | -2.9 (1.7) | 1,436 -> 1,724 | 1,260 -> 1,727 | 5 -> 8 |

- The favorite does what it should: about half of the gold and a large part of the army are of one type.
- Launcher and plane look a little better than no favorite, tank, scout and assault gun a little worse. With 8 games each
  this is a hint only; only the tank is more than two errors away from zero.
- With the rule off 16 games of 200 turns are the same turn by turn as before, so `AI_VERSION` stays 62.
- 16 games saved at turn 70 and loaded have the same state and the same favorites.

## Test Plan 40

`tools/aitest/run_plan.sh tools/aitest/specs/plan40`

768 games, 200 turns, elimination, the eight 144x144 maps, a quarter each of standard and rich resources with 150 and 250
gold, new seeds (1120 to 1123). Builder without a favorite and with each of the five units, in the same seat against three
Builders, 128 games for each. Rules, set beforehand:

1. A unit that is clearly worse than Builder without a favorite (rel with a `z` of -2 or less) is only picked when the player
   chooses it: its default becomes No. When rel is below 0.85 of Builder's as well, its way of play is looked at first.
2. The weights stay as they are for all others.
3. The rule stays off by default. Whether new games start with it on is David's choice, not the plan's.
