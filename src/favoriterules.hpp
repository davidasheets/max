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

#ifndef FAVORITERULES_HPP
#define FAVORITERULES_HPP

#include <array>
#include <cstdint>

#include "enums.hpp"
#include "resourcetable.hpp"

/* The favorite attack unit of a computer player (item 367, docs/plans/ai-favorite.md): most of its upgrade gold, its
 * research and more of its factories go into one unit type. These rules are free of the rest of the game, so they can
 * be tested alone; what the teams of the running game have is in aifavorite.hpp.
 */

/* the units that can be a favorite, in the order of the Rules dialog; a set of them is a sum of 1 << index */
enum FavoriteUnit : int32_t {
    FAVORITE_UNIT_TANK,
    FAVORITE_UNIT_LAUNCHER,
    FAVORITE_UNIT_ASSAULT_GUN,
    FAVORITE_UNIT_BOMBER,
    FAVORITE_UNIT_SCOUT,
    FAVORITE_UNIT_COUNT
};

inline constexpr int32_t FAVORITE_UNITS_ALL = (1 << FAVORITE_UNIT_COUNT) - 1;

/* the values that gold can buy: the research topics from attack to scan */
inline constexpr int32_t FAVORITE_TOPIC_COUNT = RESEARCH_TOPIC_COST;

using FavoriteTopicValues = std::array<int32_t, FAVORITE_TOPIC_COUNT>;

[[nodiscard]] ResourceID Favorite_GetUnitType(int32_t unit);

/* the FavoriteUnit of a unit type, -1 if it cannot be one */
[[nodiscard]] int32_t Favorite_GetUnit(ResourceID unit_type);

/* How often a unit of the set \p units is picked, 0 for never. On a map of islands land units rarely reach an enemy, so
 * only aircraft can be the favorite there.
 */
[[nodiscard]] int32_t Favorite_GetPickWeight(int32_t units, bool is_islands, int32_t unit);
[[nodiscard]] int32_t Favorite_GetPickWeights(int32_t units, bool is_islands);

/* the unit of a roll from 0 to the sum of the weights less 1, INVALID_ID when there is none */
[[nodiscard]] ResourceID Favorite_Pick(int32_t units, bool is_islands, int32_t roll);

/* The unit that goes with a strategy (AI_STRATEGY_AIR ...): INVALID_ID when the strategy prefers no unit, or when its
 * unit is not in \p units or no choice on a map of islands.
 */
[[nodiscard]] ResourceID Favorite_GetStrategyUnit(int32_t units, bool is_islands, int32_t strategy);

/* The value of the unit that gives the most for its price, -1 when nothing helps. \p steps is what one upgrade adds and
 * \p costs its price, 0 for a value that cannot be bought. Attack, shots, armor and hits count by the fights with a
 * tank, a scout, a gun turret and a missile turret, which get better with the turns.
 */
[[nodiscard]] int32_t Favorite_GetUpgradeTopic(ResourceID unit_type, const FavoriteTopicValues& values,
                                               const FavoriteTopicValues& steps, const FavoriteTopicValues& costs,
                                               int32_t turn);

/* The favorite may cost \p cost more: up to \p percent of the gold for upgrades. \p favorite_gold went into it so
 * far, \p all_gold into all upgrades, \p gold is left.
 */
[[nodiscard]] bool Favorite_CanSpend(int32_t percent, int64_t favorite_gold, int64_t all_gold, int64_t gold,
                                     int64_t cost);

/* the same for the range race of a team with a favorite, which gets a quarter instead of half of the gold */
[[nodiscard]] bool Favorite_CanRangeRaceSpend(int64_t race_gold, int64_t all_gold, int64_t gold, int64_t cost);

/* percent on the weight of a research topic, 100 without a favorite */
[[nodiscard]] int32_t Favorite_GetResearchPercent(ResourceID favorite, int32_t topic);

/* The weight of the favorite where the AI picks among units: three times as much, at least as much as that of all
 * \p others together, while less than half of the value of the army are favorites.
 */
[[nodiscard]] int32_t Favorite_GetBuildWeight(int32_t weight, int32_t others, int32_t favorite_value,
                                              int32_t army_value);

#endif /* FAVORITERULES_HPP */
