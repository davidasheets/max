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

#ifndef OPENINGRULES_HPP
#define OPENINGRULES_HPP

#include <cstdint>

#include "point.hpp"
#include "resourcetable.hpp"

/* The rules of Builder's opening: many mines soon, close to the base, with builders that
 * waste no way, and turrets first as soon as an enemy shows up. This file knows nothing of the game state,
 * aiopening.hpp asks the game.
 */

/* what the test switch opening adds up */
enum OpeningRule : int32_t {
    /* a free builder weighs the way to a job against its priority */
    OPENING_NEAR_JOBS = 0x01,
    /* constructors build mines before anything that can wait */
    OPENING_MINES_FIRST = 0x02,
    /* turrets come first while enemies are close and the team has little to answer them */
    OPENING_COVER_FIRST = 0x04,
    /* early mines need a decent yield, and there is one more of them every few turns */
    OPENING_GOOD_MINES = 0x08,
    /* a mine site loses value with its distance to the base */
    OPENING_CLOSE_SITES = 0x10,
    /* one constructor more every 5 turns instead of every 10 */
    OPENING_MORE_BUILDERS = 0x20,
    /* the builders of the start come with full loads */
    OPENING_FULL_LOADS = 0x40,

    /* the rules below are on trial against early rushes (item 364) and off by default */

    /* the first two gun turrets at once and at x4, the first radar and missile turret at x2 */
    OPENING_FIRST_COVER = 0x80,
    /* mines first: a light vehicle plant that is only planned counts, a second one waits for the mines */
    OPENING_ONE_PLANT = 0x100,
    /* the first new mines at up to x4 */
    OPENING_FAST_MINES = 0x200,
    /* builders without a job stay behind a turret while enemies are near */
    OPENING_SHELTER = 0x400,

    OPENING_NONE = 0x00,
    /* the default of Builder and Creeper */
    OPENING_ALL = 0x7F,
};

/* an alarm that never happened */
constexpr int32_t OPENING_NEVER{-1000};

/* enemies this close to an own building raise the alarm */
constexpr int32_t OPENING_ALARM_RANGE{20};

/* the yield a mine needs that is built only to have a number of them, in the original game */
constexpr int32_t OPENING_LEAST_YIELD{3};

/* The job with the lowest score is the one a free builder takes. \p squares is the way to it. */
[[nodiscard]] int32_t Opening_GetJobScore(int32_t priority, int32_t squares);

/* Constructors are kept for mines until the team has the first few of them (\p mines, those under construction too). */
[[nodiscard]] bool Opening_IsMinesFirst(int32_t rules, int32_t turn, int32_t mines, bool needs_cover);

/* A building that waits while mines come first: other factories than the first light vehicle plant (\p light_plants
 * counts planned ones), and what helps only later. Power, stores and turrets never wait.
 */
[[nodiscard]] bool Opening_IsDelayed(ResourceID unit_type, int32_t light_plants);

/* the least yield of a mine that is built only to have a number of them */
[[nodiscard]] int32_t Opening_GetLeastYield(int32_t rules, int32_t turn);

/* the mines the team should have by this turn, 0 for no goal */
[[nodiscard]] int32_t Opening_GetMineGoal(int32_t rules, int32_t turn, bool needs_cover);

/* what a mine site \p squares away from the nearest own building loses of its value */
[[nodiscard]] int32_t Opening_GetSitePenalty(int32_t rules, int32_t squares);

/* A team keeps one constructor more per this many turns; \p normal without the rules, 0 is off and stays off. */
[[nodiscard]] int32_t Opening_GetBuilderTurns(int32_t rules, int32_t normal, bool needs_cover);

/* enemies were near the base in the last turns */
[[nodiscard]] bool Opening_IsAlarm(int32_t turn, int32_t alarm_turn);

/* The team is short of weapons: enemies were near the base lately (\p alarm_turn is the last turn, \p enemies are those
 * near it now) and it has few of its own, or fewer than an army that grows with the turns. \p armed counts armed units
 * and turrets.
 */
[[nodiscard]] bool Opening_NeedsCover(int32_t rules, int32_t turn, int32_t alarm_turn, int32_t enemies, int32_t armed);

/* The speed at which the first cover is built: 4 for the first gun turrets, 2 for the first missile turret and radar, 0
 * for everything else. \p owned counts the buildings of the type, those under construction too.
 */
[[nodiscard]] int32_t Opening_GetFirstCoverRate(int32_t rules, int32_t turn, ResourceID unit_type, int32_t owned);

/* One of the first new mines, built as fast as the constructor can pay. \p mines counts those under construction
 * too.
 */
[[nodiscard]] bool Opening_IsFastMine(int32_t rules, int32_t turn, int32_t mines);

/* the square behind the turret, seen from the enemy */
[[nodiscard]] Point Opening_GetShelter(Point turret, Point enemy);

/* The builder has the turret between itself and the enemy, or is as good as next to it on another side. */
[[nodiscard]] bool Opening_IsSheltered(Point builder, Point turret, Point enemy);

/* the material the builders of the start carry */
[[nodiscard]] int32_t Opening_GetStartLoad(int32_t rules, ResourceID unit_type);

#endif /* OPENINGRULES_HPP */
