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

#include "autoplayvision.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <vector>

#include "aiplayer.hpp"
#include "airescout.hpp"
#include "autoplay.hpp"
#include "heatmap.hpp"
#include "task.hpp"
#include "resource_manager.hpp"
#include "units_manager.hpp"

namespace {

/* a square seen within this many turns counts as seen recently */
constexpr int32_t AutoplayVision_RecentTurns = 10;

/* a record of a mobile unit this many squares (or more) from the unit is stale */
constexpr int32_t AutoplayVision_StaleDistance = 10;

constexpr uint32_t AutoplayVision_MobileFlags = MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT;

struct AutoplayVisionTeam {
    /* the turn each square was last seen in at a turn start (column major, x * height + y), 0 = never */
    std::vector<uint16_t> last_seen;
    int64_t records_forgotten{0};
    int64_t records_disproved{0};
    int64_t records_explained{0};
    int64_t damage_from_unseen{0};
    int64_t hits_from_unseen{0};
};

std::array<AutoplayVisionTeam, PLAYER_TEAM_MAX> AutoplayVision_Teams;
int32_t AutoplayVision_Width{0};
int32_t AutoplayVision_Height{0};

bool AutoplayVision_IsAlive(const UnitInfo& unit) {
    return unit.hits > 0 && unit.GetOrderState() != ORDER_STATE_DESTROY && (unit.flags & SELECTABLE);
}

/* the task kind of a scout or AWAC: 0 explore, 1 attack, 2 repair or home, 3 escort, 4 other, 5 none */
int32_t AutoplayVision_ScoutTask(UnitInfo& unit) {
    int32_t kind = 5;

    unit.GetTasks().ForEachRaw([&](Task& task) {
        int32_t task_kind;

        switch (task.GetType()) {
            case TaskType_TaskExplore:
                task_kind = 0;
                break;

            case TaskType_TaskAttack:
            case TaskType_TaskAttackReserve:
            case TaskType_TaskSupportAttack:
            case TaskType_TaskKillUnit:
            case TaskType_TaskFrontalAttack:
            case TaskType_TaskWaitToAttack:
                task_kind = 1;
                break;

            case TaskType_TaskRepair:
            case TaskType_TaskRetreat:
            case TaskType_TaskReload:
            case TaskType_TaskMoveHome:
                task_kind = 2;
                break;

            case TaskType_TaskEscort:
                task_kind = 3;
                break;

            default:
                task_kind = 4;
                break;
        }

        kind = std::min(kind, task_kind);
    });

    return kind;
}

void AutoplayVision_FitMap() {
    if (AutoplayVision_Width != ResourceManager_MapSize.x || AutoplayVision_Height != ResourceManager_MapSize.y) {
        AutoplayVision_Width = ResourceManager_MapSize.x;
        AutoplayVision_Height = ResourceManager_MapSize.y;

        for (auto& team : AutoplayVision_Teams) {
            team.last_seen.assign(static_cast<size_t>(AutoplayVision_Width) * AutoplayVision_Height, 0);
        }
    }
}

}  // namespace

void AutoplayVision_Reset() {
    AutoplayVision_Teams.fill(AutoplayVisionTeam{});
    AutoplayVision_Width = 0;
    AutoplayVision_Height = 0;
}

void AutoplayVision_TurnStart(int32_t turn) {
    AutoplayVision_FitMap();

    const uint16_t mark = static_cast<uint16_t>(std::clamp(turn, 1, 65535));

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        const HeatMap* const heat_map = UnitsManager_TeamInfo[team].heat_map.get();

        if (!heat_map || UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_NONE) {
            continue;
        }

        std::vector<uint16_t>& last_seen = AutoplayVision_Teams[team].last_seen;

        for (int32_t x = 0; x < AutoplayVision_Width; ++x) {
            for (int32_t y = 0; y < AutoplayVision_Height; ++y) {
                if (heat_map->GetComplete(x, y)) {
                    last_seen[static_cast<size_t>(x) * AutoplayVision_Height + y] = mark;
                }
            }
        }
    }
}

void AutoplayVision_RecordUnseenDamage(uint16_t team, int32_t damage) {
    if (Autoplay_IsOn() && team < PLAYER_TEAM_MAX && damage > 0) {
        AutoplayVision_Teams[team].damage_from_unseen += damage;
        ++AutoplayVision_Teams[team].hits_from_unseen;
    }
}

void AutoplayVision_RecordDrop(uint16_t team, AutoplayVisionDrop kind) {
    if (!Autoplay_IsOn() || team >= PLAYER_TEAM_MAX) {
        return;
    }

    switch (kind) {
        case AUTOPLAY_VISION_FORGOTTEN: {
            ++AutoplayVision_Teams[team].records_forgotten;
        } break;

        case AUTOPLAY_VISION_DISPROVED: {
            ++AutoplayVision_Teams[team].records_disproved;
        } break;

        case AUTOPLAY_VISION_EXPLAINED: {
            ++AutoplayVision_Teams[team].records_explained;
        } break;
    }
}

void AutoplayVision_AddMetrics(uint16_t team, int32_t turn, nlohmann::json& line) {
    if (team >= PLAYER_TEAM_MAX) {
        return;
    }

    AutoplayVision_FitMap();

    const AutoplayVisionTeam& entry = AutoplayVision_Teams[team];
    const int64_t squares = static_cast<int64_t>(AutoplayVision_Width) * AutoplayVision_Height;
    int64_t seen{0};
    int64_t seen_recent{0};

    for (const uint16_t last : entry.last_seen) {
        if (last) {
            ++seen;

            if (turn - last < AutoplayVision_RecentTurns) {
                ++seen_recent;
            }
        }
    }

    line["map_seen_pct"] = squares ? (seen * 100) / squares : 0;
    line["map_seen_recent_pct"] = squares ? (seen_recent * 100) / squares : 0;

    int32_t true_buildings{0};
    int32_t true_mobile{0};
    int32_t scouts{0};
    int32_t awacs{0};
    /* the tasks of the team's scouts and AWACs: explore, attack, repair or home, escort, other, none */
    std::array<int32_t, 6> scout_tasks{};

    for (SmartList<UnitInfo>* list :
         {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits}) {
        list->ForEachRaw([&](UnitInfo& unit) {
            if (!AutoplayVision_IsAlive(unit)) {
                return;
            }

            if (unit.team == team) {
                if (unit.GetUnitType() == SCOUT) {
                    ++scouts;

                } else if (unit.GetUnitType() == AWAC) {
                    ++awacs;
                }

                if (unit.GetUnitType() == SCOUT || unit.GetUnitType() == AWAC) {
                    ++scout_tasks[AutoplayVision_ScoutTask(unit)];
                }

            } else if (unit.flags & AutoplayVision_MobileFlags) {
                ++true_mobile;

            } else {
                ++true_buildings;
            }
        });
    }

    line["enemy_true_buildings"] = true_buildings;
    line["enemy_true_mobile"] = true_mobile;
    line["scouts"] = scouts;
    line["awacs"] = awacs;
    line["scout_tasks"] = scout_tasks;
    line["scout_losses"] = UnitsManager_TeamInfo[team].casualties[SCOUT] + UnitsManager_TeamInfo[team].casualties[AWAC];

    {
        nlohmann::json counts = nlohmann::json::array();

        for (int32_t i = 0; i < AIRESCOUT_EXPLORE_COUNT; ++i) {
            counts.push_back(AiRescout_GetExploreCount(team, static_cast<AiRescoutExploreCount>(i)));
        }

        line["explore_counts"] = counts;
    }
    line["watchers"] = AiRescout_GetWatcherCount(team);

    if (AiRescout_IsWatching(team)) {
        nlohmann::json counts = nlohmann::json::array();

        for (int32_t i = 0; i < AIRESCOUT_WATCH_COUNT; ++i) {
            counts.push_back(AiRescout_GetCount(team, static_cast<AiRescoutWatchCount>(i)));
        }

        line["watch_counts"] = counts;
    }
    line["records_forgotten"] = entry.records_forgotten;
    line["records_disproved"] = entry.records_disproved;
    line["records_explained"] = entry.records_explained;
    line["damage_from_unseen"] = entry.damage_from_unseen;
    line["hits_from_unseen"] = entry.hits_from_unseen;

    if (team >= PLAYER_TEAM_MAX - 1 || UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_COMPUTER) {
        return;
    }

    int32_t known_buildings{0};
    int32_t known_mobile{0};
    int32_t visible{0};
    int32_t stale{0};
    int32_t areas{0};

    AiPlayer_Teams[team].GetSpottedUnits().ForEachRaw([&](SpottedUnit& record) {
        if (record.IsArea()) {
            ++areas;
            return;
        }

        const UnitInfo* const unit = record.GetUnit();

        if (!unit || !AutoplayVision_IsAlive(*unit)) {
            ++stale;
            return;
        }

        if (record.IsVisible()) {
            ++visible;
        }

        if (unit->flags & AutoplayVision_MobileFlags) {
            const Point position = record.GetLastPosition();

            if (std::max(std::abs(unit->grid_x - position.x), std::abs(unit->grid_y - position.y)) >=
                AutoplayVision_StaleDistance) {
                ++stale;

            } else {
                ++known_mobile;
            }

        } else {
            ++known_buildings;
        }
    });

    line["enemy_known_buildings"] = known_buildings;
    line["enemy_known_mobile"] = known_mobile;
    line["enemy_visible"] = visible;
    line["enemy_stale"] = stale;
    line["enemy_areas"] = areas;
}
