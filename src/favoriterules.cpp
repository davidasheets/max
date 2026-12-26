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

#include "favoriterules.hpp"

#include <algorithm>

namespace {

struct FavoriteUnitInfo {
    ResourceID unit_type;
    /* how often it is picked */
    int32_t pick_weight;
    /* what more range and more speed are worth, in percent of the same share of more strength */
    int32_t range_percent;
    int32_t speed_percent;
    bool is_aircraft;
    /* the research that helps it most */
    std::array<int32_t, 3> topics;
};

constexpr std::array<FavoriteUnitInfo, FAVORITE_UNIT_COUNT> Favorite_Units{
    {{TANK, 30, 50, 30, false, {RESEARCH_TOPIC_ATTACK, RESEARCH_TOPIC_ARMOR, RESEARCH_TOPIC_HITS}},
     {MISSLLCH, 25, 200, 30, false, {RESEARCH_TOPIC_RANGE, RESEARCH_TOPIC_ATTACK, RESEARCH_TOPIC_HITS}},
     {ARTILLRY, 15, 150, 30, false, {RESEARCH_TOPIC_ATTACK, RESEARCH_TOPIC_RANGE, RESEARCH_TOPIC_HITS}},
     {BOMBER, 15, 50, 30, true, {RESEARCH_TOPIC_ATTACK, RESEARCH_TOPIC_HITS, RESEARCH_TOPIC_ARMOR}},
     {SCOUT, 15, 50, 50, false, {RESEARCH_TOPIC_ATTACK, RESEARCH_TOPIC_HITS, RESEARCH_TOPIC_ARMOR}}}};

struct FavoriteFoe {
    int32_t attack;
    int32_t shots;
    int32_t armor;
    int32_t hits;
};

/* a tank, a scout, a gun turret and a missile turret as the game starts with them */
constexpr std::array<FavoriteFoe, 4> Favorite_Foes{{{16, 2, 10, 24}, {12, 1, 4, 16}, {16, 2, 12, 24}, {28, 1, 6, 24}}};

/* the damage to the foe per turn times the turns the unit lasts, as in UnitsManager_GetAttackDamage() */
[[nodiscard]] int64_t Favorite_GetStrength(const FavoriteTopicValues& values, const FavoriteFoe& foe) {
    const int64_t damage = std::clamp(values[RESEARCH_TOPIC_ATTACK] - foe.armor, 1, foe.hits);
    const int64_t damage_taken = std::max(foe.attack - values[RESEARCH_TOPIC_ARMOR], 1);

    return 100000 * damage * values[RESEARCH_TOPIC_SHOTS] * values[RESEARCH_TOPIC_HITS] /
           (foe.hits * damage_taken * foe.shots);
}

/* what a step of the value makes the unit better, in thousandths */
[[nodiscard]] int64_t Favorite_GetGain(const FavoriteUnitInfo& info, const FavoriteTopicValues& values, int32_t topic,
                                       int32_t step, int32_t turn) {
    if (topic == RESEARCH_TOPIC_RANGE || topic == RESEARCH_TOPIC_SPEED) {
        const int32_t percent = topic == RESEARCH_TOPIC_RANGE ? info.range_percent : info.speed_percent;

        return static_cast<int64_t>(step) * 10 * percent / values[topic];
    }

    if (topic == RESEARCH_TOPIC_SCAN) {
        return 0;
    }

    /* the enemies get better as well: half again as good at turn 200, twice as good at most */
    const int32_t growth = 100 + std::clamp(turn, 0, 400) / 4;
    FavoriteTopicValues better = values;
    int64_t gain = 0;

    better[topic] += step;

    for (const FavoriteFoe& foe : Favorite_Foes) {
        const FavoriteFoe grown{foe.attack * growth / 100, foe.shots, foe.armor * growth / 100,
                                foe.hits * growth / 100};
        const int64_t before = std::max<int64_t>(1, Favorite_GetStrength(values, grown));

        gain += (Favorite_GetStrength(better, grown) - before) * 1000 / before;
    }

    return gain / static_cast<int64_t>(Favorite_Foes.size());
}

}  // namespace

ResourceID Favorite_GetUnitType(int32_t unit) {
    return unit >= 0 && unit < FAVORITE_UNIT_COUNT ? Favorite_Units[unit].unit_type : INVALID_ID;
}

int32_t Favorite_GetUnit(ResourceID unit_type) {
    for (int32_t i = 0; i < FAVORITE_UNIT_COUNT; ++i) {
        if (Favorite_Units[i].unit_type == unit_type) {
            return i;
        }
    }

    return -1;
}

int32_t Favorite_GetPickWeight(int32_t units, bool is_islands, int32_t unit) {
    if (unit < 0 || unit >= FAVORITE_UNIT_COUNT || !(units & (1 << unit)) ||
        (is_islands && !Favorite_Units[unit].is_aircraft)) {
        return 0;
    }

    return Favorite_Units[unit].pick_weight;
}

int32_t Favorite_GetPickWeights(int32_t units, bool is_islands) {
    int32_t result = 0;

    for (int32_t i = 0; i < FAVORITE_UNIT_COUNT; ++i) {
        result += Favorite_GetPickWeight(units, is_islands, i);
    }

    return result;
}

ResourceID Favorite_Pick(int32_t units, bool is_islands, int32_t roll) {
    for (int32_t i = 0; i < FAVORITE_UNIT_COUNT; ++i) {
        const int32_t weight = Favorite_GetPickWeight(units, is_islands, i);

        if (roll < weight) {
            return Favorite_Units[i].unit_type;
        }

        roll -= weight;
    }

    return INVALID_ID;
}

ResourceID Favorite_GetStrategyUnit(int32_t units, bool is_islands, int32_t strategy) {
    int32_t unit = -1;

    switch (strategy) {
        case AI_STRATEGY_MISSILES: {
            unit = FAVORITE_UNIT_LAUNCHER;
        } break;

        /* of the five units only the plane gets across water */
        case AI_STRATEGY_AIR:
        case AI_STRATEGY_SEA: {
            unit = FAVORITE_UNIT_BOMBER;
        } break;

        case AI_STRATEGY_SCOUT_HORDE:
        case AI_STRATEGY_FAST_ATTACK: {
            unit = FAVORITE_UNIT_SCOUT;
        } break;

        case AI_STRATEGY_TANK_HORDE: {
            unit = FAVORITE_UNIT_TANK;
        } break;

        default: {
        } break;
    }

    return Favorite_GetPickWeight(units, is_islands, unit) > 0 ? Favorite_GetUnitType(unit) : INVALID_ID;
}

int32_t Favorite_GetUpgradeTopic(ResourceID unit_type, const FavoriteTopicValues& values,
                                 const FavoriteTopicValues& steps, const FavoriteTopicValues& costs, int32_t turn) {
    const int32_t unit = Favorite_GetUnit(unit_type);
    int32_t result = -1;
    int64_t best_gain = 0;

    if (unit < 0) {
        return -1;
    }

    for (int32_t topic = 0; topic < FAVORITE_TOPIC_COUNT; ++topic) {
        if (values[topic] <= 0 || costs[topic] <= 0) {
            continue;
        }

        const int64_t gain = Favorite_GetGain(Favorite_Units[unit], values, topic, steps[topic], turn);

        /* the gain per gold, multiplied crosswise */
        if (gain > 0 && (result < 0 || gain * costs[result] > best_gain * costs[topic])) {
            result = topic;
            best_gain = gain;
        }
    }

    return result;
}

bool Favorite_CanSpend(int32_t percent, int64_t favorite_gold, int64_t all_gold, int64_t gold, int64_t cost) {
    return 100 * (favorite_gold + cost) <= percent * (all_gold + gold);
}

bool Favorite_CanRangeRaceSpend(int64_t race_gold, int64_t all_gold, int64_t gold, int64_t cost) {
    return 4 * (race_gold + cost) <= all_gold + gold;
}

int32_t Favorite_GetResearchPercent(ResourceID favorite, int32_t topic) {
    const int32_t unit = Favorite_GetUnit(favorite);

    if (unit < 0) {
        return 100;
    }

    const auto& topics = Favorite_Units[unit].topics;

    return std::find(topics.begin(), topics.end(), topic) != topics.end() ? 300 : 100;
}

int32_t Favorite_GetBuildWeight(int32_t weight, int32_t others, int32_t favorite_value, int32_t army_value) {
    if (weight <= 0 || (favorite_value > 0 && 2 * favorite_value >= army_value)) {
        return weight;
    }

    return std::max(3 * weight, others);
}
