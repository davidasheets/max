/* Copyright (c) 2026 M.A.X. Port Team
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#ifndef AUTOPLAY_HPP
#define AUTOPLAY_HPP

#include <cstdint>
#include <vector>

#include "resourcetable.hpp"

class UnitInfo;

/* Autoplay: a development switch for computer-only test games (see tools/aitest and docs/plans/8b-results.md).
 *
 * It is off unless the environment variable MAX_AUTOPLAY names a JSON file with the game to play. Then the game starts
 * without intro, menus, purchase screen or landing site selection, all teams are computer players, the game runs
 * without drawing and without waiting for the clock, writes metrics of every team to the output file of the JSON file
 * at the start of every turn, and ends the process when the turns are over or one team is left. Everything in the
 * game that differs for autoplay is behind Autoplay_IsOn(), a normal game never takes those branches.
 *
 * One team of the game file can be a human player that nobody plays ("human" in its entry, see
 * Autoplay_ProcessHumanTeam()): its helpers (auto survey, bulldozers, repair, supply, scouting, work areas, Follow)
 * then work in the game as they do for a player.
 */

/* true when MAX_AUTOPLAY is set to a non-empty value */
[[nodiscard]] bool Autoplay_IsOn();

/* Reads the game file, applies its settings and plays the game. Does not return, the process ends with exit code 0
 * when the game is over, with 2 when the game file cannot be used.
 */
[[noreturn]] void Autoplay_Run();

/* Called by the game right after it loaded a save file (a game that starts from a save, see "load" in docs/plans/
 * settings-layout-and-fast-ai.md): switches the human teams to computer players, applies the config of the teams, seeds
 * the random numbers and sets the last turn. Does nothing when the game is not a loaded autoplay game.
 */
void Autoplay_AfterLoad();

/* the random seed of the game */
[[nodiscard]] uint32_t Autoplay_GetSeed();

/* Hypothesis switches for the experiments of docs/plans/batch-sg-tests.md: each one turns off a suspected limit of the
 * computer players for one team. They exist for autoplay only, there is no setting, no save data and no UI.
 */
enum AutoplaySwitch : int32_t {
    AUTOPLAY_SWITCH_NO_END_ESTIMATE,
    AUTOPLAY_SWITCH_RESERVE,
    AUTOPLAY_SWITCH_CONSTRUCTOR_CAP,
    AUTOPLAY_SWITCH_IDLE_OK,
    AUTOPLAY_SWITCH_STORAGE_CAP,
    AUTOPLAY_SWITCH_SURVEY_RING,
    AUTOPLAY_SWITCH_MINE_REACH,
    AUTOPLAY_SWITCH_FACTORY_PER_MINES,
    AUTOPLAY_SWITCH_HEAVY_PLANT,
    /* percent of the material in the constructors and engineers that counts against the need for mines (100) */
    AUTOPLAY_SWITCH_BUILDER_STOCK,
    /* Stage 1 (#167) / item 193 / item 295: 0 map-kind weights, 1 fixed rule, 2 original scores, 3 richness+gold+victory weights */
    AUTOPLAY_SWITCH_SMART_STRATEGY,
    AUTOPLAY_SWITCH_COUNTER_BUILD,
    /* item 271: waiting mines planned beyond the needs while builders are free (0 off) */
    AUTOPLAY_SWITCH_EXPAND_MINES,
    /* item 271: one more surveyor per this many mines, and one more while mine sites are short (0 off) */
    AUTOPLAY_SWITCH_SURVEY_PER_MINES,
    /* item 271: mines below the minimum go before the other building jobs (0 off) */
    AUTOPLAY_SWITCH_MINES_FIRST,
    /* item 271: mine sites on water rank after land sites (1, the default; 0 the earlier rule) */
    AUTOPLAY_SWITCH_LAND_MINES,
    /* item 271: mines beyond the needs wait for a builder instead of being dropped when every builder has jobs */
    AUTOPLAY_SWITCH_EXPAND_QUEUE,
    /* item 271: mines beyond the needs at the frontier mining tier instead of the tier of other mines */
    AUTOPLAY_SWITCH_EXPAND_LOW,
    /* item 225: 3 constructors and one more every this many turns (10, the default; 0 the earlier rule) */
    AUTOPLAY_SWITCH_BUILDER_TURNS,
    /* item 225: one more factory per this much stored material beyond 100 (50, the default; 0 the earlier rule) */
    AUTOPLAY_SWITCH_STOCK_FACTORIES,
    /* item 298: every builder and factory at its fastest affordable speed (x4) unless material is short (0 off) */
    AUTOPLAY_SWITCH_FAST_BUILD,
    /* item 298: material that will pile up within this many turns asks for factories and builders (0 off) */
    AUTOPLAY_SWITCH_SURPLUS_TURNS,
    /* item 299: until this turn combat units are capped at 4 plus one per 8 buildings, base defense excepted (0 off) */
    AUTOPLAY_SWITCH_EARLY_UNITS,
    /* item 299: gold buys range and attack of the team's towers first, 2 also radar scan (0 off) */
    AUTOPLAY_SWITCH_TOWER_UPGRADES,
    /* Set P (items 218-219) / AL (item 302): counter-building (1 = Set P damage-efficiency, 2 = exchange value) */
    AUTOPLAY_SWITCH_ADAPTIVE_COUNTER,
    /* Set P (item 220) / AL (item 305): Plan 8-fitted mid-game strategy switch every N turns (0 off) */
    AUTOPLAY_SWITCH_ADAPTIVE_STRATEGY,
    /* Set P (items 221, 194a) / AL (item 302): research & upgrades (1 = Set P breakpoints, 2 = exchange value) */
    AUTOPLAY_SWITCH_ADAPTIVE_UPGRADES,
    /* Set Q (items 276, 222, 194b) / AL (item 304): siege (1 = Set Q, 2 = firing squares & ranked counter-turret) */
    AUTOPLAY_SWITCH_SIEGE_TURRETS,
    /* Set Q (items 223, 270) / AL (item 303): local force (1 = material 125%, 2 = exchange value & recon hold) */
    AUTOPLAY_SWITCH_LOCAL_FORCE,
    /* Set Q (item 224) / AL (item 306): repair (1 = 45%/55%, 2 = trip-value with threat & cached sites) */
    AUTOPLAY_SWITCH_EARLY_REPAIR,
    /* Set AK (item 226): builder safety (1 = site/path/retreat avoidance, 2 = + far-builder escort) */
    AUTOPLAY_SWITCH_BUILDER_SAFETY,
    /* Set AK (item 227): 1 (default) refined rich claiming + mine/chokepoint turrets, 0 off, 2 mines only, 3 turrets only */
    AUTOPLAY_SWITCH_HOLD_RICH_GROUND,
    AUTOPLAY_SWITCH_COUNT
};

/* The value of a switch of the team, or \p normal when autoplay is off or the team does not set the switch. */
[[nodiscard]] int32_t Autoplay_GetSwitch(uint16_t team, AutoplaySwitch id, int32_t normal);

/* Combat metrics (kills, kills_value, losses_value, damage_dealt, first_attack_turn, first_hit_turn of the metrics
 * lines). Called where an attack takes hit points from a unit (UnitInfo::AttackUnit()); they do nothing unless autoplay
 * is on, and ignore attacks within a team. The counters start at 0 when the game starts or is loaded, they are not
 * saved.
 */
void Autoplay_RecordDamage(uint16_t attacker_team, uint16_t target_team, int32_t damage,
                           const UnitInfo* target = nullptr);

/* What happened to an attack task of a computer team (item 217): it started, its units first reached the attack zone,
 * it ended with its targets gone (won), it handed its targets to another attack (merged), or it was removed with
 * targets left (dropped: replaced by a higher priority target or given up). Each attack counts one ending.
 */
enum AutoplayAttackEvent : int32_t {
    AUTOPLAY_ATTACK_STARTED,
    AUTOPLAY_ATTACK_REACHED,
    AUTOPLAY_ATTACK_WON,
    AUTOPLAY_ATTACK_MERGED,
    AUTOPLAY_ATTACK_DROPPED,
    AUTOPLAY_ATTACK_EVENT_COUNT
};
void Autoplay_RecordAttack(uint16_t team, int32_t event);

/* The target was destroyed by the team: counts a kill and the losses of the target's team, with its build cost, for the
 * target and the units inside it when it is a transport or hangar. \p attacker (if known) is the unit that fired and
 * \p attacker_was_seen whether the target's team saw it before the shot: they sort the builders lost by where and how
 * they died (item 121 follow-up).
 */
/* A computer team's commander policy ran (item 170): one line with "commander": 1, the turn ("cmd_turn"), the team, the
 * policy version, its inputs and its outputs, for the analysis of training runs (docs/plans/commander-metrics.md).
 */
void Autoplay_RecordCommander(uint16_t team, int32_t turn, int32_t version, const std::vector<float>& inputs,
                              const std::vector<float>& outputs);

/* effect metrics: a factory finished a unit; the AI chose the build rate of a build it starts */
void Autoplay_RecordUnitBuilt(uint16_t team, ResourceID unit_type);
void Autoplay_RecordBuildRate(uint16_t team, int32_t rate);

void Autoplay_RecordKill(uint16_t attacker_team, const UnitInfo* target, const UnitInfo* attacker = nullptr,
                         bool attacker_was_seen = false);

/* The human team of a test game (the "human" entry of a team, tools/aitest/README.md): the team is a human player that
 * nobody plays. Called by the game once per tick while it waits for the human team to end its turn: at the start of the
 * team's turn the units of the kinds of the entry that are not on Auto are put on Auto, then it ends the turn as the
 * End Turn button does, once nothing of the team is moving, or after a time limit. Does nothing without a human team,
 * while the team is not on turn and after it ended its turn.
 */
void Autoplay_ProcessHumanTeam();

/* Called at the start of every game turn. Writes the metrics, and at the end of the game writes the final metrics and
 * ends the process.
 */
void Autoplay_TurnStart(int32_t turn);

/* The round trip save and state dump of a test game, at the game's turn start save (see GameManager_SaveAtTurnStart) */
void Autoplay_AtTurnStartSave(bool is_loaded);

/* Writes a snapshot of every team of the running game to a JSON file, for the analysis of saved games. Called from a
 * debugger only.
 */
void Autoplay_Census(const char* path);

#endif /* AUTOPLAY_HPP */
