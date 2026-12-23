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

#ifndef AIFORTRESS_HPP
#define AIFORTRESS_HPP

#include <cstdint>
#include <vector>

#include "enums.hpp"
#include "resourcetable.hpp"

/* Attacks on a player behind many towers (docs/plans/human-fortress-attacks.md, options A to E): the pure rules, on
 * plain values, so that unit tests run without the game. The part that knows the game is in taskraid.cpp (raids and
 * strikes) and taskattack.cpp (the decision of a group). Every option is a test switch that is off by default.
 */

/* How many towers cover each square of the map, one byte a square. */
class AiCoverMap {
    int32_t width{0};
    int32_t height{0};
    std::vector<uint8_t> cells;

public:
    void Reset(int32_t map_width, int32_t map_height);
    void AddTower(int32_t x, int32_t y, int32_t range);
    /* the towers that cover the square, 255 outside the map */
    [[nodiscard]] int32_t GetCover(int32_t x, int32_t y) const;
    /* the fewest towers that cover a square within \p range of the square, 255 when there is none */
    [[nodiscard]] int32_t GetLeastCover(int32_t x, int32_t y, int32_t range) const;
};

/* A: what a raid on the building or builder is worth, 0 for no target (towers, connectors, mines) */
[[nodiscard]] int32_t AiFortress_GetRaidWorth(ResourceID unit_type);

/* A: the rank of a raid target, the higher the better; \p distance is in squares from the nearest unit that can go */
[[nodiscard]] int32_t AiFortress_GetRaidScore(int32_t worth, int32_t distance, int32_t cover);

/* D: the enemy is a fortress when it has at least 8 known towers against ground units and these cover at least 60% of
 * its known buildings
 */
[[nodiscard]] bool AiFortress_IsFortress(int32_t towers, int32_t buildings, int32_t covered_buildings);

/* D: percent on the weight of a unit type where the AI picks among units against a fortress; \p has_anti_air tells
 * whether the known towers of the fortress against aircraft are at least a third of its towers
 */
[[nodiscard]] int32_t AiFortress_GetUnitWeightPercent(ResourceID unit_type, bool has_anti_air);

/* D: no more scouts or mobile anti-air than 4 plus one per 10 other combat units */
[[nodiscard]] bool AiFortress_IsTypeCapped(int32_t type_count, int32_t other_combat_units);

/* army_plants: how many of \p plants light vehicle plants are heavy ones instead: none of the first three, which make the
 * engineers and surveyors, then every other one
 */
[[nodiscard]] int32_t AiWaste_GetHeavyPlants(int32_t plants);

/* army_plants: no more scouts than 6 plus one per 10 other combat units; scouts an attack asks for as spotters are not
 * held back
 */
[[nodiscard]] bool AiWaste_IsScoutCapped(int32_t scouts, int32_t other_combat_units);

/* gold_refineries: the refineries that use up the gold mined per turn and the stored gold within 20 turns; at least 30
 * gold has to be stored, as gold that is used up needs no further refinery
 */
[[nodiscard]] int32_t AiWaste_GetRefineriesWanted(int32_t mined_gold, int32_t stored_gold, int32_t refinery_rate,
                                                  int32_t refineries);

/* D: percent on the research weight of a topic: range first until the siege units outrange the towers by 2 */
[[nodiscard]] int32_t AiFortress_GetResearchPercent(int32_t research_topic, int32_t siege_range, int32_t tower_range);

/* E: the team accepts a worse exchange after \p patience turns in which it destroyed less than a twentieth of the value
 * of its army, when that army is worth at least 600 material; \p patience 0 is never
 */
[[nodiscard]] bool AiFortress_IsRiskDue(int32_t patience, int32_t idle_turns, int32_t army_value);

/* C and E: the exchange a group needs to go in. \p confidence is how fresh the team's knowledge of the place is (0-1);
 * \p is_going lets a group that went in go on until the exchange is clearly worse, so that it does not turn back and
 * forth each turn.
 */
[[nodiscard]] float AiFortress_GetRequiredExchange(float confidence, bool is_risk, bool is_going);

#endif /* AIFORTRESS_HPP */
