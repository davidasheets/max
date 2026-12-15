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

#include "surveycoordination.hpp"

#include <SDL3/SDL.h>

#include <format>
#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>
#include <vector>

#include "aieconomy.hpp"
#include "autounits.hpp"
#include "enums.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

namespace {

struct Claim {
    uint16_t team;
    /* the destination, the end of the lane of a lane claim */
    Point site;
    /* a lane claim (item 151): the band of the lane from \p lane_start to \p site is claimed */
    bool is_lane{false};
    Point lane_start;
};

/* the destinations of the surveyors by the id of the unit */
std::map<uint32_t, Claim> SurveyCoordination_Claims;

struct SurveyorInfo {
    uint32_t id;
    uint16_t team;
    Point position;
};

/* The surveyors on the map: alive and not stored in a transport. Units in a transport have ORDER_IDLE and the
 * transport as their parent (units_manager.cpp, where units stored in a transport are looked up).
 */
std::vector<SurveyorInfo> SurveyCoordination_GetSurveyors() {
    std::vector<SurveyorInfo> surveyors;

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetUnitType() == SURVEYOR && (*it).hits > 0 &&
            !((*it).GetOrder() == ORDER_IDLE && (*it).GetParent())) {
            surveyors.push_back({(*it).GetId(), (*it).team, Point((*it).grid_x, (*it).grid_y)});
        }
    }

    return surveyors;
}

}  // namespace

void SurveyCoordination_Claim(UnitInfo* unit, Point site) {
    if (unit) {
        SurveyCoordination_Claims[unit->GetId()] = {unit->team, site};
    }
}

void SurveyCoordination_ClaimLane(UnitInfo* unit, Point start, Point end) {
    if (unit) {
        SurveyCoordination_Claims[unit->GetId()] = {unit->team, end, true, start};
    }
}

std::vector<std::pair<Point, Point>> SurveyCoordination_GetOtherLanes(UnitInfo* unit) {
    std::vector<std::pair<Point, Point>> lanes;

    if (!unit) {
        return lanes;
    }

    const std::vector<SurveyorInfo> surveyors = SurveyCoordination_GetSurveyors();

    for (auto it = SurveyCoordination_Claims.begin(); it != SurveyCoordination_Claims.end();) {
        const auto surveyor = std::find_if(surveyors.begin(), surveyors.end(),
                                           [&it](const SurveyorInfo& info) { return info.id == it->first; });

        if (surveyor == surveyors.end() || surveyor->team != it->second.team) {
            it = SurveyCoordination_Claims.erase(it);

        } else {
            if (it->first != unit->GetId() && it->second.team == unit->team && it->second.is_lane) {
                lanes.emplace_back(it->second.lane_start, it->second.site);
            }

            ++it;
        }
    }

    return lanes;
}

void SurveyCoordination_Release(UnitInfo* unit) {
    if (unit) {
        SurveyCoordination_Claims.erase(unit->GetId());
    }
}

void SurveyCoordination_Clear() { SurveyCoordination_Claims.clear(); }

void SurveyCoordination_ListClaims(std::vector<AutoClaimInfo>& claims) {
    for (const auto& [owner_id, survey_claim] : SurveyCoordination_Claims) {
        AutoClaimInfo claim;

        claim.unit_id = static_cast<uint16_t>(owner_id);
        claim.team = survey_claim.team;
        claim.kind = "survey";
        claim.square = survey_claim.site;
        claim.is_lane = survey_claim.is_lane;
        claim.lane_start = survey_claim.lane_start;

        claims.push_back(claim);
    }
}

bool SurveyCoordination_IsOn(uint16_t team) {
    if (team >= PLAYER_TEAM_MAX) {
        return false;
    }

    if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
        return AiEconomy_Get(team, AI_ECONOMY_SURVEY_COORDINATION) != 0;
    }

    /* 0 while "Original game" is on, like the other Automation rows */
    return Rules_GetValue("auto_survey_coordination", 1) != 0;
}

int32_t SurveyCoordination_GetPenalty(UnitInfo* unit, Point site) {
    if (!unit || !SurveyCoordination_IsOn(unit->team)) {
        return 0;
    }

    const std::vector<SurveyorInfo> surveyors = SurveyCoordination_GetSurveyors();
    int32_t penalty = 0;

    const auto add_point = [&penalty, site](Point point) {
        const int32_t distance = std::max(std::abs(point.x - site.x), std::abs(point.y - site.y));

        penalty += std::max(0, SURVEY_COORDINATION_SPACING - distance);
    };

    for (const auto& surveyor : surveyors) {
        if (surveyor.team == unit->team && surveyor.id != unit->GetId()) {
            add_point(surveyor.position);
        }
    }

    for (auto it = SurveyCoordination_Claims.begin(); it != SurveyCoordination_Claims.end();) {
        const auto surveyor = std::find_if(surveyors.begin(), surveyors.end(),
                                           [&it](const SurveyorInfo& info) { return info.id == it->first; });

        if (surveyor == surveyors.end() || surveyor->team != it->second.team) {
            /* the unit is gone, stored, or no longer a surveyor of the team */
            it = SurveyCoordination_Claims.erase(it);

        } else {
            if (surveyor->id != unit->GetId() && it->second.team == unit->team) {
                add_point(it->second.site);
            }

            ++it;
        }
    }

    return penalty;
}

std::string SurveyCoordination_SaveState() {
    json data = json::array();

    for (const auto& [id, claim] : SurveyCoordination_Claims) {
        if (claim.is_lane) {
            data.push_back(
                json::array({id, claim.team, claim.site.x, claim.site.y, claim.lane_start.x, claim.lane_start.y}));

        } else {
            data.push_back(json::array({id, claim.team, claim.site.x, claim.site.y}));
        }
    }

    return data.dump();
}

bool SurveyCoordination_LoadState(const std::string& text) {
    SurveyCoordination_Clear();

    try {
        const json data = json::parse(text);

        if (!data.is_array()) {
            return false;
        }

        for (const auto& entry : data) {
            const bool is_lane = entry.is_array() && entry.size() == 6;

            if (entry.is_array() && (entry.size() == 4 || is_lane) &&
                std::all_of(entry.begin(), entry.end(), [](const json& value) { return value.is_number_integer(); })) {
                const int64_t id = entry[0].get<int64_t>();
                const int32_t team = entry[1].get<int32_t>();
                const int32_t x = entry[2].get<int32_t>();
                const int32_t y = entry[3].get<int32_t>();

                if (id >= 0 && id <= UINT32_MAX && team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_ALIEN) {
                    Claim claim{static_cast<uint16_t>(team), Point(x, y)};

                    if (is_lane) {
                        claim.is_lane = true;
                        claim.lane_start = Point(entry[4].get<int32_t>(), entry[5].get<int32_t>());
                    }

                    SurveyCoordination_Claims[static_cast<uint32_t>(id)] = claim;
                }
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("Survey claims are damaged (%s).", e.what());

        SurveyCoordination_Clear();

        return false;
    }

    return true;
}
