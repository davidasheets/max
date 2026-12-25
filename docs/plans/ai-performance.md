# AI turn speed: what to measure, where the time goes, what to speed up (item 199, before 195)

David 2026-12-07, written 2026-12-08. Late in large games a computer turn takes 10 to 40 seconds and more, and
test runs spend most of their time there. This plan sets the measurement, gives the baseline and the hot spots
found so far, and ranks the speedups for item 195.

## 1. What to measure

- **Wall time per turn** of each team (the `turn_ms` of the autoplay jsonl) against the turn and the number of units.
  It is already in every test game, so the existing training runs are the baseline (section 3).
- **Fixed games** for before/after comparisons, run with the same binary type (RelWithDebInfo or Release, never
  Debug or ASAN):
  - the elim144 late game, turns 200-300: `g013_p01_pos_w00_p0` of gen 13 (it also hung before item 212), plus one
    more elim144 game with a different map;
  - a 4-team normal map game of 300 turns (any plan 7 spec), for the mid game and the smaller maps.
- **Where the time goes**, by subsystem (section 2): AI reactions and reminders, end-turn checks, path searches
  (job preparation, AccessMap and its parts, search), threat maps, TransporterMap, TaskManageBuildings site searches,
  TaskKillUnit, TerrainDistanceField, and the per-tick unit order loop of units_manager.
- **Identical results**: every speedup has to leave the games unchanged (section 4).

## 2. How to measure

### Sampling (now, no code change)

`gdb` stack samples of the running game (Linux, RelWithDebInfo build): attach every second, take the backtrace of
the main thread, detach; 150-350 samples over 15-30 turns are enough to rank the top 20 functions by inclusive
share. Script used here: `sample.sh PID N OUT` (one `;`-separated stack per line, read by a small counting script).
`perf record -g` gives the same with less effort where it is available (not in the cloud container). Sampling has no
cost in the game, needs no build switch and counts nested functions correctly (inclusive = in the stack,
exclusive = top of the stack).

### A permanent profiler (for David's machines and Windows)

The first try (prof195, 2026-12-07, kept in `Claude outputs/prof195/`) timed 27 slots with an RAII scope. It was
undone for three faults, which the permanent version fixes:

| fault of prof195 | permanent version |
|---|---|
| one shared file, overwritten by parallel games | one file per game in the game's own home folder: `profile_<seed>.txt` (autoplay) or next to the save (real games) |
| nothing written when the game timed out | written every N turns (setting, default 10) and at the end; a timed-out game keeps the last complete block |
| nested slots counted twice | a stack of open slots: each slot adds its time to its inclusive total and subtracts it from the parent's exclusive time, so the exclusive times add up to the measured total |

Further rules:
- Off by default: the autoplay spec key `"profile": true` or the setting `ai_profile`. When off, a scope is one
  test of a global bool (no clock read, no stack push); the cost of the build switch is not needed.
- Tiny functions called thousands of times a tick (`ConstructorBlocks_GetWaitingBuilder`, `Access_IsAccessible`,
  `UnitsManager_IsEngaged`, `UnitInfo::GetOrder`) get only a call counter; their time is the caller's slot. A clock
  read costs about 20 ns, more than these functions.
- Per slot: calls, inclusive ms, exclusive ms, max ms in one turn; per block: turns, total turn ms, units at the
  start and end; per team.
- Slots: the ones of prof195 (`prof195_temp.hpp` lists them) plus `UnitsManager_ProcessUnitOrders`,
  `TaskClearZone::ExamineZones`, `RemindMoveFinished::Execute` and `AccessMap::ProcessGroundCover`, which the
  samples below show as large.
- A tools/aitest script sums the files of a results folder by slot and turn band.

Sampling is enough for item 195 itself; the profiler is for David's own runs and for checking the result on Windows.
It is worth adding with 195 or after it, not before.

## 3. Baseline and hot spots

### Turn time against turn and unit count

From the 135 games of evolution gen 12 (elim144, Release, David's machine), median `turn_ms` of a team's turn:

| turn band | median turn ms |
|---|---|
| 0-99 | 39 |
| 100-199 | 413 |
| 200-249 | 2 800 |
| 250-274 | 8 732 |
| 275-300 | 17 038 (p90 42 s, max 188 s) |

| units of the team | median turn ms |
|---|---|
| 0-200 | 66 |
| 600-800 | 2 000 |
| 1 200-1 500 | 9 000 |
| 1 500-2 000 | 17 000 |
| 2 000+ | 34 000 |

The time grows much faster than the unit count (about the square of it): per-unit work that walks all units, or
all units of a square neighbourhood repeatedly, inside per-unit loops.

The safety limits rarely act: 32 turns ended by the round limit (`AiPlayer_EndTurnRoundsMax`, 40 rounds, only in
turn-based, end-turn and demo games) and 1 unit by the offer limit (`TASK_OFFERS_PER_TURN`) in all 135 games
(`round_limit_turns`, `offer_limit_units` of the jsonl).

Fixed baseline for 195: `g013_p01_pos_w00_p0` (gen 13, turns 0-300) played with the RelWithDebInfo binary of
a705396e in the cloud container: 1 050 s wall time. Its jsonl is the reference for identical results (section 4) and
its time the reference for speed. Sum of the teams' `turn_ms` by turn band:

| turns | baseline s |
|---|---|
| 0-49 | 6 |
| 50-99 | 19 |
| 100-149 | 63 |
| 150-199 | 161 |
| 200-249 | 958 |
| 250-300 | 1 928 |

### Hot spots (350 samples, g013, turns 222-266, RelWithDebInfo)

Inclusive share of the main thread (a function and everything it calls):

| share | function | notes |
|---|---|---|
| 42% | `Ai_CheckReactions` → `TaskManager::ExecuteReminders` | the AI's own work |
| 21% | `RemindMoveFinished::Execute` | half of it `TaskClearZone::Execute` |
| 35% | `UnitsManager_ProcessOrders` / `ProcessUnitOrders` | the per-tick loop over every unit; 15% is `UnitInfo::GetOrder` alone (exclusive), i.e. memory reads of thousands of units |
| 16% | `PathsManager::DispatchJobs` / `PrepareAndDispatchJob` | building the access map for a path job |
| 15% | `AccessMap::Init` | 9% `ProcessGroundCover` (8% `UnitInfo::IsVisibleToTeam` over every road/platform/bridge), 3% each mobile and stationary units |
| 14% | `TaskClearZone::EndTurn` / `ExamineZones` | over half of it in `ConstructorBlocks_GetWaitingBuilder` |
| 8% | `ConstructorBlocks_GetWaitingBuilder` | item 183/197 code, called from `Access_GetTeamUnit` / `Access_IsAccessible`; looks up 1 + 9 hash squares on every square with a road, bridge or platform |
| 7% | `UnitsManager_IsEngagedByInfiltrator` | walks all mobile units for an infiltrator, on every move step of every unit (`UnitInfo::Move`, `ExecuteMove`) |
| 6% | `TransporterMap::Search` | mostly its own `AccessMap::Init` |
| 5% | `TaskObtainUnits::EndTurn` | |
| 3% | `TaskManager::IsUnitNeeded`, `TaskTransport_IsClaimedByOther`, `AiPlayer::GetThreatMap` | |

Path searches themselves (`PathSearchContext::RunSearch`) are only 3%; the time is in preparing the maps, not in
the search.

## 4. Candidate speedups, ranked by gain and risk

Every one must keep the games identical: same jsonl values for every turn and team (all but `wall_ms`, `turn_ms`)
on the g013 baseline and at least 12 games of a normal test spec (`same_result.py`-style comparison of before and
after, `cmp.py` for single games). Then `AI_VERSION` stays. Autoplay counts the AI's thinking in checks per tick
(`TickTimer_HaveTimeToThink`, 2 000 a tick), not in milliseconds, so faster code that makes the same calls and the
same checks plays exactly the same game, only sooner.

| # | speedup | gain (share of late-game time) | risk |
|---|---|---|---|
| 1 | `ConstructorBlocks_GetWaitingBuilder`: return at once when no constructor waits in a block (a count kept where the constructor enters and leaves the wait, or a per-tick list of waiting constructors); computer teams never build blocks | ~8% | low |
| 2 | `UnitsManager_IsEngagedByInfiltrator`: look only at infiltrators (a list of the COMMANDO units kept by the units manager, or the squares next to the unit, where an infiltrator has to stand) instead of all mobile units | ~7% | low |
| 3 | `AccessMap::ProcessGroundCover`: the ground cover part of the access map only changes when ground cover is built, destroyed or seen; cache it per team and map epoch (the 195 idea for AccessMap / TransporterMap) | ~9% (+ part of 6% TransporterMap) | medium: the cache key has to cover every change |
| 4 | `UnitsManager_ProcessUnitOrders`: skip the long lists of units that stay idle (roads, buildings at rest) without touching each unit, e.g. a per-unit "active" mark set by the order changes, or process the ground cover list only when one of them has an order other than idle/await | up to ~15% | medium: every order change has to set the mark |
| 5 | `TaskClearZone::ExamineZones` and `RemindMoveFinished` → `TaskClearZone::Execute`: after 1, look again; avoid re-examining unchanged zones | ~5-10% | medium |
| 6 | `TaskObtainUnits::EndTurn`, `TaskManager::IsUnitNeeded`, `TaskTransport_IsClaimedByOther`: per-turn indexes instead of walks of all tasks | ~5% | medium |
| 7 | The other 195 ideas: early-out of path/target searches for units with speed 0 or no shots, `TerrainDistanceField` check in `TaskUpdateTerrain::BeginTurn`, pruning take-and-give-back task churn | small in these samples | 1-2 low, 3 changes behaviour (new `AI_VERSION`) |

Items 1 and 2 are new code of this fork (items 183/197 and the infiltrator hold) and the cheapest to fix. Item 7's
churn pruning changes what the AI does, so it is a behaviour change, measured like any other AI change.

### Done in 195, first step (2026-12-08)

Speedups 1 and 2, and a third one the second sampling found (`TaskTransport_IsClaimedByOther`: 6% of the time; it
walked all tasks of the game for every unit a transport looked at, now the moves claimed by the other transports are
gathered once per search):

| game | before | after | results |
|---|---|---|---|
| g013, 300 turns | 1 050 s | 510-570 s | identical (1 081 rows) |
| g013 turns 200-249 (sum of `turn_ms`) | 958 s | 360 s | |
| g013 turns 250-300 (sum of `turn_ms`) | 1 928 s | 931 s | |
| 4 more games (3 elim144 maps, LARGE_GREEN; 230 turns; with and without commander) | | | identical |

The gain was much larger than the sampled share (about 15%): `gdb` stops the game at system calls and between
ticks more often than inside tight loops, so it under-counts them. Treat the shares as a ranking, not as a forecast.

After the first step (300 samples, turns 220-280) the top is:
- `UnitsManager_ProcessUnitOrders` 30% (`UnitInfo::GetOrder` 20% exclusive: the first read of each unit's memory, every
  tick, for every unit of every team);
- `AccessMap::Init` 15% (ground cover 10%, stationary units 3%);
- `TaskClearZone::ExamineZones` 12% (hash look-ups of `Access_GetTeamUnit`);
- `AiAttack_FollowAttacker` / `TaskAttackReserve::ChaseAttacker` 6% (a walk of all mobile units for every reserve unit);
- `TaskObtainUnits::EndTurn` 7%.

The per-tick walk of every unit is the quadratic part: autoplay gives each tick a fixed number of checks, so the ticks
of a turn grow with the AI's work, and each tick walks every unit. The next steps are 4 (an "active" mark so the walk
skips units at rest without reading them) and 3 (cached ground cover of the access map), both medium risk.

### Step 2 (2026-12-08)

- **Ground cover of the access map** (speedup 3): the ground cover units each team knows of are kept per team, in
  list order, while the ground cover list (a new version counter of `SmartList`, changed by every insertion, removal
  and reordering) and the team's sight of ground cover (`UnitInfo_GetCoverSightEpoch`, changed by every change of
  `visible_to_team` / `spotted_by_team` of a ground cover unit) stay the same. `MAX_VERIFY_CACHES=1` checks every use
  against a fresh walk (used on all the games below, no difference). `AccessMap::Init` fell from 15% to 7%.
- **The per-tick unit walk** (speedup 4, without marks on every order change): `SmartList::ForEachUnlessSkipped`
  keeps the nodes and units of each of the five unit lists in a vector while the list's version is unchanged, reads
  the units from it with the next ones fetched ahead (`__builtin_prefetch`), and takes no reference count for units
  that rest. When a processed unit changes the list, the rest is walked from that unit's node exactly as the old
  iterator loop walks it.
- **`TaskClearZone::ExamineZones`**: `IsNewSite` (a walk of two lists for every square of every zone) is a set of the
  sites put in them by the same examination.

| game | step 1 | step 2 | results |
|---|---|---|---|
| g013, 300 turns | 510-570 s | 340 s | identical |
| g013 turns 200-249 (sum of `turn_ms`) | 360 s | 260 s | |
| g013 turns 250-300 (sum of `turn_ms`) | 931 s | 576 s | |
| 4 games of 230 turns (step 1 set) | | | identical |
| 6 helper games (human teams with auto units, 3 simultaneous, 3 turn-based; 100 turns) | | | identical |

Together g013 went from 1 050 s to 340 s (3.1x).

### Step 3 (2026-12-08): the three after step 2

- **Build requests** (`TaskManager::IsUnitNeeded`, `TaskObtainUnits::RequestUnits`): the task manager keeps a list of
  its own for the task types other tasks search for (moves, transports, unit and building orders, attacks, unit
  requests, kill unit tasks, frontal attacks, building managers), each in the order of the task list, kept in
  `AppendTask` / `RemoveTask` / `Clear` like the reaction list. The 20 loops that walked every task of every team for
  one of these types (all of them only read the tasks) walk that list. The unit and request counts walk their lists
  without reference counts (`SmartList::FindRaw`, `ForEachRaw`).
- **Reserve units following an attack** (`AiAttack_FollowAttacker`): the search for the leader walks the unit lists
  without reference counts, and `TaskMove::GetClaimedSites` (half of the function's time: a walk of every task for
  every reserve unit) walks only the moves.
- **Zone clearing**: `MapHash::operator[]` and `Access_GetTeamUnit`, the look-ups of the squares, walk their short lists
  without reference counts (the map hash look-up is one of the most called functions of the game).
- **Destroyed units** (`TaskManager::RemoveDestroyedUnit`, 13% of the last samples): only kill unit tasks, frontal
  attacks and building managers handle the event; when none of them has anything to do for the unit, the walk of
  every task is skipped (it would only call empty handlers).

g013: 340 s to 288-298 s, identical. Identical too on the 10 other games and one more 300-turn elim144 game (with
`MAX_VERIFY_CACHES=1`). In all, 1 050 s to about 290 s (3.6x).

What is left: the per-tick order check is still about a third of the time. It walks about 2 300 ground cover units
per tick that never need anything, and calls `UnitsManager_ProcessOrder` for about 1 400 mobile units per tick that are
mostly waiting (`ORDER_MOVE` / executing). Skipping them needs a mark kept by every change of a unit's order, state,
auto and follow settings (about 50 places), a larger and riskier change than the ones so far.

## 5. Time limits: does faster code let the AI do more?

- **Autoplay (all tests):** no. The thinking per tick is counted in checks, the round and offer limits in rounds
  and offers, so the results are the same at any speed. Faster code only makes test runs shorter, which is the main
  gain: more games per hour for evolution and confirmation runs.
- **Real games:** the AI thinks for `TickTimer_TimeLimit` milliseconds per tick (a share of the frame), then lets
  the screen run. Faster code does more AI work per tick, so a computer turn ends sooner; the AI does the same work
  in fewer ticks. In turn-based and end-turn games the 40-round limit ends a turn that keeps finding new work; it
  acted in 32 turns of all 135 gen 12 games, so it rarely cuts work short. A slower machine therefore makes the
  computer turns longer, not the AI weaker.
- **Hot-seat / network games:** the same as real games; the speedups do not change the order of the AI's decisions,
  so network games stay in step.

## 6. Steps for 195

1. Keep the baseline jsonl and wall time of g013 (RelWithDebInfo). Done.
2. Apply 1 and 2, compare: identical jsonl, wall time of turns 200-300. Done (with the transport claims), about 2x.
3. Sample again; apply 3 and 4 if they are still at the top, each checked the same way. Done (step 2), 3.1x in all.
4. Run 12+ games of a normal spec before and after and compare them with `same_result.py`'s rule.
5. Record the gains in the roadmap; `AI_VERSION` stays 26 when every game is identical.

## 7. Shorter test runs: review of 2026-12-24 (item 312)

Measured beside Test Plan 30 with the release build of AI version 52. **Built 2026-12-24: 1, 2, one pool per plan (3) and the code fixes 5 to 11.** Games of 250 turns on
elim144 maps, 18 at once on 20 cores; a game is one busy thread, so the runs are limited by the processor.

### Where the time goes

| turns | share of a game's time (Plans 29 and 30) |
|---|---|
| 0-149 | 7-14% |
| 150-199 | 20-24% |
| 200-250 | 61-73% |

One sampled late game (`p29_a_vs_builder_elim144_green_1wrl_s1005_rich_150_refit2_p0`, 32 800 samples up to turn 245) has
no single hot spot. The largest functions: `AccessMap::Init` 8%, `MapHash::operator[]` 5% (nearly all for `TaskClearZone`,
12% in all), `UnitsManager_ProcessUnitOrders` 5%, `MAXFloodFill::Fill` 3%. Memory allocation is negligible, so another
allocator (jemalloc, mimalloc) gains nothing.

### Test setup (no change to the game)

| # | change | gain | basis |
|---|---|---|---|
| 1 | Run root on the Linux disk (`AITEST_RUN_ROOT`, about 60 MB) instead of `/mnt/d` | 1-3% | measured: a one-turn game takes 1.2 s instead of 4.4-5.4 s |
| 2 | `run.py`: react at once to a finished game, copy results in a thread of their own | 0.6-1.4% | simulated from the game times |
| 3 | One pool for all specs of a plan | 0.6-3.4%, most for plans of short parts | simulated; playing the longest games first by an estimate gains nothing reliable and was left out |
| 4 | 19 games at once instead of 18 | up to 5% | simulated with a perfect 19th core, not tried; less room for other work on the PC |

`count_game_processes()` looks for processes named `max-port`, but the games run as `max-port.<pid>`: it always found 0, so
the guard against two runs at once did nothing. Put right with 2: a second run waits for the first.

Checked with 40 games of Plan 30 in three specs, stopped after 100 s and started again: all equal to Plan 30's own results;
timeouts, crashes and failed games are reported and played again as before.

### Code (identical games required, section 4)

The share is the time of the function in the sampled game, the most a change can gain.

| # | function | share | idea |
|---|---|---|---|
| 5 | `Access_GetActiveLoader` | 2.9% | walks every aircraft for each ready check; most of the time none has `ORDER_LOAD`: keep a count |
| 6 | `EconomyReport_GetComplexes` in `TaskManager_IsBuilderShort` | 2.3% | walks all buildings once per base only to sort bases by size: count in one walk, and check the number of builders first |
| 7 | `TaskManager::RemoveTask` | 2.3% | searches the task lists for the task: keep its place |
| 8 | `TaskManager::MarkTasksForProcessing` (in `AiPlayer::CheckEndTurn`) | up to 2.0% | walks every task of every team with reference counts: `ForEachRaw` |
| 9 | `UnitsManager_ClearDelayedReactions` | 1.7% | walks every unit; `delayed_reaction` is set in two places (and copied or loaded): skip while none is set |
| 10 | `TaskManager::FindTaskForUnit` | 1.6% | walks every task three times with reference counts |
| 11 | `AutoUnits_IsAuto` | 1.4% | six flags read per resting unit and tick: test computer teams first or keep one combined flag |

Together at most 14%.

**Built, result: 1.9% less processor time in late games** (ten Plan 30 games of 250 turns, each one faster, 0.5 to 3.1%; short games
no clear difference). That is much less than the shares promised: most of the work remains, only its reference counts and
searches went away.

- 5: the raw walk with the order checked first; a count of loading aircraft was not needed.
- 6, 7, 8, 10, 11: as planned. The task list remembers the place of each task (`TaskManager::task_places`).
- 9: **the skip does not work**: some unit had the mark at every one of 20,000 checks in a late game (some carry it
  for good). Only the walk was made cheaper.

Checked with the build before: 24 games of 80 to 250 turns (four strategies, 4 and 8 teams, turn based and simultaneous, human teams
with helpers) all identical, save and load round trips and two duels identical, a debug build game with its assertions, a run with
`MAX_VERIFY_CACHES=1`, and an AddressSanitizer run without a finding.

**Test games that depended on the clock (item 313, done, AI version 54).** The duel `p25_a_duel_g123_s3_still_off` ended in three
different ways with the same build, depending on the load of the PC. Three causes:

- `UnitInfo::BusyWaitOrder()` waits for a builder that an infiltrator disables to stop, at most 10 real seconds. A builder still on
  its finished 2x2 site, or one that another infiltrator had disabled meanwhile, never "stops", so every such wait ran to
  the limit. In a normal game the game stood still for 10 seconds. It now ends at once in both cases.
- The helpers of human teams (auto repair, supply, bulldozer, scout, follow) look for work again after 500 real ms.
- The cache of the squares in enemy fire, by which the helpers steer, is renewed after 250 real ms.

All of them (and the check of the attack history) now read `TickTimer_GetGameTime()`: real time in a normal game, in autoplay the
ticks played at 24 per second. **New waits that decide something in the game must use it, never `SDL_GetTicks()`.**

AI version 55 adds two that a search of the whole code for clock calls found: the 15 seconds a unit on sentry may keep a
turn from ending (`SentryFire_IsPending`), and the 10 ms a rule or victory script may run (`src/scripter.cpp`; a test game has no
limit there). What still reads the real clock is the screen, sound, menus, mouse, network, log texts, measured run times,
the pace of a normal game (tick length, thinking time, turn timer: autoplay counts ticks or checks there) and random
seeds (autoplay sets its own).

Checked: the 280 duels of Test Plan 25 finish and none reaches the limit of a wait; two duels and four helper games are the same alone
and seven times each with 42 games at once; results of games with a human team are not comparable with those before
version 54.

### Tried and not worth it

- **Profile-guided optimisation**: 1.5-3.3% less processor time (4 pairs, 2 maps not used for the training, identical
  games). It needs training games and two full builds for every change of the source. (Autoplay ends with `std::_Exit`, which
  writes no profile: `__gcov_dump()` has to be called first.)
- **`SDL_VIDEODRIVER=dummy`**: less than 0.1 s per game.

### Shorter games: a choice of test design, not a speedup

Plans 28 to 30 (Plan 30 without part c), relative asset value with the same games read at an earlier turn, 12 comparisons of an arm with its
base, 4 of them clear (|z| > 2) at the end:

| read at turn | time spent | clear results found | wrong sign | clear only early | correlation of z with the end |
|---|---|---|---|---|---|
| 150 | 8-14% | 2 of 4 | 0 | 1 | 0.67 |
| 175 | 15-24% | 3 of 4 | 0 | 1 | 0.83 |
| 200 | 29-39% | 4 of 4 | 0 | 1 | 0.94 |
| 225 | 53-63% | 4 of 4 | 0 | 0 | 0.98 |

Games of 200 turns would take about a third of the time, or give about three times the games. The differences are smaller at
turn 200 (Refit2 against Builder +0.048 instead of +0.075), elimination was not compared, and 12 comparisons are few.
**Decided (David, 2026-12-24): new plans play at most 200 turns unless there is a real need for 250**
(`tools/aitest/README.md`, "How many turns").
