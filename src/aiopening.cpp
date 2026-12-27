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

#include "aiopening.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <nlohmann/json.hpp>
#include <vector>

#include "access.hpp"
#include "aicommander.hpp"
#include "ailog.hpp"
#include "aiplayer.hpp"
#include "autoplay.hpp"
#include "game_manager.hpp"
#include "task_manager.hpp"
#include "taskmove.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

namespace {

struct OpeningState {
    /* the turn needs_cover was found out for */
    int32_t turn{0};
    int32_t alarm_turn{OPENING_NEVER};
    int32_t cover_turns{0};
    bool needs_cover{false};
    /* where an enemy near the base was seen last, no place before the first alarm */
    Point enemy{-1, -1};
};

std::array<OpeningState, PLAYER_TEAM_MAX> AiOpening_States;

bool IsArmed(UnitInfo& unit) { return unit.hits > 0 && unit.GetBaseValues()->GetAttribute(ATTRIB_ATTACK) > 0; }

bool IsNearBase(const UnitInfo& unit, uint16_t team) {
    return UnitsManager_StationaryUnits.AnyRaw([&unit, team](const UnitInfo& building) {
        return building.team == team && std::abs(building.grid_x - unit.grid_x) <= OPENING_ALARM_RANGE &&
               std::abs(building.grid_y - unit.grid_y) <= OPENING_ALARM_RANGE;
    });
}

void Update(uint16_t team, OpeningState& state) {
    int32_t armed{0};
    int32_t enemies{0};

    UnitsManager_StationaryUnits.ForEachRaw([&armed, team](UnitInfo& unit) {
        if (unit.team == team && IsArmed(unit)) {
            ++armed;
        }
    });

    for (SmartList<UnitInfo>* const units : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        units->ForEachRaw([&armed, &enemies, &state, team](UnitInfo& unit) {
            if (unit.team == team) {
                if (IsArmed(unit)) {
                    ++armed;
                }

            } else if (unit.team < PLAYER_TEAM_ALIEN && AiPlayer_Teams[team].IsEnemyTeam(unit.team) &&
                       unit.IsVisibleToTeam(team) && IsArmed(unit) && IsNearBase(unit, team)) {
                ++enemies;
                state.enemy = Point(unit.grid_x, unit.grid_y);
            }
        });
    }

    if (enemies > 0) {
        state.alarm_turn = state.turn;
    }

    state.needs_cover = Opening_NeedsCover(AiOpening_GetRules(team), state.turn, state.alarm_turn, enemies, armed);

    if (state.needs_cover) {
        ++state.cover_turns;
    }
}

}  // namespace

int32_t AiOpening_GetRules(uint16_t team) {
    const bool is_builder =
        team < PLAYER_TEAM_ALIEN && AiCommander_IsBuilderStrategy(AiPlayer_Teams[team].GetStrategy());

    return Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_OPENING, is_builder ? OPENING_ALL : OPENING_NONE);
}

bool AiOpening_NeedsCover(uint16_t team) {
    if (team >= PLAYER_TEAM_ALIEN || !(AiOpening_GetRules(team) & OPENING_COVER_FIRST)) {
        return false;
    }

    OpeningState& state = AiOpening_States[team];

    if (state.turn != GameManager_TurnCounter) {
        state.turn = GameManager_TurnCounter;

        Update(team, state);
    }

    return state.needs_cover;
}

bool AiOpening_IsUrgent(uint16_t team, ResourceID unit_type) {
    return (unit_type == GUNTURRT || unit_type == ANTIMSSL) && AiOpening_NeedsCover(team);
}

int32_t AiOpening_CountBuildings(uint16_t team, ResourceID unit_type) {
    int32_t count{0};

    UnitsManager_StationaryUnits.ForEachRaw([&count, team, unit_type](const UnitInfo& unit) {
        /* a building that is not ready yet stands idle, its builder is counted */
        if (unit.team == team && unit.GetUnitType() == unit_type && unit.GetOrder() != ORDER_IDLE) {
            ++count;
        }
    });

    UnitsManager_MobileLandSeaUnits.ForEachRaw([&count, team, unit_type](const UnitInfo& unit) {
        if (unit.team != team || unit.GetOrder() != ORDER_BUILD) {
            return;
        }

        /* a builder that is done has no build list any more, it holds the finished building */
        if (unit.GetOrderState() == ORDER_STATE_UNIT_READY) {
            if (const UnitInfo* const building = unit.GetParent(); building && building->GetUnitType() == unit_type) {
                ++count;
            }

        } else if (unit.GetBuildList().GetCount() > 0 && unit.GetConstructedUnitType() == unit_type) {
            ++count;
        }
    });

    return count;
}

int32_t AiOpening_GetFirstCoverRate(uint16_t team, ResourceID unit_type) {
    const int32_t rules = AiOpening_GetRules(team);

    /* most calls end here, without the count */
    if (Opening_GetFirstCoverRate(rules, GameManager_TurnCounter, unit_type, 0) == 0) {
        return 0;
    }

    return Opening_GetFirstCoverRate(rules, GameManager_TurnCounter, unit_type,
                                     AiOpening_CountBuildings(team, unit_type));
}

bool AiOpening_IsFastMine(uint16_t team, ResourceID unit_type) {
    const int32_t rules = AiOpening_GetRules(team);

    return unit_type == MININGST && Opening_IsFastMine(rules, GameManager_TurnCounter, 0) &&
           Opening_IsFastMine(rules, GameManager_TurnCounter, AiOpening_CountBuildings(team, MININGST));
}

/* the free square nearest to the shelter that the builder can stand on and no other builder is on its way to
 * (\p taken), false when there is none next to it
 */
static bool AiOpening_FindShelterSquare(const UnitInfo& builder, Point shelter, const std::vector<Point>& taken,
                                        Point& square) {
    for (int32_t radius = 0; radius <= 2; ++radius) {
        for (int32_t x = shelter.x - radius; x <= shelter.x + radius; ++x) {
            for (int32_t y = shelter.y - radius; y <= shelter.y + radius; ++y) {
                if (std::max(std::abs(x - shelter.x), std::abs(y - shelter.y)) == radius && x >= 0 && y >= 0 &&
                    x < ResourceManager_MapSize.x && y < ResourceManager_MapSize.y &&
                    std::find(taken.begin(), taken.end(), Point(x, y)) == taken.end() &&
                    Access_IsAccessible(builder.GetUnitType(), builder.team, x, y, AccessModifier_SameClassBlocks)) {
                    square = Point(x, y);

                    return true;
                }
            }
        }
    }

    return false;
}

void AiOpening_ShelterBuilders(uint16_t team) {
    if (team >= PLAYER_TEAM_ALIEN || !(AiOpening_GetRules(team) & OPENING_SHELTER)) {
        return;
    }

    /* looks for enemies near the base */
    [[maybe_unused]] const bool needs_cover = AiOpening_NeedsCover(team);
    const OpeningState& state = AiOpening_States[team];

    if (!Opening_IsAlarm(state.turn, state.alarm_turn) || state.enemy.x < 0) {
        return;
    }

    std::vector<Point> turrets;

    UnitsManager_StationaryUnits.ForEachRaw([&turrets, team](const UnitInfo& unit) {
        if (unit.team == team && unit.hits > 0 && unit.GetOrder() != ORDER_IDLE &&
            (unit.GetUnitType() == GUNTURRT || unit.GetUnitType() == ANTIMSSL)) {
            turrets.emplace_back(unit.grid_x, unit.grid_y);
        }
    });

    if (turrets.empty()) {
        return;
    }

    std::vector<Point> taken;

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        UnitInfo& unit = *it;

        if (unit.team != team || (unit.GetUnitType() != CONSTRCT && unit.GetUnitType() != ENGINEER) ||
            unit.GetTask() || !Task_IsReadyToTakeOrders(&unit)) {
            continue;
        }

        const Point position(unit.grid_x, unit.grid_y);

        if (std::any_of(turrets.begin(), turrets.end(), [&](const Point& turret) {
                return Opening_IsSheltered(position, turret, state.enemy);
            })) {
            continue;
        }

        const Point turret =
            *std::min_element(turrets.begin(), turrets.end(), [position](const Point& a, const Point& b) {
                return Access_GetApproximateDistance(position, a) < Access_GetApproximateDistance(position, b);
            });
        Point square;

        if (AiOpening_FindShelterSquare(unit, Opening_GetShelter(turret, state.enemy), taken, square)) {
            taken.push_back(square);

            AILOG(log, "Shelter: {} at [{},{}] goes to [{},{}] behind the turret at [{},{}].",
                  ResourceManager_GetUnit(unit.GetUnitType()).GetSingularName().data(), position.x + 1,
                  position.y + 1, square.x + 1, square.y + 1, turret.x + 1, turret.y + 1);

            SmartPointer<Task> move(
                new (std::nothrow) TaskMove(&unit, nullptr, 0, CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE, square, nullptr));

            TaskManager.AppendTask(*move);
        }
    }
}

int32_t AiOpening_GetCoverTurns(uint16_t team) {
    return team < PLAYER_TEAM_ALIEN ? AiOpening_States[team].cover_turns : 0;
}

void AiOpening_Reset(uint16_t team) {
    if (team < PLAYER_TEAM_MAX) {
        AiOpening_States[team] = {};
    }
}

void AiOpening_Clear() { AiOpening_States.fill({}); }

std::string AiOpening_SaveState() {
    json data = json::object();

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        const OpeningState& state = AiOpening_States[team];

        if (state.turn > 0) {
            data[std::to_string(team)] = {{"turn", state.turn},
                                          {"alarm_turn", state.alarm_turn},
                                          {"cover_turns", state.cover_turns},
                                          {"needs_cover", state.needs_cover ? 1 : 0},
                                          {"enemy", {state.enemy.x, state.enemy.y}}};
        }
    }

    return data.dump();
}

bool AiOpening_LoadState(const std::string& text) {
    AiOpening_Clear();

    try {
        const json data = json::parse(text);

        if (!data.is_object()) {
            return false;
        }

        for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
            const auto it = data.find(std::to_string(team));

            if (it != data.end() && it->is_object()) {
                AiOpening_States[team] = {it->value("turn", 0), it->value("alarm_turn", OPENING_NEVER),
                                          it->value("cover_turns", 0), it->value("needs_cover", 0) != 0};

                /* saves from before the rule Shelter have no place */
                if (const auto enemy = it->find("enemy"); enemy != it->end() && enemy->size() == 2) {
                    AiOpening_States[team].enemy = Point(enemy->at(0).get<int32_t>(), enemy->at(1).get<int32_t>());
                }
            }
        }

        return true;

    } catch (const std::exception&) {
        AiOpening_Clear();

        return false;
    }
}
