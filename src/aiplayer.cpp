/* Copyright (c) 2022 M.A.X. Port Team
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

#include "aiplayer.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "access.hpp"
#include "ai.hpp"
#include "aiattack.hpp"
#include "aiautostrategy.hpp"
#include "aicommander.hpp"
#include "aidifficulty.hpp"
#include "aiexchange.hpp"
#include "aifavorite.hpp"
#include "aifortress.hpp"
#include "ailoadout.hpp"
#include "ailog.hpp"
#include "aiopening.hpp"
#include "airesearch.hpp"
#include "aistyle.hpp"
#include "attack_census.hpp"
#include "autoplay.hpp"
#include "autoplayvision.hpp"
#include "builder.hpp"
#include "cargo.hpp"
#include "circumferencewalker.hpp"
#include "complex.hpp"
#include "continent.hpp"
#include "drawmap.hpp"
#include "fileteams.hpp"
#include "game_manager.hpp"
#include "gamerecord.hpp"
#include "menu.hpp"
#include "message_manager.hpp"
#include "randomizer.hpp"
#include "reminders.hpp"
#include "remote.hpp"
#include "researchmenu.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "task.hpp"
#include "task_manager.hpp"
#include "taskassistmove.hpp"
#include "taskattack.hpp"
#include "taskcheckassaults.hpp"
#include "taskdefensereserve.hpp"
#include "taskescort.hpp"
#include "taskexplore.hpp"
#include "taskfindmines.hpp"
#include "taskmanagebuildings.hpp"
#include "taskmineassistant.hpp"
#include "taskmove.hpp"
#include "taskplacemines.hpp"
#include "taskraid.hpp"
#include "taskscavenge.hpp"
#include "tasksupplybuilders.hpp"
#include "taskstealthmanager.hpp"
#include "tasksurvey.hpp"
#include "tasktowerchain.hpp"
#include "taskupdateterrain.hpp"
#include "unit.hpp"
#include "units_manager.hpp"
#include "upgradecontrol.hpp"
#include "world.hpp"
#include "zonewalker.hpp"

AiPlayer AiPlayer_Teams[PLAYER_TEAM_MAX - 1];
std::unique_ptr<TerrainDistanceField> AiPlayer_TerrainDistanceField;

/* the strategy that a team on "Evolved Auto" plays */
static int32_t AiPlayer_PickEvolvedStrategy() {
    static constexpr uint8_t kEvolved[] = {AI_STRATEGY_VANGUARD, AI_STRATEGY_APEX, AI_STRATEGY_SOVEREIGN,
                                           AI_STRATEGY_BUILDER, AI_STRATEGY_CREEPER};

    return kEvolved[Randomizer_Generate(static_cast<int32_t>(std::size(kEvolved)))];
}

/* A factory type and the weight of the best type that it builds.
 */
struct AiPlayer_Factory {
    ResourceID factory_type;
    int32_t weight;
};

static bool AiPlayer_IsFactoryRankedBefore(const AiPlayer_Factory& factory, const AiPlayer_Factory& other) {
    return factory.weight != other.weight ? factory.weight > other.weight : factory.factory_type < other.factory_type;
}

/* The name of an attribute that upgrades or research raise, for the AI log.
 */
static const char* AiPlayer_GetAttributeName(const int32_t attribute) {
    static constexpr const char* names[RESEARCH_TOPIC_COUNT] = {"attack", "rounds", "range", "armor",
                                                                "hits",   "speed",  "scan",  "cost"};
    const char* result = "unknown";

    if (attribute >= 0 && attribute < RESEARCH_TOPIC_COUNT) {
        result = names[attribute];
    }

    return result;
}

void AiPlayer::AddBuilding(UnitInfo* unit) { FindManager(Point(unit->grid_x, unit->grid_y))->AddUnit(*unit); }

void AiPlayer::RebuildWeightTable(WeightTable& table, ResourceID unit_type, int32_t factor) {
    for (uint32_t i = 0; i < table.GetCount(); ++i) {
        if (table[i].unit_type == unit_type) {
            table[i].weight *= factor;
        }
    }
}

void AiPlayer::RebuildWeightTables(ResourceID unit_type, int32_t factor) {
    RebuildWeightTable(weight_table_ground_defense, unit_type, factor);
    RebuildWeightTable(weight_table_scout, unit_type, factor);
    RebuildWeightTable(weight_table_tanks, unit_type, factor);
    RebuildWeightTable(weight_table_assault_guns, unit_type, factor);
    RebuildWeightTable(weight_table_missile_launcher, unit_type, factor);
    RebuildWeightTable(weight_table_air_defense, unit_type, factor);
    RebuildWeightTable(weight_table_aircrafts, unit_type, factor);
    RebuildWeightTable(weight_table_bomber, unit_type, factor);
    RebuildWeightTable(weight_table_9, unit_type, factor);
    RebuildWeightTable(weight_table_fastboat, unit_type, factor);
    RebuildWeightTable(weight_table_corvette, unit_type, factor);
    RebuildWeightTable(weight_table_submarine, unit_type, factor);
    RebuildWeightTable(weight_table_battleships, unit_type, factor);
    RebuildWeightTable(weight_table_missileboat, unit_type, factor);
    RebuildWeightTable(weight_table_support_ships, unit_type, factor);
    RebuildWeightTable(weight_table_commando, unit_type, factor);
    RebuildWeightTable(weight_table_infantry, unit_type, factor);
    RebuildWeightTable(weight_table_generic, unit_type, factor);
}

void AiPlayer::UpdateWeightTables() {
    switch (strategy) {
        case AI_STRATEGY_DEFENSIVE:
        case AI_STRATEGY_FORTRESS:
        case AI_STRATEGY_VANGUARD:
        case AI_STRATEGY_APEX:
        case AI_STRATEGY_SOVEREIGN:
        case AI_STRATEGY_BUILDER:
        case AI_STRATEGY_CREEPER: {
            RebuildWeightTables(GUNTURRT, 3);
            RebuildWeightTables(ANTIMSSL, 3);
            RebuildWeightTables(ANTIAIR, 3);
        } break;

        case AI_STRATEGY_MISSILES: {
            RebuildWeightTables(MISSLLCH, 5);
            RebuildWeightTables(MSSLBOAT, 5);
        } break;

        case AI_STRATEGY_AIR: {
            RebuildWeightTables(FIGHTER, 5);
            RebuildWeightTables(BOMBER, 5);
        } break;

        case AI_STRATEGY_SEA: {
            RebuildWeightTables(FASTBOAT, 2);
            RebuildWeightTables(CORVETTE, 2);
            RebuildWeightTables(SUBMARNE, 2);
            RebuildWeightTables(BATTLSHP, 2);
            RebuildWeightTables(MSSLBOAT, 2);
        } break;

        case AI_STRATEGY_SCOUT_HORDE: {
            weight_table_tanks.Add(SCOUT, 1);
            weight_table_assault_guns.Add(SCOUT, 2);
            weight_table_ground_defense.Add(SCOUT, 1);
            weight_table_missile_launcher.Add(SCOUT, 1);

            RebuildWeightTables(SCOUT, 10);
        } break;

        case AI_STRATEGY_TANK_HORDE: {
            RebuildWeightTables(TANK, 10);
        } break;

        case AI_STRATEGY_FAST_ATTACK: {
            RebuildWeightTables(ARTILLRY, 3);
            RebuildWeightTables(BOMBER, 2);
            RebuildWeightTables(SP_FLAK, 2);
            RebuildWeightTables(CORVETTE, 2);
            RebuildWeightTables(FASTBOAT, 2);
        } break;

        case AI_STRATEGY_COMBINED_ARMS: {
            RebuildWeightTables(TANK, 5);
            RebuildWeightTables(MISSLLCH, 5);
        } break;

        case AI_STRATEGY_ESPIONAGE: {
            RebuildWeightTables(SUBMARNE, 4);
            RebuildWeightTables(COMMANDO, 4);
            RebuildWeightTables(MISSLLCH, 2);
            RebuildWeightTables(MSSLBOAT, 2);
        } break;
    }
}

void AiPlayer::MoveFinishedCallback(Task* task, UnitInfo* unit, char result) {}

Point AiPlayer::GetUnitClusterCoordinates(uint16_t team, SmartList<UnitInfo>* units) {
    int32_t team_unit_count = 0;
    int32_t grid_x = 0;
    int32_t grid_y = 0;
    Point result(0, 0);

    for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
        if ((*it).team == team) {
            ++team_unit_count;
            grid_x += (*it).grid_x;
            grid_y += (*it).grid_y;
        }
    }

    if (team_unit_count > 0) {
        result.x = grid_x / team_unit_count;
        result.y = grid_y / team_unit_count;
    }

    return result;
}

Point AiPlayer::GetTeamClusterCoordinates(uint16_t team) {
    Point site = GetUnitClusterCoordinates(team, &UnitsManager_StationaryUnits);

    if (site.x == 0 && site.y == 0) {
        site = GetUnitClusterCoordinates(team, &UnitsManager_MobileLandSeaUnits);
    }

    return site;
}

/* Starts an attack on the target unless a task has it already. Attacks on threats near the team's buildings, the sweeps
 * of each weak team and the other attacks have places of their own, as many as the attack limit each. Without a free
 * one the new attack takes the place of the lowest ranked one of its kind that ranks below it and has no units yet.
 */
void AiPlayer::DetermineAttack(SpottedUnit* spotted_unit, uint16_t task_priority, bool is_sweep) {
    if (!spotted_unit->GetTask() && !TaskStealthManager::IsLeftToInfiltrators(*spotted_unit, player_team)) {
        /* a test opponent style (item 215) that holds back: only targets in reach of its buildings (the mobile tier) */
        if (task_priority != TASK_PRIORITY_ATTACK_MOBILE && AiStyle_IsAttackHeld(player_team)) {
            return;
        }

        if (task_priority > TASK_PRIORITY_ATTACK_MOBILE && AiAttack_IsPriorityTarget(*spotted_unit, player_team)) {
            task_priority = TASK_PRIORITY_ATTACK_PRIORITY_TARGET;
        }

        uint16_t target_task_priority =
            AiAttack_GetTargetFlags(nullptr, *spotted_unit) + task_priority + TASK_PRIORITY_OFFSET_CENSUS_SLACK;
        const bool is_urgent = task_priority == TASK_PRIORITY_ATTACK_MOBILE;
        SmartPointer<TaskAttack> lowest;
        int32_t count = 0;

        for (auto it = TaskManager.GetTaskList().Begin(), it_end = TaskManager.GetTaskList().End(); it != it_end;
             ++it) {
            if ((*it).GetTeam() == player_team && (*it).GetType() == TaskType_TaskAttack) {
                TaskAttack* const attack = dynamic_cast<TaskAttack*>(it->Get());

                if (attack->IsUrgent() == is_urgent &&
                    (is_urgent || (is_sweep ? attack->IsSweepOf(spotted_unit->GetUnitTeam()) : !attack->IsSweep()))) {
                    ++count;

                    if (!attack->HasUnits() && attack->ComparePriority(target_task_priority) > 0 &&
                        (!lowest || attack->ComparePriority(lowest->GetPriority()) > 0)) {
                        lowest = attack;
                    }
                }
            }
        }

        if (count < attack_limit || lowest) {
            if (count >= attack_limit) {
                lowest->RemoveSelf();
            }

            SmartPointer<TaskAttack> attack(new (std::nothrow) TaskAttack(spotted_unit, task_priority));

            attack->SetSweep(is_sweep);

            TaskManager.AppendTask(*attack);
        }
    }
}

int32_t AiPlayer::GetAttackValueShare() const { return attack_value_share; }

int32_t AiPlayer::GetMilitaryValue() const {
    SmartList<UnitInfo>* const lists[] = {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits};
    int32_t result = 0;

    // armed mobile units by their strength, as the attack census counts them
    for (auto units : lists) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            if ((*it).team == player_team && (*it).hits > 0 && (*it).GetBaseValues()->GetAttribute(ATTRIB_ATTACK) > 0) {
                result += Ai_GetStrength(*it);
            }
        }
    }

    return result;
}

void AiPlayer::UpdateAttackLimits() {
    const int32_t military_value = GetMilitaryValue();

    attack_limit = std::clamp((military_value + AttackValue - 1) / AttackValue, AttackTaskLimitMin, AttackTaskLimitMax);

    // an attack may draw twice its even share, as the places are rarely all taken
    attack_value_share = std::max(AttackValue, (2 * military_value) / attack_limit);

    const int32_t local_force_mode = Autoplay_GetSwitch(player_team, AUTOPLAY_SWITCH_LOCAL_FORCE, 0);
    if (local_force_mode == 1) {
        SyncEnemyModel();
        attack_value_share =
            std::max(attack_value_share, enemy_model.ComputeScaledAttackShare(military_value, PLAYER_TEAM_MAX, 0));
    }

    AILOG(log, "Attack limit {} for military value {}, share {}.", attack_limit, military_value, attack_value_share);
}

void AiPlayer::DetermineTargetLocation(Point position) {
    if (spotted_units.GetCount() > 0) {
        SpottedUnit* target = nullptr;
        int32_t distance;
        int32_t minimum_distance;

        for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
            const ResourceID unit_type = (*it).GetUnitType();

            if (!target || unit_type == MININGST || target->GetUnitType() != MININGST) {
                distance = Access_GetApproximateDistance(position, (*it).GetLastPosition());

                if (!target || (unit_type == MININGST && target->GetUnitType() != MININGST) ||
                    distance < minimum_distance) {
                    target = it->Get();
                    minimum_distance = distance;
                }
            }
        }

        target_location = target->GetLastPosition();

    } else {
        target_location.x = ResourceManager_MapSize.x / 2;
        target_location.y = ResourceManager_MapSize.y / 2;
    }
}

bool AiPlayer::IsKeyFacility(ResourceID unit_type) {
    return unit_type == MININGST || unit_type == GREENHSE || unit_type == SHIPYARD || unit_type == LIGHTPLT ||
           unit_type == LANDPLT || unit_type == AIRPLT;
}

/* The turns a research topic takes as the original AI rates them: range counts half, speed double and shots more the
 * further the next level of shots is away.
 */
static int32_t AiPlayer_GetResearchTurns(uint16_t team, int32_t research_topic) {
    int32_t turns_to_complete = UnitsManager_TeamInfo[team].research_topics[research_topic].turns_to_complete;

    if (research_topic == RESEARCH_TOPIC_RANGE) {
        turns_to_complete /= 2;
    }

    if (research_topic == RESEARCH_TOPIC_SHOTS) {
        turns_to_complete *= 5 - (UnitsManager_TeamInfo[team].research_topics[research_topic].research_level % 5);
    }

    if (research_topic == RESEARCH_TOPIC_SPEED) {
        turns_to_complete *= 2;
    }

    return turns_to_complete;
}

/* The topic of the original AI: the fewest rated turns of attack to scan, the earlier topic on a tie. Cost, which makes
 * every unit cheaper, is a choice only while the materials do not pay for the team's orders.
 */
static int32_t AiPlayer_GetOriginalResearchTopic(uint16_t team) {
    const int32_t topic_count = TaskManager.IsProductionLimited(team) ? RESEARCH_TOPIC_COUNT : RESEARCH_TOPIC_COST;
    int32_t best_research_topic = RESEARCH_TOPIC_ATTACK;
    int32_t best_turns_to_complete = AiPlayer_GetResearchTurns(team, best_research_topic);

    for (int32_t research_topic = RESEARCH_TOPIC_SHOTS; research_topic < topic_count; ++research_topic) {
        const int32_t turns_to_complete = AiPlayer_GetResearchTurns(team, research_topic);

        if (turns_to_complete < best_turns_to_complete) {
            best_research_topic = research_topic;
            best_turns_to_complete = turns_to_complete;
        }
    }

    return best_research_topic;
}

/* Set P: the combat values of a unit type for the enemy model; cost is in build turns (the model converts it to
 * material where it compares with the AI's own values)
 */
static AiUnitCombatStats AiPlayer_FillCombatStats(ResourceID unit_type, UnitValues* values, bool is_stationary) {
    AiUnitCombatStats stats;
    stats.unit_type = unit_type;
    stats.is_stationary = is_stationary;

    if (values) {
        stats.attack = static_cast<int16_t>(values->GetAttribute(ATTRIB_ATTACK));
        stats.shots = static_cast<int16_t>(values->GetAttribute(ATTRIB_ROUNDS));
        stats.range = static_cast<int16_t>(values->GetAttribute(ATTRIB_RANGE));
        stats.armor = static_cast<int16_t>(values->GetAttribute(ATTRIB_ARMOR));
        stats.hits = static_cast<int16_t>(std::max<int32_t>(1, values->GetAttribute(ATTRIB_HITS)));
        stats.speed = static_cast<int16_t>(values->GetAttribute(ATTRIB_SPEED));
        stats.scan = static_cast<int16_t>(values->GetAttribute(ATTRIB_SCAN));
        stats.cost = static_cast<int16_t>(std::max<int32_t>(1, values->GetAttribute(ATTRIB_TURNS)));
    }

    return stats;
}

AiUnitCombatStats AiPlayer_FillUnitCombatStats(UnitInfo* unit) {
    if (!unit) {
        return AiUnitCombatStats{};
    }
    return AiPlayer_FillCombatStats(unit->GetUnitType(), unit->GetBaseValues(), (unit->flags & STATIONARY) != 0);
}

static bool AiPlayer_CanUpgradeAttribute(uint16_t team, ResourceID unit_type, int32_t attribute);

AiRangeRace AiPlayer_GetRangeRace(uint16_t team) {
    const auto get_range = [team](ResourceID unit_type) {
        return static_cast<int32_t>(
            UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[team], unit_type)->GetAttribute(ATTRIB_RANGE));
    };
    AiPlayer& player = AiPlayer_Teams[team];
    AiRangeRace race;

    race.launcher = get_range(MISSLLCH);
    race.turret = get_range(ANTIMSSL);
    race.anti_air = get_range(ANTIAIR);

    /* only what the team has seen, with the values the units had then */
    for (auto it = player.GetSpottedUnits().Begin(), it_end = player.GetSpottedUnits().End(); it != it_end; ++it) {
        const ResourceID unit_type = (*it).GetUnitType();
        UnitValues* const values = (*it).GetValues();

        if (!values || !player.IsEnemyTeam((*it).GetUnitTeam()) || values->GetAttribute(ATTRIB_ATTACK) <= 0 ||
            unit_type == LANDMINE || unit_type == SEAMINE || unit_type == COMMANDO) {
            continue;
        }

        const int32_t range = values->GetAttribute(ATTRIB_RANGE);

        if ((*it).GetUnitFlags() & STATIONARY) {
            if (Access_IsValidAttackTargetType(unit_type, TANK)) {
                race.enemy_tower = std::max(race.enemy_tower, range);
            }

        } else if (Access_IsValidAttackTargetType(unit_type, GUNTURRT)) {
            int32_t& longest = (*it).GetUnitFlags() & MOBILE_AIR_UNIT ? race.enemy_bomber : race.enemy_siege;

            longest = std::max(longest, range);
        }
    }

    return race;
}

int32_t AiPlayer_GetRangeRaceParts(uint16_t team) {
    const bool is_builder =
        team < PLAYER_TEAM_ALIEN && AiCommander_IsBuilderStrategy(AiPlayer_Teams[team].GetStrategy());

    return Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_RANGE_RACE, is_builder ? AI_RANGE_RACE_DEFAULT : 0);
}

int32_t AiPlayer_GetWantedLaunchers(uint16_t team) {
    const bool is_builder = team < PLAYER_TEAM_ALIEN && AiPlayer_Teams[team].GetStrategy() == AI_STRATEGY_BUILDER;

    return Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_LAUNCHERS, is_builder ? AI_BUILDER_LAUNCHERS : 0);
}

int32_t AiPlayer_GetArmyPlants(uint16_t team) {
    const bool is_builder = team < PLAYER_TEAM_ALIEN && AiPlayer_Teams[team].GetStrategy() == AI_STRATEGY_BUILDER;

    return Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_ARMY_PLANTS, is_builder ? AI_BUILDER_ARMY_PLANTS : 0);
}

static constexpr int32_t AiPlayer_GoldTopics[] = {RESEARCH_TOPIC_ATTACK, RESEARCH_TOPIC_SHOTS, RESEARCH_TOPIC_RANGE,
                                                  RESEARCH_TOPIC_ARMOR,  RESEARCH_TOPIC_HITS,  RESEARCH_TOPIC_SPEED,
                                                  RESEARCH_TOPIC_SCAN};

/* what gold paid for a value of a unit type so far, from the values themselves, so that nothing has to be saved */
static int64_t AiPlayer_GetUpgradeGold(uint16_t team, ResourceID unit_type, int32_t topic) {
    TeamUnits* const team_units = UnitsManager_TeamInfo[team].team_units;
    const int32_t base = team_units->GetBaseUnitValues(unit_type)->GetAttribute(topic);
    const int32_t current = team_units->GetCurrentUnitValues(unit_type)->GetAttribute(topic);
    const int32_t factor = ResearchMenu_CalculateFactor(team, topic, unit_type);

    return std::max(0, UpgradeControl_CalculateCost(topic, current, factor, base) -
                           UpgradeControl_CalculateCost(topic, base + factor, factor, base));
}

int64_t AiPlayer_GetUpgradeGold(uint16_t team, ResourceID unit_type) {
    int64_t result = 0;

    for (const int32_t topic : AiPlayer_GoldTopics) {
        result += AiPlayer_GetUpgradeGold(team, unit_type, topic);
    }

    return result;
}

/* the units of a type that the team has or that its factories are asked for */
int32_t AiPlayer_CountUnits(uint16_t team, ResourceID unit_type) {
    const auto& orders = TaskManager.GetTasksOfType(TaskType_TaskCreateUnit);
    int32_t result = 0;

    for (SmartList<UnitInfo>* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if ((*it).team == team && (*it).hits > 0 && (*it).GetUnitType() == unit_type) {
                ++result;
            }
        }
    }

    for (auto it = orders.Begin(), it_end = orders.End(); it != it_end; ++it) {
        if ((*it).GetTeam() == team) {
            const TaskCreate* const task = dynamic_cast<const TaskCreate*>(it->Get());

            if (task && task->GetUnitType() == unit_type) {
                ++result;
            }
        }
    }

    return result;
}

/* Item 367: the best upgrade of the favorite unit of the team, as long as its share of the gold allows it. The gold is
 * kept for it until it is enough.
 */
bool AiPlayer::ChooseFavoriteUpgrade() {
    const ResourceID unit_type = AiFavorite_Get(player_team);

    if (unit_type == INVALID_ID) {
        return false;
    }

    const CTInfo& info = UnitsManager_TeamInfo[player_team];
    SmartPointer<UnitValues> unit_values = info.team_units->GetCurrentUnitValues(unit_type);
    FavoriteTopicValues values{};
    FavoriteTopicValues steps{};
    FavoriteTopicValues costs{};

    for (const int32_t topic : AiPlayer_GoldTopics) {
        values[topic] = unit_values->GetAttribute(topic);

        if (AiResearch_Get(player_team, topic) > 0 && AiPlayer_CanUpgradeAttribute(player_team, unit_type, topic)) {
            steps[topic] = TeamUnits_UpgradeOffsetFactor(player_team, unit_type, topic);
            costs[topic] = TeamUnits_GetUpgradeCost(player_team, unit_type, topic);
        }
    }

    const int32_t topic = Favorite_GetUpgradeTopic(unit_type, values, steps, costs, GameManager_TurnCounter);

    if (topic < 0 || !Favorite_CanSpend(AiFavorite_GetGoldPercent(), AiPlayer_GetUpgradeGold(player_team, unit_type),
                                        info.stats_gold_spent_on_upgrades, info.team_units->GetGold(), costs[topic])) {
        return false;
    }

    build_order = BuildOrder(topic, unit_type);
    upgrade_cost = costs[topic];

    return true;
}

/* Item 310: the range that the race buys next, as long as its share of the gold allows it. The gold is kept for it until
 * it is enough.
 */
bool AiPlayer::ChooseRangeRaceUpgrade() {
    const int32_t parts = AiPlayer_GetRangeRaceParts(player_team);

    if (parts == 0) {
        return false;
    }

    const ResourceID unit_type = AiRangeRace_GetUpgrade(parts, AiPlayer_GetRangeRace(player_team));

    if (unit_type == INVALID_ID || AiResearch_Get(player_team, RESEARCH_TOPIC_RANGE) <= 0 ||
        !AiPlayer_CanUpgradeAttribute(player_team, unit_type, RESEARCH_TOPIC_RANGE)) {
        return false;
    }

    CTInfo& info = UnitsManager_TeamInfo[player_team];
    const int32_t cost = TeamUnits_GetUpgradeCost(player_team, unit_type, RESEARCH_TOPIC_RANGE);
    int64_t race_gold = 0;

    const ResourceID favorite = AiFavorite_Get(player_team);

    /* what the ranges of the race cost so far; those of the favorite unit are its own business */
    for (const ResourceID type : {MISSLLCH, ANTIMSSL, ANTIAIR}) {
        if (type != favorite) {
            race_gold += AiPlayer_GetUpgradeGold(player_team, type, RESEARCH_TOPIC_RANGE);
        }
    }

    if (!AiRangeRace_CanSpend(parts, race_gold, info.stats_gold_spent_on_upgrades, info.team_units->GetGold(), cost)) {
        return false;
    }

    if (favorite != INVALID_ID &&
        (unit_type == favorite || !Favorite_CanRangeRaceSpend(race_gold, info.stats_gold_spent_on_upgrades,
                                                              info.team_units->GetGold(), cost))) {
        return false;
    }

    build_order = BuildOrder(RESEARCH_TOPIC_RANGE, unit_type);
    upgrade_cost = cost;

    return true;
}

/* The topic with the fewest rated turns divided by its research weight (AI research, 100 is the original game, 0 is
 * never). The products are compared instead of the quotients, so that with the original weights (100, cost 0) the
 * choice is that of the original AI. Without any weight the original choice is kept.
 */
static int32_t AiPlayer_GetWeightedResearchTopic(uint16_t team) {
    int32_t best_research_topic = -1;
    int64_t best_turns = 0;
    int64_t best_weight = 0;

    const int32_t upgrade_mode = Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_ADAPTIVE_UPGRADES, 0);
    const AiEnemyModel* enemy_model = nullptr;
    const int32_t race_parts = AiPlayer_GetRangeRaceParts(team);
    int32_t own_max_siege_range = 0;
    int32_t own_avg_attack = 0;
    int32_t own_avg_armor = 0;

    if (upgrade_mode == 1) {
        enemy_model = &AiPlayer_Teams[team].GetEnemyModel();
        TeamUnits* const team_units = UnitsManager_TeamInfo[team].team_units;
        int32_t attack_sum = 0;
        int32_t armor_sum = 0;
        int32_t count = 0;

        for (const ResourceID type : {TANK, ARTILLRY, MISSLLCH, BOMBER, FIGHTER}) {
            SmartPointer<UnitValues> vals = team_units->GetCurrentUnitValues(type);
            if (!vals) {
                continue;
            }
            if (type == ARTILLRY || type == MISSLLCH || type == BOMBER) {
                own_max_siege_range = std::max(own_max_siege_range, static_cast<int32_t>(vals->GetAttribute(ATTRIB_RANGE)));
            }
            attack_sum += vals->GetAttribute(ATTRIB_ATTACK);
            armor_sum += vals->GetAttribute(ATTRIB_ARMOR);
            ++count;
        }

        if (count > 0) {
            own_avg_attack = attack_sum / count;
            own_avg_armor = armor_sum / count;
        }
    }

    const ResourceID favorite = AiFavorite_Get(team);
    const bool is_production_limited = TaskManager.IsProductionLimited(team);
    const bool is_race_on = (race_parts & AI_RANGE_RACE_RESEARCH) && AiResearch_Get(team, RESEARCH_TOPIC_RANGE) > 0 &&
                            AiRangeRace_IsOn(race_parts, AiPlayer_GetRangeRace(team));

    /* item 310: range alone until the race is won, together with the topics of the favorite unit if the team has one */
    if (is_race_on && favorite == INVALID_ID) {
        return RESEARCH_TOPIC_RANGE;
    }

    for (int32_t research_topic = RESEARCH_TOPIC_ATTACK; research_topic < RESEARCH_TOPIC_COUNT; ++research_topic) {
        int64_t weight = AiResearch_Get(team, research_topic);

        /* cheaper units while the materials do not pay for the orders, also with the weight 0 of the original game */
        if (research_topic == RESEARCH_TOPIC_COST && weight <= 0 && is_production_limited) {
            weight = 100;
        }

        if (weight <= 0) {
            continue;
        }

        if (enemy_model) {
            const int32_t pct = enemy_model->GetResearchWeightPercent(
                research_topic, own_max_siege_range, own_avg_attack, own_avg_armor, GameManager_TurnCounter);
            weight = std::max<int64_t>(1, (weight * pct) / 100);
        }

        weight = std::max<int64_t>(1, (weight * AiFortress_GetResearchWeight(team, research_topic)) / 100);

        if (favorite != INVALID_ID) {
            weight = weight *
                     (is_race_on && research_topic == RESEARCH_TOPIC_RANGE
                          ? 300
                          : Favorite_GetResearchPercent(favorite, research_topic)) /
                     100;
            weight = std::max<int64_t>(1, weight);
        }

        const int64_t turns = AiPlayer_GetResearchTurns(team, research_topic);

        if (best_research_topic < 0 || turns * best_weight < best_turns * weight) {
            best_research_topic = research_topic;
            best_turns = turns;
            best_weight = weight;
        }
    }

    return best_research_topic >= 0 ? best_research_topic : AiPlayer_GetOriginalResearchTopic(team);
}

void AiPlayer::DetermineResearchProjects() {
    const int32_t best_research_topic = AiPlayer_GetWeightedResearchTopic(player_team);

    if (best_research_topic != AiPlayer_GetOriginalResearchTopic(player_team)) {
        SDL_Log("AI research: team %i researches topic %i instead of %i.", player_team + 1, best_research_topic,
                AiPlayer_GetOriginalResearchTopic(player_team));
    }

    int32_t center_count = 0;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == player_team && (*it).GetUnitType() == RESEARCH && (*it).IsPowered()) {
            ++center_count;

            if ((*it).research_topic != best_research_topic) {
                ResearchMenu_UpdateResearchProgress(player_team, (*it).research_topic, -1);
                (*it).research_topic = best_research_topic;
                ResearchMenu_UpdateResearchProgress(player_team, (*it).research_topic, 1);
            }
        }
    }

    AILOG(log, "Research: {} centers on {}, level {}, {} turns left{}.", center_count,
          AiPlayer_GetAttributeName(best_research_topic),
          UnitsManager_TeamInfo[player_team].research_topics[best_research_topic].research_level,
          UnitsManager_TeamInfo[player_team].research_topics[best_research_topic].turns_to_complete,
          TaskManager.IsProductionLimited(player_team) ? ", the materials limit the production" : "");

    if (Remote_IsNetworkGame) {
        Remote_SendNetPacket_09(player_team);
    }
}

bool AiPlayer::IsPotentialSpotter(uint16_t team, UnitInfo* unit) {
    int32_t distance = unit->GetBaseValues()->GetAttribute(ATTRIB_SCAN);

    distance = distance * distance;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == team && Access_GetSquaredDistance(unit, it->Get()) <= distance) {
            return true;
        }
    }

    return false;
}

void AiPlayer::UpdateAccessMap(Point point1, Point point2, AccessMap& access_map) {
    Point site(point1);
    Point distance;
    int32_t surface_type = Access_GetSurfaceType(point1.x, point1.y);
    int32_t step;

    distance.x = labs(point2.x - point1.x);
    distance.y = labs(point2.y - point1.y);

    if (distance.x > distance.y) {
        step = point2.y < point1.y ? -1 : 1;

        if (point2.x < point1.x) {
            site = point2;
            step = -step;
        }

        for (int32_t x = 0, y = distance.y / 2; x < distance.x; ++x) {
            ++site.x;
            y += distance.y;

            if (y >= distance.x) {
                site.y += step;
                y -= distance.x;
            }

            if (!access_map(site.x, site.y)) {
                surface_type = Access_GetSurfaceType(site.x, site.y);
            }

            if (surface_type == Access_GetSurfaceType(site.x, site.y)) {
                info_map[site.x][site.y] |= INFO_MAP_FRONTIER;
            }
        }

    } else {
        step = point2.x < point1.x ? -1 : 1;

        if (point2.y < point1.y) {
            site = point2;
            step = -step;
        }

        for (int32_t y = 0, x = distance.x / 2; y < distance.y; ++y) {
            ++site.y;
            x += distance.x;

            if (x >= distance.y) {
                site.x += step;
                x -= distance.y;
            }

            if (!access_map(site.x, site.y)) {
                surface_type = Access_GetSurfaceType(site.x, site.y);
            }

            if (surface_type == Access_GetSurfaceType(site.x, site.y)) {
                info_map[site.x][site.y] |= INFO_MAP_FRONTIER;
            }
        }
    }
}

bool AiPlayer::CheckAttacks() {
    if (Ai_GetReactionState() == AI_REACTION_STATE_ANIMATIONS_ACTIVE) {
        return true;
    }

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == player_team && AiAttack_EvaluateAttack(it->Get())) {
            return true;
        }
    }

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).team == player_team && AiAttack_EvaluateAttack(it->Get())) {
            return true;
        }
    }

    for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == player_team && AiAttack_EvaluateAttack(it->Get())) {
            return true;
        }
    }

    return false;
}

void AiPlayer::RegisterReadyAndAbleUnits(SmartList<UnitInfo>* units) {
    for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
        if ((*it).team == player_team && Task_IsReadyToTakeOrders(it->Get()) && (*it).speed > 0) {
            TaskManager.EnqueueUnitForReactionCheck(*it);
        }
    }
}

bool AiPlayer::AreActionsPending() {
    return Ai_GetReactionState() == AI_REACTION_STATE_ANIMATIONS_ACTIVE || TaskManager.GetRemindersCount() > 0;
}

bool AiPlayer::IsDemoMode() {
    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER ||
            UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_REMOTE) {
            return false;
        }
    }

    return true;
}

void AiPlayer::RegisterIdleUnits() {
    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == player_team && !(*it).GetTask()) {
            if ((*it).GetBaseValues()->GetAttribute(ATTRIB_AMMO) > 0 || (*it).GetUnitType() == LIGHTPLT ||
                (*it).GetUnitType() == LANDPLT || (*it).GetUnitType() == SHIPYARD || (*it).GetUnitType() == AIRPLT ||
                (*it).GetUnitType() == TRAINHAL) {
                TaskManager.ClearUnitTasksAndRemindAvailable(it->Get());
            }
        }
    }

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).team == player_team && !(*it).GetTask()) {
            TaskManager.ClearUnitTasksAndRemindAvailable(it->Get());
        }
    }

    for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == player_team && !(*it).GetTask()) {
            TaskManager.ClearUnitTasksAndRemindAvailable(it->Get());
        }
    }
}

int32_t AiPlayer::GetTotalProjectedDamage(const SpottedUnit& target, int32_t caution_level, uint16_t team,
                                          SmartList<UnitInfo>* units) {
    int32_t result = 0;

    for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
        if ((*it).team == team) {
            result += AiPlayer_GetProjectedDamage(it->Get(), target, caution_level);
        }
    }

    return result;
}

// an area record by what the team knows of its attacker: a commando or submarine that the team does not see stays out
bool AiPlayer::IsAbleToAttack(const SpottedUnit& attacker, ResourceID target_type) {
    const ResourceID unit_type = attacker.GetUnitType();

    return attacker.GetAmmo() > 0 && !attacker.IsDisabled() && !attacker.IsIdle() && attacker.GetHits() > 0 &&
           Access_IsValidAttackTargetType(unit_type, target_type) && unit_type != LANDMINE && unit_type != SEAMINE &&
           unit_type != COMMANDO && unit_type != SUBMARNE;
}

WeightTable AiPlayer::GetWeightTable(ResourceID unit_type) {
    WeightTable result;

    switch (unit_type) {
        case FASTBOAT: {
            result = weight_table_fastboat;
        } break;

        case FIGHTER:
        case ALNPLANE:
        case AIRTRANS:
        case AWAC: {
            result = weight_table_aircrafts;
        } break;

        case CORVETTE: {
            result = weight_table_corvette;
        } break;

        case JUGGRNT:
        case BATTLSHP: {
            result = weight_table_battleships;
        } break;

        case SUBMARNE: {
            result = weight_table_submarine;
        } break;

        case MSSLBOAT: {
            result = weight_table_missileboat;
        } break;

        case SEATRANS:
        case CARGOSHP: {
            result = weight_table_support_ships;
        } break;

        case ALNTANK:
        case TANK: {
            result = weight_table_tanks;
        } break;

        case ALNASGUN:
        case ARTILLRY:
        case ROCKTLCH: {
            result = weight_table_assault_guns;
        } break;

        case BOMBER: {
            result = weight_table_bomber;
        } break;

        case MISSLLCH: {
            result = weight_table_missile_launcher;
        } break;

        case COMMANDO: {
            result = weight_table_commando;
        } break;

        case INFANTRY: {
            result = weight_table_infantry;
        } break;

        case SCOUT: {
            result = weight_table_scout;
        } break;

        case SP_FLAK:
        case ANTIAIR: {
            result = weight_table_air_defense;
        } break;

        case LANDMINE:
        case SEAMINE: {
            result = weight_table_generic;
        } break;

        case GUNTURRT:
        case ARTYTRRT:
        case ANTIMSSL: {
            result = weight_table_ground_defense;
        } break;

        case INVALID_ID: {
            WeightTable table;

            table += weight_table_air_defense;
            table += weight_table_bomber;
            table += weight_table_submarine;

            if (AiDifficulty_GetLevel(player_team) >= OPPONENT_TYPE_EXPERT) {
                table += weight_table_commando;
            }

            const bool adaptive_counter = Autoplay_GetSwitch(player_team, AUTOPLAY_SWITCH_ADAPTIVE_COUNTER, 0) == 1;
            const bool counter_build =
                !adaptive_counter && ((AiCommander_IsBuilderStrategy(strategy) && !Autoplay_IsOn()) ||
                                      (Autoplay_GetSwitch(player_team, AUTOPLAY_SWITCH_COUNTER_BUILD, 0) != 0));

            for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
                const ResourceID spotted_type = (*it).GetUnitType();
                UnitValues* const spotted_values = (*it).GetValues();

                table += GetWeightTable(spotted_type);

                if (counter_build && spotted_values && spotted_values->GetAttribute(ATTRIB_ATTACK) > 0) {
                    table += GetWeightTable(spotted_type);
                }
            }

            result = table;

        } break;

        default: {
            result = weight_table_generic;
        } break;
    }

    return result;
}

void AiPlayer::AddThreatToMineMap(int32_t grid_x, int32_t grid_y, int32_t range, int32_t damage_potential,
                                  int32_t factor) {
    Point position(grid_x, grid_y);
    Rect bounds;

    rect_init(&bounds, 0, 0, ResourceManager_MapSize.x, ResourceManager_MapSize.y);

    for (int32_t direction = 0; direction < 8; direction += 2) {
        for (int32_t i = 0; i < range; ++i) {
            position += DIRECTION_OFFSETS[direction];

            if (Access_IsInsideBounds(&bounds, &position)) {
                int8_t mine_value = mine_map[position.x][position.y];

                if (mine_value >= 0) {
                    SetMineMapEntry(position.x, position.y,
                                    (((damage_potential - mine_value) * factor) / 10) + mine_value);
                }
            }
        }
    }
}

void AiPlayer::MineSpotted(UnitInfo* unit) {
    if (mine_map) {
        Point position(unit->grid_x, unit->grid_y);
        int32_t base_attack = unit->GetBaseValues()->GetAttribute(ATTRIB_ATTACK);

        AddThreatToMineMap(position.x - 1, position.y + 1, 2, base_attack, 7);
        AddThreatToMineMap(position.x - 2, position.y + 2, 4, base_attack, 5);
        AddThreatToMineMap(position.x - 3, position.y + 3, 6, base_attack, 2);
        AddThreatToMineMap(position.x - 4, position.y + 4, 8, base_attack, 1);

        if (!find_mines_task) {
            find_mines_task = new (std::nothrow) TaskFindMines(player_team, position);

            TaskManager.AppendTask(*find_mines_task);
        }
    }
}

bool AiPlayer::IsSurfaceTypePresent(Point site, int32_t range, int32_t surface_type) {
    ZoneWalker walker(site, range);

    do {
        if (Access_GetModifiedSurfaceType(walker.GetGridX(), walker.GetGridY(), true) == surface_type) {
            return true;
        }

    } while (walker.FindNext());

    return false;
}

/* Strategies that suit a clan, the reverse of the choices in AiPlayer::SelectTeamClan(). */
static bool AiPlayer_IsClanStrategy(int32_t clan, int32_t strategy) {
    switch (clan) {
        case TEAM_CLAN_THE_CHOSEN:
            return strategy == AI_STRATEGY_AIR;

        case TEAM_CLAN_CRIMSON_PATH:
            return strategy == AI_STRATEGY_SEA || strategy == AI_STRATEGY_ESPIONAGE;

        case TEAM_CLAN_VON_GRIFFIN:
            return strategy == AI_STRATEGY_COMBINED_ARMS || strategy == AI_STRATEGY_ESPIONAGE;

        case TEAM_CLAN_AYERS_HAND:
            return strategy == AI_STRATEGY_MISSILES || strategy == AI_STRATEGY_COMBINED_ARMS;

        case TEAM_CLAN_MUSASHI:
            return strategy == AI_STRATEGY_TANK_HORDE || strategy == AI_STRATEGY_COMBINED_ARMS;

        case TEAM_CLAN_SACRED_EIGHTS:
            return strategy == AI_STRATEGY_SCOUT_HORDE || strategy == AI_STRATEGY_FAST_ATTACK;

        case TEAM_CLAN_7_KNIGHTS:
            return strategy == AI_STRATEGY_DEFENSIVE || strategy == AI_STRATEGY_FORTRESS;

        case TEAM_CLAN_AXIS_INC:
            return strategy == AI_STRATEGY_DEFENSIVE || strategy == AI_STRATEGY_MISSILES ||
                   strategy == AI_STRATEGY_AIR || strategy == AI_STRATEGY_SEA ||
                   strategy == AI_STRATEGY_COMBINED_ARMS || strategy == AI_STRATEGY_FORTRESS;

        default:
            return true;
    }
}

int32_t AiPlayer::SelectTeamClan() {
    int32_t team_clan{Ai_GetChosenClan(player_team)};

    /* a clan the player chose for this computer team stays, the strategy was picked to suit it */
    switch (team_clan != TEAM_CLAN_RANDOM ? AI_STRATEGY_RANDOM : strategy) {
        case AI_STRATEGY_RANDOM: {
        } break;

        case AI_STRATEGY_DEFENSIVE:
        case AI_STRATEGY_FORTRESS:
        case AI_STRATEGY_VANGUARD:
        case AI_STRATEGY_APEX:
        case AI_STRATEGY_SOVEREIGN:
        case AI_STRATEGY_BUILDER:
        case AI_STRATEGY_CREEPER: {
            if (Randomizer_Generate(7)) {
                team_clan = TEAM_CLAN_7_KNIGHTS;

            } else {
                team_clan = TEAM_CLAN_AXIS_INC;
            }
        } break;

        case AI_STRATEGY_MISSILES: {
            if (Randomizer_Generate(7)) {
                team_clan = TEAM_CLAN_AYERS_HAND;

            } else {
                team_clan = TEAM_CLAN_AXIS_INC;
            }
        } break;

        case AI_STRATEGY_AIR: {
            if (Randomizer_Generate(7)) {
                team_clan = TEAM_CLAN_THE_CHOSEN;

            } else {
                team_clan = TEAM_CLAN_AXIS_INC;
            }
        } break;

        case AI_STRATEGY_SEA: {
            if (Randomizer_Generate(7)) {
                team_clan = TEAM_CLAN_CRIMSON_PATH;

            } else {
                team_clan = TEAM_CLAN_AXIS_INC;
            }
        } break;

        case AI_STRATEGY_SCOUT_HORDE: {
            team_clan = TEAM_CLAN_SACRED_EIGHTS;
        } break;

        case AI_STRATEGY_TANK_HORDE: {
            team_clan = TEAM_CLAN_MUSASHI;
        } break;

        case AI_STRATEGY_FAST_ATTACK: {
            team_clan = TEAM_CLAN_SACRED_EIGHTS;
        } break;

        case AI_STRATEGY_COMBINED_ARMS: {
            if (Randomizer_Generate(7)) {
                team_clan = TEAM_CLAN_VON_GRIFFIN + Randomizer_Generate(3);

            } else {
                team_clan = TEAM_CLAN_AXIS_INC;
            }
        } break;

        case AI_STRATEGY_ESPIONAGE: {
            if (Randomizer_Generate(7)) {
                team_clan = TEAM_CLAN_CRIMSON_PATH;

            } else {
                team_clan = TEAM_CLAN_VON_GRIFFIN;
            }
        } break;

        default: {
            SDL_assert(0);
        } break;
    }

    ResourceManager_GetSettings()->SetNumericValue(menu_team_clan_setting[player_team], team_clan);

    SDL_Log("AI: team %i plays clan %i%s with strategy %i%s.", player_team, team_clan,
            Ai_GetChosenClan(player_team) != TEAM_CLAN_RANDOM ? " (chosen by the player)" : "", strategy,
            Ai_GetChosenStrategy(player_team) == strategy ? " (chosen by the player)" : "");

    ResourceManager_InitClanUnitValues(player_team);

    return team_clan;
}

void AiPlayer::RollGreenhouseRatio() {
    switch (strategy) {
        case AI_STRATEGY_DEFENSIVE:
        case AI_STRATEGY_FORTRESS:
        case AI_STRATEGY_VANGUARD:
        case AI_STRATEGY_APEX:
        case AI_STRATEGY_SOVEREIGN:
        case AI_STRATEGY_BUILDER:
        case AI_STRATEGY_CREEPER:
        case AI_STRATEGY_AIR:
        case AI_STRATEGY_SEA: {
            greenhouse_ratio = Randomizer_Generate(6) + 7;
        } break;

        case AI_STRATEGY_SCOUT_HORDE:
        case AI_STRATEGY_TANK_HORDE: {
            greenhouse_ratio = 5;
        } break;

        case AI_STRATEGY_MISSILES:
        case AI_STRATEGY_FAST_ATTACK:
        case AI_STRATEGY_COMBINED_ARMS:
        case AI_STRATEGY_ESPIONAGE: {
            greenhouse_ratio = Randomizer_Generate(4) + 4;
        } break;

        default: {
            greenhouse_ratio = 0;
        } break;
    }
}

void AiPlayer::RollMinefieldDensity() {
    if (AiDifficulty_GetLevel(player_team) >= OPPONENT_TYPE_AVERAGE) {
        switch (strategy) {
            case AI_STRATEGY_AIR:
            case AI_STRATEGY_SEA: {
                if (Randomizer_Generate(100) + 1 < 50) {
                    minefield_density = (Randomizer_Generate(5) + Randomizer_Generate(5)) * 6;

                } else {
                    minefield_density = 0;
                }
            } break;

            case AI_STRATEGY_DEFENSIVE:
            case AI_STRATEGY_FORTRESS:
            case AI_STRATEGY_VANGUARD:
            case AI_STRATEGY_APEX:
            case AI_STRATEGY_SOVEREIGN:
            case AI_STRATEGY_BUILDER:
            case AI_STRATEGY_CREEPER: {
                minefield_density = (Randomizer_Generate(7) + Randomizer_Generate(7)) * 12;
            } break;

            case AI_STRATEGY_SCOUT_HORDE:
            case AI_STRATEGY_TANK_HORDE: {
                minefield_density = 0;
            } break;

            case AI_STRATEGY_MISSILES:
            case AI_STRATEGY_FAST_ATTACK:
            case AI_STRATEGY_COMBINED_ARMS:
            case AI_STRATEGY_ESPIONAGE: {
                if (Randomizer_Generate(100) + 1 < 25) {
                    minefield_density = (Randomizer_Generate(5) + Randomizer_Generate(5)) * 6;

                } else {
                    minefield_density = 0;
                }
            } break;
        }

    } else {
        minefield_density = 0;
    }
}

bool AiPlayer::AddUnitToTeamMissionSupplies(ResourceID unit_type, uint16_t supplies) {
    TeamMissionSupplies* mission_supplies = &UnitsManager_TeamMissionSupplies[player_team];
    int32_t build_cost = Ai_GetNormalRateBuildCost(unit_type, player_team);
    bool result;

    if (Builder_IsBuildable(player_team, unit_type) && mission_supplies->units.GetCount() < 20) {
        if (build_cost <= mission_supplies->team_gold) {
            if (supplies > (mission_supplies->team_gold - build_cost) * 5) {
                supplies = (mission_supplies->team_gold - build_cost) * 5;
            }

            mission_supplies->units.PushBack(&unit_type);
            mission_supplies->cargos.PushBack(&supplies);

            mission_supplies->team_gold -= supplies / 5 + build_cost;

            result = true;

        } else {
            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

int32_t AiPlayer::GetVictoryConditionsFactor() {
    int32_t result;

    if (ini_setting_victory_type != VICTORY_TYPE_DURATION) {
        result = 2;

    } else if (ini_setting_victory_limit < 100) {
        result = 0;

    } else if (ini_setting_victory_limit < 200) {
        result = 1;

    } else {
        result = 2;
    }

    return result;
}

void AiPlayer::RollTeamMissionSupplies(int32_t clan) {
    TeamMissionSupplies* mission_supplies = &UnitsManager_TeamMissionSupplies[player_team];
    ResourceID unit_type;
    uint16_t cargo;

    auto clans = ResourceManager_GetClans();
    std::string clan_id =
        ResourceManager_GetClanID(static_cast<TeamClanType>(UnitsManager_TeamInfo[player_team].team_clan));

    mission_supplies->team_gold = ResourceManager_GetSettings()->GetNumericValue("start_gold");

    if (clans) {
        mission_supplies->team_gold += clans->GetCredits(clan_id);
    }

    mission_supplies->units.Clear();
    mission_supplies->cargos.Clear();

    auto mission_manager = ResourceManager_GetMissionManager();

    if (mission_manager && mission_manager->GetGameRulesHandler()) {
        if (!mission_manager->GetGameRulesHandler()->GetMissionLoadout(player_team, clan_id, *mission_supplies)) {
            /* There is no error reporting from RollTeamMissionSupplies */
            SDL_assert(0);
        }
    }

    /* a loadout the player chose for this computer team replaces its own shopping */
    if (AiLoadout_Apply(player_team, *mission_supplies)) {
        return;
    }

    switch (strategy) {
        case AI_STRATEGY_FORTRESS: {
            /* mines first and many builders, no army: surveyors, constructors with a little material for the first
             * mines, a scanner, a few upgrades and engineers with the rest of the gold */
            AddUnitToTeamMissionSupplies(SURVEYOR, 0);
            AddUnitToTeamMissionSupplies(SURVEYOR, 0);

            for (int32_t i = 0; i < 3; ++i) {
                AddUnitToTeamMissionSupplies(CONSTRCT, 20);
            }

            AddUnitToTeamMissionSupplies(SCANNER, 0);

            ChooseInitialUpgrades(mission_supplies->team_gold / 8);

            while (AddUnitToTeamMissionSupplies(ENGINEER, 8)) {
            }
        } break;

        case AI_STRATEGY_BUILDER:
        case AI_STRATEGY_CREEPER: {
            /* Modeled after the Engineers Full opening: surveyor + scout, builder-heavy core with cargo,
             * upgrades for radar scan, gun/missile turrets, and builder speed, then more builders with any spare gold.
             */
            const int32_t opening_rules = AiOpening_GetRules(player_team);
            const int32_t constructor_load = Opening_GetStartLoad(opening_rules, CONSTRCT);
            const int32_t engineer_load = Opening_GetStartLoad(opening_rules, ENGINEER);

            AddUnitToTeamMissionSupplies(SCOUT, 0);
            AddUnitToTeamMissionSupplies(SURVEYOR, 0);

            if (clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(CONSTRCT, constructor_load);
                AddUnitToTeamMissionSupplies(CONSTRCT, constructor_load);
            }

            for (int32_t i = 0; i < 4; ++i) {
                if (!AddUnitToTeamMissionSupplies(ENGINEER, engineer_load)) {
                    break;
                }
            }

            ChooseInitialUpgrades((mission_supplies->team_gold * 3) / 4);

            while (AddUnitToTeamMissionSupplies(ENGINEER, engineer_load)) {
            }

            while (AddUnitToTeamMissionSupplies(ENGINEER, 8)) {
            }
        } break;

        case AI_STRATEGY_DEFENSIVE:
        case AI_STRATEGY_VANGUARD:
        case AI_STRATEGY_APEX:
        case AI_STRATEGY_SOVEREIGN: {
            if (clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(ENGINEER, 0);
            }

            AddUnitToTeamMissionSupplies(SCANNER, 0);
            AddUnitToTeamMissionSupplies(MISSLLCH, 0);

            if (clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(ENGINEER, 0);
            }

            AddUnitToTeamMissionSupplies(TANK, 0);

            if (clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(CONSTRCT, 8);
            }

            ChooseInitialUpgrades(((Randomizer_Generate(5) + 4) * mission_supplies->team_gold) / 16);

            if (GetVictoryConditionsFactor() > 1) {
                AddUnitToTeamMissionSupplies(SURVEYOR, 0);
            }

            AddUnitToTeamMissionSupplies(MINELAYR, 16);

            if (GetVictoryConditionsFactor() > 1) {
                while (AddUnitToTeamMissionSupplies(ENGINEER, 8)) {
                    AddUnitToTeamMissionSupplies(ENGINEER, 24);
                    AddUnitToTeamMissionSupplies(CONSTRCT, 20);
                }

            } else {
                AddUnitToTeamMissionSupplies(SCOUT, 0);
                ChooseInitialUpgrades(mission_supplies->team_gold / 2);

                if (AiDifficulty_GetLevel(player_team) >= OPPONENT_TYPE_AVERAGE) {
                    while (AddUnitToTeamMissionSupplies(TANK, 0)) {
                    }

                } else {
                    while (AddUnitToTeamMissionSupplies(TANK, 0)) {
                        AddUnitToTeamMissionSupplies(MISSLLCH, 0);
                    }
                }
            }
        } break;

        case AI_STRATEGY_MISSILES: {
            AddUnitToTeamMissionSupplies(SCANNER, 0);
            AddUnitToTeamMissionSupplies(MISSLLCH, 0);
            AddUnitToTeamMissionSupplies(TANK, 0);

            if (clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(ENGINEER, 0);
            }

            AddUnitToTeamMissionSupplies(SCOUT, 0);

            if (GetVictoryConditionsFactor() > 0 && clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(CONSTRCT, 0);
            }

            ChooseInitialUpgrades(((Randomizer_Generate(5) + 4) * mission_supplies->team_gold) / 16);

            if (GetVictoryConditionsFactor() > 0 && clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(ENGINEER, 0);
            }

            AddUnitToTeamMissionSupplies(MISSLLCH, 0);

            if (GetVictoryConditionsFactor() > 1) {
                AddUnitToTeamMissionSupplies(SURVEYOR, 0);
            }

            while (AddUnitToTeamMissionSupplies(TANK, 0)) {
                if (GetVictoryConditionsFactor() > 1) {
                    AddUnitToTeamMissionSupplies(CONSTRCT, 20);
                    AddUnitToTeamMissionSupplies(ENGINEER, 8);
                }

                AddUnitToTeamMissionSupplies(MISSLLCH, 0);
            }
        } break;

        case AI_STRATEGY_AIR: {
            AddUnitToTeamMissionSupplies(SCOUT, 0);
            AddUnitToTeamMissionSupplies(SCANNER, 0);
            AddUnitToTeamMissionSupplies(MISSLLCH, 0);

            if (GetVictoryConditionsFactor() > 0 && clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(CONSTRCT, 4);
            }

            if (clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(ENGINEER, 8);
            }

            ChooseInitialUpgrades(((Randomizer_Generate(4) + 1) * mission_supplies->team_gold) / 16);

            AddUnitToTeamMissionSupplies(SCOUT, 0);

            if (GetVictoryConditionsFactor() > 1) {
                AddUnitToTeamMissionSupplies(SURVEYOR, 0);

                if (clan != TEAM_CLAN_AXIS_INC) {
                    AddUnitToTeamMissionSupplies(CONSTRCT, 40);
                    AddUnitToTeamMissionSupplies(ENGINEER, 8);
                }
            }

            AddUnitToTeamMissionSupplies(SCOUT, 0);

            if (GetVictoryConditionsFactor() > 1) {
                while (AddUnitToTeamMissionSupplies(CONSTRCT, 40)) {
                }

            } else {
                ChooseInitialUpgrades(mission_supplies->team_gold / 2);

                while (AddUnitToTeamMissionSupplies(MISSLLCH, 0)) {
                }
            }
        } break;

        case AI_STRATEGY_SEA: {
            AddUnitToTeamMissionSupplies(SCANNER, 0);
            AddUnitToTeamMissionSupplies(MISSLLCH, 0);

            if (clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(ENGINEER, 0);
            }

            if (GetVictoryConditionsFactor() > 0 && clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(CONSTRCT, 0);
            }

            ChooseInitialUpgrades(((Randomizer_Generate(4) + 1) * mission_supplies->team_gold) / 16);

            AddUnitToTeamMissionSupplies(SP_FLAK, 0);
            AddUnitToTeamMissionSupplies(SCOUT, 0);

            if (GetVictoryConditionsFactor() > 0 && clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(ENGINEER, 0);
            }

            if (GetVictoryConditionsFactor() > 1) {
                AddUnitToTeamMissionSupplies(SURVEYOR, 0);
                AddUnitToTeamMissionSupplies(CONSTRCT, 40);
            }

            AddUnitToTeamMissionSupplies(SCOUT, 0);

            if (GetVictoryConditionsFactor() > 1) {
                AddUnitToTeamMissionSupplies(ENGINEER, 8);
            }

            AddUnitToTeamMissionSupplies(SCOUT, 0);

            if (GetVictoryConditionsFactor() > 1) {
                while (AddUnitToTeamMissionSupplies(CONSTRCT, 40)) {
                }

            } else {
                ChooseInitialUpgrades(mission_supplies->team_gold / 2);

                while (AddUnitToTeamMissionSupplies(SCOUT, 0)) {
                }
            }
        } break;

        case AI_STRATEGY_SCOUT_HORDE: {
            if (clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(ENGINEER, 0);
            }

            ChooseInitialUpgrades(((Randomizer_Generate(4) + 2) * mission_supplies->team_gold) / 8);

            while (AddUnitToTeamMissionSupplies(SCOUT, 0)) {
            }
        } break;

        case AI_STRATEGY_TANK_HORDE: {
            AddUnitToTeamMissionSupplies(SCANNER, 0);
            AddUnitToTeamMissionSupplies(SCOUT, 0);
            AddUnitToTeamMissionSupplies(TANK, 0);
            AddUnitToTeamMissionSupplies(SCOUT, 0);
            AddUnitToTeamMissionSupplies(TANK, 0);
            AddUnitToTeamMissionSupplies(SCOUT, 0);
            AddUnitToTeamMissionSupplies(TANK, 0);
            AddUnitToTeamMissionSupplies(REPAIR, 0);

            ChooseInitialUpgrades(((Randomizer_Generate(6) + 1) * mission_supplies->team_gold) / 8);

            AddUnitToTeamMissionSupplies(TANK, 0);
            AddUnitToTeamMissionSupplies(TANK, 0);

            if (GetVictoryConditionsFactor() > 1) {
                AddUnitToTeamMissionSupplies(ENGINEER, 0);
            }

            while (AddUnitToTeamMissionSupplies(TANK, 0)) {
            }
        } break;

        case AI_STRATEGY_FAST_ATTACK: {
            if (clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(ENGINEER, 0);
            }

            AddUnitToTeamMissionSupplies(SCOUT, 0);
            AddUnitToTeamMissionSupplies(ARTILLRY, 0);
            AddUnitToTeamMissionSupplies(SCOUT, 0);
            AddUnitToTeamMissionSupplies(ARTILLRY, 0);

            if (GetVictoryConditionsFactor() > 0 && clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(CONSTRCT, 0);
            }

            ChooseInitialUpgrades(((Randomizer_Generate(5) + 3) * mission_supplies->team_gold) / 12);

            if (GetVictoryConditionsFactor() > 0 && clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(ENGINEER, 0);
            }

            if (GetVictoryConditionsFactor() > 1) {
                AddUnitToTeamMissionSupplies(SURVEYOR, 0);
            }

            while (AddUnitToTeamMissionSupplies(SCOUT, 0)) {
                AddUnitToTeamMissionSupplies(ARTILLRY, 0);
                AddUnitToTeamMissionSupplies(SCOUT, 0);
                AddUnitToTeamMissionSupplies(ARTILLRY, 0);

                if (GetVictoryConditionsFactor() > 1) {
                    AddUnitToTeamMissionSupplies(CONSTRCT, 20);
                    AddUnitToTeamMissionSupplies(ENGINEER, 8);
                }
            }

        } break;

        case AI_STRATEGY_COMBINED_ARMS: {
            AddUnitToTeamMissionSupplies(SCANNER, 0);
            AddUnitToTeamMissionSupplies(MISSLLCH, 0);
            AddUnitToTeamMissionSupplies(TANK, 0);
            AddUnitToTeamMissionSupplies(SCOUT, 0);

            if (clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(ENGINEER, 0);
            }

            if (GetVictoryConditionsFactor() > 0 && clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(CONSTRCT, 0);
            }

            if (GetVictoryConditionsFactor() > 1) {
                AddUnitToTeamMissionSupplies(SURVEYOR, 0);
            }

            AddUnitToTeamMissionSupplies(MISSLLCH, 0);
            AddUnitToTeamMissionSupplies(TANK, 0);

            ChooseInitialUpgrades(((Randomizer_Generate(10) + 3) * mission_supplies->team_gold) / 16);

            while (AddUnitToTeamMissionSupplies(SCOUT, 0)) {
                if (GetVictoryConditionsFactor() > 1) {
                    AddUnitToTeamMissionSupplies(CONSTRCT, 20);
                    AddUnitToTeamMissionSupplies(ENGINEER, 8);
                }

                AddUnitToTeamMissionSupplies(MISSLLCH, 0);
                AddUnitToTeamMissionSupplies(TANK, 0);
            }
        } break;

        case AI_STRATEGY_ESPIONAGE: {
            if (clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(ENGINEER, 0);
            }

            AddUnitToTeamMissionSupplies(SCANNER, 0);
            AddUnitToTeamMissionSupplies(MISSLLCH, 0);
            AddUnitToTeamMissionSupplies(SCOUT, 0);

            if (GetVictoryConditionsFactor() > 0 && clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(CONSTRCT, 0);
            }

            ChooseInitialUpgrades(((Randomizer_Generate(11) + 2) * mission_supplies->team_gold) / 16);

            if (GetVictoryConditionsFactor() > 0 && clan != TEAM_CLAN_AXIS_INC) {
                AddUnitToTeamMissionSupplies(ENGINEER, 0);
            }

            if (GetVictoryConditionsFactor() > 1) {
                AddUnitToTeamMissionSupplies(SURVEYOR, 0);
            }

            if (GetVictoryConditionsFactor() > 1) {
                while (AddUnitToTeamMissionSupplies(CONSTRCT, 20)) {
                }

            } else {
                while (AddUnitToTeamMissionSupplies(TANK, 0)) {
                    AddUnitToTeamMissionSupplies(MISSLLCH, 0);
                }
            }
        } break;
    }

    ChooseInitialUpgrades(mission_supplies->team_gold);
}

/* Adds the upgrade of the attribute of the type to the orders, unless they hold it already.
 */
static void AiPlayer_AddBuildOrderOnce(SmartObjectArray<BuildOrder>& build_orders, ResourceID unit_type,
                                       int32_t attribute) {
    bool is_listed = false;

    for (uint32_t i = 0; i < build_orders.GetCount() && !is_listed; ++i) {
        is_listed = build_orders[i]->unit_type == unit_type && build_orders[i]->primary_attribute == attribute;
    }

    if (!is_listed) {
        BuildOrder order(attribute, unit_type);

        build_orders.PushBack(&order);
    }
}

/* Adds the upgrade of the attribute of the type to the orders when the team can build the type. A covert
 * reconnaissance type gets Scan and Speed side by side, so that the orders weigh the two by their cost: its scan keeps
 * it out of sight, and hit and hide spends its speed.
 */
void AiPlayer::AddBuildOrder(SmartObjectArray<BuildOrder>* build_orders, uint16_t team, ResourceID unit_type,
                             int32_t attribute) {
    if (Builder_IsBuildable(team, unit_type)) {
        AiPlayer_AddBuildOrderOnce(*build_orders, unit_type, attribute);

        if ((attribute == ATTRIB_SCAN || attribute == ATTRIB_SPEED) &&
            TaskStealthManager::IsReconUnitType(team, unit_type)) {
            AiPlayer_AddBuildOrderOnce(*build_orders, unit_type,
                                       (attribute == ATTRIB_SCAN) ? ATTRIB_SPEED : ATTRIB_SCAN);
        }
    }
}

void AiPlayer::CheckReconnaissanceNeeds(SmartObjectArray<BuildOrder>* build_orders, ResourceID unit_type, bool mode) {
    TeamUnits* team_units = UnitsManager_TeamInfo[player_team].team_units;
    int32_t unit_range_max = 0;
    int32_t unit_scan = team_units->GetBaseUnitValues(unit_type)->GetAttribute(ATTRIB_SCAN);

    // ranges come from the armed enemy units the team has spotted, never from the enemies' unit tables
    for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
        if (IsEnemyTeam((*it).GetUnitTeam())) {
            UnitValues* unit_values = (*it).GetValues();

            if (unit_values->GetAttribute(ATTRIB_ATTACK) > 0 && (mode || unit_values->GetAttribute(ATTRIB_SPEED)) &&
                Access_IsValidAttackTargetType((*it).GetUnitType(), unit_type)) {
                if (team_units->GetBaseUnitValues((*it).GetUnitType())->GetAttribute(ATTRIB_RANGE) > unit_scan) {
                    // do not compete with units that are in another league
                    continue;
                }

                unit_range_max = std::max(unit_range_max, unit_values->GetAttribute(ATTRIB_RANGE) + 1);
            }
        }
    }

    if (unit_range_max >
        UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[player_team], unit_type)->GetAttribute(ATTRIB_SCAN)) {
        AddBuildOrder(build_orders, player_team, unit_type, ATTRIB_SCAN);
    }
}

int32_t AiPlayer::GetMaxSpottedScan(ResourceID unit_type) {
    int32_t result = 0;

    for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == unit_type && IsEnemyTeam((*it).GetUnitTeam())) {
            result = std::max(result, (*it).GetValues()->GetAttribute(ATTRIB_SCAN));
        }
    }

    return result;
}

SmartObjectArray<BuildOrder> AiPlayer::ChooseStrategicBuildOrders(bool mode) {
    SmartObjectArray<BuildOrder> build_orders;

    if (mode) {
        switch (strategy) {
            case AI_STRATEGY_MISSILES:
            case AI_STRATEGY_COMBINED_ARMS: {
                CheckReconnaissanceNeeds(&build_orders, SCANNER, false);
            } break;

            case AI_STRATEGY_AIR: {
                CheckReconnaissanceNeeds(&build_orders, AWAC, true);
            } break;

            case AI_STRATEGY_SEA: {
                CheckReconnaissanceNeeds(&build_orders, FASTBOAT, true);
            } break;
        }
    }

    if (!build_orders->GetCount()) {
        switch (strategy) {
            case AI_STRATEGY_BUILDER:
            case AI_STRATEGY_CREEPER: {
                AddBuildOrder(&build_orders, player_team, RADAR, ATTRIB_SCAN);
                AddBuildOrder(&build_orders, player_team, ANTIMSSL, ATTRIB_RANGE);
                AddBuildOrder(&build_orders, player_team, ANTIMSSL, ATTRIB_ATTACK);
                AddBuildOrder(&build_orders, player_team, GUNTURRT, ATTRIB_RANGE);
                AddBuildOrder(&build_orders, player_team, GUNTURRT, ATTRIB_ATTACK);
                AddBuildOrder(&build_orders, player_team, GUNTURRT, ATTRIB_ARMOR);
                AddBuildOrder(&build_orders, player_team, GUNTURRT, ATTRIB_HITS);
                AddBuildOrder(&build_orders, player_team, ANTIMSSL, ATTRIB_ARMOR);
                AddBuildOrder(&build_orders, player_team, ANTIMSSL, ATTRIB_HITS);
                AddBuildOrder(&build_orders, player_team, CONSTRCT, ATTRIB_SPEED);
                AddBuildOrder(&build_orders, player_team, ENGINEER, ATTRIB_SPEED);
                AddBuildOrder(&build_orders, player_team, SURVEYOR, ATTRIB_SPEED);

                if (!mode) {
                    AddBuildOrder(&build_orders, player_team, GUNTURRT, ATTRIB_ROUNDS);
                    AddBuildOrder(&build_orders, player_team, ANTIAIR, ATTRIB_ROUNDS);
                    AddBuildOrder(&build_orders, player_team, ANTIAIR, ATTRIB_RANGE);
                    AddBuildOrder(&build_orders, player_team, ANTIAIR, ATTRIB_ATTACK);
                }
            } break;

            case AI_STRATEGY_DEFENSIVE:
            case AI_STRATEGY_FORTRESS:
            case AI_STRATEGY_VANGUARD:
            case AI_STRATEGY_APEX:
            case AI_STRATEGY_SOVEREIGN: {
                AddBuildOrder(&build_orders, player_team, ANTIMSSL, ATTRIB_RANGE);
                AddBuildOrder(&build_orders, player_team, ANTIMSSL, ATTRIB_ATTACK);

                if (!mode) {
                    AddBuildOrder(&build_orders, player_team, RADAR, ATTRIB_SCAN);

                    AddBuildOrder(&build_orders, player_team, GUNTURRT, ATTRIB_ATTACK);
                    AddBuildOrder(&build_orders, player_team, GUNTURRT, ATTRIB_ROUNDS);
                    AddBuildOrder(&build_orders, player_team, GUNTURRT, ATTRIB_ARMOR);
                    AddBuildOrder(&build_orders, player_team, GUNTURRT, ATTRIB_HITS);
                    AddBuildOrder(&build_orders, player_team, GUNTURRT, ATTRIB_RANGE);

                    AddBuildOrder(&build_orders, player_team, ANTIAIR, ATTRIB_ROUNDS);
                    AddBuildOrder(&build_orders, player_team, ANTIAIR, ATTRIB_RANGE);
                    AddBuildOrder(&build_orders, player_team, ANTIAIR, ATTRIB_ATTACK);
                }

            } break;

            case AI_STRATEGY_MISSILES: {
                AddBuildOrder(&build_orders, player_team, MISSLLCH, ATTRIB_RANGE);

                if (!mode) {
                    AddBuildOrder(&build_orders, player_team, SCANNER, ATTRIB_SCAN);

                    AddBuildOrder(&build_orders, player_team, MISSLLCH, ATTRIB_ATTACK);

                    AddBuildOrder(&build_orders, player_team, SCANNER, ATTRIB_SPEED);

                    AddBuildOrder(&build_orders, player_team, MISSLLCH, ATTRIB_SPEED);

                    AddBuildOrder(&build_orders, player_team, MSSLBOAT, ATTRIB_RANGE);
                    AddBuildOrder(&build_orders, player_team, MSSLBOAT, ATTRIB_ATTACK);
                    AddBuildOrder(&build_orders, player_team, MSSLBOAT, ATTRIB_SPEED);

                    AddBuildOrder(&build_orders, player_team, FASTBOAT, ATTRIB_SCAN);
                    AddBuildOrder(&build_orders, player_team, FASTBOAT, ATTRIB_SPEED);
                }
            } break;

            case AI_STRATEGY_AIR: {
                AddBuildOrder(&build_orders, player_team, FIGHTER, ATTRIB_ATTACK);
                AddBuildOrder(&build_orders, player_team, FIGHTER, ATTRIB_RANGE);

                AddBuildOrder(&build_orders, player_team, BOMBER, ATTRIB_ATTACK);

                if (!mode) {
                    AddBuildOrder(&build_orders, player_team, FIGHTER, ATTRIB_ROUNDS);
                    AddBuildOrder(&build_orders, player_team, FIGHTER, ATTRIB_HITS);
                    AddBuildOrder(&build_orders, player_team, FIGHTER, ATTRIB_ARMOR);

                    AddBuildOrder(&build_orders, player_team, AWAC, ATTRIB_SCAN);

                    AddBuildOrder(&build_orders, player_team, BOMBER, ATTRIB_ROUNDS);
                    AddBuildOrder(&build_orders, player_team, BOMBER, ATTRIB_HITS);
                    AddBuildOrder(&build_orders, player_team, BOMBER, ATTRIB_ARMOR);
                }

            } break;

            case AI_STRATEGY_SEA: {
                AddBuildOrder(&build_orders, player_team, BATTLSHP, ATTRIB_ATTACK);
                AddBuildOrder(&build_orders, player_team, BATTLSHP, ATTRIB_ARMOR);
                AddBuildOrder(&build_orders, player_team, BATTLSHP, ATTRIB_HITS);

                AddBuildOrder(&build_orders, player_team, MSSLBOAT, ATTRIB_RANGE);

                if (!mode) {
                    AddBuildOrder(&build_orders, player_team, SUBMARNE, ATTRIB_ATTACK);
                    AddBuildOrder(&build_orders, player_team, SUBMARNE, ATTRIB_SCAN);

                    AddBuildOrder(&build_orders, player_team, BATTLSHP, ATTRIB_ROUNDS);

                    AddBuildOrder(&build_orders, player_team, MSSLBOAT, ATTRIB_ATTACK);

                    AddBuildOrder(&build_orders, player_team, FASTBOAT, ATTRIB_ATTACK);
                    AddBuildOrder(&build_orders, player_team, FASTBOAT, ATTRIB_ROUNDS);
                    AddBuildOrder(&build_orders, player_team, FASTBOAT, ATTRIB_RANGE);
                    AddBuildOrder(&build_orders, player_team, FASTBOAT, ATTRIB_SPEED);
                    AddBuildOrder(&build_orders, player_team, FASTBOAT, ATTRIB_SCAN);

                    AddBuildOrder(&build_orders, player_team, CORVETTE, ATTRIB_ATTACK);
                    AddBuildOrder(&build_orders, player_team, CORVETTE, ATTRIB_ROUNDS);
                    AddBuildOrder(&build_orders, player_team, CORVETTE, ATTRIB_SPEED);
                    AddBuildOrder(&build_orders, player_team, CORVETTE, ATTRIB_SCAN);
                }

            } break;

            case AI_STRATEGY_SCOUT_HORDE: {
                AddBuildOrder(&build_orders, player_team, SCOUT, ATTRIB_ATTACK);
                AddBuildOrder(&build_orders, player_team, SCOUT, ATTRIB_ARMOR);
                AddBuildOrder(&build_orders, player_team, SCOUT, ATTRIB_HITS);
                AddBuildOrder(&build_orders, player_team, SCOUT, ATTRIB_SPEED);
            } break;

            case AI_STRATEGY_TANK_HORDE: {
                AddBuildOrder(&build_orders, player_team, SCOUT, ATTRIB_SPEED);

                AddBuildOrder(&build_orders, player_team, TANK, ATTRIB_ATTACK);
                AddBuildOrder(&build_orders, player_team, TANK, ATTRIB_ROUNDS);
                AddBuildOrder(&build_orders, player_team, TANK, ATTRIB_HITS);
                AddBuildOrder(&build_orders, player_team, TANK, ATTRIB_ARMOR);
                AddBuildOrder(&build_orders, player_team, TANK, ATTRIB_SPEED);

                if (!mode) {
                    AddBuildOrder(&build_orders, player_team, TANK, ATTRIB_RANGE);
                }
            } break;

            case AI_STRATEGY_FAST_ATTACK: {
                AddBuildOrder(&build_orders, player_team, SCOUT, ATTRIB_SCAN);

                AddBuildOrder(&build_orders, player_team, ARTILLRY, ATTRIB_ATTACK);
                AddBuildOrder(&build_orders, player_team, ARTILLRY, ATTRIB_ROUNDS);
                AddBuildOrder(&build_orders, player_team, ARTILLRY, ATTRIB_RANGE);

                if (!mode) {
                    AddBuildOrder(&build_orders, player_team, ARTILLRY, ATTRIB_SPEED);

                    AddBuildOrder(&build_orders, player_team, SCOUT, ATTRIB_ATTACK);
                    AddBuildOrder(&build_orders, player_team, SCOUT, ATTRIB_SPEED);

                    AddBuildOrder(&build_orders, player_team, SP_FLAK, ATTRIB_ATTACK);
                    AddBuildOrder(&build_orders, player_team, SP_FLAK, ATTRIB_ROUNDS);
                    AddBuildOrder(&build_orders, player_team, SP_FLAK, ATTRIB_RANGE);
                    AddBuildOrder(&build_orders, player_team, SP_FLAK, ATTRIB_SPEED);

                    AddBuildOrder(&build_orders, player_team, BOMBER, ATTRIB_ATTACK);

                    AddBuildOrder(&build_orders, player_team, FASTBOAT, ATTRIB_ATTACK);
                    AddBuildOrder(&build_orders, player_team, FASTBOAT, ATTRIB_ROUNDS);
                    AddBuildOrder(&build_orders, player_team, FASTBOAT, ATTRIB_RANGE);
                    AddBuildOrder(&build_orders, player_team, FASTBOAT, ATTRIB_SPEED);
                    AddBuildOrder(&build_orders, player_team, FASTBOAT, ATTRIB_SCAN);

                    AddBuildOrder(&build_orders, player_team, CORVETTE, ATTRIB_RANGE);
                    AddBuildOrder(&build_orders, player_team, CORVETTE, ATTRIB_ROUNDS);
                    AddBuildOrder(&build_orders, player_team, CORVETTE, ATTRIB_ATTACK);
                    AddBuildOrder(&build_orders, player_team, CORVETTE, ATTRIB_SPEED);
                    AddBuildOrder(&build_orders, player_team, CORVETTE, ATTRIB_SCAN);
                }
            } break;

            case AI_STRATEGY_COMBINED_ARMS: {
                AddBuildOrder(&build_orders, player_team, MISSLLCH, ATTRIB_RANGE);

                AddBuildOrder(&build_orders, player_team, TANK, ATTRIB_ATTACK);
                AddBuildOrder(&build_orders, player_team, TANK, ATTRIB_ARMOR);
                AddBuildOrder(&build_orders, player_team, TANK, ATTRIB_HITS);

                if (!mode) {
                    AddBuildOrder(&build_orders, player_team, SCANNER, ATTRIB_SCAN);
                    AddBuildOrder(&build_orders, player_team, SCANNER, ATTRIB_SPEED);

                    AddBuildOrder(&build_orders, player_team, MISSLLCH, ATTRIB_ATTACK);
                    AddBuildOrder(&build_orders, player_team, MISSLLCH, ATTRIB_SPEED);

                    AddBuildOrder(&build_orders, player_team, TANK, ATTRIB_ROUNDS);
                    AddBuildOrder(&build_orders, player_team, TANK, ATTRIB_SPEED);
                }
            } break;

            case AI_STRATEGY_ESPIONAGE: {
                AddBuildOrder(&build_orders, player_team, COMMANDO, ATTRIB_SCAN);
                AddBuildOrder(&build_orders, player_team, COMMANDO, ATTRIB_SPEED);

                AddBuildOrder(&build_orders, player_team, MISSLLCH, ATTRIB_RANGE);

                if (!mode) {
                    AddBuildOrder(&build_orders, player_team, SUBMARNE, ATTRIB_ATTACK);
                    AddBuildOrder(&build_orders, player_team, SUBMARNE, ATTRIB_SCAN);

                    AddBuildOrder(&build_orders, player_team, SCANNER, ATTRIB_SCAN);

                    AddBuildOrder(&build_orders, player_team, AWAC, ATTRIB_SCAN);

                    AddBuildOrder(&build_orders, player_team, MSSLBOAT, ATTRIB_RANGE);

                    AddBuildOrder(&build_orders, player_team, CLNTRANS, ATTRIB_SPEED);
                }
            } break;
        }
    }

    if (!mode) {
        ProcessBuildOrders(build_orders, false);
    }

    return build_orders;
}

/* The scan upgrades that come before all others: for the recon types and radars that known enemies outrange, and for
 * infiltrators and submarines whose scan known detectors match, with their speed beside it. The team must build, or
 * own, units of the type.
 */
SmartObjectArray<BuildOrder> AiPlayer::ChooseScanBuildOrders() {
    SmartObjectArray<BuildOrder> build_orders;

    CheckReconnaissanceNeeds(&build_orders, SCANNER, true);
    CheckReconnaissanceNeeds(&build_orders, AWAC, true);
    CheckReconnaissanceNeeds(&build_orders, FASTBOAT, true);
    CheckReconnaissanceNeeds(&build_orders, SCOUT, true);
    CheckReconnaissanceNeeds(&build_orders, RADAR, true);

    if (GetMaxSpottedScan(INFANTRY) >=
        UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[player_team], COMMANDO)->GetAttribute(ATTRIB_SCAN)) {
        AddBuildOrder(&build_orders, player_team, COMMANDO, ATTRIB_SCAN);
    }

    if (GetMaxSpottedScan(CORVETTE) >=
        UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[player_team], SUBMARNE)->GetAttribute(ATTRIB_SCAN)) {
        AddBuildOrder(&build_orders, player_team, SUBMARNE, ATTRIB_SCAN);
    }

    ProcessBuildOrders(build_orders, true);

    return build_orders;
}

/* Adds the unit type to the list once.
 */
static void AiPlayer_AddUnitType(SmartObjectArray<ResourceID>& unit_types, ResourceID unit_type) {
    if (unit_types->Find(&unit_type) < 0) {
        unit_types.PushBack(&unit_type);
    }
}

/* Keeps the orders for the unit types the team builds, and for the building types it owns, which it upgrades where
 * they stand. With mobile units, also for the mobile types it owns, which upgrade in their repair shops.
 */
void AiPlayer::ProcessBuildOrders(SmartObjectArray<BuildOrder> build_orders, bool with_mobile_units) {
    SmartObjectArray<ResourceID> unit_types;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == player_team) {
            AiPlayer_AddUnitType(unit_types, (*it).GetUnitType());

            if ((*it).GetOrder() == ORDER_BUILD && (*it).GetOrderState() != ORDER_STATE_UNIT_READY) {
                AiPlayer_AddUnitType(unit_types, (*it).GetConstructedUnitType());
            }
        }
    }

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).team == player_team) {
            if (with_mobile_units) {
                AiPlayer_AddUnitType(unit_types, (*it).GetUnitType());
            }

            if ((*it).GetOrder() == ORDER_BUILD && (*it).GetOrderState() != ORDER_STATE_UNIT_READY) {
                AiPlayer_AddUnitType(unit_types, (*it).GetConstructedUnitType());
            }
        }
    }

    if (with_mobile_units) {
        for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == player_team) {
                AiPlayer_AddUnitType(unit_types, (*it).GetUnitType());
            }
        }
    }

    for (int32_t i = build_orders.GetCount() - 1; i >= 0; --i) {
        if (unit_types->Find(&build_orders[i]->unit_type) < 0) {
            build_orders.Remove(i);
        }
    }
}

SmartObjectArray<BuildOrder> AiPlayer::ChooseGenericBuildOrders() {
    SmartObjectArray<BuildOrder> result;

    AddBuildOrder(&result, player_team, ANTIMSSL, ATTRIB_RANGE);
    AddBuildOrder(&result, player_team, ANTIMSSL, ATTRIB_ATTACK);
    AddBuildOrder(&result, player_team, ANTIMSSL, ATTRIB_ROUNDS);

    AddBuildOrder(&result, player_team, RADAR, ATTRIB_SCAN);

    AddBuildOrder(&result, player_team, GUNTURRT, ATTRIB_ATTACK);
    AddBuildOrder(&result, player_team, GUNTURRT, ATTRIB_ROUNDS);
    AddBuildOrder(&result, player_team, GUNTURRT, ATTRIB_ARMOR);
    AddBuildOrder(&result, player_team, GUNTURRT, ATTRIB_HITS);
    AddBuildOrder(&result, player_team, GUNTURRT, ATTRIB_RANGE);

    AddBuildOrder(&result, player_team, ANTIAIR, ATTRIB_ROUNDS);
    AddBuildOrder(&result, player_team, ANTIAIR, ATTRIB_RANGE);
    AddBuildOrder(&result, player_team, ANTIAIR, ATTRIB_ATTACK);

    AddBuildOrder(&result, player_team, MISSLLCH, ATTRIB_RANGE);
    AddBuildOrder(&result, player_team, MISSLLCH, ATTRIB_ATTACK);
    AddBuildOrder(&result, player_team, MISSLLCH, ATTRIB_ROUNDS);

    AddBuildOrder(&result, player_team, SCANNER, ATTRIB_SCAN);

    AddBuildOrder(&result, player_team, MSSLBOAT, ATTRIB_RANGE);
    AddBuildOrder(&result, player_team, MSSLBOAT, ATTRIB_ATTACK);
    AddBuildOrder(&result, player_team, MSSLBOAT, ATTRIB_ROUNDS);

    AddBuildOrder(&result, player_team, FASTBOAT, ATTRIB_SCAN);
    AddBuildOrder(&result, player_team, FASTBOAT, ATTRIB_ATTACK);
    AddBuildOrder(&result, player_team, FASTBOAT, ATTRIB_ROUNDS);
    AddBuildOrder(&result, player_team, FASTBOAT, ATTRIB_RANGE);

    AddBuildOrder(&result, player_team, FIGHTER, ATTRIB_ATTACK);
    AddBuildOrder(&result, player_team, FIGHTER, ATTRIB_ROUNDS);
    AddBuildOrder(&result, player_team, FIGHTER, ATTRIB_RANGE);
    AddBuildOrder(&result, player_team, FIGHTER, ATTRIB_HITS);
    AddBuildOrder(&result, player_team, FIGHTER, ATTRIB_ARMOR);

    AddBuildOrder(&result, player_team, BOMBER, ATTRIB_ATTACK);
    AddBuildOrder(&result, player_team, BOMBER, ATTRIB_ROUNDS);
    AddBuildOrder(&result, player_team, BOMBER, ATTRIB_HITS);
    AddBuildOrder(&result, player_team, BOMBER, ATTRIB_ARMOR);

    AddBuildOrder(&result, player_team, AWAC, ATTRIB_SCAN);

    AddBuildOrder(&result, player_team, BATTLSHP, ATTRIB_ATTACK);
    AddBuildOrder(&result, player_team, BATTLSHP, ATTRIB_ARMOR);
    AddBuildOrder(&result, player_team, BATTLSHP, ATTRIB_RANGE);
    AddBuildOrder(&result, player_team, BATTLSHP, ATTRIB_HITS);
    AddBuildOrder(&result, player_team, BATTLSHP, ATTRIB_ROUNDS);

    AddBuildOrder(&result, player_team, SUBMARNE, ATTRIB_ATTACK);
    AddBuildOrder(&result, player_team, SUBMARNE, ATTRIB_SCAN);
    AddBuildOrder(&result, player_team, SUBMARNE, ATTRIB_ROUNDS);

    AddBuildOrder(&result, player_team, CORVETTE, ATTRIB_ATTACK);
    AddBuildOrder(&result, player_team, CORVETTE, ATTRIB_ROUNDS);
    AddBuildOrder(&result, player_team, CORVETTE, ATTRIB_SCAN);
    AddBuildOrder(&result, player_team, CORVETTE, ATTRIB_RANGE);

    AddBuildOrder(&result, player_team, SCOUT, ATTRIB_SPEED);
    AddBuildOrder(&result, player_team, SCOUT, ATTRIB_SCAN);

    AddBuildOrder(&result, player_team, TANK, ATTRIB_ATTACK);
    AddBuildOrder(&result, player_team, TANK, ATTRIB_ROUNDS);
    AddBuildOrder(&result, player_team, TANK, ATTRIB_HITS);
    AddBuildOrder(&result, player_team, TANK, ATTRIB_ARMOR);

    AddBuildOrder(&result, player_team, ARTILLRY, ATTRIB_ATTACK);
    AddBuildOrder(&result, player_team, ARTILLRY, ATTRIB_ROUNDS);
    AddBuildOrder(&result, player_team, ARTILLRY, ATTRIB_RANGE);
    AddBuildOrder(&result, player_team, ARTILLRY, ATTRIB_SPEED);

    AddBuildOrder(&result, player_team, SP_FLAK, ATTRIB_ATTACK);
    AddBuildOrder(&result, player_team, SP_FLAK, ATTRIB_ROUNDS);
    AddBuildOrder(&result, player_team, SP_FLAK, ATTRIB_RANGE);

    AddBuildOrder(&result, player_team, COMMANDO, ATTRIB_SCAN);
    AddBuildOrder(&result, player_team, COMMANDO, ATTRIB_SPEED);

    ProcessBuildOrders(result, false);

    return result;
}

void AiPlayer::ChooseInitialUpgrades(int32_t team_gold) {
    SmartObjectArray<BuildOrder> strategic_orders = ChooseStrategicBuildOrders(true);
    SmartObjectArray<BuildOrder> orders;

    ChooseNextUpgrade(strategic_orders, orders);

    while (build_order.unit_type != INVALID_ID && upgrade_cost <= team_gold) {
        team_gold -= upgrade_cost;
        UnitsManager_TeamMissionSupplies[player_team].team_gold -= upgrade_cost;
        UnitsManager_TeamInfo[player_team].stats_gold_spent_on_upgrades += upgrade_cost;

        UpgradeUnitType();

        strategic_orders = ChooseStrategicBuildOrders(true);

        ChooseNextUpgrade(strategic_orders, orders);
    }
}

void AiPlayer::UpgradeUnitType() {
    if (build_order.unit_type != INVALID_ID) {
        SmartPointer<UnitValues> unit_values(
            UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[player_team], build_order.unit_type));
        auto upgrade_level =
            TeamUnits_UpgradeOffsetFactor(player_team, build_order.unit_type, build_order.primary_attribute);

        if (build_order.primary_attribute == RESEARCH_TOPIC_HITS ||
            build_order.primary_attribute == RESEARCH_TOPIC_SPEED) {
            auto current_level = unit_values->GetAttribute(build_order.primary_attribute);

            if (current_level + upgrade_level > UINT16_MAX) {
                upgrade_level = UINT16_MAX - current_level;
            }
        }

        unit_values = new (std::nothrow) UnitValues(*unit_values);

        unit_values->UpdateVersion();
        unit_values->MarkAsNotInUse();

        unit_values->AddAttribute(build_order.primary_attribute, upgrade_level);

        if (!(AiResearch_GetConfig(player_team) == AiResearch_GetDefaultConfig())) {
            SDL_Log("AI research: team %i upgrades topic %i of unit type %i for %i gold.", player_team + 1,
                    build_order.primary_attribute, build_order.unit_type, upgrade_cost);
        }

        GameRecord_AddUpgrade(
            player_team, build_order.unit_type,
            *UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[player_team], build_order.unit_type),
            *unit_values);

        UnitsManager_TeamInfo[player_team].team_units->SetCurrentUnitValues(build_order.unit_type, *unit_values);

        /* the team's units of that type can be upgraded now; their markers show at once (a watched autoplay team) */
        DrawMap_InvalidateUpgradeMarkers();

        if (Remote_IsNetworkGame) {
            Remote_SendNetPacket_10(player_team, build_order.unit_type);
        }
    }
}

AiPlayer::AiPlayer() : dimension_x(0), info_map(nullptr), mine_map(nullptr), target_location(1, 1) {}

AiPlayer::~AiPlayer() {
    if (info_map) {
        for (int32_t i = 0; i < dimension_x; ++i) {
            delete[] info_map[i];
        }

        delete[] info_map;
        info_map = nullptr;
    }

    if (mine_map) {
        for (int32_t i = 0; i < dimension_x; ++i) {
            delete[] mine_map[i];
        }

        delete[] mine_map;
        mine_map = nullptr;
    }
}

int32_t AiPlayer::GetStrategy() const { return strategy; }

/* Changes the strategy of a running game. The strategy is read where it is needed (build orders, upgrades, mines,
 * clan based choices), so only what was derived from it once has to be redone: the weight tables, which are not part
 * of a save file, and the greenhouse ratio and minefield density that were rolled for the old strategy. The tasks and
 * units of the computer player are left alone. Before the first turn of the computer player (need_init) BeginTurn()
 * derives all of that from the strategy, and "Auto" is still allowed.
 */
void AiPlayer::SetStrategy(int32_t new_strategy) {
    new_strategy = std::clamp(new_strategy, static_cast<int32_t>(AI_STRATEGY_RANDOM), AI_STRATEGY_MAX - 1);

    if (new_strategy == AI_STRATEGY_EVOLVED_RANDOM) {
        new_strategy = AiPlayer_PickEvolvedStrategy();
    }

    if (new_strategy == strategy || (new_strategy == AI_STRATEGY_RANDOM && !need_init)) {
        return;
    }

    strategy = new_strategy;

    if (!need_init) {
        InitWeightTables();
        UpdateWeightTables();
        RollGreenhouseRatio();
        RollMinefieldDensity();
    }

    SDL_Log("AI: team %i now plays strategy %i.", player_team, strategy);
}
uint8_t** AiPlayer::GetInfoMap() { return info_map; }

Point AiPlayer::GetTargetLocation() const { return target_location; }

uint16_t AiPlayer::GetGreenhouseRatio() const { return greenhouse_ratio; }

int8_t** AiPlayer::GetMineMap() { return mine_map; }

void AiPlayer::AddTransportOrder(TransportOrder* transport_order) { transport_orders.PushBack(*transport_order); }

Task* AiPlayer::FindManager(Point site) {
    SmartPointer<Task> task;

    if (task_list.GetCount() > 0) {
        Point position;
        Point location;
        auto task_it = task_list.Begin(), task_it_end = task_list.End();
        Rect bounds;
        int32_t distance;
        int32_t minimum_distance;

        task = *task_it;

        task->GetBounds(&bounds);

        position = site;

        position -= Point(bounds.ulx, bounds.uly);

        minimum_distance = position.x * position.x + position.y * position.y;

        for (++task_it; task_it != task_it_end; ++task_it) {
            (*task_it).GetBounds(&bounds);

            position = site;

            position -= Point(bounds.ulx, bounds.uly);

            distance = position.x * position.x + position.y * position.y;

            if (distance < minimum_distance) {
                task = *task_it;
                minimum_distance = distance;
            }
        }

    } else {
        task = new (std::nothrow) TaskManageBuildings(player_team, site);

        task_list.PushBack(*task);
        TaskManager.AppendTask(*task);

        defense_reserve_task = new (std::nothrow) TaskDefenseReserve(player_team, site);
        TaskManager.AppendTask(*defense_reserve_task);

        attack_reserve_task = new (std::nothrow) TaskAttackReserve(player_team, site);
        TaskManager.AppendTask(*attack_reserve_task);
    }

    return task.Get();
}

SmartList<SpottedUnit>& AiPlayer::GetSpottedUnits() { return spotted_units; }

const std::vector<BaseCircle>& AiPlayer::GetOwnBases() const { return own_bases; }

const std::vector<BaseCircle>& AiPlayer::GetEnemyBases() const { return enemy_bases; }

uint32_t AiPlayer::GetBaseCirclesVersion() const { return base_circles_version; }

void AiPlayer::UpdateBaseCircles() {
    BaseCircles_FindOwnBases(player_team, own_bases);
    BaseCircles_FindEnemyBases(*this, enemy_bases);

    ++base_circles_version;

    AILOG(log, "Base circles of team {}: own {}, enemy {}.", player_team, own_bases.size(), enemy_bases.size());

    for (const auto& circle : own_bases) {
        AILOG_LOG(log, "Own base at [{},{}], radius {}, units {}, value {}.", circle.center.x + 1, circle.center.y + 1,
                  circle.radius, circle.units, circle.value);
    }

    for (const auto& circle : enemy_bases) {
        AILOG_LOG(log, "Enemy base of team {} at [{},{}], radius {}, units {}, value {}.", circle.team,
                  circle.center.x + 1, circle.center.y + 1, circle.radius, circle.units, circle.value);
    }
}

void AiPlayer::AddMilitaryUnit(UnitInfo* unit) {
    if (Access_IsValidAttackTargetType(unit->GetUnitType(), FIGHTER)) {
        air_force.PushBack(*unit);

    } else {
        ground_forces.PushBack(*unit);
    }

    if (unit->shots > 0 && !need_init) {
        TaskManager.AppendReminder(new (std::nothrow) class RemindAttack(*unit), true);
    }
}

bool AiPlayer::IsEnemyTeam(const uint8_t team) const {
    return (team != player_team) && (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE) &&
           (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_ELIMINATED);
}

/* a building that is off can be started, but one an infiltrator disabled stays disabled until its turns are over */
static bool AiPlayer_CanPowerOn(const UnitInfo* unit) {
    return !unit->IsSwitchedOn() && unit->GetOrder() != ORDER_IDLE && !unit->IsDisabled();
}

void AiPlayer::BeginTurn() {
    if (UnitsManager_TeamInfo[player_team].team_type == TEAM_TYPE_COMPUTER) {
        AiCommander_BeginTurn(player_team);

        if (AiFavorite_IsOn(player_team)) {
            EnsureMapShapeCached();
            AiFavorite_BeginTurn(player_team, strategy, cached_map_kind == AI_MAP_KIND_ISLANDS);
        }

        if (!AiPlayer_TerrainDistanceField) {
            AiPlayer_TerrainDistanceField = std::make_unique<TerrainDistanceField>(ResourceManager_MapSize);
        }

        end_turn_retry_counter = 0;
        end_turn_rounds = 0;

        transport_orders.Clear();
        reach_maps.clear();
        way_maps.clear();
        ForgetBlockedClearings();

        ForgetSpottedUnits();

        if (GameManager_PlayMode == PLAY_MODE_TURN_BASED) {
            char message[80];

            sprintf(message, _(2ab8), menu_get_team_color_name(player_team));

            MessageManager_DrawMessage(message, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
        }

        Point position = GetTeamClusterCoordinates(player_team);

        DetermineTargetLocation(position);

        UpdateAttackLimits();

        ATTACK_CENSUS_LOG(player_team);

        if (need_init) {
            SDL_assert(check_assaults_task == nullptr);

            check_assaults_task = new (std::nothrow) TaskCheckAssaults(player_team);

            TaskManager.AppendTask(*check_assaults_task);

            if (strategy == AI_STRATEGY_RANDOM) {
                switch (UnitsManager_TeamInfo[player_team].team_clan) {
                    case TEAM_CLAN_THE_CHOSEN: {
                        strategy = AI_STRATEGY_AIR;
                    } break;

                    case TEAM_CLAN_CRIMSON_PATH: {
                        strategy = AI_STRATEGY_SEA;
                    } break;

                    case TEAM_CLAN_AYERS_HAND: {
                        strategy = AI_STRATEGY_MISSILES;
                    } break;

                    case TEAM_CLAN_SACRED_EIGHTS: {
                        strategy = AI_STRATEGY_FAST_ATTACK;
                    } break;

                    case TEAM_CLAN_7_KNIGHTS: {
                        strategy = AI_STRATEGY_DEFENSIVE;
                    } break;

                    default: {
                        strategy = AI_STRATEGY_COMBINED_ARMS;
                    } break;
                }
            }

            if (greenhouse_ratio < 0) {
                RollGreenhouseRatio();
            }

            if (minefield_density < 0) {
                RollMinefieldDensity();
            }

            UpdateWeightTables();

            dimension_x = ResourceManager_MapSize.x;

            if (!info_map) {
                info_map = new (std::nothrow) uint8_t*[ResourceManager_MapSize.x];

                for (int32_t i = 0; i < ResourceManager_MapSize.x; ++i) {
                    info_map[i] = new (std::nothrow) uint8_t[ResourceManager_MapSize.y];

                    memset(info_map[i], INFO_MAP_NO_INFO, ResourceManager_MapSize.y);
                }
            }

            if (!mine_map) {
                mine_map = new (std::nothrow) int8_t*[ResourceManager_MapSize.x];

                for (int32_t i = 0; i < ResourceManager_MapSize.x; ++i) {
                    mine_map[i] = new (std::nothrow) int8_t[ResourceManager_MapSize.y];

                    memset(mine_map[i], 0, ResourceManager_MapSize.y);
                }
            }

            for (int32_t x = 0; x < ResourceManager_MapSize.x; ++x) {
                for (int32_t y = 0; y < ResourceManager_MapSize.y; ++y) {
                    if (UnitsManager_TeamInfo[player_team].heat_map &&
                        UnitsManager_TeamInfo[player_team].heat_map->GetComplete(x, y)) {
                        info_map[x][y] = INFO_MAP_EXPLORED;
                    }
                }
            }

            InitSearch();

            if (position.x || position.y) {
                SmartPointer<Task> survey(new (std::nothrow) TaskSurvey(player_team, position));

                for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
                     it != it_end; ++it) {
                    if ((*it).team == player_team && (*it).GetUnitType() == SURVEYOR) {
                        survey->AddUnit(*it);
                    }
                }

                TaskManager.AppendTask(*survey);

                SmartPointer<Task> explore(new (std::nothrow) TaskExplore(player_team, position));

                TaskManager.AppendTask(*explore);
            }

            for (auto it = UnitsManager_GroundCoverUnits.Begin(), it_end = UnitsManager_GroundCoverUnits.End();
                 it != it_end; ++it) {
                if ((*it).team == player_team && (*it).GetOrder() != ORDER_IDLE &&
                    ((*it).GetUnitType() == WTRPLTFM || (*it).GetUnitType() == BRIDGE)) {
                    AddBuilding(it->Get());
                }
            }

            for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                 it != it_end; ++it) {
                if ((*it).team == player_team && (*it).GetOrder() != ORDER_IDLE) {
                    AddBuilding(it->Get());
                }
            }

            for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
                 it != it_end; ++it) {
                /* a builder that reports its building ready but has none (a human player's builder taken over by the
                 * computer, save of 2026-12-15) would crash the building task: it is left alone
                 */
                if ((*it).team == player_team && (*it).GetOrder() == ORDER_BUILD &&
                    ((*it).GetOrderState() != ORDER_STATE_UNIT_READY || (*it).GetParent())) {
                    AddBuilding(it->Get());
                }
            }

            for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
                 it != it_end; ++it) {
                if ((*it).team == player_team && (*it).GetOrder() == ORDER_IDLE &&
                    (*it).GetOrderState() == ORDER_STATE_PREPARE_STORE) {
                    SmartPointer<Task> move(new (std::nothrow) TaskMove(it->Get(), &MoveFinishedCallback));

                    TaskManager.AppendTask(*move);
                }
            }

            for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End();
                 it != it_end; ++it) {
                if ((*it).team == player_team) {
                    TaskEscort_AppendEscorts(it->Get());

                    if ((*it).GetBaseValues()->GetAttribute(ATTRIB_AMMO) > 0) {
                        AddMilitaryUnit(it->Get());
                    }
                }
            }

            for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
                 it != it_end; ++it) {
                if ((*it).team == player_team) {
                    TaskEscort_AppendEscorts(it->Get());

                    if ((*it).GetBaseValues()->GetAttribute(ATTRIB_AMMO) > 0) {
                        AddMilitaryUnit(it->Get());
                    }
                }
            }

            for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                 it != it_end; ++it) {
                if ((*it).team == player_team) {
                    if ((*it).GetBaseValues()->GetAttribute(ATTRIB_AMMO) > 0) {
                        AddMilitaryUnit(it->Get());
                    }
                }
            }

            for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
                if (IsKeyFacility((*it).GetUnitType()) && IsEnemyTeam((*it).GetUnitTeam())) {
                    DetermineAttack(it->Get(), TASK_PRIORITY_ATTACK_DEFAULT);
                }
            }

            if (!find_mines_task) {
                bool is_found = false;
                int32_t grid_x;
                int32_t grid_y;

                for (grid_x = 0; grid_x < ResourceManager_MapSize.x && !is_found; ++grid_x) {
                    for (grid_y = 0; grid_y < ResourceManager_MapSize.y && !is_found; ++grid_y) {
                        if (mine_map[grid_x][grid_y] > 0) {
                            is_found = true;
                        }
                    }
                }

                if (is_found) {
                    find_mines_task = new (std::nothrow) TaskFindMines(player_team, Point(grid_x, grid_y));

                    TaskManager.AppendTask(*find_mines_task);
                }
            }

            SmartPointer<Task> mine_assistant(new (std::nothrow) TaskMineAssistant(player_team));
            TaskManager.AppendTask(*mine_assistant);

            SmartPointer<Task> update_terrain(new (std::nothrow) TaskUpdateTerrain(player_team));
            TaskManager.AppendTask(*update_terrain);

            if (AiDifficulty_GetLevel(player_team) >= OPPONENT_TYPE_APPRENTICE) {
                SmartPointer<Task> scavenge(new (std::nothrow) TaskScavenge(player_team));
                TaskManager.AppendTask(*scavenge);

                SmartPointer<Task> assist_move(new (std::nothrow) TaskAssistMove(player_team));
                TaskManager.AppendTask(*assist_move);
            }

            SmartPointer<Task> stealth_manager(new (std::nothrow) TaskStealthManager(player_team));
            TaskManager.AppendTask(*stealth_manager);

            need_init = false;
        }

        TaskSupplyBuilders::Update(player_team, supply_task);

        UpdateBaseCircles();
        kill_zones.Decay(GameManager_TurnCounter);
        UpdateSearch();

        const int32_t siege_mode = Autoplay_GetSwitch(player_team, AUTOPLAY_SWITCH_SIEGE_TURRETS, 0);
        std::vector<uint32_t> threatening_turrets;
        std::vector<AiBaseThreatTurret> ranked_turrets;

        if (siege_mode == 1) {
            std::vector<AiGridPoint> buildings;
            for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                 it != it_end; ++it) {
                const ResourceID btype = (*it).GetUnitType();
                if ((*it).team == player_team && !((*it).flags & GROUND_COVER) && btype != LANDMINE &&
                    btype != SEAMINE) {
                    buildings.push_back({static_cast<int16_t>((*it).grid_x), static_cast<int16_t>((*it).grid_y)});
                }
            }
            if (!buildings.empty()) {
                SyncEnemyModel();
                threatening_turrets = enemy_model.FindBaseThreateningTurrets(buildings, 2);
            }
        } else if (siege_mode >= 2) {
            std::vector<AiBuildingFootprint> buildings;
            bool has_constructor = false;
            for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                 it != it_end; ++it) {
                const ResourceID btype = (*it).GetUnitType();
                if ((*it).team == player_team && !((*it).flags & GROUND_COVER) && btype != LANDMINE &&
                    btype != SEAMINE) {
                    buildings.push_back({static_cast<int16_t>((*it).grid_x), static_cast<int16_t>((*it).grid_y),
                                         (*it).GetNormalRateBuildCost()});
                }
            }
            for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
                 it != it_end; ++it) {
                if ((*it).team == player_team && (*it).GetUnitType() == CONSTRCT && (*it).hits > 0) {
                    has_constructor = true;
                    break;
                }
            }
            if (!buildings.empty()) {
                SyncEnemyModel();
                ranked_turrets = enemy_model.RankBaseThreateningTurrets(buildings, 2);

                // Attack base-threatening turrets in descending order of threatened own-building material.
                for (const AiBaseThreatTurret& rt : ranked_turrets) {
                    for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
                        if ((*it).GetUnitId() == rt.unit_id && !(*it).GetTask()) {
                            DetermineAttack(it->Get(), TASK_PRIORITY_ATTACK_MOBILE);
                            break;
                        }
                    }
                }

                // Offer a counter-turret (ANTIMSSL / ARTYTRRT) outside the top threat's reach when exchange favors it.
                if (has_constructor && !ranked_turrets.empty()) {
                    const AiBaseThreatTurret& top = ranked_turrets[0];
                    const ResourceID counter_type = Builder_IsBuildable(player_team, ANTIMSSL)
                                                        ? ANTIMSSL
                                                        : (Builder_IsBuildable(player_team, ARTYTRRT) ? ARTYTRRT
                                                                                                      : INVALID_ID);
                    if (counter_type != INVALID_ID) {
                        TeamUnits* const team_units = UnitsManager_TeamInfo[player_team].team_units;
                        SmartPointer<UnitValues> own_vals = team_units->GetCurrentUnitValues(counter_type);
                        const int32_t own_range = own_vals ? own_vals->GetAttribute(ATTRIB_RANGE) : 0;

                        if (own_vals && own_range > top.range) {
                            const AiUnitCombatStats own_stats =
                                AiPlayer_FillCombatStats(counter_type, own_vals.Get(), true);
                            AiUnitCombatStats enemy_stats;
                            bool have_enemy_stats = false;
                            for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
                                if ((*it).GetUnitId() == top.unit_id && (*it).GetValues()) {
                                    enemy_stats = AiPlayer_FillCombatStats(top.unit_type, (*it).GetValues(), true);
                                    have_enemy_stats = true;
                                    break;
                                }
                            }

                            if (have_enemy_stats &&
                                AiExchange_Value({{own_stats, 1.0f}}, {{enemy_stats, 1.0f}}) >= 1.2f) {
                                const int64_t own_r2 = static_cast<int64_t>(own_range) * own_range;
                                bool already_covered = false;

                                for (auto it = UnitsManager_StationaryUnits.Begin(),
                                          it_end = UnitsManager_StationaryUnits.End();
                                     it != it_end; ++it) {
                                    const ResourceID utype = (*it).GetUnitType();
                                    if ((*it).team == player_team && (utype == ANTIMSSL || utype == ARTYTRRT)) {
                                        const int64_t dx = static_cast<int64_t>((*it).grid_x) - top.x;
                                        const int64_t dy = static_cast<int64_t>((*it).grid_y) - top.y;
                                        if (dx * dx + dy * dy <= own_r2) {
                                            already_covered = true;
                                            break;
                                        }
                                    }
                                }

                                if (!already_covered) {
                                    for (auto it = TaskManager.GetTaskList().Begin(),
                                              it_end = TaskManager.GetTaskList().End();
                                         it != it_end; ++it) {
                                        if ((*it).GetTeam() == player_team &&
                                            (*it).GetType() == TaskType_TaskCreateBuilding) {
                                            TaskCreateBuilding* const cbt =
                                                dynamic_cast<TaskCreateBuilding*>(it->Get());
                                            if (cbt &&
                                                (cbt->GetUnitType() == ANTIMSSL || cbt->GetUnitType() == ARTYTRRT)) {
                                                const Point cp = cbt->DeterminePosition();
                                                const int64_t dx = static_cast<int64_t>(cp.x) - top.x;
                                                const int64_t dy = static_cast<int64_t>(cp.y) - top.y;
                                                if (dx * dx + dy * dy <= own_r2) {
                                                    already_covered = true;
                                                    break;
                                                }
                                            }
                                        }
                                    }
                                }

                                if (!already_covered) {
                                    const int64_t enemy_r2 = static_cast<int64_t>(top.range) * top.range;
                                    const Point base_pos = position;
                                    Point best_site(-1, -1);
                                    int64_t best_base_d2 = INT64_MAX;
                                    ZoneWalker walker(Point(top.x, top.y), own_range);

                                    do {
                                        const int32_t sx = walker.GetGridX();
                                        const int32_t sy = walker.GetGridY();
                                        const int64_t edx = static_cast<int64_t>(sx) - top.x;
                                        const int64_t edy = static_cast<int64_t>(sy) - top.y;
                                        const int64_t ed2 = edx * edx + edy * edy;
                                        if (ed2 <= enemy_r2 || ed2 > own_r2) {
                                            continue;
                                        }
                                        if (enemy_model.IsCoveredByKnownTurret(sx, sy, false)) {
                                            continue;
                                        }
                                        if (!Access_IsAccessible(counter_type, player_team, sx, sy,
                                                                 AccessModifier_SameClassBlocks)) {
                                            continue;
                                        }
                                        const int64_t bdx = static_cast<int64_t>(sx) - base_pos.x;
                                        const int64_t bdy = static_cast<int64_t>(sy) - base_pos.y;
                                        const int64_t bd2 = bdx * bdx + bdy * bdy;
                                        if (bd2 < best_base_d2) {
                                            best_base_d2 = bd2;
                                            best_site = Point(sx, sy);
                                        }
                                    } while (walker.FindNext());

                                    if (best_site.x >= 0) {
                                        if (TaskManageBuildings* const mgr =
                                                dynamic_cast<TaskManageBuildings*>(FindManager(best_site))) {
                                            mgr->AddCreateOrder(new (std::nothrow) TaskCreateBuilding(
                                                mgr, TASK_PRIORITY_BUILDING_DEFENSE, counter_type, best_site, mgr));
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        AiFortress_BeginTurn(player_team);

        for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
            if (!(*it).GetTask()) {
                const ResourceID target_type = (*it).GetUnitType();
                const uint16_t target_team = (*it).GetUnitTeam();
                const bool is_base_threat_turret =
                    !threatening_turrets.empty() &&
                    std::find(threatening_turrets.begin(), threatening_turrets.end(), (*it).GetUnitId()) !=
                        threatening_turrets.end();

                if (AiAttack_IsWithinReach(*it, player_team) || is_base_threat_turret) {
                    DetermineAttack(it->Get(), TASK_PRIORITY_ATTACK_MOBILE);

                } else if ((IsEnemyTeam(target_team) || target_team == PLAYER_TEAM_ALIEN) && !(*it).IsGivenUp()) {
                    if ((target_type == CONSTRCT && (*it).IsBuilding()) || IsKeyFacility(target_type) ||
                        AiStyle_IsRaidTarget(player_team, target_type) ||
                        (target_team == PLAYER_TEAM_ALIEN &&
                         ((*it).GetUnitFlags() & (MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT)))) {
                        DetermineAttack(it->Get(), TASK_PRIORITY_ATTACK_DEFAULT);
                    }
                }
            }
        }

        int32_t fuel_reserves = 0;

        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == player_team && (*it).GetUnitType() == FDUMP) {
                fuel_reserves += (*it).storage;
            }
        }

        /* The mines that are off go on again. Each one that goes on lets the production manager balance its complex at
         * once, so the mines that can mine fuel go first: a mine without fuel switched on into a complex with an empty
         * fuel stock needs power the generators cannot make, and is switched off again (the original order was the
         * order of the unit list, which could keep a complex without any working mine for several turns).
         */
        std::vector<SmartPointer<UnitInfo>> mines_to_start;

        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == player_team && (*it).GetUnitType() == MININGST && AiPlayer_CanPowerOn(it->Get())) {
                mines_to_start.emplace_back(it->Get());
            }
        }

        std::stable_sort(mines_to_start.begin(), mines_to_start.end(),
                         [](const SmartPointer<UnitInfo>& a, const SmartPointer<UnitInfo>& b) {
                             return a->fuel_mining_max > b->fuel_mining_max;
                         });

        for (auto& mine : mines_to_start) {
            UnitsManager_SetNewOrder(mine.Get(), ORDER_REQUEST_COMMAND, ORDER_POWER_ON, ORDER_STATE_INIT);
        }

        if (fuel_reserves >= 10) {
            for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                 it != it_end; ++it) {
                if ((*it).team == player_team &&
                    ((*it).GetUnitType() == COMMTWR || (*it).GetUnitType() == GREENHSE ||
                     (*it).GetUnitType() == RESEARCH) &&
                    AiPlayer_CanPowerOn(it->Get())) {
                    UnitsManager_SetNewOrder(it->Get(), ORDER_REQUEST_COMMAND, ORDER_POWER_ON, ORDER_STATE_INIT);
                }
            }
        }

        BuyUpgrades();
        RegisterIdleUnits();
        DetermineResearchProjects();

        /* item 309: on for Builder since test plan 30 */
        if (const int32_t least_squares =
                Autoplay_GetSwitch(player_team, AUTOPLAY_SWITCH_REFIT_TOWERS,
                                   AiCommander_IsBuilderStrategy(strategy) ? 2 : 0);
            least_squares > 0 && AiDifficulty_GetLevel(player_team) >= OPPONENT_TYPE_AVERAGE) {
            AiPlayer_RefitTowers(player_team, least_squares);
        }

        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == player_team) {
                if (AiDifficulty_GetLevel(player_team) >= OPPONENT_TYPE_AVERAGE) {
                    if ((*it).GetUnitType() == RADAR || (*it).GetUnitType() == GUNTURRT ||
                        (*it).GetUnitType() == ARTYTRRT || (*it).GetUnitType() == ANTIMSSL ||
                        (*it).GetUnitType() == ANTIAIR) {
                        if ((*it).GetOrder() != ORDER_UPGRADE && ShouldUpgradeUnit(it->Get())) {
                            AiPlayer_UpgradeStationaryUnit(it->Get());
                        }
                    }
                }
            }
        }

        for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
             it != it_end; ++it) {
            if ((*it).team == player_team) {
                if ((*it).GetTask()) {
                    Task_RemindMoveFinished(it->Get());
                }

                if ((*it).shots > 0) {
                    TaskManager.AppendReminder(new (std::nothrow) class RemindAttack(*it), true);
                }
            }
        }

        for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == player_team) {
                if ((*it).GetTask()) {
                    Task_RemindMoveFinished(it->Get());
                }

                if ((*it).shots > 0) {
                    TaskManager.AppendReminder(new (std::nothrow) class RemindAttack(*it), true);
                }
            }
        }

        AiOpening_ShelterBuilders(player_team);

        TaskManager.BeginTurn(player_team);
    }
}

void AiPlayer::GuessEnemyAttackDirections() {
    if (info_map) {
        const World* world = ResourceManager_GetActiveWorld();
        AccessMap access_map(world);
        SmartList<UnitInfo> units;
        Point site;

        for (site.x = 0; site.x < ResourceManager_MapSize.x; ++site.x) {
            for (site.y = 0; site.y < ResourceManager_MapSize.y; ++site.y) {
                info_map[site.x][site.y] &= ~INFO_MAP_FRONTIER;
            }
        }

        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == player_team) {
                units.PushBack(*it);
            }
        }

        for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
             it != it_end; ++it) {
            if ((*it).team == player_team && IsPotentialSpotter(player_team, it->Get())) {
                units.PushBack(*it);
            }
        }

        for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == player_team && IsPotentialSpotter(player_team, it->Get())) {
                units.PushBack(*it);
            }
        }

        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            ZoneWalker walker(Point((*it).grid_x, (*it).grid_y), (*it).GetBaseValues()->GetAttribute(ATTRIB_SCAN) + 8);

            do {
                access_map(walker.GetGridX(), walker.GetGridY()) = 0x01;
            } while (walker.FindNext());
        }

        const ThreatModel* const model = GetThreatModel();

        if (model) {
            for (site.x = 0; site.x < ResourceManager_MapSize.x; ++site.x) {
                for (site.y = 0; site.y < ResourceManager_MapSize.y; ++site.y) {
                    if (model->IsInSight(site)) {
                        access_map(site.x, site.y) = 0x00;
                    }
                }
            }
        }

        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            CircumferenceWalker walker(Point((*it).grid_x, (*it).grid_y),
                                       (*it).GetBaseValues()->GetAttribute(ATTRIB_SCAN) + 10);

            do {
                if (!access_map(walker.GetGridX(), walker.GetGridY())) {
                    UpdateAccessMap(*walker.GetGridXY(), Point((*it).grid_x, (*it).grid_y), access_map.GetMap());
                }
            } while (walker.FindNext());
        }
    }
}

/* Plans the team's mine fields: cells in the range of its turrets and near its buildings that no enemy sees, without
 * the cells of its stationary units and the two cells around its buildings, marked up to the mine field density.
 */
void AiPlayer::PlanMinefields() {
    if (info_map && minefield_density > 0) {
        const World* world = ResourceManager_GetActiveWorld();
        AccessMap access_map(world);

        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == player_team) {
                if ((*it).GetUnitType() == GUNTURRT || (*it).GetUnitType() == ANTIMSSL ||
                    (*it).GetUnitType() == ARTYTRRT) {
                    ZoneWalker walker(Point((*it).grid_x, (*it).grid_y),
                                      (*it).GetBaseValues()->GetAttribute(ATTRIB_RANGE));
                    int32_t surface_type = Access_GetSurfaceType((*it).grid_x, (*it).grid_y);

                    do {
                        if (Access_GetSurfaceType(walker.GetGridX(), walker.GetGridY()) == surface_type) {
                            access_map(walker.GetGridX(), walker.GetGridY()) = 0x01;
                        }

                    } while (walker.FindNext());

                } else if ((*it).flags & BUILDING) {
                    ZoneWalker walker(Point((*it).grid_x, (*it).grid_y), 8);
                    int32_t surface_type = Access_GetSurfaceType((*it).grid_x, (*it).grid_y);

                    do {
                        if (Access_GetSurfaceType(walker.GetGridX(), walker.GetGridY()) == surface_type) {
                            access_map(walker.GetGridX(), walker.GetGridY()) = 0x01;
                        }

                    } while (walker.FindNext());
                }
            }
        }

        for (auto it = TaskManager.GetTasksOfType(TaskType_TaskCreateBuilding).Begin(),
                  it_end = TaskManager.GetTasksOfType(TaskType_TaskCreateBuilding).End();
             it != it_end; ++it) {
            if ((*it).GetTeam() == player_team && (*it).GetType() == TaskType_TaskCreateBuilding) {
                TaskCreateBuilding* create_building = dynamic_cast<TaskCreateBuilding*>(it->Get());

                if (create_building->IsActivelyBuilding()) {
                    if (ResourceManager_GetUnit(create_building->GetUnitType()).GetFlags() & BUILDING) {
                        Point position = create_building->DeterminePosition();
                        ZoneWalker walker(position, 8);
                        int32_t surface_type = Access_GetSurfaceType(position.x, position.y);

                        do {
                            if (Access_GetSurfaceType(walker.GetGridX(), walker.GetGridY()) == surface_type) {
                                access_map(walker.GetGridX(), walker.GetGridY()) = 0x01;
                            }

                        } while (walker.FindNext());
                    }
                }
            }
        }

        for (auto it = TaskManager.GetTasksOfType(TaskType_TaskCreateBuilding).Begin(),
                  it_end = TaskManager.GetTasksOfType(TaskType_TaskCreateBuilding).End();
             it != it_end; ++it) {
            if ((*it).GetTeam() == player_team && (*it).GetType() == TaskType_TaskCreateBuilding) {
                TaskCreateBuilding* create_building = dynamic_cast<TaskCreateBuilding*>(it->Get());

                if (create_building->IsActivelyBuilding()) {
                    Rect bounds;

                    create_building->GetBounds(&bounds);

                    if (ResourceManager_GetUnit(create_building->GetUnitType()).GetFlags() & BUILDING) {
                        bounds.ulx = std::max(0, bounds.ulx - 2);
                        bounds.uly = std::max(0, bounds.uly - 2);
                        bounds.lrx = std::min(static_cast<int32_t>(ResourceManager_MapSize.x), bounds.lrx + 2);
                        bounds.lry = std::min(static_cast<int32_t>(ResourceManager_MapSize.y), bounds.lry + 2);
                    }

                    for (int32_t x = bounds.ulx; x < bounds.lrx; ++x) {
                        for (int32_t y = bounds.uly; y < bounds.lry; ++y) {
                            access_map(x, y) = 0x00;
                        }
                    }
                }
            }
        }

        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == player_team) {
                Rect bounds;

                (*it).GetBounds(&bounds);

                if (ResourceManager_GetUnit((*it).GetUnitType()).GetFlags() & BUILDING) {
                    bounds.ulx = std::max(0, bounds.ulx - 2);
                    bounds.uly = std::max(0, bounds.uly - 2);
                    bounds.lrx = std::min(static_cast<int32_t>(ResourceManager_MapSize.x), bounds.lrx + 2);
                    bounds.lry = std::min(static_cast<int32_t>(ResourceManager_MapSize.y), bounds.lry + 2);
                }

                for (int32_t x = bounds.ulx; x < bounds.lrx; ++x) {
                    for (int32_t y = bounds.uly; y < bounds.lry; ++y) {
                        access_map(x, y) = 0x00;
                    }
                }
            }
        }

        const ThreatModel* const model = GetThreatModel();

        if (model) {
            for (int32_t x = 0; x < ResourceManager_MapSize.x; ++x) {
                for (int32_t y = 0; y < ResourceManager_MapSize.y; ++y) {
                    if (model->IsInSight(Point(x, y))) {
                        access_map(x, y) = 0x00;
                    }
                }
            }
        }

        int32_t mineable_cell_count = 0;
        int32_t pending_mine_order_count = 0;
        int32_t existing_mine_count = 0;

        for (int32_t x = 0; x < ResourceManager_MapSize.x; ++x) {
            for (int32_t y = 0; y < ResourceManager_MapSize.y; ++y) {
                if (access_map(x, y)) {
                    ++mineable_cell_count;

                    if (info_map[x][y] & INFO_MAP_MINE_FIELD) {
                        ++pending_mine_order_count;

                        access_map(x, y) = 0x00;
                    }

                } else {
                    info_map[x][y] &= ~INFO_MAP_MINE_FIELD;
                }
            }
        }

        for (auto it = UnitsManager_GroundCoverUnits.Begin(), it_end = UnitsManager_GroundCoverUnits.End();
             it != it_end; ++it) {
            if ((*it).team == player_team && ((*it).GetUnitType() == LANDMINE || (*it).GetUnitType() == SEAMINE)) {
                if (access_map((*it).grid_x, (*it).grid_y)) {
                    ++existing_mine_count;

                    info_map[(*it).grid_x][(*it).grid_y] &= ~INFO_MAP_MINE_FIELD;
                    access_map((*it).grid_x, (*it).grid_y) = 0x00;
                }
            }
        }

        int32_t mine_orders_to_add =
            ((minefield_density * mineable_cell_count) / 100) - pending_mine_order_count - existing_mine_count;

        constexpr int32_t MaximumPendingMineOrders{32};

        if (mine_orders_to_add >= MaximumPendingMineOrders - pending_mine_order_count) {
            mine_orders_to_add = MaximumPendingMineOrders - pending_mine_order_count;
        }

        mineable_cell_count -= pending_mine_order_count + existing_mine_count;

        if (mine_orders_to_add > 0) {
            for (int32_t x = 0; x < ResourceManager_MapSize.x && mine_orders_to_add; ++x) {
                for (int32_t y = 0; y < ResourceManager_MapSize.y && mine_orders_to_add; ++y) {
                    if (access_map(x, y)) {
                        if (Randomizer_Generate(mineable_cell_count) + 1 <= mine_orders_to_add) {
                            info_map[x][y] |= INFO_MAP_MINE_FIELD;
                            --mine_orders_to_add;
                        }

                        --mineable_cell_count;
                    }
                }
            }

            if (!place_mines_task) {
                place_mines_task = (new (std::nothrow) TaskPlaceMines(player_team));
                TaskManager.AppendTask(*place_mines_task);
            }
        }
    }
}

void AiPlayer::ChangeTasksPendingFlag(bool value) { tasks_pending = value; }

void AiPlayer::LogEndTurnState() const {
    AILOG(log, "Team {}: finished turn {}, init needed {}, tasks pending {}, end turn checks {}.", player_team,
          UnitsManager_TeamInfo[player_team].finished_turn, need_init, tasks_pending, end_turn_retry_counter);
}

/* Runs the team's end turn checks, one per call. Their count wraps around while the team waits for a player to end
 * the turn, and the checks start over.
 */
bool AiPlayer::CheckEndTurn() {
    bool result;

    /* Each round of end-of-turn reminders can wake a task that does a little and sets the pending flag again, which
     * starts the count to the next round over: the team then never finishes its turn and the game waits for it for
     * ever (seen in a long computer-only game). After this many rounds the team ends its turn where the game would
     * end it anyway.
     */
    static constexpr int32_t AiPlayer_EndTurnRoundsMax{40};

    if (!need_init && end_turn_rounds >= AiPlayer_EndTurnRoundsMax &&
        (GameManager_PlayMode == PLAY_MODE_TURN_BASED || GameManager_GameState == GAME_STATE_9_END_TURN ||
         IsDemoMode())) {
        if (end_turn_rounds == AiPlayer_EndTurnRoundsMax) {
            SDL_Log("AI: team %i ends its turn %i after %i rounds of end of turn reminders.", player_team + 1,
                    GameManager_TurnCounter, end_turn_rounds);

            Ai_CountRoundLimit(player_team);

            ++end_turn_rounds;
        }

        GameManager_RefreshOrders(player_team, true);

        return false;
    }

    if (!need_init) {
        if (!tasks_pending) {
            if (!end_turn_retry_counter) {
                TaskManager.MarkTasksForProcessing(player_team);
            }

            ++end_turn_retry_counter;

#if !defined(NDEBUG)
            if (!end_turn_retry_counter) {
                Reminders_ClearTaskCounts();
            }
#endif /* !defined(NDEBUG) */

            if (end_turn_retry_counter >= 10) {
                if (end_turn_retry_counter != 10 || AreActionsPending()) {
                    if (end_turn_retry_counter != 20) {
                        if (end_turn_retry_counter != 30) {
                            if (end_turn_retry_counter != 60) {
                                if (end_turn_retry_counter > 120) {
                                    if (GameManager_PlayMode == PLAY_MODE_TURN_BASED ||
                                        GameManager_GameState == GAME_STATE_9_END_TURN || IsDemoMode()) {
                                        GameManager_RefreshOrders(player_team, true);
                                    }
                                }

                                result = false;

                            } else {
                                TaskManager.EndTurn(player_team);
                                ++end_turn_rounds;

                                result = true;
                            }

                        } else {
                            RegisterReadyAndAbleUnits(&UnitsManager_MobileLandSeaUnits);
                            RegisterReadyAndAbleUnits(&UnitsManager_MobileAirUnits);

                            result = true;
                        }

                    } else {
                        CheckAttacks();

                        result = true;
                    }

                } else {
                    TaskManager.EndTurn(player_team);
                    ++end_turn_rounds;

                    result = true;
                }

            } else {
                result = false;
            }

        } else {
            end_turn_retry_counter = 0;

            result = false;
        }

    } else {
        BeginTurn();

        result = true;
    }

    return result;
}

bool AiPlayer::CreateBuilding(ResourceID unit_type, Point position, Task* task) {
    return dynamic_cast<TaskManageBuildings*>(FindManager(position))
        ->CreateBuilding(unit_type, task, task->GetPriority());
}

void AiPlayer::Init(uint16_t team) {
    strategy = AI_STRATEGY_RANDOM;
    greenhouse_ratio = -1;
    minefield_density = -1;

    if (info_map) {
        for (int32_t x = 0; x < dimension_x; ++x) {
            delete[] info_map[x];
        }

        delete[] info_map;
        info_map = nullptr;
    }

    if (mine_map) {
        for (int32_t x = 0; x < dimension_x; ++x) {
            delete[] mine_map[x];
        }

        delete[] mine_map;
        mine_map = nullptr;
    }

    spotted_units.Clear();
    threat_model.Reset();
    enemy_model.Reset();
    AiFortress_Reset(team);
    AiOpening_Reset(team);
    enemy_model_epoch = 0;
    enemy_model_turn = -1;
    own_force_mobile.clear();
    own_force_all.clear();
    own_force_turn = -1;
    repair_sites.clear();
    repair_sites_turn = -1;
    cached_map_shape_valid = false;
    best_upgrade_breakpoint = 100;
    ChangeRecords();
    own_bases.clear();
    enemy_bases.clear();
    sight_turns.clear();
    lost_contacts.clear();
    searched_teams = 0;
    kill_zones.Reset();
    reach_maps.clear();
    way_maps.clear();
    blocked_clearings.clear();
    air_force.Clear();
    ground_forces.Clear();

    player_team = team;
    need_init = true;
    tasks_pending = true;

    builder_types.clear();

    for (int32_t unit_type = UNIT_START; unit_type < UNIT_END; ++unit_type) {
        builder_types.push_back(Builder_GetBuilderType(player_team, static_cast<ResourceID>(unit_type)));
    }

    task_list.Clear();

    find_mines_task = nullptr;
    supply_task = nullptr;
    place_mines_task = nullptr;

    task_clear_ground_zone = nullptr;
    task_clear_air_zone = nullptr;

    check_assaults_task = nullptr;
    attack_reserve_task = nullptr;
    defense_reserve_task = nullptr;

    attack_limit = AttackTaskLimitMin;

    InitWeightTables();
}

/* The weight tables a computer player starts with, UpdateWeightTables() then adds the weights of its strategy. */
void AiPlayer::InitWeightTables() {
    int32_t opponent = AiDifficulty_GetLevel(player_team);

    weight_table_ground_defense.Clear();
    weight_table_ground_defense.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_EXPERT) {
        weight_table_ground_defense.Add(COMMANDO, 2);
    }

    weight_table_ground_defense.Add(TANK, 1);
    weight_table_ground_defense.Add(ARTILLRY, 1);
    weight_table_ground_defense.Add(ROCKTLCH, 1);
    weight_table_ground_defense.Add(MISSLLCH, 2);
    weight_table_ground_defense.Add(BATTLSHP, 1);
    weight_table_ground_defense.Add(MSSLBOAT, 2);
    weight_table_ground_defense.Add(BOMBER, 2);
    weight_table_ground_defense.Add(JUGGRNT, 1);
    weight_table_ground_defense.Add(ALNTANK, 1);
    weight_table_ground_defense.Add(ALNASGUN, 1);
    weight_table_ground_defense.Add(ALNPLANE, 1);

    weight_table_scout.Clear();
    weight_table_scout.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_EXPERT) {
        weight_table_scout.Add(COMMANDO, 1);
    }

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_scout.Add(ARTYTRRT, 1);
        weight_table_scout.Add(ANTIMSSL, 1);
    }

    if (opponent >= OPPONENT_TYPE_APPRENTICE) {
        weight_table_scout.Add(GUNTURRT, 1);
    }

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_scout.Add(SUBMARNE, 1);
    }

    weight_table_scout.Add(SCOUT, 2);
    weight_table_scout.Add(TANK, 1);
    weight_table_scout.Add(ARTILLRY, 2);
    weight_table_scout.Add(ROCKTLCH, 1);
    weight_table_scout.Add(MISSLLCH, 2);
    weight_table_scout.Add(BATTLSHP, 2);
    weight_table_scout.Add(MSSLBOAT, 2);
    weight_table_scout.Add(BOMBER, 3);
    weight_table_scout.Add(JUGGRNT, 1);
    weight_table_scout.Add(ALNTANK, 1);
    weight_table_scout.Add(ALNASGUN, 1);
    weight_table_scout.Add(ALNPLANE, 1);

    weight_table_tanks.Clear();
    weight_table_tanks.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_APPRENTICE) {
        weight_table_tanks.Add(GUNTURRT, 1);
    }

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_tanks.Add(ANTIMSSL, 1);
    }

    if (opponent >= OPPONENT_TYPE_EXPERT) {
        weight_table_tanks.Add(COMMANDO, 1);
    }

    weight_table_tanks.Add(TANK, 2);
    weight_table_tanks.Add(ARTILLRY, 1);
    weight_table_tanks.Add(ROCKTLCH, 1);
    weight_table_tanks.Add(MISSLLCH, 2);
    weight_table_tanks.Add(BATTLSHP, 2);
    weight_table_tanks.Add(MSSLBOAT, 2);
    weight_table_tanks.Add(BOMBER, 3);
    weight_table_tanks.Add(JUGGRNT, 1);
    weight_table_tanks.Add(ALNTANK, 1);
    weight_table_tanks.Add(ALNASGUN, 1);
    weight_table_tanks.Add(ALNPLANE, 1);

    weight_table_assault_guns.Clear();
    weight_table_assault_guns.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_EXPERT) {
        weight_table_assault_guns.Add(COMMANDO, 1);
    }

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_assault_guns.Add(ANTIMSSL, 1);
    }

    if (opponent >= OPPONENT_TYPE_APPRENTICE) {
        weight_table_assault_guns.Add(GUNTURRT, 1);
    }

    weight_table_assault_guns.Add(TANK, 2);
    weight_table_assault_guns.Add(ARTILLRY, 1);
    weight_table_assault_guns.Add(ROCKTLCH, 1);
    weight_table_assault_guns.Add(MISSLLCH, 2);
    weight_table_assault_guns.Add(BATTLSHP, 2);
    weight_table_assault_guns.Add(MSSLBOAT, 2);
    weight_table_assault_guns.Add(BOMBER, 3);
    weight_table_assault_guns.Add(JUGGRNT, 1);
    weight_table_assault_guns.Add(ALNTANK, 1);
    weight_table_assault_guns.Add(ALNASGUN, 1);
    weight_table_assault_guns.Add(ALNPLANE, 1);

    weight_table_missile_launcher.Clear();
    weight_table_missile_launcher.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_EXPERT) {
        weight_table_missile_launcher.Add(COMMANDO, 1);
    }

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_missile_launcher.Add(ANTIMSSL, 1);
    }

    weight_table_missile_launcher.Add(TANK, 1);
    weight_table_missile_launcher.Add(ARTILLRY, 1);
    weight_table_missile_launcher.Add(ROCKTLCH, 1);
    weight_table_missile_launcher.Add(MISSLLCH, 2);
    weight_table_missile_launcher.Add(BATTLSHP, 1);
    weight_table_missile_launcher.Add(MSSLBOAT, 2);
    weight_table_missile_launcher.Add(BOMBER, 3);
    weight_table_missile_launcher.Add(JUGGRNT, 1);
    weight_table_missile_launcher.Add(ALNTANK, 1);
    weight_table_missile_launcher.Add(ALNASGUN, 1);
    weight_table_missile_launcher.Add(ALNPLANE, 1);

    weight_table_air_defense.Clear();
    weight_table_air_defense.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_EXPERT) {
        weight_table_air_defense.Add(COMMANDO, 2);
    }

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_air_defense.Add(ANTIMSSL, 1);
    }

    if (opponent >= OPPONENT_TYPE_APPRENTICE) {
        weight_table_air_defense.Add(GUNTURRT, 1);
    }

    weight_table_air_defense.Add(SCOUT, 1);
    weight_table_air_defense.Add(TANK, 1);
    weight_table_air_defense.Add(ARTILLRY, 1);
    weight_table_air_defense.Add(ROCKTLCH, 1);
    weight_table_air_defense.Add(MISSLLCH, 1);
    weight_table_air_defense.Add(BATTLSHP, 1);
    weight_table_air_defense.Add(MSSLBOAT, 1);
    weight_table_air_defense.Add(JUGGRNT, 1);
    weight_table_air_defense.Add(ALNTANK, 1);
    weight_table_air_defense.Add(ALNASGUN, 1);

    weight_table_aircrafts.Clear();
    weight_table_aircrafts.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_aircrafts.Add(ANTIAIR, 3);
    }

    weight_table_aircrafts.Add(SP_FLAK, 3);
    weight_table_aircrafts.Add(FASTBOAT, 3);
    weight_table_aircrafts.Add(FIGHTER, 1);
    weight_table_aircrafts.Add(ALNPLANE, 1);

    weight_table_bomber.Clear();
    weight_table_bomber.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_bomber.Add(ANTIAIR, 1);
    }

    weight_table_bomber.Add(SP_FLAK, 1);
    weight_table_bomber.Add(FASTBOAT, 1);
    weight_table_bomber.Add(FIGHTER, 3);

    weight_table_bomber.Add(ALNPLANE, 3);

    weight_table_9.Clear();
    weight_table_9.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_9.Add(ANTIAIR, 1);
    }

    weight_table_9.Add(SP_FLAK, 1);
    weight_table_9.Add(FASTBOAT, 1);
    weight_table_9.Add(FIGHTER, 1);
    weight_table_9.Add(ALNPLANE, 1);

    weight_table_fastboat.Clear();
    weight_table_fastboat.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_fastboat.Add(ARTYTRRT, 1);
        weight_table_fastboat.Add(ANTIMSSL, 1);
        weight_table_fastboat.Add(SUBMARNE, 1);
    }

    weight_table_fastboat.Add(ARTILLRY, 1);
    weight_table_fastboat.Add(ROCKTLCH, 1);
    weight_table_fastboat.Add(MISSLLCH, 1);
    weight_table_fastboat.Add(CORVETTE, 1);
    weight_table_fastboat.Add(BATTLSHP, 1);
    weight_table_fastboat.Add(MSSLBOAT, 1);
    weight_table_fastboat.Add(JUGGRNT, 1);
    weight_table_fastboat.Add(ALNTANK, 1);
    weight_table_fastboat.Add(ALNASGUN, 1);

    weight_table_corvette.Clear();
    weight_table_corvette.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_corvette.Add(ARTYTRRT, 1);
        weight_table_corvette.Add(ANTIMSSL, 1);
    }

    weight_table_corvette.Add(ARTILLRY, 1);
    weight_table_corvette.Add(ROCKTLCH, 1);
    weight_table_corvette.Add(MISSLLCH, 1);
    weight_table_corvette.Add(CORVETTE, 1);
    weight_table_corvette.Add(BATTLSHP, 2);
    weight_table_corvette.Add(MSSLBOAT, 2);
    weight_table_corvette.Add(BOMBER, 3);
    weight_table_corvette.Add(JUGGRNT, 1);
    weight_table_corvette.Add(ALNASGUN, 1);
    weight_table_corvette.Add(ALNPLANE, 1);

    weight_table_submarine.Clear();
    weight_table_submarine.SetTeam(player_team);
    weight_table_submarine.Add(CORVETTE, 1);

    weight_table_battleships.Clear();
    weight_table_battleships.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_battleships.Add(SUBMARNE, 3);
        weight_table_battleships.Add(ANTIMSSL, 1);
    }

    weight_table_battleships.Add(ARTILLRY, 1);

    weight_table_battleships.Add(ROCKTLCH, 1);
    weight_table_battleships.Add(MISSLLCH, 1);
    weight_table_battleships.Add(CORVETTE, 1);
    weight_table_battleships.Add(BATTLSHP, 2);
    weight_table_battleships.Add(MSSLBOAT, 1);
    weight_table_battleships.Add(BOMBER, 3);
    weight_table_battleships.Add(JUGGRNT, 1);
    weight_table_battleships.Add(ALNASGUN, 1);
    weight_table_battleships.Add(ALNPLANE, 1);

    weight_table_support_ships.Clear();
    weight_table_support_ships.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_APPRENTICE) {
        weight_table_support_ships.Add(GUNTURRT, 1);
    }

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_support_ships.Add(ARTYTRRT, 1);
        weight_table_support_ships.Add(ANTIMSSL, 1);
        weight_table_support_ships.Add(SUBMARNE, 1);
    }

    weight_table_support_ships.Add(SCOUT, 1);
    weight_table_support_ships.Add(TANK, 1);
    weight_table_support_ships.Add(ARTILLRY, 1);
    weight_table_support_ships.Add(ROCKTLCH, 1);
    weight_table_support_ships.Add(MISSLLCH, 1);
    weight_table_support_ships.Add(CORVETTE, 1);
    weight_table_support_ships.Add(BATTLSHP, 1);
    weight_table_support_ships.Add(MSSLBOAT, 1);
    weight_table_support_ships.Add(BOMBER, 1);
    weight_table_support_ships.Add(JUGGRNT, 1);
    weight_table_support_ships.Add(ALNTANK, 1);
    weight_table_support_ships.Add(ALNASGUN, 1);
    weight_table_support_ships.Add(ALNPLANE, 1);

    weight_table_missileboat.Clear();
    weight_table_missileboat.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_missileboat.Add(ANTIMSSL, 1);
    }

    weight_table_missileboat.Add(MISSLLCH, 1);
    weight_table_missileboat.Add(CORVETTE, 1);
    weight_table_missileboat.Add(BATTLSHP, 1);

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_missileboat.Add(SUBMARNE, 3);
    }

    weight_table_missileboat.Add(MSSLBOAT, 1);
    weight_table_missileboat.Add(BOMBER, 3);
    weight_table_missileboat.Add(JUGGRNT, 1);
    weight_table_missileboat.Add(ALNPLANE, 1);

    weight_table_commando.Clear();
    weight_table_commando.SetTeam(player_team);
    weight_table_commando.Add(INFANTRY, 1);

    weight_table_infantry.Clear();
    weight_table_infantry.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_AVERAGE) {
        weight_table_infantry.Add(ANTIMSSL, 1);
    }

    if (opponent >= OPPONENT_TYPE_APPRENTICE) {
        weight_table_infantry.Add(GUNTURRT, 1);
    }

    weight_table_infantry.Add(TANK, 1);

    weight_table_infantry.Add(ARTILLRY, 1);
    weight_table_infantry.Add(ROCKTLCH, 1);
    weight_table_infantry.Add(MISSLLCH, 1);
    weight_table_infantry.Add(INFANTRY, 1);
    weight_table_infantry.Add(BATTLSHP, 1);
    weight_table_infantry.Add(MSSLBOAT, 1);
    weight_table_infantry.Add(BOMBER, 1);
    weight_table_infantry.Add(JUGGRNT, 1);
    weight_table_infantry.Add(ALNTANK, 1);
    weight_table_infantry.Add(ALNASGUN, 1);
    weight_table_infantry.Add(ALNPLANE, 1);

    weight_table_generic.Clear();
    weight_table_generic.SetTeam(player_team);

    if (opponent >= OPPONENT_TYPE_EXPERT) {
        weight_table_generic.Add(COMMANDO, 1);
        weight_table_generic.Add(INFANTRY, 1);
    }

    weight_table_generic.Add(SCOUT, 1);
    weight_table_generic.Add(TANK, 1);
    weight_table_generic.Add(ARTILLRY, 1);
    weight_table_generic.Add(ROCKTLCH, 1);
    weight_table_generic.Add(MISSLLCH, 1);
    weight_table_generic.Add(BATTLSHP, 1);
    weight_table_generic.Add(MSSLBOAT, 1);
    weight_table_generic.Add(BOMBER, 1);
    weight_table_generic.Add(JUGGRNT, 1);
    weight_table_generic.Add(ALNTANK, 1);
    weight_table_generic.Add(ALNASGUN, 1);
    weight_table_generic.Add(ALNPLANE, 1);
}

int32_t AiPlayer::GetPredictedAttack(const SpottedUnit& target, int32_t caution_level) {
    return GetTotalProjectedDamage(target, caution_level, player_team, &UnitsManager_MobileLandSeaUnits) +
           GetTotalProjectedDamage(target, caution_level, player_team, &UnitsManager_MobileAirUnits);
}

/* Brings the threat model up to date for a query, after the turn start of a team that was just set up; false while
 * there is no map.
 */
bool AiPlayer::UpdateThreatModel() {
    bool result;

    if (ResourceManager_MapSize.x > 0) {
        if (need_init) {
            BeginTurn();
        }

        threat_model.Update(spotted_units, records_epoch, ground_forces, air_force);

        result = true;

    } else {
        result = false;
    }

    return result;
}

/* The damage the unit can take on each cell, from the threat model.
 */
int16_t** AiPlayer::GetDamagePotentialMap(UnitInfo* unit, int32_t caution_level) {
    int16_t** result;

    if (UpdateThreatModel()) {
        result = threat_model.GetView(ThreatModel::GetRiskLevel(unit),
                                      unit->GetBaseValues()->GetAttribute(ATTRIB_ARMOR), caution_level, mine_map);

    } else {
        result = nullptr;
    }

    return result;
}

/* The damage a unit of the type can take on each cell, from the threat model.
 */
int16_t** AiPlayer::GetDamagePotentialMap(ResourceID unit_type, int32_t caution_level) {
    int16_t** result;

    if (UpdateThreatModel()) {
        result = threat_model.GetView(ThreatModel::GetRiskLevel(unit_type),
                                      UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[player_team], unit_type)
                                          ->GetAttribute(ATTRIB_ARMOR),
                                      caution_level, mine_map);

    } else {
        result = nullptr;
    }

    return result;
}

/* The damage the unit can take on the site, from the threat model.
 */
int32_t AiPlayer::GetDamagePotential(UnitInfo* unit, Point site, int32_t caution_level) {
    int32_t result;

    if (caution_level != CAUTION_LEVEL_NONE && UpdateThreatModel()) {
        result = QueryThreatModel(unit, site, caution_level);

    } else {
        result = 0;
    }

    return result;
}

// the threat model as the team last brought it up to date, -1 before its first use
int32_t AiPlayer::GetModelDamagePotential(UnitInfo* unit, Point site, int32_t caution_level) const {
    int32_t result;

    if (caution_level == CAUTION_LEVEL_NONE) {
        result = 0;

    } else if (threat_model.IsBuilt()) {
        result = QueryThreatModel(unit, site, caution_level);

    } else {
        result = -1;
    }

    return result;
}

/* The sight estimate of the threat model, brought up to date.
 */
bool AiPlayer::IsInEnemySight(UnitInfo* unit, Point site) {
    return UpdateThreatModel() && threat_model.IsSeen(site, ThreatModel::GetRiskLevel(unit));
}

const ThreatModel* AiPlayer::GetThreatModel() {
    const ThreatModel* result;

    if (UpdateThreatModel()) {
        result = &threat_model;

    } else {
        result = nullptr;
    }

    return result;
}

ThreatModel::StopResult AiPlayer::SimulateStop(UnitInfo* unit, Point site, int32_t shots,
                                               std::vector<ThreatModel::Reactor>& reactors) {
    ThreatModel::StopResult result{0, 0, false};

    if (UpdateThreatModel()) {
        const std::vector<ThreatModel::Stop> stops{{site, ThreatModel::GetRiskLevel(unit),
                                                    unit->GetBaseValues()->GetAttribute(ATTRIB_ARMOR), unit->hits,
                                                    shots}};
        std::vector<ThreatModel::StopResult> results;

        threat_model.SimulateReactions(stops, reactors, results);

        result = results.front();
    }

    return result;
}

int32_t AiPlayer::GetNextTurnFire(UnitInfo* unit, Point site, const std::vector<const SpottedUnit*>& excluded) {
    int32_t result;

    if (UpdateThreatModel()) {
        result = threat_model.GetNextTurnFire(site, ThreatModel::GetRiskLevel(unit),
                                              unit->GetBaseValues()->GetAttribute(ATTRIB_ARMOR), excluded);

    } else {
        result = 0;
    }

    return result;
}

int32_t AiPlayer::GetMineDamage(UnitInfo* unit, Point site) {
    int32_t result;

    if (UpdateThreatModel()) {
        result = QueryThreatModel(unit, site, CAUTION_LEVEL_NONE);

    } else {
        result = 0;
    }

    return result;
}

// the model's damage on the site; fire at a stealthy unit counts only where an enemy is thought to detect it
int32_t AiPlayer::QueryThreatModel(UnitInfo* unit, Point site, int32_t caution_level) const {
    return threat_model.GetDamage(site, ThreatModel::GetRiskLevel(unit),
                                  unit->GetBaseValues()->GetAttribute(ATTRIB_ARMOR), caution_level, mine_map);
}

// the threat model follows the changed records at its next use
void AiPlayer::ChangeRecords() { ++records_epoch; }

/* The damage map of the unit's kind as the team last read it, -1 without one.
 */
int32_t AiPlayer::GetCachedDamagePotential(UnitInfo* unit, Point site, int32_t caution_level) const {
    int32_t result;

    if (caution_level == CAUTION_LEVEL_NONE) {
        result = 0;

    } else {
        result = threat_model.GetViewDamage(site, ThreatModel::GetRiskLevel(unit),
                                            unit->GetBaseValues()->GetAttribute(ATTRIB_ARMOR), caution_level);
    }

    return result;
}

void AiPlayer::ClearZone(Zone* zone) {
    if (zone->unit->flags & MOBILE_AIR_UNIT) {
        if (!task_clear_air_zone) {
            task_clear_air_zone = new (std::nothrow) TaskClearZone(player_team, MOBILE_AIR_UNIT);

            TaskManager.AppendTask(*task_clear_air_zone);
        }

        task_clear_air_zone->AddZone(zone);

    } else {
        if (!task_clear_ground_zone) {
            task_clear_ground_zone = new (std::nothrow) TaskClearZone(player_team, MOBILE_SEA_UNIT | MOBILE_LAND_UNIT);
            TaskManager.AppendTask(*task_clear_ground_zone);
        }

        task_clear_ground_zone->AddZone(zone);
    }
}

void AiPlayer::WithdrawZone(Zone* zone) {
    TaskClearZone* const task =
        (zone->unit->flags & MOBILE_AIR_UNIT) ? task_clear_air_zone.Get() : task_clear_ground_zone.Get();

    if (task) {
        task->RemoveZone(zone);
    }
}

/* the scouts of the team and those ordered against its other armed units */
bool AiPlayer::IsScoutCapped() const {
    int32_t scouts = 0;
    int32_t others = 0;

    for (SmartList<UnitInfo>* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if ((*it).team == player_team && (*it).hits > 0) {
                if ((*it).GetUnitType() == SCOUT) {
                    ++scouts;

                } else if ((*it).GetBaseValues()->GetAttribute(ATTRIB_ATTACK) > 0) {
                    ++others;
                }
            }
        }
    }

    for (auto it = TaskManager.GetTasksOfType(TaskType_TaskCreateUnit).Begin(),
              it_end = TaskManager.GetTasksOfType(TaskType_TaskCreateUnit).End();
         it != it_end; ++it) {
        if ((*it).GetTeam() == player_team) {
            const TaskCreate* const task = dynamic_cast<TaskCreate*>(it->Get());

            if (task && task->GetUnitType() == SCOUT) {
                ++scouts;
            }
        }
    }

    return AiWaste_IsScoutCapped(scouts, others);
}

/* Item 367: more of the favorite unit while it is less than half of the army. Where no target is asked for
 * (\p is_any_target) it can be picked from the start, before the team knows an enemy it is good against.
 */
void AiPlayer::AddFavoriteWeight(WeightTable& table, uint16_t flags, bool is_any_target) {
    const ResourceID favorite = AiFavorite_Get(player_team);

    if (favorite == INVALID_ID) {
        return;
    }

    if (is_any_target && table.GetWeight(favorite) == 0) {
        table.Add(favorite, 1);
    }

    int32_t others = 0;

    for (uint32_t i = 0; i < table.GetCount(); ++i) {
        if (table[i].unit_type != INVALID_ID && table[i].unit_type != favorite) {
            others += table[i].weight;
        }
    }

    const int32_t favorite_value =
        AiPlayer_CountUnits(player_team, favorite) * Ai_GetNormalRateBuildCost(favorite, player_team);
    const int32_t army_value = GetMilitaryValue();

    for (uint32_t i = 0; i < table.GetCount(); ++i) {
        if (table[i].unit_type == favorite) {
            table[i].weight = static_cast<int16_t>(std::min<int32_t>(
                Favorite_GetBuildWeight(table[i].weight, others, favorite_value, army_value), INT16_MAX));
        }
    }
}

WeightTable AiPlayer::GetFilteredWeightTable(ResourceID unit_type, uint16_t flags) {
    WeightTable table(GetWeightTable(unit_type));

    if (flags & 0x01) {
        for (uint32_t i = 0; i < table.GetCount(); ++i) {
            if (table[i].unit_type != INVALID_ID &&
                (ResourceManager_GetUnit(table[i].unit_type).GetFlags() & STATIONARY)) {
                table[i].weight = 0;
            }
        }
    }

    if (flags & 0x02) {
        for (uint32_t i = 0; i < table.GetCount(); ++i) {
            if (table[i].unit_type != INVALID_ID &&
                (ResourceManager_GetUnit(table[i].unit_type).GetFlags() & REGENERATING_UNIT)) {
                table[i].weight = 0;
            }
        }
    }

    if (AiCommander_IsActive(player_team)) {
        for (uint32_t i = 0; i < table.GetCount(); ++i) {
            if (table[i].unit_type != INVALID_ID && table[i].weight > 0) {
                const int32_t pct = AiCommander_GetUnitWeightPercent(player_team, table[i].unit_type);
                table[i].weight = std::max<int16_t>(1, static_cast<int16_t>((table[i].weight * pct) / 100));
            }
        }
    }

    /* a test opponent style (item 215) leans on the units of its style */
    if (AiStyle_GetStyle(player_team) != AI_STYLE_NONE) {
        for (uint32_t i = 0; i < table.GetCount(); ++i) {
            if (table[i].unit_type != INVALID_ID && table[i].weight > 0) {
                const int32_t pct = AiStyle_GetUnitWeightPercent(player_team, table[i].unit_type);
                table[i].weight = std::max<int16_t>(1, static_cast<int16_t>((table[i].weight * pct) / 100));
            }
        }
    }

    /* enough scouts for the size of the army (test switch army_plants): the plants roll another type */
    if (AiPlayer_GetArmyPlants(player_team) == 1 && IsScoutCapped()) {
        for (uint32_t i = 0; i < table.GetCount(); ++i) {
            if (table[i].unit_type == SCOUT) {
                table[i].weight = 0;
            }
        }
    }

    /* against a fortress (test switch siege_army) */
    for (uint32_t i = 0; i < table.GetCount(); ++i) {
        if (table[i].unit_type != INVALID_ID && table[i].weight > 0) {
            const int32_t pct = AiFortress_GetUnitWeight(player_team, table[i].unit_type);

            /* times 4, so that a quarter of the smallest weight is left */
            if (AiFortress_GetUnitWeight(player_team, MISSLLCH) != 100) {
                table[i].weight = static_cast<int16_t>(std::clamp((table[i].weight * pct) / 25, 1, INT16_MAX));
            }
        }
    }

    /* more missile launchers while they outrange the known towers */
    if (const int32_t parts = AiPlayer_GetRangeRaceParts(player_team); parts != 0) {
        const int32_t pct = AiRangeRace_GetLauncherWeightPercent(parts, AiPlayer_GetRangeRace(player_team));

        for (uint32_t i = 0; i < table.GetCount(); ++i) {
            if (table[i].unit_type == MISSLLCH) {
                table[i].weight = static_cast<int16_t>(std::min((table[i].weight * pct) / 100, INT16_MAX));
            }
        }
    }

    /* enough missile launchers once the team knows a tower */
    if (const int32_t wanted = AiPlayer_GetWantedLaunchers(player_team); wanted > 0) {
        if (AiPlayer_GetRangeRace(player_team).enemy_tower > 0) {
            const int32_t launchers = AiFortress_CountLaunchers(player_team);
            int32_t others = 0;

            for (uint32_t i = 0; i < table.GetCount(); ++i) {
                if (table[i].unit_type != INVALID_ID && table[i].unit_type != MISSLLCH) {
                    others += table[i].weight;
                }
            }

            for (uint32_t i = 0; i < table.GetCount(); ++i) {
                if (table[i].unit_type == MISSLLCH) {
                    table[i].weight = static_cast<int16_t>(std::min<int32_t>(
                        AiBattery_GetLauncherWeight(table[i].weight, others, launchers, wanted), INT16_MAX));
                }
            }
        }
    }

    AddFavoriteWeight(table, flags, unit_type == INVALID_ID);

    const int32_t counter_mode = Autoplay_GetSwitch(player_team, AUTOPLAY_SWITCH_ADAPTIVE_COUNTER, 0);
    if (unit_type == INVALID_ID && counter_mode == 1) {
        SyncEnemyModel();
        if (enemy_model.GetAllEnemies().total_combat_cost >= 12.0f) {
            EnsureMapShapeCached();

            for (const ResourceID seed_type : enemy_model.GetSeedCounterUnits(cached_map_has_water)) {
                const uint32_t seed_flags = ResourceManager_GetUnit(seed_type).GetFlags();
                if ((flags & 0x01) && (seed_flags & STATIONARY)) {
                    continue;
                }
                if ((flags & 0x02) && (seed_flags & REGENERATING_UNIT)) {
                    continue;
                }
                if (table.GetWeight(seed_type) == 0) {
                    table.Add(seed_type, 4);
                }
            }

            TeamUnits* const team_units = UnitsManager_TeamInfo[player_team].team_units;
            std::vector<AiUnitCombatStats> candidates;
            std::vector<uint32_t> indices;
            candidates.reserve(table.GetCount());
            indices.reserve(table.GetCount());

            for (uint32_t i = 0; i < table.GetCount(); ++i) {
                if (table[i].unit_type != INVALID_ID && table[i].weight > 0) {
                    SmartPointer<UnitValues> vals = team_units->GetCurrentUnitValues(table[i].unit_type);
                    const bool is_stat = (ResourceManager_GetUnit(table[i].unit_type).GetFlags() & STATIONARY) != 0;
                    candidates.push_back(AiPlayer_FillCombatStats(table[i].unit_type, vals.Get(), is_stat));
                    indices.push_back(i);
                }
            }

            const std::vector<int32_t> mults = enemy_model.ComputeCounterMultipliers(candidates);
            for (size_t k = 0; k < indices.size(); ++k) {
                UnitWeight& entry = table[indices[k]];
                entry.weight = std::max<int16_t>(1, static_cast<int16_t>((entry.weight * mults[k]) / 100));
            }
        }
    }

    for (uint32_t i = 0; i < table.GetCount(); ++i) {
        if (UnitInfo_IsStealthUnitType(table[i].unit_type)) {
            table[i].weight = 0;
        }
    }

    return table;
}

int32_t AiPlayer::GetCounterShare(ResourceID unit_type, ResourceID target_type) {
    const WeightTable table(GetWeightTable(target_type));
    int32_t weight = 0;
    int32_t total_weight = 0;
    int32_t result = 0;

    for (uint32_t i = 0; i < table.GetCount(); ++i) {
        if (table[i].unit_type != INVALID_ID &&
            !(ResourceManager_GetUnit(table[i].unit_type).GetFlags() & STATIONARY)) {
            total_weight += table[i].weight;

            if (table[i].unit_type == unit_type) {
                weight += table[i].weight;
            }
        }
    }

    if (total_weight > 0) {
        result = (weight * 1000) / total_weight;
    }

    return result;
}

void AiPlayer::SetInfoMapPoint(Point site) {
    if (info_map) {
        info_map[site.x][site.y] |= INFO_MAP_EXPLORED;
    }

    if (!sight_turns.empty()) {
        sight_turns[site.x * ResourceManager_MapSize.y + site.y] = GameManager_TurnCounter;
    }
}

bool AiPlayer::IsSearching() const { return searched_teams != 0; }

Point AiPlayer::GetSearchPoint(Point site) const {
    Point result = site;

    if (!lost_contacts.empty()) {
        result = lost_contacts.back().position;
    }

    return result;
}

bool AiPlayer::IsSearched(Point site, uint32_t surfaces) const {
    bool result;

    if (kill_zones.IsKillZone(site)) {
        result = true;

    } else if (!info_map || !(info_map[site.x][site.y] & INFO_MAP_EXPLORED)) {
        result = false;

    } else if (sight_turns.empty()) {
        result = true;

    } else if (sight_turns[site.x * ResourceManager_MapSize.y + site.y] < kill_zones.GetEdgeTurn(site)) {
        result = false;

    } else if (!searched_teams) {
        result = true;

    } else {
        const int32_t sight_turn = sight_turns[site.x * ResourceManager_MapSize.y + site.y];
        bool has_contact = false;

        result = true;

        for (const LostContact& contact : lost_contacts) {
            if (contact.open_surfaces & surfaces) {
                const int32_t delta_x = site.x - contact.position.x;
                const int32_t delta_y = site.y - contact.position.y;

                has_contact = true;

                if (sight_turn < contact.turn &&
                    delta_x * delta_x + delta_y * delta_y <= LostContactRadius * LostContactRadius) {
                    result = false;
                }
            }
        }

        if (!has_contact) {
            result = GameManager_TurnCounter - sight_turn < SearchMemoryTurns;
        }
    }

    return result;
}

bool AiPlayer::FindReconPoint(Point site, Point& point, uint32_t& surfaces) const {
    const World* const world = ResourceManager_GetActiveWorld();
    int32_t best_distance = INT32_MAX;
    bool result = false;

    surfaces = SURFACE_TYPE_NONE;

    if (!sight_turns.empty()) {
        for (int32_t grid_x = 0; grid_x < ResourceManager_MapSize.x; ++grid_x) {
            for (int32_t grid_y = 0; grid_y < ResourceManager_MapSize.y; ++grid_y) {
                const Point cell(grid_x, grid_y);

                if (sight_turns[grid_x * ResourceManager_MapSize.y + grid_y] < kill_zones.GetEdgeTurn(cell)) {
                    const int32_t distance = Access_GetSquaredDistance(site, cell);

                    surfaces |= world->GetSurfaceType(grid_x, grid_y);

                    if (distance < best_distance) {
                        best_distance = distance;
                        point = cell;
                        result = true;
                    }
                }
            }
        }
    }

    return result;
}

const KillZoneMap& AiPlayer::GetKillZones() const { return kill_zones; }

ResourceID AiPlayer::GetBuilderType(ResourceID unit_type) const {
    return unit_type < builder_types.size() ? builder_types[unit_type] : INVALID_ID;
}

std::vector<ResourceID> AiPlayer::GetFactoryTypes(const WeightTable& table, ResourceID first_type) const {
    std::vector<AiPlayer_Factory> factories;
    std::vector<ResourceID> result;

    for (uint32_t i = 0; i < table.GetCount(); ++i) {
        const ResourceID factory_type = GetBuilderType(table[i].unit_type);

        if (table[i].weight > 0 && factory_type != INVALID_ID) {
            const int32_t weight = factory_type == first_type ? INT32_MAX : table[i].weight;
            size_t index = 0;

            while (index < factories.size() && factories[index].factory_type != factory_type) {
                ++index;
            }

            if (index < factories.size()) {
                factories[index].weight = std::max(factories[index].weight, weight);

            } else {
                factories.push_back({factory_type, weight});
            }
        }
    }

    std::sort(factories.begin(), factories.end(), AiPlayer_IsFactoryRankedBefore);

    for (const AiPlayer_Factory& factory : factories) {
        result.push_back(factory.factory_type);
    }

    if (result.empty()) {
        result.push_back(first_type);
    }

    return result;
}

const ReachMap& AiPlayer::GetReachMap(ResourceID unit_type) {
    const ReachMap* result = nullptr;

    for (const std::unique_ptr<ReachMap>& reach_map : reach_maps) {
        if (reach_map->GetUnitType() == unit_type) {
            result = reach_map.get();
        }
    }

    if (!result) {
        std::unique_ptr<ReachMap> reach_map = std::make_unique<ReachMap>(player_team, unit_type);

        result = reach_map.get();
        reach_maps.push_back(std::move(reach_map));
    }

    return *result;
}

const WayMap& AiPlayer::GetWayMap(ResourceID unit_type) {
    size_t index = 0;

    while (index < way_maps.size() && way_maps[index]->GetUnitType() != unit_type) {
        ++index;
    }

    if (index == way_maps.size()) {
        way_maps.push_back(std::make_unique<WayMap>(player_team, unit_type));
    }

    return *way_maps[index];
}

void AiPlayer::AddBlockedClearing(Point site) {
    BlockedClearing* blocked_clearing = nullptr;

    for (BlockedClearing& entry : blocked_clearings) {
        if (entry.site == site) {
            blocked_clearing = &entry;
        }
    }

    if (blocked_clearing) {
        blocked_clearing->turn = GameManager_TurnCounter;

    } else {
        blocked_clearings.push_back({site, GameManager_TurnCounter});
    }
}

bool AiPlayer::IsClearingBlocked(Point site) const {
    bool result = false;

    for (const BlockedClearing& entry : blocked_clearings) {
        if (entry.site == site) {
            result = true;
        }
    }

    return result;
}

void AiPlayer::ForgetBlockedClearings() {
    for (size_t index = blocked_clearings.size(); index > 0; --index) {
        if (blocked_clearings[index - 1].turn + BlockedClearingTurns <= GameManager_TurnCounter) {
            blocked_clearings.erase(blocked_clearings.begin() + (index - 1));
        }
    }
}

void AiPlayer::UnitLost(UnitInfo* unit) {
    if (unit->team == player_team || unit->IsVisibleToTeam(player_team)) {
        const bool is_on_water =
            ResourceManager_GetActiveWorld()->GetSurfaceType(unit->grid_x, unit->grid_y) == SURFACE_TYPE_WATER;
        uint32_t domain;

        if (unit->flags & MOBILE_AIR_UNIT) {
            domain = MOBILE_AIR_UNIT;

        } else if ((unit->flags & MOBILE_SEA_UNIT) && (!(unit->flags & MOBILE_LAND_UNIT) || is_on_water)) {
            domain = MOBILE_SEA_UNIT;

        } else {
            domain = MOBILE_LAND_UNIT;
        }

        kill_zones.AddLoss(Point(unit->grid_x, unit->grid_y), unit->team, domain, Ai_GetStrength(*unit),
                           GameManager_TurnCounter);

        AILOG(log, "Team {}: {} of team {} lost at [{},{}], kill zone loss {}.", player_team,
              ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(), unit->team, unit->grid_x + 1,
              unit->grid_y + 1, kill_zones.GetLoss(Point(unit->grid_x, unit->grid_y), 0));
    }
}

/* The explored cells count as seen now, at the start of a game and after a load.
 */
void AiPlayer::InitSearch() {
    sight_turns.assign(ResourceManager_MapSize.x * ResourceManager_MapSize.y, 0);

    for (int32_t grid_x = 0; grid_x < ResourceManager_MapSize.x; ++grid_x) {
        for (int32_t grid_y = 0; grid_y < ResourceManager_MapSize.y; ++grid_y) {
            if (info_map[grid_x][grid_y] & INFO_MAP_EXPLORED) {
                sight_turns[grid_x * ResourceManager_MapSize.y + grid_y] = GameManager_TurnCounter;
            }
        }
    }
}

/* Computers know which teams are still in play. The search runs while one of them is an enemy of which the team holds
 * no record, and gives up a lost contact once its team is found again, its surroundings are seen or it is old.
 */
void AiPlayer::UpdateSearch() {
    const HeatMap* const heat_map = UnitsManager_TeamInfo[player_team].heat_map.get();

    if (heat_map) {
        for (int32_t grid_x = 0; grid_x < ResourceManager_MapSize.x; ++grid_x) {
            for (int32_t grid_y = 0; grid_y < ResourceManager_MapSize.y; ++grid_y) {
                if (heat_map->GetComplete(grid_x, grid_y)) {
                    sight_turns[grid_x * ResourceManager_MapSize.y + grid_y] = GameManager_TurnCounter;
                }
            }
        }
    }

    searched_teams = 0;

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (IsEnemyTeam(team)) {
            searched_teams |= 1u << team;
        }
    }

    for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
        if (!(*it).IsArea() && (*it).GetUnitTeam() < PLAYER_TEAM_MAX - 1) {
            searched_teams &= ~(1u << (*it).GetUnitTeam());
        }
    }

    for (size_t index = lost_contacts.size(); index > 0; --index) {
        LostContact& contact = lost_contacts[index - 1];

        contact.open_surfaces = GetOpenSurfaces(contact);

        if (!(searched_teams & (1u << contact.team)) || !contact.open_surfaces ||
            GameManager_TurnCounter - contact.turn >= SearchMemoryTurns) {
            lost_contacts.erase(lost_contacts.begin() + (index - 1));
        }
    }

    if (searched_teams) {
        std::string teams;

        for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
            if (searched_teams & (1u << team)) {
                teams += std::format("{}{}", teams.empty() ? "" : " ", team);
            }
        }

        AILOG(log, "Team {}: search for teams {}, {} lost contacts.", player_team, teams, lost_contacts.size());
    }
}

void AiPlayer::AddLostContact(const SpottedUnit& record) {
    LostContact contact;

    contact.position = record.GetLastPosition();
    contact.team = record.GetUnitTeam();
    contact.turn = GameManager_TurnCounter;
    contact.open_surfaces = 0;

    lost_contacts.push_back(contact);

    if (lost_contacts.size() > LostContactLimit) {
        lost_contacts.erase(lost_contacts.begin());
    }
}

/* The surfaces of the cells near the contact that the team has not seen since it lost the contact.
 */
uint32_t AiPlayer::GetOpenSurfaces(const LostContact& contact) const {
    const World* const world = ResourceManager_GetActiveWorld();
    uint32_t result = SURFACE_TYPE_NONE;

    for (int32_t grid_x = std::max(0, contact.position.x - LostContactRadius);
         grid_x <= std::min(ResourceManager_MapSize.x - 1, contact.position.x + LostContactRadius); ++grid_x) {
        for (int32_t grid_y = std::max(0, contact.position.y - LostContactRadius);
             grid_y <= std::min(ResourceManager_MapSize.y - 1, contact.position.y + LostContactRadius); ++grid_y) {
            const int32_t delta_x = grid_x - contact.position.x;
            const int32_t delta_y = grid_y - contact.position.y;

            if (delta_x * delta_x + delta_y * delta_y <= LostContactRadius * LostContactRadius &&
                sight_turns[grid_x * ResourceManager_MapSize.y + grid_y] < contact.turn) {
                result |= world->GetSurfaceType(grid_x, grid_y);
            }
        }
    }

    return result;
}

void AiPlayer::UpdateMineMap(Point site) {
    if (mine_map && mine_map[site.x][site.y] < 0) {
        SetMineMapEntry(site.x, site.y, 0);
    }
}

void AiPlayer::MarkMineMapPoint(Point site) {
    if (mine_map) {
        SetMineMapEntry(site.x, site.y, -1);
    }
}

/* A cell of the mine belief; the threat model follows a change of a suspected mine.
 */
void AiPlayer::SetMineMapEntry(int32_t grid_x, int32_t grid_y, int8_t value) {
    int8_t& entry = mine_map[grid_x][grid_y];

    if (entry != value && (entry > 0 || value > 0)) {
        threat_model.ChangeMineBelief(grid_x, grid_y);
    }

    entry = value;
}

const int8_t* const* AiPlayer::GetMineMap() const { return mine_map; }

int8_t AiPlayer::GetMineMapEntry(Point site) {
    int8_t result;

    if (mine_map) {
        result = mine_map[site.x][site.y];

    } else {
        result = 0;
    }

    return result;
}

bool AiPlayer::IsPassable(const int16_t* const* damage_potential_map, int32_t unit_hits, Point site) {
    return damage_potential_map[site.x][site.y] < unit_hits || GetMineMapEntry(site) <= 0;
}

int32_t AiPlayer::FindRevealCell(UnitInfo* unit, const std::vector<Point>& cells) {
    const int32_t scan = unit->GetBaseValues()->GetAttribute(ATTRIB_SCAN);
    int32_t result = -1;

    for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
        if (!(*it).IsArea() && !(*it).IsVisible() && IsAbleToAttack(*it, unit->GetUnitType())) {
            const Point position = (*it).GetLastPosition();
            const int32_t limit = (result >= 0) ? result : static_cast<int32_t>(cells.size());

            for (int32_t i = 0; i < limit; ++i) {
                if (Access_GetSquaredDistance(cells[i], position) <= scan * scan) {
                    result = i;

                    break;
                }
            }
        }
    }

    return result;
}

/* A mine is suspected where a mine layer in sight stops, with the values of the mine type, as the team does not know
 * the layer's clan or upgrades.
 */
void AiPlayer::FindMines(UnitInfo* unit) {
    if (mine_map) {
        Point position(unit->grid_x, unit->grid_y);
        int32_t attack = TeamUnits_CreateStockValues(LANDMINE)->GetAttribute(ATTRIB_ATTACK);

        SetMineMapEntry(position.x, position.y, (attack + mine_map[position.x][position.y]) / 2);

        if (!find_mines_task) {
            find_mines_task = new (std::nothrow) TaskFindMines(player_team, position);

            TaskManager.AppendTask(*find_mines_task);
        }
    }
}

WeightTable AiPlayer::GetExtendedWeightTable(const SpottedUnit& spotted_unit, uint8_t flags) {
    const uint16_t target_team = spotted_unit.GetUnitTeam();
    WeightTable table = GetFilteredWeightTable(spotted_unit.GetUnitType(), flags);
    TeamUnits* team_units = UnitsManager_TeamInfo[player_team].team_units;
    Point position = spotted_unit.GetLastPosition();

    if (target_team == PLAYER_TEAM_ALIEN) {
        table = GetFilteredWeightTable(ADUMP, flags);
    }

    if (spotted_unit.GetUnitFlags() & STATIONARY) {
        bool is_water_present = false;
        Rect bounds;
        auto world = ResourceManager_GetActiveWorld();

        spotted_unit.GetLastBounds(&bounds);

        for (int32_t x = bounds.ulx; x < bounds.lrx; ++x) {
            for (int32_t y = bounds.uly; y < bounds.lry; ++y) {
                if (world->GetSurfaceType(x, y) == SURFACE_TYPE_WATER) {
                    is_water_present = true;
                }
            }
        }

        if (is_water_present) {
            table.Add(CORVETTE, 1);
        }
    }

    for (uint32_t i = 0; i < table.GetCount(); ++i) {
        if (table[i].unit_type != INVALID_ID) {
            int32_t surface_type = ResourceManager_GetUnit(table[i].unit_type).GetLandType();
            int32_t unit_range = team_units->GetCurrentUnitValues(table[i].unit_type)->GetAttribute(ATTRIB_RANGE);

            if (surface_type == SURFACE_TYPE_LAND && !IsSurfaceTypePresent(position, unit_range, SURFACE_TYPE_LAND)) {
                table[i].weight = 0;
            }

            if (surface_type == SURFACE_TYPE_WATER && !IsSurfaceTypePresent(position, unit_range, SURFACE_TYPE_WATER)) {
                table[i].weight = 0;
            }
        }
    }

    return table;
}

bool AiPlayer::ShouldUpgradeUnit(UnitInfo* unit) {
    bool result;
    UnitValues* base_values = unit->GetBaseValues();
    UnitValues* current_values =
        UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[player_team], unit->GetUnitType());

    if (base_values != current_values) {
        /* the next upgrade is worth waiting for, but there is always a next one for the favorite unit */
        if (build_order.unit_type != unit->GetUnitType() || unit->GetUnitType() == AiFavorite_Get(player_team)) {
            if (!(unit->flags & REGENERATING_UNIT)) {
                if (unit->GetUnitType() != CONSTRCT && unit->GetUnitType() != ENGINEER &&
                    unit->GetUnitType() != BULLDOZR && unit->GetUnitType() != MINELAYR) {
                    if (base_values->GetAttribute(ATTRIB_RANGE) < current_values->GetAttribute(ATTRIB_RANGE)) {
                        result = true;

                    } else {
                        if (base_values->GetAttribute(ATTRIB_HITS) * 13 <
                            current_values->GetAttribute(ATTRIB_HITS) * 10) {
                            result = true;

                        } else {
                            if (base_values->GetAttribute(ATTRIB_ARMOR) * 12 <
                                current_values->GetAttribute(ATTRIB_ARMOR) * 10) {
                                result = true;

                            } else {
                                if (base_values->GetAttribute(ATTRIB_ATTACK) * 13 <
                                    current_values->GetAttribute(ATTRIB_ATTACK) * 10) {
                                    result = true;

                                } else {
                                    if (base_values->GetAttribute(ATTRIB_SPEED) * 13 <
                                        current_values->GetAttribute(ATTRIB_SPEED) * 10) {
                                        result = true;

                                    } else {
                                        if (base_values->GetAttribute(ATTRIB_ROUNDS) <
                                            current_values->GetAttribute(ATTRIB_ROUNDS)) {
                                            result = true;

                                        } else {
                                            if (base_values->GetAttribute(ATTRIB_SCAN) * 12 <
                                                current_values->GetAttribute(ATTRIB_SCAN) * 10) {
                                                result = true;

                                            } else {
                                                result = false;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                } else {
                    result = false;
                }

            } else {
                result = false;
            }

        } else {
            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

// the team's own scan can show that a unit that cannot move is gone, but a stealth unit shows only to its detection,
// which the scan does not cover
static bool AiPlayer_IsSpottedUnitDisprovable(const SpottedUnit& spotted_unit) { return !spotted_unit.IsStealthy(); }

// a hidden mobile unit is forgotten in time and one that cannot move is disproved, so only a record that is neither,
// a mine, cannot outlive its unit
static bool AiPlayer_IsSpottedUnitDismissable(const SpottedUnit& spotted_unit) {
    return (spotted_unit.GetUnitFlags() & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) ||
           AiPlayer_IsSpottedUnitDisprovable(spotted_unit);
}

/* The team loses its own unit, or the record of an enemy unit that is gone. The record stays, without the unit, only if
 * the team did not see the unit's end: it does not see the unit now and last saw it alive.
 */
void AiPlayer::RemoveUnit(UnitInfo* unit) {
    if (player_team == unit->team) {
        air_force.Remove(*unit);
        ground_forces.Remove(*unit);

    } else {
        for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
            if (unit == (*it).GetUnit()) {
                ChangeRecords();

                if (!(*it).IsVisible() && (*it).GetHits() > 0 && AiPlayer_IsSpottedUnitDismissable(*it)) {
                    AILOG(log, "Team {}: keep {} id {} of team {} at [{},{}], which died out of sight.", player_team,
                          ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(), unit->GetId(),
                          unit->team, (*it).GetLastPositionX() + 1, (*it).GetLastPositionY() + 1);

                    (*it).DropUnit();

                } else {
                    if ((*it).IsVisible()) {
                        enemy_model.RemoveSeenDestroyed(unit->GetId());
                    }
                    spotted_units.Remove(*it);
                }
            }
        }
    }
}

SpottedUnit* AiPlayer::FindSpottedUnit(UnitInfo* unit) {
    for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
        if ((*it).GetUnit() == unit) {
            return it->Get();
        }
    }

    return nullptr;
}

void AiPlayer::UnitSpotted(UnitInfo* unit) {
    if (unit->team != player_team &&
        (!(unit->flags & GROUND_COVER) || unit->GetUnitType() == LANDMINE || unit->GetUnitType() == SEAMINE)) {
        ChangeRecords();

        SpottedUnit* spotted_unit = FindSpottedUnit(unit);

        if (spotted_unit) {
            spotted_unit->SetVisible(true);

        } else {
            SmartPointer<SpottedUnit> spotted_unit2(new (std::nothrow) SpottedUnit(unit, player_team));

            spotted_units.PushBack(*spotted_unit2);

            if (unit->GetUnitType() == LANDMINE || unit->GetUnitType() == SEAMINE) {
                MineSpotted(unit);
            }

            bool is_key_facility = false;

            for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
                if (IsKeyFacility((*it).GetUnitType())) {
                    is_key_facility = true;
                    break;
                }
            }

            if ((IsKeyFacility(unit->GetUnitType()) || (!is_key_facility && unit->GetUnitType() == CONSTRCT) ||
                 AiStyle_IsRaidTarget(player_team, unit->GetUnitType())) &&
                IsEnemyTeam(unit->team)) {
                DetermineAttack(&*spotted_unit2, TASK_PRIORITY_ATTACK_DEFAULT);
            }
        }
    }
}

void AiPlayer::UnitHidden(UnitInfo* unit) {
    if (unit->team != player_team &&
        (!(unit->flags & GROUND_COVER) || unit->GetUnitType() == LANDMINE || unit->GetUnitType() == SEAMINE)) {
        SpottedUnit* spotted_unit = FindSpottedUnit(unit);

        if (spotted_unit) {
            ChangeRecords();

            spotted_unit->SetVisible(false);
        }
    }
}

// a unit of the team on the site was hit by an attacker the team does not see; the team sees the type of the shot and
// the direction it came from, so it records the area the attacker can have fired from, or moves its area record of the
// same kind that holds the new area's middle; a mine fires from the site itself, so the site is its cell
void AiPlayer::AttackerUnseen(UnitInfo* attacker, Point site) {
    if (attacker->team == player_team) {
        return;
    }

    if (attacker->grid_x == site.x && attacker->grid_y == site.y) {
        UnitSpotted(attacker);

        return;
    }

    const Point center = SpottedUnit::GetAreaCenter(attacker, site);

    ChangeRecords();

    for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
        if ((*it).IsArea() && (*it).GetUnitType() == attacker->GetUnitType() && (*it).GetUnitTeam() == attacker->team &&
            (*it).IsWithinArea(center)) {
            AILOG(log, "Team {}: move the area of {} of team {} from [{},{}] to [{},{}], hit at [{},{}].", player_team,
                  ResourceManager_GetUnit(attacker->GetUnitType()).GetSingularName().data(), attacker->team,
                  (*it).GetLastPositionX() + 1, (*it).GetLastPositionY() + 1, center.x + 1, center.y + 1, site.x + 1,
                  site.y + 1);

            (*it).MoveArea(center);

            return;
        }
    }

    SmartPointer<SpottedUnit> area(new (std::nothrow) SpottedUnit(attacker, player_team, center));

    spotted_units.PushBack(*area);

    AILOG(log, "Team {}: area of {} of team {} at [{},{}], radius {}, hit at [{},{}].", player_team,
          ResourceManager_GetUnit(attacker->GetUnitType()).GetSingularName().data(), attacker->team, center.x + 1,
          center.y + 1, area->GetAreaRadius(), site.x + 1, site.y + 1);
}

// a unit of the area's type and team in sight within the area is the attacker the team could not see, as far as the
// team can tell
bool AiPlayer::IsAreaExplained(const SpottedUnit& area) const {
    for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
        if (!(*it).IsArea() && (*it).IsVisible() && (*it).GetUnitType() == area.GetUnitType() &&
            (*it).GetUnitTeam() == area.GetUnitTeam() && area.IsWithinArea((*it).GetLastPosition())) {
            return true;
        }
    }

    return false;
}

// turns a hidden mobile unit is remembered after the team saw it last: an armed one the longer the faster it is and an
// aircraft two turns more, an unarmed one two turns
static int32_t AiPlayer_GetMemoryTurns(const SpottedUnit& spotted_unit) {
    UnitValues* const values = spotted_unit.GetValues();
    int32_t result;

    if (values->GetAttribute(ATTRIB_ATTACK) > 0) {
        result = 2 + values->GetAttribute(ATTRIB_SPEED) / 4;

        if (spotted_unit.GetUnitFlags() & MOBILE_AIR_UNIT) {
            result += 2;
        }

        result = std::clamp(result, 2, 10);

    } else {
        result = 2;
    }

    return result;
}

// the team's own scan covers a cell of a hidden unit that cannot move, where it would see the unit if it were still
// there; an area record of such a unit needs the scan over its whole area
bool AiPlayer::IsSpottedUnitDisproved(SpottedUnit& spotted_unit) const {
    const auto& heat_map = UnitsManager_TeamInfo[player_team].heat_map;
    bool result = false;

    if (heat_map && AiPlayer_IsSpottedUnitDisprovable(spotted_unit) && spotted_unit.IsArea()) {
        ZoneWalker walker(spotted_unit.GetLastPosition(), spotted_unit.GetAreaRadius());

        result = true;

        do {
            if (!heat_map->IsVisible(walker.GetGridX(), walker.GetGridY())) {
                result = false;
                break;
            }
        } while (walker.FindNext());

    } else if (heat_map && AiPlayer_IsSpottedUnitDisprovable(spotted_unit)) {
        const Point position = spotted_unit.GetLastPosition();

        result = heat_map->IsVisible(position.x, position.y);

        if (!result && (spotted_unit.GetUnitFlags() & BUILDING)) {
            result = heat_map->IsVisible(position.x + 1, position.y) ||
                     heat_map->IsVisible(position.x, position.y + 1) ||
                     heat_map->IsVisible(position.x + 1, position.y + 1);
        }
    }

    return result;
}

// at the turn start a hidden mobile unit is forgotten once it has been free to move for its time, and a hidden unit
// that cannot move, a stationary one or one the team saw disabled, once the scan shows that it is gone; an area record
// also goes once a unit in sight explains it; the task that targets the unit learns of it before the record is dropped
void AiPlayer::ForgetSpottedUnits() {
    for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
        if (!(*it).IsVisible()) {
            const bool is_mobile =
                ((*it).GetUnitFlags() & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) && !(*it).IsDisabled();
            const bool is_explained = (*it).IsArea() && IsAreaExplained(*it);
            bool is_forgotten;

            if (is_explained) {
                is_forgotten = true;

            } else if (is_mobile) {
                is_forgotten = (*it).GetTurnsFreeToMove() >= AiPlayer_GetMemoryTurns(*it);

            } else {
                is_forgotten = IsSpottedUnitDisproved(*it);
            }

            if (is_forgotten) {
                SmartPointer<SpottedUnit> spotted_unit(it->Get());
                SmartPointer<Task> task(spotted_unit->GetTask());

                AILOG(log, "Team {}: {} {}{} id {} of team {} at [{},{}], last seen in turn {}.", player_team,
                      is_explained ? "explain" : (is_mobile ? "forget" : "disprove"),
                      spotted_unit->IsArea() ? "the area of " : "",
                      ResourceManager_GetUnit(spotted_unit->GetUnitType()).GetSingularName().data(),
                      spotted_unit->GetUnitId(), spotted_unit->GetUnitTeam(), spotted_unit->GetLastPositionX() + 1,
                      spotted_unit->GetLastPositionY() + 1, spotted_unit->GetLastSeenTurn());

                AutoplayVision_RecordDrop(player_team, is_explained ? AUTOPLAY_VISION_EXPLAINED
                                                       : is_mobile  ? AUTOPLAY_VISION_FORGOTTEN
                                                                    : AUTOPLAY_VISION_DISPROVED);

                if (task) {
                    task->EventTargetLost(*spotted_unit);
                }

                if (is_mobile && !is_explained && IsEnemyTeam(spotted_unit->GetUnitTeam())) {
                    AddLostContact(*spotted_unit);
                }

                ChangeRecords();

                spotted_units.Remove(*spotted_unit);
            }
        }
    }
}

/* A stored path serves a request only when it passes the destination within the request's minimum distance, as the
 * move follows the path to its last cell.
 */
bool AiPlayer::MatchPath(TaskPathRequest* request) {
    UnitInfo* unit = request->GetClient();
    Point position(unit->grid_x, unit->grid_y);
    int32_t minimum_distance = request->GetMinimumDistance();
    Point site = request->GetDestination();
    int32_t distance = Access_GetApproximateDistance(position, site) / 2;
    bool result;

    distance -= minimum_distance;

    if (distance >= unit->GetBaseValues()->GetAttribute(ATTRIB_SPEED)) {
        int32_t transport_category = TransportOrder::DetermineCategory(unit->GetUnitType());
        bool flag = request->AllowsGenericTransporter();
        TransportOrder* transport_order = nullptr;
        Point source;
        Point arrival;
        Point transport_source;
        Point transport_arrival;
        int32_t minimum_distance2 = 0;

        for (auto it = transport_orders.Begin(), it_end = transport_orders.End(); it != it_end; ++it) {
            if ((*it).GetTransportCategory() == transport_category && (flag || (*it).GetUnitType() == INVALID_ID)) {
                int32_t distance1;

                source = (*it).MatchStartPosition(position);
                distance1 = Access_GetApproximateDistance(position, source) / 2;

                if (distance1 < distance / 3 && (*it).FindArrival(source, site, minimum_distance, &arrival)) {
                    if (!transport_order || distance1 < minimum_distance2) {
                        transport_order = it->Get();
                        minimum_distance2 = distance1;
                        transport_source = source;
                        transport_arrival = arrival;
                    }
                }
            }
        }

        if (transport_order) {
            transport_order->UsePrecalculatedPath(request, transport_source, transport_arrival);

            result = true;

        } else {
            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

bool AiPlayer::SelectStrategy() {
    SmartArray<Continent> continents;
    const World* world = ResourceManager_GetActiveWorld();
    AccessMap access_map(world);
    Point site;
    int32_t continent_size = 0;
    uint16_t strategy_scores[AI_STRATEGY_MAX];

    for (site.x = 0; site.x < ResourceManager_MapSize.x; ++site.x) {
        for (site.y = 0; site.y < ResourceManager_MapSize.y; ++site.y) {
            switch (Access_GetSurfaceType(site.x, site.y)) {
                case SURFACE_TYPE_LAND: {
                    access_map(site.x, site.y) = 0x02;
                } break;

                case SURFACE_TYPE_WATER:
                case SURFACE_TYPE_COAST: {
                    access_map(site.x, site.y) = 0x01;
                } break;

                default: {
                    access_map(site.x, site.y) = 0x00;
                } break;
            }
        }
    }

    for (site.x = 0; site.x < ResourceManager_MapSize.x; ++site.x) {
        for (site.y = 0; site.y < ResourceManager_MapSize.y; ++site.y) {
            if (access_map(site.x, site.y) == 0x02) {
                SmartPointer<Continent> continent(new (std::nothrow)
                                                      Continent(access_map.GetMap(), continents.GetCount() + 3, site));

                if (continent->IsViableContinent(false, player_team)) {
                    continents.Insert(&*continent);
                }
            }
        }
    }

    int32_t opponent_class = AiDifficulty_GetLevel(player_team);

    for (uint32_t i = 0; i < AI_STRATEGY_MAX; ++i) {
        strategy_scores[i] = 0;
    }

    if (opponent_class >= OPPONENT_TYPE_AVERAGE) {
        int32_t continent_score = 0;
        continent_size = 0;

        for (uint32_t i = 0; i < continents.GetCount(); ++i) {
            if (continents[i].GetContinentSize() > continent_size) {
                continent_size = continents[i].GetContinentSize();
            }
        }

        for (uint32_t i = 0; i < continents.GetCount(); ++i) {
            if (continent_size <= 80 || continents[i].GetContinentSize() >= 80) {
                if (continents[i].IsViableContinent(true, player_team)) {
                    ++continent_score;

                } else {
                    continent_score = 100;
                }
            }
        }

        if (continent_score == 1) {
            switch (opponent_class) {
                case OPPONENT_TYPE_AVERAGE: {
                    strategy_scores[AI_STRATEGY_TANK_HORDE] = 1;
                } break;

                case OPPONENT_TYPE_EXPERT: {
                    strategy_scores[AI_STRATEGY_TANK_HORDE] = 6;
                } break;

                case OPPONENT_TYPE_MASTER: {
                    strategy_scores[AI_STRATEGY_TANK_HORDE] = 12;
                } break;

                case OPPONENT_TYPE_GOD: {
                    strategy_scores[AI_STRATEGY_TANK_HORDE] = 24;
                } break;
            }
        }
    }

    continent_size = 0;

    for (uint32_t i = 0; i < continents.GetCount(); ++i) {
        continents[i].TestIsolated();
    }

    for (int64_t i = static_cast<int64_t>(continents.GetCount()) - 1; i >= 0; --i) {
        if (continents[i].IsViableContinent(true, player_team)) {
            if (continents[i].GetContinentSize() > continent_size) {
                continent_size = continents[i].GetContinentSize();
            }

        } else {
            continents.Erase(i);
        }
    }

    if (continent_size > 80) {
        for (int64_t i = static_cast<int64_t>(continents.GetCount()) - 1; i >= 0; --i) {
            if (continents[i].GetContinentSize() < 80) {
                continents.Erase(i);
            }
        }
    }

    int32_t isolated_continents = 0;
    int32_t continents_in_close_proximity = 0;

    for (uint32_t i = 0; i < continents.GetCount(); ++i) {
        if (continents[i].IsIsolated()) {
            ++isolated_continents;
        }

        if (continents[i].IsCloseProximity()) {
            ++continents_in_close_proximity;
        }
    }

    strategy_scores[AI_STRATEGY_MISSILES] = continents.GetCount();

    if (opponent_class >= OPPONENT_TYPE_APPRENTICE) {
        strategy_scores[AI_STRATEGY_DEFENSIVE] = continents.GetCount();
    }

    if (opponent_class >= OPPONENT_TYPE_AVERAGE && strategy_scores[AI_STRATEGY_TANK_HORDE] == 0) {
        strategy_scores[AI_STRATEGY_DEFENSIVE] = continents.GetCount();

        if (isolated_continents > 0) {
            strategy_scores[AI_STRATEGY_SCOUT_HORDE] = 1;

        } else {
            strategy_scores[AI_STRATEGY_SCOUT_HORDE] = continents.GetCount();
        }

        if (opponent_class >= OPPONENT_TYPE_MASTER) {
            strategy_scores[AI_STRATEGY_SCOUT_HORDE] *= 2;
        }

        if (opponent_class >= OPPONENT_TYPE_GOD) {
            strategy_scores[AI_STRATEGY_SCOUT_HORDE] *= 2;
        }
    }

    strategy_scores[AI_STRATEGY_AIR] = continents_in_close_proximity * 2;

    if (opponent_class >= OPPONENT_TYPE_EXPERT) {
        strategy_scores[AI_STRATEGY_ESPIONAGE] = continents.GetCount();
    }

    strategy_scores[AI_STRATEGY_SEA] = isolated_continents * 2;

    strategy_scores[AI_STRATEGY_FAST_ATTACK] = continents.GetCount() - continents_in_close_proximity;

    strategy_scores[AI_STRATEGY_COMBINED_ARMS] = (continents.GetCount() - continents_in_close_proximity) * 2;

    strategy = AI_STRATEGY_RANDOM;

    {
        char strategy_string[80];
        const char* strategy_strings[AI_STRATEGY_MAX] = {"random",        "defensive",   "missiles",   "air",
                                                         "sea",           "scout horde", "tank horde", "fast attack",
                                                         "combined arms", "espionage",   "fortress",   "evolved auto",
                                                         "vanguard",      "apex",        "sovereign",  "builder",
                                                         "creeper"};

        SDL_utf8strlcpy(strategy_string,
                        ResourceManager_GetSettings()->GetStringValue(menu_team_strategy_setting[player_team]).c_str(),
                        sizeof(strategy_string));
        if (strategy_string[0] != '\0') {
            for (int32_t i = 0; i < AI_STRATEGY_MAX; ++i) {
                if (!SDL_strcasecmp(strategy_string, strategy_strings[i])) {
                    /* Fortress and the evolved strategies have no map score, the random choice never picks them */
                    if (strategy_scores[i] == 0 && i != AI_STRATEGY_FORTRESS && i != AI_STRATEGY_EVOLVED_RANDOM &&
                        !AiCommander_IsEvolvedStrategy(i)) {
                        strategy = AI_STRATEGY_RANDOM;

                    } else {
                        strategy = i;
                    }

                    break;
                }
            }
        }
    }

    /* the strategy the player chose for this computer team, unless this map rules it out */
    if (strategy == AI_STRATEGY_RANDOM) {
        const int32_t chosen_strategy = Ai_GetChosenStrategy(player_team);

        if (chosen_strategy != AI_STRATEGY_RANDOM) {
            if (strategy_scores[chosen_strategy] > 0 || chosen_strategy == AI_STRATEGY_FORTRESS ||
                chosen_strategy == AI_STRATEGY_EVOLVED_RANDOM || AiCommander_IsEvolvedStrategy(chosen_strategy) ||
                AiStyle_IsForcedStrategy(player_team, chosen_strategy)) {
                strategy = chosen_strategy;

            } else {
                SDL_Log("AI: team %i cannot play strategy %i on this map, choosing another one.", player_team,
                        chosen_strategy);
            }
        }
    }

    if (strategy == AI_STRATEGY_EVOLVED_RANDOM) {
        strategy = AiPlayer_PickEvolvedStrategy();
        SDL_Log("AI: team %i Evolved Auto chose strategy %i.", player_team, strategy);
    }

    /* every strategy: an evolved one sets its profile, any other clears the policy and phases a team of an earlier game
     * of this session may still have (autoplay sets them from the spec)
     */
    if (!Autoplay_IsOn()) {
        AiCommander_ApplyStrategyProfile(player_team, strategy, true);
    }

    /* "smart_strategy" test switch: 0 the map-kind weights of item 193, 1 the earlier fixed rule, 2 the original map
     * scores, 3 the weights of item 295, 4 as 0 without the Creeper (item 320)
     */
    const int32_t smart_strategy = Autoplay_GetSwitch(player_team, AUTOPLAY_SWITCH_SMART_STRATEGY, 0);
    bool map_kind_weights = false;

    if (strategy == AI_STRATEGY_RANDOM && (smart_strategy == 0 || smart_strategy >= 3) &&
        opponent_class >= OPPONENT_TYPE_AVERAGE) {
        std::vector<bool> passable(static_cast<size_t>(ResourceManager_MapSize.x * ResourceManager_MapSize.y), false);

        for (site.x = 0; site.x < ResourceManager_MapSize.x; ++site.x) {
            for (site.y = 0; site.y < ResourceManager_MapSize.y; ++site.y) {
                const int32_t surface = Access_GetSurfaceType(site.x, site.y);

                passable[site.x + site.y * ResourceManager_MapSize.x] =
                    (surface == SURFACE_TYPE_LAND || surface == SURFACE_TYPE_COAST);
            }
        }

        const AiMapShape shape =
            AiAutoStrategy_MeasureMap(passable, ResourceManager_MapSize.x, ResourceManager_MapSize.y);
        const AiMapKind map_kind = AiAutoStrategy_GetMapKind(shape);

        if (smart_strategy == 3) {
            AiAutoStrategyContext ctx;
            ctx.raw_resource = ResourceManager_GetSettings()->GetNumericValue("raw_resource");
            ctx.start_gold = ResourceManager_GetSettings()->GetNumericValue("start_gold");
            ctx.victory_type = ini_setting_victory_type;

            for (int32_t i = 0; i < AI_STRATEGY_MAX; ++i) {
                strategy_scores[i] = AiAutoStrategy_GetWeightForGame(
                    map_kind, i, strategy_scores[i] > 0 || i == AI_STRATEGY_FORTRESS || AiCommander_IsEvolvedStrategy(i),
                    ctx);
            }

            map_kind_weights = true;

            SDL_Log("AI: team %i Auto (295, raw %i, gold %i), map kind %s (largest land %i of %i squares, %i regions).",
                    player_team, ctx.raw_resource, ctx.start_gold, AiAutoStrategy_GetMapKindName(map_kind),
                    shape.largest_region, shape.land_squares, shape.regions);
        } else {
            for (int32_t i = 0; i < AI_STRATEGY_MAX; ++i) {
                strategy_scores[i] = AiAutoStrategy_GetWeight(map_kind, i, strategy_scores[i] > 0 ||
                                                                               i == AI_STRATEGY_FORTRESS ||
                                                                               AiCommander_IsEvolvedStrategy(i));
            }

            const int32_t map_squares = ResourceManager_MapSize.x * ResourceManager_MapSize.y;
            const int32_t auto_picks = Autoplay_GetSwitch(player_team, AUTOPLAY_SWITCH_AUTO_PICKS, AI_AUTO_PICKS_ALL);

            if (smart_strategy != 4) {
                strategy_scores[AI_STRATEGY_CREEPER] =
                    AiAutoStrategy_GetCreeperWeight(map_kind, map_squares, ini_setting_victory_type);

                if ((auto_picks & AI_AUTO_PICKS_CREEPER_FOR_POINTS) &&
                    ini_setting_victory_type != VICTORY_TYPE_ELIMINATION) {
                    strategy_scores[AI_STRATEGY_CREEPER] = AiAutoStrategy_GetCreeperPointsWeight(
                        map_kind, map_squares, ini_setting_victory_type, ini_setting_victory_limit);
                }
            }

            if (auto_picks & AI_AUTO_PICKS_LESS_APEX) {
                strategy_scores[AI_STRATEGY_APEX] = AiAutoStrategy_GetApexWeight(
                    strategy_scores[AI_STRATEGY_APEX], map_kind, map_squares, ini_setting_victory_type);
            }

            map_kind_weights = true;

            SDL_Log("AI: team %i Auto, map kind %s (largest land %i of %i squares, %i regions).", player_team,
                    AiAutoStrategy_GetMapKindName(map_kind), shape.largest_region, shape.land_squares, shape.regions);
        }
    }

    if (strategy == AI_STRATEGY_RANDOM && smart_strategy == 1) {
        if (isolated_continents > 0 && isolated_continents == static_cast<int32_t>(continents.GetCount())) {
            strategy = strategy_scores[AI_STRATEGY_AIR] > 0 ? AI_STRATEGY_AIR : AI_STRATEGY_SEA;

        } else {
            strategy = AI_STRATEGY_COMBINED_ARMS;
        }
    }

    if (strategy == AI_STRATEGY_RANDOM) {
        int32_t total_score = 0;
        int32_t potential_strategies = 0;
        uint16_t map_strategy_scores[AI_STRATEGY_MAX];

        for (int32_t i = 0; i < AI_STRATEGY_MAX; ++i) {
            map_strategy_scores[i] = strategy_scores[i];

            if (strategy_scores[i] > 0) {
                ++potential_strategies;
            }
        }

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
            if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER && team != player_team &&
                AiPlayer_Teams[team].GetStrategy() != AI_STRATEGY_RANDOM &&
                AiPlayer_Teams[team].GetStrategy() != AI_STRATEGY_FORTRESS &&
                !AiCommander_IsEvolvedStrategy(AiPlayer_Teams[team].GetStrategy())) {
                --potential_strategies;
            }
        }

        if (potential_strategies > 0) {
            for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
                if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER && team != player_team &&
                    AiPlayer_Teams[team].GetStrategy() != AI_STRATEGY_RANDOM) {
                    /* with the map-kind weights a strategy another computer team plays is only less likely: the
                     * strong ones are few, and other teams taking them would leave the weak ones
                     */
                    uint16_t& score = strategy_scores[AiPlayer_Teams[team].GetStrategy()];

                    score = map_kind_weights ? score / 3 : 0;
                }
            }
        }

        /* the player chose the clan: keep to the strategies that suit it, preferably ones that no other computer
         * team plays, and only drop the clan's strategies if this map allows none of them
         */
        const int32_t chosen_clan = Ai_GetChosenClan(player_team);

        if (chosen_clan != TEAM_CLAN_RANDOM) {
            bool found = false;

            const uint16_t* const score_sets[] = {strategy_scores, map_strategy_scores};

            for (const uint16_t* scores : score_sets) {
                int32_t clan_total = 0;

                for (int32_t i = 0; i < AI_STRATEGY_MAX; ++i) {
                    clan_total += AiPlayer_IsClanStrategy(chosen_clan, i) ? scores[i] : 0;
                }

                if (clan_total > 0) {
                    uint16_t clan_scores[AI_STRATEGY_MAX];

                    for (int32_t i = 0; i < AI_STRATEGY_MAX; ++i) {
                        clan_scores[i] = AiPlayer_IsClanStrategy(chosen_clan, i) ? scores[i] : 0;
                    }

                    std::copy(std::begin(clan_scores), std::end(clan_scores), strategy_scores);
                    found = true;
                    break;
                }
            }

            if (!found) {
                SDL_Log("AI: team %i plays clan %i, none of its strategies suit this map, choosing any strategy.",
                        player_team, chosen_clan);
            }
        }

        for (int32_t i = 0; i < AI_STRATEGY_MAX; ++i) {
            total_score += strategy_scores[i];

            if (strategy_scores[i] > 0) {
                ++potential_strategies;
            }
        }

        /* the other computer teams took every strong strategy many times over: pick among them anyway */
        if (total_score == 0 && map_kind_weights) {
            std::copy(std::begin(map_strategy_scores), std::end(map_strategy_scores), strategy_scores);

            for (int32_t i = 0; i < AI_STRATEGY_MAX; ++i) {
                total_score += strategy_scores[i];
            }
        }

        if (total_score > 0) {
            total_score = Randomizer_Generate(total_score) + 1;

            int32_t index = -1;

            do {
                ++index;
                total_score -= strategy_scores[index];
            } while (total_score > 0);

            strategy = index;
        }

        /* Auto picked an evolved strategy (item 193): it plays with that strategy's settings */
        if (AiCommander_IsEvolvedStrategy(strategy)) {
            AiCommander_ApplyStrategyProfile(player_team, strategy, true);
        }
    }

    switch (strategy) {
        case AI_STRATEGY_SEA: {
            for (int64_t i = static_cast<int64_t>(continents.GetCount()) - 1; i >= 0; --i) {
                if (!continents[i].IsIsolated()) {
                    continents.Erase(i);
                }
            }
        } break;

        case AI_STRATEGY_FAST_ATTACK:
        case AI_STRATEGY_COMBINED_ARMS: {
            for (int64_t i = static_cast<int64_t>(continents.GetCount()) - 1; i >= 0; --i) {
                if (continents[i].IsCloseProximity()) {
                    continents.Erase(i);
                }
            }
        } break;

        case AI_STRATEGY_AIR: {
            /* an Air style test opponent (item 215) plays air on maps without close continents too: it keeps them all
             */
            if (strategy_scores[AI_STRATEGY_AIR] > 0 || !AiStyle_IsForcedStrategy(player_team, AI_STRATEGY_AIR)) {
                for (int64_t i = static_cast<int64_t>(continents.GetCount()) - 1; i >= 0; --i) {
                    if (!continents[i].IsCloseProximity()) {
                        continents.Erase(i);
                    }
                }
            }
        } break;
    }

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (continents.GetCount() > 1 && team != player_team &&
            UnitsManager_TeamMissionSupplies[team].units.GetCount() > 0 &&
            UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
            uint8_t filler = access_map(UnitsManager_TeamMissionSupplies[team].starting_position.x,
                                        UnitsManager_TeamMissionSupplies[team].starting_position.y);

            for (int64_t i = static_cast<int64_t>(continents.GetCount()) - 1; i >= 0 && continents.GetCount() > 1;
                 --i) {
                if (continents[i].GetFiller() == filler) {
                    continents.Erase(i);
                }
            }
        }
    }

    Point map_center(ResourceManager_MapSize.x / 2, ResourceManager_MapSize.y / 2);

    if (strategy == AI_STRATEGY_DEFENSIVE || strategy == AI_STRATEGY_FORTRESS ||
        AiCommander_IsEvolvedStrategy(strategy) || strategy == AI_STRATEGY_AIR || strategy == AI_STRATEGY_SEA ||
        strategy == AI_STRATEGY_ESPIONAGE) {
        int32_t maximum_distance = 0;
        int32_t distance;

        for (uint32_t i = 0; i < continents.GetCount(); ++i) {
            Point continent_center = continents[i].GetCenter();

            distance = Access_GetApproximateDistance(map_center, continent_center);

            if (distance > maximum_distance) {
                maximum_distance = distance;
            }
        }

        for (int64_t i = static_cast<int64_t>(continents.GetCount()) - 1; i >= 0; --i) {
            Point continent_center = continents[i].GetCenter();

            distance = Access_GetApproximateDistance(map_center, continent_center);

            if (distance < maximum_distance / 2) {
                continents.Erase(i);
            }
        }
    }

    if (strategy == AI_STRATEGY_SCOUT_HORDE) {
        int32_t minimum_distance = ResourceManager_MapSize.x + ResourceManager_MapSize.y;
        int32_t distance;

        for (uint32_t i = 0; i < continents.GetCount(); ++i) {
            Point continent_center = continents[i].GetCenter();

            distance = Access_GetApproximateDistance(map_center, continent_center);

            if (distance < minimum_distance) {
                minimum_distance = distance;
            }
        }

        for (int64_t i = static_cast<int64_t>(continents.GetCount()) - 1; i >= 0; --i) {
            Point continent_center = continents[i].GetCenter();

            distance = Access_GetApproximateDistance(map_center, continent_center);

            if (distance > minimum_distance * 2) {
                continents.Erase(i);
            }
        }
    }

    int32_t total_continent_size = 0;
    bool result;

    for (uint32_t i = 0; i < continents.GetCount(); ++i) {
        total_continent_size += continents[i].GetContinentSize();
    }

    if (total_continent_size) {
        total_continent_size = Randomizer_Generate(total_continent_size) + 1;

        int32_t index = -1;

        do {
            ++index;

            total_continent_size -= continents[index].GetContinentSize();
        } while (total_continent_size > 0);

        continents[index].SelectLandingSite(player_team, strategy);

        continents.Release();

        RollTeamMissionSupplies(SelectTeamClan());

        RollGreenhouseRatio();
        RollMinefieldDensity();

        result = true;

    } else {
        UnitsManager_TeamInfo[player_team].team_type = TEAM_TYPE_NONE;

        result = false;
    }

    return result;
}

void AiPlayer::FileSave(SmartFileWriter& file) {
    uint32_t item_count;

    file.Write(player_team);
    file.Write(strategy);
    file.Write(greenhouse_ratio);
    file.Write(minefield_density);

    file.WriteObjectCount(spotted_units.GetCount());

    for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
        (*it).FileSave(file);
    }

    item_count = info_map ? 1 : 0;

    file.WriteObjectCount(item_count);

    if (item_count) {
        for (int32_t x = 0; x < ResourceManager_MapSize.x; ++x) {
            file.Write(info_map[x], ResourceManager_MapSize.y);
        }
    }

    item_count = mine_map ? 1 : 0;

    file.WriteObjectCount(item_count);

    if (item_count) {
        for (int32_t x = 0; x < ResourceManager_MapSize.x; ++x) {
            file.Write(mine_map[x], ResourceManager_MapSize.y);
        }
    }

    file.Write(target_location);
}

void AiPlayer::FileLoad(SmartFileReader& file) {
    uint32_t item_count;

    file.Read(player_team);
    file.Read(strategy);

    AiFortress_Reset(player_team);

    if (!Autoplay_IsOn()) {
        AiCommander_ApplyStrategyProfile(player_team, strategy, false);
    }

    if (file.GetFormat() == SmartFileFormat::V70) {
        int16_t unused_field;
        file.Read(unused_field);
    }

    file.Read(greenhouse_ratio);
    file.Read(minefield_density);

    if (file.GetFormat() == SmartFileFormat::V70) {
        int16_t target_team;
        file.Read(target_team);
    }

    item_count = file.ReadObjectCount();

    spotted_units.Clear();
    own_bases.clear();
    enemy_bases.clear();
    air_force.Clear();
    ground_forces.Clear();

    for (uint32_t i = 0; i < item_count && !file.HasFailed(); ++i) {
        SmartPointer<SpottedUnit> spotted_unit(new (std::nothrow) SpottedUnit(file));

        spotted_units.PushBack(*spotted_unit);
    }

    threat_model.Reset();
    enemy_model.Reset();
    enemy_model_epoch = 0;
    enemy_model_turn = -1;
    own_force_mobile.clear();
    own_force_all.clear();
    own_force_turn = -1;
    repair_sites.clear();
    repair_sites_turn = -1;
    cached_map_shape_valid = false;
    best_upgrade_breakpoint = 100;
    ChangeRecords();

    SDL_assert(info_map == nullptr);

    /* the maps below have the width of the loaded game's map; Init and the destructor free them by this count, which
     * otherwise kept the width of the map of the game played before the load (a load after a game on a larger map
     * freed past the end of the arrays at the next load)
     */
    dimension_x = ResourceManager_MapSize.x;

    item_count = file.ReadObjectCount();

    if (item_count) {
        info_map = new (std::nothrow) uint8_t*[ResourceManager_MapSize.x];

        for (int32_t x = 0; x < ResourceManager_MapSize.x; ++x) {
            info_map[x] = new (std::nothrow) uint8_t[ResourceManager_MapSize.y];

            file.Read(info_map[x], ResourceManager_MapSize.y);

            for (int32_t y = 0; y < ResourceManager_MapSize.y; ++y) {
                info_map[x][y] &= (INFO_MAP_EXPLORED | INFO_MAP_MINE_FIELD);
            }
        }
    }

    SDL_assert(mine_map == nullptr);

    item_count = file.ReadObjectCount();

    if (item_count) {
        mine_map = new (std::nothrow) int8_t*[ResourceManager_MapSize.x];

        for (int32_t x = 0; x < ResourceManager_MapSize.x; ++x) {
            mine_map[x] = new (std::nothrow) int8_t[ResourceManager_MapSize.y];

            file.Read(mine_map[x], ResourceManager_MapSize.y);
        }
    }

    file.Read(target_location);
}

/* Whether gold can still raise the attribute of the unit type: hits and speed stop at 255. */
static bool AiPlayer_CanUpgradeAttribute(uint16_t team, ResourceID unit_type, int32_t attribute) {
    if (attribute == RESEARCH_TOPIC_HITS || attribute == RESEARCH_TOPIC_SPEED) {
        SmartPointer<UnitValues> unit_values = UnitsManager_TeamInfo[team].team_units->GetCurrentUnitValues(unit_type);

        if (unit_values->GetAttribute(attribute) == UINT8_MAX) {
            return false;
        }
    }

    return true;
}

/* Set P (item 218): rebuilds the enemy model from the team's spotted units, once a turn and after every change of the
 * records
 */
void AiPlayer::SyncEnemyModel() {
    if (enemy_model_epoch == records_epoch && enemy_model_turn == GameManager_TurnCounter) {
        return;
    }

    std::vector<AiEnemyObservation> obs_list;
    TeamUnits* const team_units = UnitsManager_TeamInfo[player_team].team_units;

    for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
        const uint16_t team = (*it).GetUnitTeam();
        const uint32_t uflags = (*it).GetUnitFlags();
        const ResourceID type = (*it).GetUnitType();

        if (!IsEnemyTeam(team) || (uflags & GROUND_COVER) || type == LANDMINE || type == SEAMINE) {
            continue;
        }

        UnitValues* const vals = (*it).GetValues();
        if (!vals) {
            continue;
        }

        AiEnemyObservation obs;
        obs.unit_id = (*it).GetUnitId();
        obs.enemy_team = team;
        obs.stats = AiPlayer_FillCombatStats(type, vals, (uflags & STATIONARY) != 0);
        obs.x = (*it).GetLastPositionX();
        obs.y = (*it).GetLastPositionY();
        obs.last_seen_turn = (*it).GetLastSeenTurn();
        obs.visible = (*it).IsVisible();

        SmartPointer<UnitValues> own_vals = team_units->GetCurrentUnitValues(type);
        if (own_vals) {
            obs.own_reference = AiPlayer_FillCombatStats(type, own_vals.Get(), (uflags & STATIONARY) != 0);
            obs.has_own_reference = true;
        }

        obs_list.push_back(obs);
    }

    enemy_model.SyncFromSpotted(obs_list, GameManager_TurnCounter);
    enemy_model_epoch = records_epoch;
    enemy_model_turn = GameManager_TurnCounter;
}

const AiEnemyModel& AiPlayer::GetEnemyModel() {
    SyncEnemyModel();
    return enemy_model;
}

const std::vector<AiForceEntry>& AiPlayer::GetOwnForce(bool include_stationary) {
    if (own_force_turn != GameManager_TurnCounter) {
        own_force_mobile.clear();
        own_force_all.clear();

        auto collect = [this](SmartList<UnitInfo>& list, bool is_stationary) {
            for (auto it = list.Begin(), it_end = list.End(); it != it_end; ++it) {
                if ((*it).team != player_team || (*it).hits <= 0) {
                    continue;
                }

                const ResourceID type = (*it).GetUnitType();
                if (is_stationary && (((*it).flags & GROUND_COVER) || type == LANDMINE || type == SEAMINE)) {
                    continue;
                }

                UnitValues* const vals = (*it).GetBaseValues();
                if (!vals || vals->GetAttribute(ATTRIB_ATTACK) <= 0 || vals->GetAttribute(ATTRIB_ROUNDS) <= 0) {
                    continue;
                }

                const AiUnitCombatStats stats = AiPlayer_FillCombatStats(type, vals, is_stationary);
                if (!is_stationary) {
                    AiEnemyModel_MergeForceEntry(own_force_mobile, stats, 1.0f);
                }
                AiEnemyModel_MergeForceEntry(own_force_all, stats, 1.0f);
            }
        };

        collect(UnitsManager_MobileLandSeaUnits, false);
        collect(UnitsManager_MobileAirUnits, false);
        collect(UnitsManager_StationaryUnits, true);

        own_force_turn = GameManager_TurnCounter;
    }

    return include_stationary ? own_force_all : own_force_mobile;
}

int32_t AiPlayer::GetNearestRepairTripTurns(UnitInfo* unit) {
    if (!unit) {
        return -1;
    }

    if (repair_sites_turn != GameManager_TurnCounter) {
        repair_sites.clear();
        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            if ((*it).team != player_team || (*it).hits <= 0) {
                continue;
            }
            const ResourceID t = (*it).GetUnitType();
            if (t == DEPOT || t == HANGAR || t == DOCK || t == BARRACKS) {
                repair_sites.push_back(
                    AiRepairSite{static_cast<int16_t>((*it).grid_x), static_cast<int16_t>((*it).grid_y), t});
            }
        }
        for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
             it != it_end; ++it) {
            if ((*it).team == player_team && (*it).hits > 0 && (*it).GetUnitType() == REPAIR) {
                repair_sites.push_back(
                    AiRepairSite{static_cast<int16_t>((*it).grid_x), static_cast<int16_t>((*it).grid_y), REPAIR});
            }
        }
        repair_sites_turn = GameManager_TurnCounter;
    }

    ResourceID shop_type = INVALID_ID;
    bool check_mobile_repair = false;
    bool is_air = false;
    if (unit->GetUnitType() == COMMANDO || unit->GetUnitType() == INFANTRY) {
        shop_type = BARRACKS;
    } else if (unit->flags & MOBILE_LAND_UNIT) {
        shop_type = DEPOT;
        check_mobile_repair = true;
    } else if (unit->flags & MOBILE_AIR_UNIT) {
        shop_type = HANGAR;
        is_air = true;
    } else if (unit->flags & MOBILE_SEA_UNIT) {
        shop_type = DOCK;
    }

    if (shop_type == INVALID_ID) {
        return -1;
    }

    const int32_t speed = std::max<int32_t>(1, unit->GetBaseValues()->GetAttribute(ATTRIB_SPEED));
    int32_t best_dist = INT32_MAX;

    for (const AiRepairSite& site : repair_sites) {
        if (site.type != shop_type && !(check_mobile_repair && site.type == REPAIR)) {
            continue;
        }
        if (!is_air && site.type != DOCK &&
            !Access_IsAccessible(unit->GetUnitType(), player_team, site.x, site.y, AccessModifier_NoModifiers)) {
            // Check neighboring squares (buildings/depots may sit on an occupied tile).
            bool any_adj = false;
            for (int32_t dy = -1; dy <= 1 && !any_adj; ++dy) {
                for (int32_t dx = -1; dx <= 1 && !any_adj; ++dx) {
                    const int32_t nx = site.x + dx;
                    const int32_t ny = site.y + dy;
                    if (nx >= 0 && ny >= 0 && nx < ResourceManager_MapSize.x && ny < ResourceManager_MapSize.y &&
                        Access_IsAccessible(unit->GetUnitType(), player_team, nx, ny, AccessModifier_NoModifiers)) {
                        any_adj = true;
                    }
                }
            }
            if (!any_adj) {
                continue;
            }
        }
        const int32_t dist = std::max(std::abs(site.x - unit->grid_x), std::abs(site.y - unit->grid_y));
        if (dist < best_dist) {
            best_dist = dist;
        }
    }

    if (best_dist == INT32_MAX) {
        return -1;
    }

    return std::max(1, (best_dist + speed - 1) / speed);
}

void AiPlayer::EnsureMapShapeCached() {
    if (cached_map_shape_valid) {
        return;
    }

    const int32_t w = ResourceManager_MapSize.x;
    const int32_t h = ResourceManager_MapSize.y;
    std::vector<bool> passable(static_cast<size_t>(w * h), false);
    int32_t water_squares = 0;

    for (int32_t x = 0; x < w; ++x) {
        for (int32_t y = 0; y < h; ++y) {
            const int32_t surface = Access_GetSurfaceType(x, y);
            const bool is_land = (surface == SURFACE_TYPE_LAND || surface == SURFACE_TYPE_COAST);
            passable[static_cast<size_t>(x + y * w)] = is_land;
            if (surface == SURFACE_TYPE_WATER) {
                ++water_squares;
            }
        }
    }

    const AiMapShape shape = AiAutoStrategy_MeasureMap(passable, w, h);
    cached_map_kind = AiAutoStrategy_GetMapKind(shape);
    cached_map_has_water = water_squares >= std::max<int32_t>(50, (w * h) / 20);
    cached_map_shape_valid = true;
}

/* Considers the upgrade of one build order. An upgrade wins when its cost divided by its research weight (AI research,
 * 100 is the original game, 0 is never) is lower than that of the best one so far times \p factor; the products are
 * compared, so with the original weights the choice is that of the original AI, which compared the plain costs.
 */
void AiPlayer::ConsiderUpgrade(const BuildOrder& order, int32_t factor, int32_t& best_weight) {
    int64_t weight = AiResearch_Get(player_team, order.primary_attribute);

    if (weight <= 0 || !AiPlayer_CanUpgradeAttribute(player_team, order.unit_type, order.primary_attribute)) {
        return;
    }

    int32_t bp_pct = 100;
    const int32_t upgrade_mode = Autoplay_GetSwitch(player_team, AUTOPLAY_SWITCH_ADAPTIVE_UPGRADES, 0);

    if (upgrade_mode == 1) {
        SyncEnemyModel();
        SmartPointer<UnitValues> vals =
            UnitsManager_TeamInfo[player_team].team_units->GetCurrentUnitValues(order.unit_type);
        const bool is_stat = (ResourceManager_GetUnit(order.unit_type).GetFlags() & STATIONARY) != 0;
        const AiUnitCombatStats stats = AiPlayer_FillCombatStats(order.unit_type, vals.Get(), is_stat);
        const int32_t step = TeamUnits_UpgradeOffsetFactor(player_team, order.unit_type, order.primary_attribute);
        bp_pct = enemy_model.GetUpgradeBreakpointPercent(stats, order.primary_attribute, step);
        weight = std::max<int64_t>(1, (weight * bp_pct) / 100);
    }

    const int64_t new_upgrade_cost = TeamUnits_GetUpgradeCost(player_team, order.unit_type, order.primary_attribute);

    if (new_upgrade_cost * factor * best_weight < static_cast<int64_t>(upgrade_cost) * weight) {
        build_order = order;
        upgrade_cost = static_cast<int32_t>(new_upgrade_cost);
        best_weight = static_cast<int32_t>(weight);
        best_upgrade_breakpoint = bp_pct;
    }
}

/* Topics with a research weight above 100 are also bought for the other values of the ordered unit types, not only for
 * the value an order names, so that a computer player that prefers range buys range for its tanks. Gold cannot buy
 * cost, and a value the unit type does not have (range of a unit without a weapon) is left out.
 */
void AiPlayer::ConsiderFavoredUpgrades(const BuildOrder& order, int32_t factor, int32_t& best_weight) {
    SmartPointer<UnitValues> unit_values =
        UnitsManager_TeamInfo[player_team].team_units->GetCurrentUnitValues(order.unit_type);

    for (int32_t topic = RESEARCH_TOPIC_ATTACK; topic < RESEARCH_TOPIC_COST; ++topic) {
        if (topic != order.primary_attribute && AiResearch_Get(player_team, topic) > 100 &&
            unit_values->GetAttribute(topic) > 0) {
            ConsiderUpgrade(BuildOrder(topic, order.unit_type), factor, best_weight);
        }
    }
}

/* The upgrade that the team's own plans want before all others: that of its towers, of its favorite unit or of the
 * range race. The gold is kept for it until it is enough. False when there is none.
 */
bool AiPlayer::ChoosePlannedUpgrade() {
    /* the weight of the best upgrade so far, the cost to beat at first counts as one of weight 100 */
    int32_t best_weight = 100;

    upgrade_cost = INT16_MAX;
    build_order.unit_type = INVALID_ID;
    best_upgrade_breakpoint = 100;

    /* item 299 (test switch tower_upgrades): range and attack of the towers the team has 2 or more of come first; the
     * gold is kept for them until it is enough. Value 2 adds the scan of the radars (with one radar or more), so the
     * towers see as far as they shoot.
     */
    if (const int32_t tower_upgrades = Autoplay_GetSwitch(player_team, AUTOPLAY_SWITCH_TOWER_UPGRADES, 0);
        tower_upgrades > 0) {
        if (tower_upgrades >= 2) {
            for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                 it != it_end; ++it) {
                if ((*it).team == player_team && (*it).GetUnitType() == RADAR) {
                    ConsiderUpgrade(BuildOrder(RESEARCH_TOPIC_SCAN, RADAR), 1, best_weight);
                    break;
                }
            }
        }

        for (const ResourceID tower : {ANTIMSSL, GUNTURRT, ANTIAIR, ARTYTRRT}) {
            int32_t count{0};

            for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                 it != it_end && count < 2; ++it) {
                if ((*it).team == player_team && (*it).GetUnitType() == tower) {
                    ++count;
                }
            }

            if (count >= 2) {
                ConsiderUpgrade(BuildOrder(RESEARCH_TOPIC_RANGE, tower), 1, best_weight);
                ConsiderUpgrade(BuildOrder(RESEARCH_TOPIC_ATTACK, tower), 1, best_weight);
            }
        }

        if (build_order.unit_type != INVALID_ID) {
            return true;
        }
    }

    return ChooseFavoriteUpgrade() || ChooseRangeRaceUpgrade();
}

void AiPlayer::ChooseUpgrade(SmartObjectArray<BuildOrder> build_orders1, SmartObjectArray<BuildOrder> build_orders2,
                             bool is_general) {
    /* the weight of the best upgrade so far, the cost to beat at first counts as one of weight 100 */
    int32_t best_weight = 100;

    upgrade_cost = INT16_MAX;
    build_order.unit_type = INVALID_ID;
    best_upgrade_breakpoint = 100;

    for (uint32_t i = 0; i < build_orders1.GetCount(); ++i) {
        ConsiderUpgrade(*build_orders1[i], 1, best_weight);
        ConsiderFavoredUpgrades(*build_orders1[i], 1, best_weight);
    }

    /* the generic orders have to be half as expensive until one of them was taken */
    int32_t factor = 2;

    for (uint32_t i = 0; i < build_orders2.GetCount(); ++i) {
        const ResourceID previous_type = build_order.unit_type;
        const int32_t previous_attribute = build_order.primary_attribute;
        const int32_t previous_cost = upgrade_cost;

        ConsiderUpgrade(*build_orders2[i], factor, best_weight);
        ConsiderFavoredUpgrades(*build_orders2[i], factor, best_weight);

        if (build_order.unit_type != previous_type || build_order.primary_attribute != previous_attribute ||
            upgrade_cost != previous_cost) {
            factor = 1;
        }
    }

    if (is_general && Autoplay_GetSwitch(player_team, AUTOPLAY_SWITCH_ADAPTIVE_UPGRADES, 0) == 1) {
        static constexpr ResourceID kTracked[] = {TANK,     ARTILLRY, MISSLLCH, ROCKTLCH, FIGHTER, BOMBER,
                                                  SP_FLAK,  CORVETTE, BATTLSHP, MSSLBOAT, SUBMARNE, GUNTURRT,
                                                  ANTIMSSL, ANTIAIR,  ARTYTRRT, RADAR,    SCANNER};
        int32_t tracked_counts[UNIT_END]{};

        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
             it != it_end; ++it) {
            if ((*it).team == player_team) {
                ++tracked_counts[(*it).GetUnitType()];
            }
        }
        for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
             it != it_end; ++it) {
            if ((*it).team == player_team) {
                ++tracked_counts[(*it).GetUnitType()];
            }
        }
        for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == player_team) {
                ++tracked_counts[(*it).GetUnitType()];
            }
        }

        TeamUnits* const team_units = UnitsManager_TeamInfo[player_team].team_units;

        for (const ResourceID type : kTracked) {
            if (tracked_counts[type] < 3) {
                continue;
            }
            SmartPointer<UnitValues> vals = team_units->GetCurrentUnitValues(type);
            if (!vals) {
                continue;
            }
            for (const int32_t topic : {RESEARCH_TOPIC_ATTACK, RESEARCH_TOPIC_SHOTS, RESEARCH_TOPIC_RANGE,
                                        RESEARCH_TOPIC_ARMOR, RESEARCH_TOPIC_SPEED, RESEARCH_TOPIC_SCAN}) {
                if (vals->GetAttribute(topic) > 0) {
                    ConsiderUpgrade(BuildOrder(static_cast<uint8_t>(topic), type), 1, best_weight);
                }
            }
        }
    }
}

/* Upgrades the towers whose range is least_squares or more behind the range the team has reached (test switch
 * refit_towers), those furthest behind first. A tower does it itself, as when a player clicks its Upgrade button, so
 * neither a free store nor well filled stores are needed; some material stays in the base for its builders.
 */
void AiPlayer_RefitTowers(uint16_t team, int32_t least_squares) {
    constexpr int32_t reserve = 50;
    std::vector<std::pair<int32_t, UnitInfo*>> towers;
    std::map<Complex*, int32_t> stocks;
    /* the towers of a chain have to see as far as they shoot */
    const bool has_radars = TaskTowerChain_GetMode(team) != TOWERCHAIN_MODE_OFF;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        const ResourceID type = (*it).GetUnitType();

        if ((*it).team == team && (*it).GetComplex() &&
            (type == GUNTURRT || type == ANTIMSSL || type == ANTIAIR || type == ARTYTRRT ||
             (has_radars && type == RADAR)) &&
            Task_IsReadyToTakeOrders(it->Get())) {
            const int32_t attribute = type == RADAR ? ATTRIB_SCAN : ATTRIB_RANGE;
            const int32_t squares =
                UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[team], type)->GetAttribute(attribute) -
                (*it).GetBaseValues()->GetAttribute(attribute);

            if (squares >= least_squares) {
                towers.emplace_back(squares, it->Get());
            }
        }
    }

    std::stable_sort(towers.begin(), towers.end(), [](const auto& a, const auto& b) { return a.first > b.first; });

    for (const auto& [squares, tower] : towers) {
        const auto [stock, is_new] = stocks.try_emplace(tower->GetComplex(), 0);

        if (is_new) {
            Cargo materials;
            Cargo capacity;

            tower->GetComplex()->GetCargoInfo(materials, capacity);
            stock->second = materials.raw;
        }

        if (const int32_t cost = tower->GetUpgradeCost(); stock->second - cost >= reserve) {
            stock->second -= cost;
            UnitsManager_SetNewOrder(tower, ORDER_REQUEST_COMMAND, ORDER_UPGRADE, ORDER_STATE_INIT, {.parent = tower});
        }
    }
}

/* Pays for the chosen upgrade from the team's gold and applies it.
 */
void AiPlayer::BuyUpgrade() {
    TeamUnits* const team_units = UnitsManager_TeamInfo[player_team].team_units;
    const int32_t team_gold = static_cast<int32_t>(team_units->GetGold()) - upgrade_cost;

    team_units->SetGold(team_gold);
    UnitsManager_TeamInfo[player_team].stats_gold_spent_on_upgrades += upgrade_cost;

    AILOG(log, "Upgrade: {} {} for {} gold, {} left.",
          ResourceManager_GetUnit(build_order.unit_type).GetSingularName().data(),
          AiPlayer_GetAttributeName(build_order.primary_attribute), upgrade_cost, team_gold);

    UpgradeUnitType();

    if (Remote_IsNetworkGame) {
        Remote_SendNetPacket_09(player_team);
    }
}

/* The planned upgrade, or without one the cheapest of the orders.
 */
void AiPlayer::ChooseNextUpgrade(SmartObjectArray<BuildOrder> build_orders1,
                                 SmartObjectArray<BuildOrder> build_orders2) {
    if (!ChoosePlannedUpgrade()) {
        ChooseUpgrade(build_orders1, build_orders2, true);
    }
}

/* Buys the upgrades the team's gold pays for: those of its own plans first, then the scan upgrades it needs, and
 * while one of them costs more than the gold but no more than the gold and a few turns of income, nothing else, so the
 * gold is kept for it. Then the cheapest of the strategic and generic orders.
 */
void AiPlayer::BuyUpgrades() {
    TeamUnits* const team_units = UnitsManager_TeamInfo[player_team].team_units;
    SmartObjectArray<BuildOrder> no_orders;
    SmartObjectArray<BuildOrder> scan_orders = ChooseScanBuildOrders();
    bool is_gold_kept = false;

    while (ChoosePlannedUpgrade()) {
        if (upgrade_cost > static_cast<int32_t>(team_units->GetGold())) {
            return;
        }

        BuyUpgrade();
    }

    ChooseUpgrade(scan_orders, no_orders, false);

    while (build_order.unit_type != INVALID_ID && upgrade_cost <= static_cast<int32_t>(team_units->GetGold())) {
        BuyUpgrade();

        scan_orders = ChooseScanBuildOrders();

        ChooseUpgrade(scan_orders, no_orders, false);
    }

    if (build_order.unit_type != INVALID_ID) {
        const int32_t gold = team_units->GetGold();
        const int32_t income = GetGoldIncome();

        if (upgrade_cost <= gold + income * ScanSavingTurns) {
            AILOG(log, "Upgrade: gold kept for {} {}, {} of {} gold, {} a turn.",
                  ResourceManager_GetUnit(build_order.unit_type).GetSingularName().data(),
                  AiPlayer_GetAttributeName(build_order.primary_attribute), gold, upgrade_cost, income);

            is_gold_kept = true;

        } else {
            AILOG(log, "Upgrade: {} {} out of reach, {} of {} gold, {} a turn.",
                  ResourceManager_GetUnit(build_order.unit_type).GetSingularName().data(),
                  AiPlayer_GetAttributeName(build_order.primary_attribute), gold, upgrade_cost, income);
        }
    }

    if (!is_gold_kept) {
        SmartObjectArray<BuildOrder> strategic_orders = ChooseStrategicBuildOrders(false);
        SmartObjectArray<BuildOrder> generic_orders = ChooseGenericBuildOrders();

        const bool is_reserving = Autoplay_GetSwitch(player_team, AUTOPLAY_SWITCH_ADAPTIVE_UPGRADES, 0) == 1;
        const int32_t gold_reserve =
            is_reserving ? AiEnemyModel_GetGoldReserve(ResourceManager_GetSettings()->GetNumericValue("gold_resource"))
                         : 0;

        ChooseNextUpgrade(strategic_orders, generic_orders);

        while (build_order.unit_type != INVALID_ID && upgrade_cost <= static_cast<int32_t>(team_units->GetGold()) &&
               (!is_reserving || best_upgrade_breakpoint >= 180 ||
                static_cast<int32_t>(team_units->GetGold()) - upgrade_cost >= gold_reserve)) {
            BuyUpgrade();
            ChooseNextUpgrade(strategic_orders, generic_orders);
        }
    }
}

int32_t AiPlayer::GetGoldIncome() const {
    int32_t result = 0;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == player_team && (*it).GetUnitType() == COMMTWR && (*it).IsSwitchedOn()) {
            result += Cargo_GetGoldConsumptionRate(COMMTWR);
        }
    }

    return result;
}

int32_t AiPlayer::GetEnemyReach(ResourceID unit_type) {
    int32_t result = 0;

    for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
        if (IsEnemyTeam((*it).GetUnitTeam()) &&
            ((*it).GetUnitFlags() & (MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT)) &&
            Access_IsValidAttackTargetType((*it).GetUnitType(), unit_type)) {
            UnitValues* const unit_values = (*it).GetValues();

            if (unit_values->GetAttribute(ATTRIB_ATTACK) > 0) {
                result = std::max(result, unit_values->GetAttribute(ATTRIB_RANGE));
            }
        }
    }

    return result;
}

/* From Master up, the turret or radar upgrades itself, as a player's upgrade button does, when its complex holds the
 * cost besides the upgrades that the units of the complex have ordered and not yet carried out. Below Master, a Storage
 * Unit of the complex upgrades it once the complex's raw material fills three quarters of its storage.
 */
void AiPlayer_UpgradeStationaryUnit(UnitInfo* unit) {
    Complex* complex = unit->GetComplex();

    if (complex) {
        Cargo materials;
        Cargo capacity;

        complex->GetCargoInfo(materials, capacity);

        if (AiDifficulty_GetLevel(unit->team) >= OPPONENT_TYPE_MASTER) {
            int32_t cost = unit->GetUpgradeCost();

            for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                 it != it_end; ++it) {
                if ((*it).GetComplex() == complex && (*it).GetOrder() == ORDER_UPGRADE && (*it).GetParent()) {
                    cost += (*it).GetParent()->GetUpgradeCost();
                }
            }

            if (materials.raw >= cost && UnitsManager_IsValidPartner(unit, unit, ORDER_UPGRADE)) {
                AILOG(log, "Upgrade {} at [{},{}] for {} raw material.",
                      ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(), unit->grid_x + 1,
                      unit->grid_y + 1, unit->GetUpgradeCost());

                UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_UPGRADE, ORDER_STATE_INIT,
                                         {.parent = unit});
            }

        } else if (materials.raw >= ((capacity.raw * 3) / 4)) {
            for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                 it != it_end; ++it) {
                if ((*it).GetComplex() == complex && (*it).GetUnitType() == ADUMP) {
                    if (Task_IsReadyToTakeOrders(it->Get()) &&
                        UnitsManager_IsValidPartner(it->Get(), unit, ORDER_UPGRADE)) {
                        UnitsManager_SetNewOrder(it->Get(), ORDER_REQUEST_COMMAND, ORDER_UPGRADE, ORDER_STATE_INIT,
                                                 {.parent = unit});
                        break;
                    }
                }
            }
        }
    }
}

int32_t AiPlayer_CalculateProjectedDamage(UnitInfo* friendly_unit, const SpottedUnit& target, int32_t caution_level) {
    UnitValues* unit_values = friendly_unit->GetBaseValues();
    const Point position = target.GetLastPosition();
    int32_t range = unit_values->GetAttribute(ATTRIB_RANGE);
    int32_t distance;
    int32_t shots;
    int32_t result;

    if (!target.IsVisible()) {
        range = std::min(range, unit_values->GetAttribute(ATTRIB_SCAN));
    }

    distance = Access_GetSquaredDistance(friendly_unit, position);
    shots = 0;

    if (AiPlayer_TerrainDistanceField->GetMinimumRange(
            position, ResourceManager_GetUnit(friendly_unit->GetUnitType()).GetLandType()) <= range * range) {
        if (unit_values->GetAttribute(ATTRIB_MOVE_AND_FIRE) &&
            AiDifficulty_GetLevel(friendly_unit->team) >= OPPONENT_TYPE_AVERAGE) {
            int32_t distance2 = ((friendly_unit->speed / 2) + range);

            if (distance <= distance2 * distance2) {
                shots = friendly_unit->shots;
            }

        } else {
            int32_t base_rounds = unit_values->GetAttribute(ATTRIB_ROUNDS);
            int32_t base_speed = unit_values->GetAttribute(ATTRIB_SPEED);

            for (shots = friendly_unit->shots; shots > 0; --shots) {
                int32_t distance2 = friendly_unit->speed - ((base_speed * shots) / base_rounds) + range;

                if (distance <= distance2 * distance2) {
                    break;
                }
            }
        }

        if (caution_level > CAUTION_LEVEL_AVOID_REACTION_FIRE) {
            range += friendly_unit->speed;
        }

        if (caution_level > CAUTION_LEVEL_AVOID_REACTION_FIRE && distance <= range * range) {
            shots += std::min(unit_values->GetAttribute(ATTRIB_ROUNDS), friendly_unit->ammo - shots);
        }

        if (shots > 0) {
            result = shots * UnitsManager_GetAttackDamage(friendly_unit, target.GetUnitType(), target.GetValues(), 0);

        } else {
            result = 0;
        }

    } else {
        result = 0;
    }

    return result;
}

int32_t AiPlayer_GetProjectedDamage(UnitInfo* friendly_unit, const SpottedUnit& target, int32_t caution_level) {
    int32_t result;

    if (friendly_unit->shots > 0 && Task_IsReadyToTakeOrders(friendly_unit) &&
        AiAttack_IsValidAttackTarget(friendly_unit, target)) {
        if (caution_level != CAUTION_LEVEL_AVOID_REACTION_FIRE ||
            friendly_unit->GetBaseValues()->GetAttribute(ATTRIB_MOVE_AND_FIRE)) {
            if (Task_IsUnitLendable(friendly_unit, TASK_PRIORITY_FRONTAL_ATTACK)) {
                result = AiPlayer_CalculateProjectedDamage(friendly_unit, target, caution_level);

            } else {
                result = 0;
            }

        } else {
            result = 0;
        }

    } else {
        result = 0;
    }

    return result;
}
