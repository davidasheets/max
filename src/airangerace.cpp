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

#include "airangerace.hpp"

#include <algorithm>

static constexpr int32_t AiRangeRace_GroundLead{2};
static constexpr int32_t AiRangeRace_AirLead{4};

static int32_t AiRangeRace_GetGap(int32_t own, int32_t enemy, int32_t lead) {
    return enemy > 0 ? std::max(0, enemy + lead - own) : 0;
}

int32_t AiRangeRace_GetLauncherGap(const AiRangeRace& race) {
    return AiRangeRace_GetGap(race.launcher, race.enemy_tower, AiRangeRace_GroundLead);
}

int32_t AiRangeRace_GetTurretGap(const AiRangeRace& race) {
    return AiRangeRace_GetGap(race.turret, std::max(race.enemy_tower, race.enemy_siege), AiRangeRace_GroundLead);
}

int32_t AiRangeRace_GetAirGap(const AiRangeRace& race) {
    return AiRangeRace_GetGap(race.anti_air, race.enemy_bomber, AiRangeRace_AirLead);
}

bool AiRangeRace_IsOn(int32_t parts, const AiRangeRace& race) {
    return AiRangeRace_GetUpgrade(parts, race) != INVALID_ID;
}

ResourceID AiRangeRace_GetUpgrade(int32_t parts, const AiRangeRace& race) {
    const int32_t launcher_gap = parts & AI_RANGE_RACE_GROUND ? AiRangeRace_GetLauncherGap(race) : 0;
    const int32_t turret_gap = parts & AI_RANGE_RACE_GROUND ? AiRangeRace_GetTurretGap(race) : 0;
    const int32_t air_gap = parts & AI_RANGE_RACE_AIR ? AiRangeRace_GetAirGap(race) : 0;
    const int32_t largest = std::max({launcher_gap, turret_gap, air_gap});

    if (largest <= 0) {
        return INVALID_ID;
    }

    return launcher_gap == largest ? MISSLLCH : turret_gap == largest ? ANTIMSSL : ANTIAIR;
}

bool AiRangeRace_CanSpend(int32_t parts, int64_t race_gold, int64_t all_gold, int64_t gold, int64_t cost) {
    return (parts & AI_RANGE_RACE_ALL_GOLD) || 2 * (race_gold + cost) <= all_gold + gold;
}

int32_t AiRangeRace_GetLauncherWeightPercent(int32_t parts, const AiRangeRace& race) {
    return (parts & AI_RANGE_RACE_LAUNCHERS) && race.enemy_tower > 0 && race.launcher > race.enemy_tower ? 400 : 100;
}

int32_t AiRangeRace_GetGoldDemand(int32_t parts, const AiRangeRace& race, int32_t mines) {
    return (parts & AI_RANGE_RACE_ECONOMY) && AiRangeRace_IsOn(parts, race) ? std::max(0, mines) : 0;
}

int32_t AiRangeRace_GetRefineryMines(int32_t parts, const AiRangeRace& race, int32_t usual) {
    return (parts & AI_RANGE_RACE_ECONOMY) && AiRangeRace_IsOn(parts, race) ? std::min(usual, 4) : usual;
}
