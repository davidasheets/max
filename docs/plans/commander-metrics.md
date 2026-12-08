# Metrics for test games and for Commander training (after item 121)

David 2026-12-08: add the builder-loss metric of item 121, list other metrics that could help, and look at the inputs
and outputs of Commander training runs (item 170) that would make training over many runs work better.

## 1. Added: where and how builders die

New fields of every metrics line (cumulative, like `builders_lost`; counted in `Autoplay_CountBuilderLoss`):

| field | counts the builders lost ... |
|---|---|
| `builders_lost_far` | more than 10 squares from the nearest building of the team (connectors, ground cover, mines and the builder's own site not counted) |
| `builders_lost_working` | while building (order Build) |
| `builders_lost_seen` | to an attacker the team saw before the shot (fire it knew of) |
| `builders_lost_to_turrets` | to a stationary attacker |
| `builders_lost_to_air` | to an aircraft |
| `builders_lost_constructors` | that were constructors |
| `builders_lost_distance_sum` | sum of the distances to the nearest building in squares (99 at most); / `builders_lost` = mean |

The game plays exactly as before (g013: every other value identical over 1 081 rows). First look, g013 at turn 300:
team 0 lost 81 builders, 18 far from its buildings, 42 to attackers it had seen, 4 while building, 6 to aircraft, none
to turrets, mean distance 7 squares; team 3 lost 35, 13 far, 15 seen, 7 to turrets, mean 25 squares. So in this game
most builders die near the base to enemies the team already knew of, not on lone raids far out. A few hundred games
(any spec) will show whether that holds; then the builder-safety change can be aimed (avoid known fire near the base
versus escorts far out).

## 2. Why the Commander training found nothing (cmd_elim144_axis)

- **The fitness measured the base arm, not the Commander.** Every generation the center policy scored +4 to +8 against
  the Balanced yardstick (history.csv), but the confirmation run shows the same base arm without any Commander
  (`none`) scores 13.75 ± 0.94, the best of all arms; the trained policies are 0.3 to 2.3 below it. The training was
  climbing on a fixed advantage of the evolved economy over Balanced, and the policy's own contribution is a small
  difference inside a large, noisy number.
- **The signal per generation is mostly noise.** In the confirmation (16 mirrored worlds) the paired difference of a
  policy against `none` has a standard error of about 0.5, so about 2 per world. With 4 worlds per policy in training,
  a perturbation's score is known to about ±1, while the effects being looked for are a few tenths. The rank-based
  gradient of 8 antithetic pairs then points in a mostly random direction, and "best" (gen 6) was a lucky
  generation, picked by one noisy center score.
- **No record of what the policy did.** The games keep only the end result; nobody can tell which of the 16 outputs
  changed anything, whether inputs sit at their clamp, or whether the policy behaves differently by map or phase.

## 3. Outputs to record from each game (game side)

Ordered by value for training; all off unless the spec or the training script asks for them, except the cheap counters.

1. **Commander trace** (one record each time a team's policy runs, every `interval` turns): turn, the 32 inputs, the
   16 raw outputs and the decoded directives. Uses:
   - check the inputs: which are always 0, which sit at the ±2 clamp, which never change (dead inputs);
   - see which outputs saturate at ±1 or never cross a bucket boundary (dead outputs);
   - the trajectories of every training game (28 000+ team-games so far, none recorded) become a data set: offline
     analysis of which directives go with better outcomes in which situations, and a behaviour-cloning or
     advantage-weighted warm start instead of starting from zero each time.
2. **Directive hit counters** (per team and directive): how often the AI read each override and how often the
   Commander's value differed from the base value (like `switch_uses`). Plan 1 found that `builders` never binds
   (teams always have more builders than the floor), and in elimination games the eco-sphere outputs are forced off:
   outputs that change nothing should be removed from the network, which shrinks the search space.
3. **Effect metrics**, to see whether an output changes behaviour at all:
   - units built per class (land heavy, land light, air, sea, counter units): do the five bias outputs move the mix?
   - research spent per topic group (offense, range/scan, defense/cost): do the research outputs move it?
   - builds started at x1 / x2 / x4: does `build_speed` change them?
   - factory turns idle and turns building, per factory type (production use).
4. **Combat by class**: kills and losses split into land / air / sea / turrets, damage taken per turn, the turn of the
   first enemy building seen, attacks started / won / given up (the attack tasks of the AI).
5. **Economy flows** already exist as stocks (`stored_*`, `mined_*`); add the material and fuel wasted (production
   lost to full storage, the counters behind the item 48 markers) and gold spent per kind (upgrades / research).
6. **Builder and mine losses**: done (section 1).

## 4. Inputs the policy could use (Commander features)

The 32 features are all counts and levels of the team itself plus enemy sightings. What is missing:

- **Changes, not only levels**: assets, combat value, kills and losses over the last interval. A level says where the
  team is; the change says whether the current directives work.
- **Income**: material, fuel and gold mined per turn (not stored), and material wasted.
- **Threat**: known enemy combat value (spotted units weighted by cost, not counts) against own combat value; damage
  taken in the last interval (under attack); builders and mines lost in the last interval.
- **Distance**: to the nearest known enemy building and to the nearest known enemy combat unit (front close or far).
- **Production use**: share of factories idle; builders idle already exists.
- **Research and upgrades**: own research levels in the three groups; relative to what the team has seen of enemies
  is not known to the AI, so own levels only.
- **Map**: resource richness of the map (resource settings, or deposits per square surveyed), which the economy
  directives depend on.
- **Memory**: the previous decoded directives (or raw outputs), so the policy can hold a course instead of flipping
  every interval.

Adding inputs changes the parameter count. A policy can grow without losing what it learned: new input weights start
at 0, which leaves its outputs exactly as before, and training goes on from there (`--init-from` would need to pad).

## 5. Training outputs and process (train_commander.py)

1. **Score the Commander, not the base arm**: in each world also play the base arm without Commander (`none`), and
   use the policy's paired difference to `none` in the same world as the fitness, or use `none` as the opponent
   instead of Balanced. This is what the confirmation measures, so training and confirmation agree.
2. **Fewer perturbations, more worlds**: e.g. 4 pairs x 8-12 worlds instead of 8 x 4, or reuse each generation's
   worlds for two generations; the number to watch is the noise of a policy's score against the spread of the scores
   (below).
3. **A fixed validation set**: every K generations (say 5) play the center policy and `none` on the same 16 fixed
   worlds; keep "best" by that, not by one generation's center score; plot it as the learning curve.
4. **Per-world results to CSV** every generation (policy, world, regime, swap, fitness parts): variance between worlds
   versus between policies (signal to noise), per-regime and per-map progress, and outlier worlds.
5. **Diagnostics in history.csv**: gradient norm, step size, parameter norm, the share of rank differences that are
   zero, the center's decoded directives, and the validation score.
6. **Shorter games where they predict the end**: the per-turn lines already give relative assets at turns 150 and
   200; if they predict the turn 250-300 result well (check on the 28 000 existing team-games), score early and play
   more worlds for the same time. Item 195 already made the late turns 3.6x faster.
7. **Rebuild before training**: the binary has to match `ai_version.hpp` (the last confirmation was all rejected for
   AI version 25 against 26); the training script could check the binary's version before the first generation.

## Suggested order

1. Training process: score against `none` (5.1), validation set (5.3), per-world CSV (5.4), version check (5.7). Small
   script changes, and without them more runs repeat the same result.
2. Commander trace and directive hit counters (3.1, 3.2): find and drop dead outputs and inputs.
3. Effect metrics (3.3), then new inputs (section 4) with zero-initialised weights.
4. Builder safety (item 121 follow-up) once a few hundred games show where builders die.
