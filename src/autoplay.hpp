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
#include <string>

#include "resourcetable.hpp"

class UnitInfo;

/* Autoplay: a development switch for computer-only test games (see tools/aitest).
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

/* Called by the game right after it loaded a save file (a game that starts from a save, "load" in
 * tools/aitest/README.md): switches the human teams to computer players, applies the config of the teams, seeds the
 * random numbers and sets the last turn. Does nothing when the game is not a loaded autoplay game.
 */
void Autoplay_AfterLoad();

/* the file the game record goes to ("record" of the game file), empty when the game is not recorded */
[[nodiscard]] const std::string& Autoplay_GetRecordPath();

/* whether the record keeps saves ("record_saves" of the game file), they are large for hundreds of games */
[[nodiscard]] bool Autoplay_HasRecordSaves();

/* the random seed of the game */
[[nodiscard]] uint32_t Autoplay_GetSeed();

/* Hypothesis switches for experiments on the growth of the economy: each one turns off a suspected limit of the
 * computer players for one team. They exist for autoplay only, there is no setting, no save data and no UI.
 */
enum AutoplaySwitch : int32_t {
    AUTOPLAY_SWITCH_NO_END_ESTIMATE,
    AUTOPLAY_SWITCH_RESERVE,
    AUTOPLAY_SWITCH_CONSTRUCTOR_CAP,
    AUTOPLAY_SWITCH_IDLE_OK,
    AUTOPLAY_SWITCH_STORAGE_CAP,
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
    /* item 298: material that will pile up within this many turns asks for factories and builders (0 off; default 10
     * for the Builder strategy, 0 for the others) */
    AUTOPLAY_SWITCH_SURPLUS_TURNS,
    /* item 299: until this turn combat units are capped at 4 plus one per 8 buildings, base defense excepted (0 off) */
    AUTOPLAY_SWITCH_EARLY_UNITS,
    /* item 299: gold buys range and attack of the team's towers first, 2 also radar scan (0 off) */
    AUTOPLAY_SWITCH_TOWER_UPGRADES,
    /* Set P (items 218-219): counter-building (1 = damage-efficiency) */
    AUTOPLAY_SWITCH_ADAPTIVE_COUNTER,
    /* Set P (items 221, 194a): research & upgrades (1 = breakpoints) */
    AUTOPLAY_SWITCH_ADAPTIVE_UPGRADES,
    /* Set Q (items 276, 222, 194b) / AL (item 304): siege (1 = Set Q, 2 = firing squares & ranked counter-turret) */
    AUTOPLAY_SWITCH_SIEGE_TURRETS,
    /* Set Q (items 223, 270) / AL (item 303): local force (1 = material 125%, 2 = exchange value & recon hold) */
    AUTOPLAY_SWITCH_LOCAL_FORCE,
    /* Set Q (item 224) / AL (item 306): repair (1 = 45%/55%, 2 = trip-value with threat & cached sites) */
    AUTOPLAY_SWITCH_EARLY_REPAIR,
    /* Set AK (item 227): 1 (default) rich claiming + mine/chokepoint turrets, 0 off, 2 mines only, 3 turrets only,
     * 4 as 1 with the enemy check at the mine site instead of the base
     */
    AUTOPLAY_SWITCH_HOLD_RICH_GROUND,
    /* Attacks on a player behind many towers (all 0 off, see taskraid.hpp).
     * A: 1 = small groups raid buildings no known tower covers from where they fire
     */
    AUTOPLAY_SWITCH_RAID_EXPOSED,
    /* B: 1 = towers creeping toward the base, and their builders, are struck at once; units hold their base in an even
     * fight
     */
    AUTOPLAY_SWITCH_STRIKE_CREEP,
    /* C: 1 = an attack group decides once a turn by the exchange value to go in together, wait or change its target */
    AUTOPLAY_SWITCH_GROUP_DECISION,
    /* D: 1 = against a fortress units that outrange towers and range research, fewer scouts and mobile anti-air */
    AUTOPLAY_SWITCH_SIEGE_ARMY,
    /* E: the turns without a gain after which up to 40% of the army accepts a worse exchange (0.7 for 1.2) */
    AUTOPLAY_SWITCH_RISK_BUDGET,
    /* Where the material goes. Teams that expand with light vehicle plants:
     * 1 = from the fourth on every other one is a heavy one, and no more scouts for the army than
     * AiWaste_IsScoutCapped() allows, 2 = the plants only (default for Builder), 0 = off (default for the others)
     */
    AUTOPLAY_SWITCH_ARMY_PLANTS,
    /* 1 = engineers build the water platforms of planned mines before connectors */
    AUTOPLAY_SWITCH_MINE_PLATFORMS,
    /* gold refineries for the mined and stored gold come at the priority of stores, and before more gold stores, once the
     * team has this many mines (normally 8, 0 = off)
     */
    AUTOPLAY_SWITCH_GOLD_REFINERIES,
    /* towers whose range is this many squares or more behind the team's current range are upgraded as soon as their base
     * has the material, not only from stores that are 3/4 full (0 = off)
     */
    AUTOPLAY_SWITCH_REFIT_TOWERS,
    /* the tower chain of the Creeper (TowerChainMode): 2 = whole blocks (default), 1 = missile turret and radar only,
     * 0 = none, the team plays as Builder
     */
    AUTOPLAY_SWITCH_TOWER_CHAIN,
    /* the rules of Builder's opening, a sum of OpeningRule: 255 = the default of
     * Builder and Creeper, 0 = none (default for the others)
     */
    AUTOPLAY_SWITCH_OPENING,
    /* the engineers of the Creeper that build a block of the tower chain together (3 or 4), 0 = every tower gets its
     * engineer when one is free
     */
    AUTOPLAY_SWITCH_TOWER_CREW,
    /* the fastest speed of that crew (1, 2 or 4), as far as the load of an engineer pays for it; 0 = the usual rules */
    AUTOPLAY_SWITCH_TOWER_SPEED,
    /* build the eco-spheres that the race for victory points asks for (pointsrace.hpp): 1 = yes (default for Builder
     * and Creeper), 0 = no (default for the others)
     */
    AUTOPLAY_SWITCH_POINTS_RACE,
    /* item 363: what Auto picks, a sum of AiAutoPicks (aiautostrategy.hpp), 3 = both rules (default), 0 = none, as in AI
     * version 59
     */
    AUTOPLAY_SWITCH_AUTO_PICKS,
    /* item 310: gold and research into range once the team is outranged, a sum of AiRangeRacePart (airangerace.hpp),
     * 31 = all but the whole gold (default for Builder and Creeper), 0 = off (default for the
     * others)
     */
    AUTOPLAY_SWITCH_RANGE_RACE,
    /* item 310: the most launcher batteries the team has at once, 0 = none (default): 2 to 4 missile launchers and a
     * spotter that take one tower after another from squares no known tower covers
     */
    AUTOPLAY_SWITCH_BATTERY,
    /* item 310: the missile launchers the team wants once it knows an enemy tower, 12 for Builder, 0 = the usual choice
     * (default for the others); up to that number half of the units its plants choose are launchers
     */
    AUTOPLAY_SWITCH_LAUNCHERS,
    /* item 367: the favorite attack unit, goes over the rule ai_favorite: 1 tank, 2 missile launcher, 3 assault gun,
     * 4 ground attack plane, 5 scout, 6 one of them by the roll, 0 none
     */
    AUTOPLAY_SWITCH_FAVORITE,
    /* item 366: the team uses the rule repair_upgrades, goes over the setting ai_repair_upgrades (1 = yes, 0 = no) */
    AUTOPLAY_SWITCH_AI_REPAIR,
    /* item 366: the same for the rules auto_transfer (ai_auto_transfer) and auto_supply (ai_auto_supply) */
    AUTOPLAY_SWITCH_AI_TRANSFER,
    AUTOPLAY_SWITCH_AI_SUPPLY,
    /* item 369: constructors and engineers on their way to a site keep their job more often, a sum of BuilderJobRule
     * (builderjobs.hpp), 3 = both rules, 0 = as before (default)
     */
    AUTOPLAY_SWITCH_BUILDER_JOBS,
    /* item 372: material and gold are not lost for want of room, a sum of AiStoresRule (aistores.hpp), 7 = all rules
     * (default), 0 = none
     */
    AUTOPLAY_SWITCH_FULL_STORES,
    /* item 373: how full (percent) the stores for material must be before the rule Spend of full_stores builds at x2
     * (default 50) and at x4 (default 75)
     */
    AUTOPLAY_SWITCH_SPEND_X2,
    AUTOPLAY_SWITCH_SPEND_X4,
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

/* What the options A to E against a fortress did (the list "fortress" of the metrics lines, in this order) */
enum AutoplayFortressEvent : int32_t {
    AUTOPLAY_FORTRESS_RAIDS,
    AUTOPLAY_FORTRESS_RAID_SHOT,
    AUTOPLAY_FORTRESS_RAID_WON,
    AUTOPLAY_FORTRESS_STRIKES,
    AUTOPLAY_FORTRESS_STRIKE_SHOT,
    AUTOPLAY_FORTRESS_STRIKE_WON,
    /* a unit did not retreat because its group went in or it defends its base */
    AUTOPLAY_FORTRESS_HELD,
    /* the decisions of attack groups, one a turn and target */
    AUTOPLAY_FORTRESS_GROUP_GO,
    AUTOPLAY_FORTRESS_GROUP_WAIT,
    /* the turns the team took risks, and those it knew of a fortress */
    AUTOPLAY_FORTRESS_RISK_TURN,
    AUTOPLAY_FORTRESS_ENEMY_TURN,
    /* an attack changed the target it works on (counted without the options too) */
    AUTOPLAY_FORTRESS_TARGET_CHANGE,
    /* launcher batteries: started, shots that hit, towers destroyed, launchers lost */
    AUTOPLAY_FORTRESS_BATTERIES,
    AUTOPLAY_FORTRESS_BATTERY_SHOT,
    AUTOPLAY_FORTRESS_BATTERY_WON,
    AUTOPLAY_FORTRESS_BATTERY_LOST,
    AUTOPLAY_FORTRESS_EVENT_COUNT
};
void Autoplay_RecordFortress(uint16_t team, int32_t event);

/* the value of the enemy units and buildings the team destroyed since the start or the load of the game */
[[nodiscard]] int64_t Autoplay_GetKillsValue(uint16_t team);

/* The target was destroyed by the team: counts a kill and the losses of the target's team, with its build cost, for the
 * target and the units inside it when it is a transport or hangar. \p attacker (if known) is the unit that fired and
 * \p attacker_was_seen whether the target's team saw it before the shot: they sort the builders lost by where and how
 * they died (item 121 follow-up).
 */
/* A computer team's commander policy ran (item 170): one line with "commander": 1, the turn ("cmd_turn"), the team, the
 * policy version, its inputs and its outputs, for the analysis of training runs.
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
