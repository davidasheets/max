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

#ifndef AIRANGERACE_HPP
#define AIRANGERACE_HPP

#include <cstdint>

#include "enums.hpp"
#include "resourcetable.hpp"

/* The range race (item 310, docs/plans/ai-range.md): a computer team that knows an enemy weapon which reaches as far as
 * its own puts gold and research into range until it is ahead. Ground and air are looked at apart. The rules are free
 * of the rest of the game, so they can be tested alone; aiplayer.cpp fills in what the team knows. Which parts a team
 * plays by is in AiPlayer_GetRangeRaceParts().
 */

/* the parts of the race, a team plays by a sum of them */
enum AiRangeRacePart : int32_t {
    /* gold buys the range of missile launchers and missile turrets */
    AI_RANGE_RACE_GROUND = 1,
    /* gold buys the range of anti-air turrets */
    AI_RANGE_RACE_AIR = 2,
    /* all research centers work on range while a race that is on is not won */
    AI_RANGE_RACE_RESEARCH = 4,
    /* more gold is mined, and refineries come before the usual number of mines */
    AI_RANGE_RACE_ECONOMY = 8,
    /* more missile launchers while theirs is the longest range */
    AI_RANGE_RACE_LAUNCHERS = 16,
    /* the race may take all gold, not only half of it */
    AI_RANGE_RACE_ALL_GOLD = 32
};

/* what Builder (AI version 61, Test Plan 37) and Creeper (62, Test Plan 38) play by */
inline constexpr int32_t AI_RANGE_RACE_DEFAULT = AI_RANGE_RACE_GROUND | AI_RANGE_RACE_AIR | AI_RANGE_RACE_RESEARCH |
                                                 AI_RANGE_RACE_ECONOMY | AI_RANGE_RACE_LAUNCHERS;

/* the range of the values the team builds with, and the longest ranges it has seen of its enemies (0 = none seen) */
struct AiRangeRace {
    int32_t launcher{0};
    int32_t turret{0};
    int32_t anti_air{0};
    int32_t enemy_tower{0};
    int32_t enemy_siege{0};
    int32_t enemy_bomber{0};
};

/* The squares that are missing to be ahead, 0 when the race is won or there is no one to race. Launchers have to
 * outrange the towers by 2, turrets the towers and siege units by 2, anti-air turrets the bombers by 4.
 */
[[nodiscard]] int32_t AiRangeRace_GetLauncherGap(const AiRangeRace& race);
[[nodiscard]] int32_t AiRangeRace_GetTurretGap(const AiRangeRace& race);
[[nodiscard]] int32_t AiRangeRace_GetAirGap(const AiRangeRace& race);

/* a race that is one of the \p parts is not won */
[[nodiscard]] bool AiRangeRace_IsOn(int32_t parts, const AiRangeRace& race);

/* The unit type whose range gets the next gold, INVALID_ID for none: the one with the largest gap, launchers before
 * turrets before anti-air when they are equal.
 */
[[nodiscard]] ResourceID AiRangeRace_GetUpgrade(int32_t parts, const AiRangeRace& race);

/* The race may pay \p cost: with half of the gold it has to stay behind the gold for everything else.
 * \p race_gold went into the ranges of the race so far, \p all_gold into all upgrades, \p gold is left.
 */
[[nodiscard]] bool AiRangeRace_CanSpend(int32_t parts, int64_t race_gold, int64_t all_gold, int64_t gold,
                                        int64_t cost);

/* percent on the weight of missile launchers where the AI picks among units */
[[nodiscard]] int32_t AiRangeRace_GetLauncherWeightPercent(int32_t parts, const AiRangeRace& race);

/* the gold per turn to mine beyond the usual needs, and the mines from which refineries are urgent (\p usual without
 * a race)
 */
[[nodiscard]] int32_t AiRangeRace_GetGoldDemand(int32_t parts, const AiRangeRace& race, int32_t mines);
[[nodiscard]] int32_t AiRangeRace_GetRefineryMines(int32_t parts, const AiRangeRace& race, int32_t usual);

#endif /* AIRANGERACE_HPP */
