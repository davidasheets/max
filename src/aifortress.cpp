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

#include "aifortress.hpp"

#include <algorithm>
#include <array>
#include <climits>
#include <functional>
#include <queue>
#include <utility>

#include "aiexchange.hpp"

static constexpr int32_t AiCoverMap_Outside{255};

void AiCoverMap::Reset(int32_t map_width, int32_t map_height) {
    width = std::max(0, map_width);
    height = std::max(0, map_height);
    cells.assign(static_cast<size_t>(width) * height, 0);
}

void AiCoverMap::AddTower(int32_t x, int32_t y, int32_t range) {
    for (int32_t site_y = std::max(0, y - range); site_y <= std::min(height - 1, y + range); ++site_y) {
        for (int32_t site_x = std::max(0, x - range); site_x <= std::min(width - 1, x + range); ++site_x) {
            const int32_t dx = site_x - x;
            const int32_t dy = site_y - y;
            uint8_t& cell = cells[static_cast<size_t>(site_y) * width + site_x];

            if (dx * dx + dy * dy <= range * range && cell < AiCoverMap_Outside - 1) {
                ++cell;
            }
        }
    }
}

int32_t AiCoverMap::GetCover(int32_t x, int32_t y) const {
    if (x < 0 || y < 0 || x >= width || y >= height) {
        return AiCoverMap_Outside;
    }

    return cells[static_cast<size_t>(y) * width + x];
}

int32_t AiCoverMap::GetLeastCover(int32_t x, int32_t y, int32_t range) const {
    int32_t result = AiCoverMap_Outside;

    for (int32_t dy = -range; dy <= range && result > 0; ++dy) {
        for (int32_t dx = -range; dx <= range && result > 0; ++dx) {
            if (dx * dx + dy * dy <= range * range) {
                result = std::min(result, GetCover(x + dx, y + dy));
            }
        }
    }

    return result;
}

static constexpr std::array<std::array<int32_t, 2>, 8> AiWayMap_Steps{
    {{0, -1}, {1, 0}, {0, 1}, {-1, 0}, {1, -1}, {1, 1}, {-1, 1}, {-1, -1}}};

void AiWayMap::Search(const std::vector<uint8_t>& costs, int32_t map_width, int32_t map_height, int32_t start_x,
                      int32_t start_y, int32_t limit) {
    using Entry = std::pair<int32_t, int32_t>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;

    width = map_width;
    height = map_height;
    lengths.assign(static_cast<size_t>(width) * height, -1);
    steps.assign(lengths.size(), -1);

    lengths[start_x * height + start_y] = 0;
    queue.emplace(0, start_x * height + start_y);

    while (!queue.empty()) {
        const auto [length, index] = queue.top();

        queue.pop();

        if (length != lengths[index]) {
            continue;
        }

        for (size_t i = 0; i < AiWayMap_Steps.size(); ++i) {
            const int32_t x = index / height + AiWayMap_Steps[i][0];
            const int32_t y = index % height + AiWayMap_Steps[i][1];

            if (x < 0 || y < 0 || x >= width || y >= height) {
                continue;
            }

            const int32_t next = x * height + y;
            const int32_t next_length = length + costs[next] * (i < 4 ? 2 : 3);

            if (costs[next] > 0 && next_length <= limit && (lengths[next] < 0 || next_length < lengths[next])) {
                lengths[next] = next_length;
                steps[next] = static_cast<int8_t>(i);
                queue.emplace(next_length, next);
            }
        }
    }
}

int32_t AiWayMap::GetLength(int32_t x, int32_t y) const {
    return x >= 0 && y >= 0 && x < width && y < height ? lengths[x * height + y] : -1;
}

void AiWayMap::GetStop(int32_t& x, int32_t& y, int32_t length) const {
    while (GetLength(x, y) > length && steps[x * height + y] >= 0) {
        const auto& step = AiWayMap_Steps[steps[x * height + y]];

        x -= step[0];
        y -= step[1];
    }
}

int32_t AiBattery_GetLauncherWeight(int32_t weight, int32_t others, int32_t launchers, int32_t wanted) {
    return weight > 0 && launchers < wanted ? std::max(weight, others) : weight;
}

int32_t AiBattery_GetSiteScore(int32_t length, int32_t damage, int32_t hits) {
    return damage >= hits ? -1 : length + damage * 100 / hits;
}

int32_t AiFortress_GetRaidWorth(ResourceID unit_type) {
    switch (unit_type) {
        case MININGST:
        case GREENHSE:
        case POWERSTN: {
            return 100;
        }

        case LANDPLT:
        case LIGHTPLT:
        case AIRPLT:
        case SHIPYARD:
        case RESEARCH:
        case CONSTRCT: {
            return 80;
        }

        case POWGEN:
        case RADAR:
        case ENGINEER:
        case SURVEYOR: {
            return 60;
        }

        case ADUMP:
        case FDUMP:
        case GOLDSM:
        case DEPOT:
        case HANGAR:
        case DOCK:
        case COMMTWR:
        case BARRACKS:
        case HABITAT:
        case TRAINHAL: {
            return 40;
        }

        default: {
            return 0;
        }
    }
}

int32_t AiBattery_GetTargetWorth(ResourceID unit_type) {
    switch (unit_type) {
        case ANTIMSSL:
        case ARTYTRRT: {
            return 100;
        }

        case GUNTURRT: {
            return 80;
        }

        case ANTIAIR:
        case RADAR: {
            return 60;
        }

        default: {
            return 0;
        }
    }
}

int32_t AiBattery_GetTargetScore(int32_t worth, int32_t distance) { return worth - 3 * distance; }

int32_t AiFortress_GetRaidScore(int32_t worth, int32_t distance, int32_t cover) {
    return worth <= 0 ? INT32_MIN : 2 * worth - 3 * distance - 60 * cover;
}

bool AiFortress_IsFortress(int32_t towers, int32_t buildings, int32_t covered_buildings) {
    return towers >= 8 && buildings > 0 && covered_buildings * 100 >= buildings * 60;
}

int32_t AiFortress_GetUnitWeightPercent(ResourceID unit_type, bool has_anti_air) {
    switch (unit_type) {
        case MISSLLCH:
        case ARTILLRY: {
            return 400;
        }

        case ROCKTLCH: {
            return 200;
        }

        case BOMBER: {
            return has_anti_air ? 100 : 300;
        }

        case SCOUT:
        case SP_FLAK: {
            return 25;
        }

        default: {
            return 100;
        }
    }
}

bool AiFortress_IsTypeCapped(int32_t type_count, int32_t other_combat_units) {
    return type_count >= 4 + std::max(0, other_combat_units) / 10;
}

bool AiWaste_IsScoutCapped(int32_t scouts, int32_t other_combat_units) {
    return scouts >= 6 + std::max(0, other_combat_units) / 10;
}

int32_t AiWaste_GetHeavyPlants(int32_t plants) { return std::max(0, plants - 2) / 2; }

int32_t AiWaste_GetRefineriesWanted(int32_t mined_gold, int32_t stored_gold, int32_t refinery_rate,
                                    int32_t refineries) {
    if (stored_gold < 30 || refinery_rate <= 0) {
        return refineries;
    }

    return std::max(refineries, (mined_gold + stored_gold / 20) / refinery_rate);
}

int32_t AiFortress_GetResearchPercent(int32_t research_topic, int32_t siege_range, int32_t tower_range) {
    if (research_topic == RESEARCH_TOPIC_RANGE) {
        return siege_range < tower_range + 2 ? 300 : 100;
    }

    return research_topic == RESEARCH_TOPIC_ATTACK ? 130 : 100;
}

bool AiFortress_IsRiskDue(int32_t patience, int32_t idle_turns, int32_t army_value) {
    return patience > 0 && idle_turns >= patience && army_value >= 600;
}

float AiFortress_GetRequiredExchange(float confidence, bool is_risk, bool is_going) {
    float result = AiExchange_RequiredCommitExchange(is_risk ? 0.7f : 1.2f, std::clamp(confidence, 0.3f, 1.0f));

    if (is_going) {
        result *= 0.75f;
    }

    return result;
}
