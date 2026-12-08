# Review of the Commander setup (item 170), 2026-12-08

The runtime (src/aicommander*.cpp, the hooks in aieconomy/airesearch/aiplayer), the shipped strategies (Apex,
Sovereign with embedded version 1 weights; Vanguard, Builder without a commander), autoplay, train_commander.py and
confirm_commander.py, after policy version 2 and AI version 27.

## Bugs

Fixed 2026-12-08 (still AI version 27, not yet used for results): 1 (every computer team's strategy now sets or
clears the profile outside autoplay) and 2 (a version 1 policy keeps the team's values until its first evaluation; in
g013 only turn 1 of one team changed), and 3 (version 1 policies keep the team's mines per factory, factory spare and
points chase: Apex and Sovereign play as trained; g013 with a version 1 policy matches its AI version 26 result except
that turn-1 row).

1. **Commander and phases stay on in the next game of a session.** `AiCommander_ApplyStrategyProfile` sets a
   team's policy and phase configuration only when the team plays an evolved strategy (new game, load, AI settings
   dialog); nothing clears them otherwise outside autoplay (`AiCommander_ClearAll` is only called by autoplay). A team
   that played Apex keeps the Apex policy and the evolved phases in the next game or a loaded save even with another
   strategy, until the program restarts.
2. **Version 1 directives are all zero until the first evaluation.** A version 1 policy (Apex, Sovereign) answers
   every economy value with its directives from the moment it is set, but they are only computed at the team's next
   turn start. After loading a save, the rest of that turn runs with mines per factory 0, build speed 0 (By strategy),
   defense depth 0, mine cover and material priority off. Fix: the team's own values until the first evaluation
   (version 2 has no such gap: its default adjustments are neutral).
3. **AI version 27 changed Apex and Sovereign.** Their weights were trained when outputs 0 and 1 and the points chase
   did nothing. Now they act: Apex/Sovereign play differently from what was measured. Two options:
   - keep them as trained: for version 1 policies, return the team's own value for mines per factory, factory spare
     and the points chase (exactly the old behaviour; the phase fix still applies to Vanguard and Builder);
   - or re-confirm them at version 27 and retrain if they lost strength.
   The first is safe and quick; recommended.
4. **Vanguard and Builder changed too** (version 27): their phase values for mines per factory and factory spare now
   act (Builder late game mines per factory 3, the evolved early mines per factory 1, mid factory spare 0). Their
   win rates were measured without that; re-confirm (the Builder 59% of the elim144 evolution) before relying on them.
5. **Autoplay cannot test the shipped strategies as shipped.** The profile is skipped when autoplay is on, so a spec
   with strategy Apex plays the Apex strategy number without the Apex policy and evolved settings. Spec key proposal:
   `"profile": "apex"` (or vanguard, sovereign, builder) applies the profile the game applies.

## What the data says

6. **The only measured gain of a commander may come from one setting.** In cmd_v25_g15_confirm (150-turn points
   games, 192 team-games each): Apex (g15 latest) won 45.8% with relative points 1.41, its base without commander
   (Vanguard's settings, g15_c06) 32.3% and 1.18, Sovereign (g15 best) 14.1%, Balanced 7.8%. A version 1 output near 0
   turns eco-sphere cover on (and the points chase, which only acts since AI version 27), which the base arm lacks.
   Test the base arm with eco-sphere cover on and no commander: if it matches Apex, the network adds little over one
   setting.
7. **In elimination training, several inputs and outputs are dead**: the eco-sphere output is forced off; inputs 1
   (elimination flag), 2 (map size), 4 (team count), 24 and 25 (points) and 49 (resources) never change in elim144
   runs. Harmless for ES, but they cost parameters; dropping them from the network is a later option.
8. **The elim144 Commander run found nothing** (commander-metrics.md section 2): fitness against Balanced measured the
   base arm, and about 2 per world of noise against effects of a few tenths. Addressed by the 2026-12-08 training
   changes (opponent without commander, more worlds, validation).

## Training method

9. **Adam on a noisy ES gradient is a random walk.** Adam scales every parameter's step to about the learning rate
   whatever the gradient's size, so with mostly noise every parameter still moves 0.03 a generation. Watch `step_norm`
   and `theta_norm` in diagnostics.csv; if the validation does not improve while the norm grows, use a smaller
   learning rate (0.01) or plain gradient ascent on the normalised gradient.
10. **Discrete outputs start in their dead zone.** Version 2 starts at zero; a step output needs |output| > 0.25 to
    move by one step, the on/off outputs > 0.5, build speed > 0.2. With sigma 0.08 most perturbations do not cross
    them, so at first only the continuous outputs (unit weights, research) get a gradient. The `neutral` share of each
    output in trace_summary.json shows it; if the discrete ones stay neutral for 10+ generations, raise sigma (0.15)
    or scale those outputs up before decoding.
11. **The fitness game and the validation game differ**: training is now against the base arm without commander (2
   against 2), validation and confirmation against Balanced. A policy that beats its own base arm need not beat
   Balanced by more; validation measures the real target and picks best_policy.json.
12. **Cheaper, less noisy fitness**: the relative assets at turns 150-200 may predict the 250-300 result well; check on
    the 28 000 existing Commander team-games before using an earlier turn or an average over turns.
13. **Cost per generation**: 9 policies x 8 worlds x 2 = 144 games, about 1.5 hours with 10 jobs on elim144 300-turn
    games at the speed of item 195; validation adds 24 games every 5 generations (the no-commander games once).

## Outputs that could be added

14. Research speed is never steered (the three groups cover attack/shots, range/scan, armor/hits/cost); attack gather,
    eco-sphere ratio, radar cover and repair give-up are not outputs; turret mix (gun / AA / missile / artillery) is not
    steered. Add only after the trace summaries show which current outputs matter.

## Recommended now

Fix 1, 2 and 3 (keep Apex/Sovereign as trained), add 5 (`profile` spec key), then re-confirm Builder and Vanguard at
version 27 (4) and run the test of 6. Items 9-12 are things to watch in the first version 2 run.
