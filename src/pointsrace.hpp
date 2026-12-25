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

#ifndef POINTSRACE_HPP
#define POINTSRACE_HPP

#include <cstdint>
#include <vector>

/* The race for victory points: every working eco-sphere gives its team one point per turn. The rules are free of the
 * rest of the game, so they can be tested alone; aieconomy.cpp fills them in for the computer players.
 */

/* what a team does about it, a sum of these */
enum PointsRaceRule : int32_t {
    POINTSRACE_NONE = 0,
    /* build the eco-spheres that the points of the leader ask for, before the other growth */
    POINTSRACE_KEEP_PACE = 1,
    /* no new step of the tower chain while the team is behind */
    POINTSRACE_CHAIN_WAITS = 2,
    /* build the eco-spheres at up to x2 while the team is behind */
    POINTSRACE_FAST = 4,
    /* up to two of the eco-spheres go before the mines that wait for a constructor */
    POINTSRACE_FIRST = 8,
    /* expect the rivals to go on adding eco-spheres as fast as so far */
    POINTSRACE_GROWTH = 16,
    POINTSRACE_ALL = 31
};

struct PointsRaceTeam {
    int32_t points;
    /* the eco-spheres that work now */
    int32_t spheres;
};

/* the turns until a new eco-sphere gives its first point: the way of the constructor and the construction */
inline constexpr int32_t POINTSRACE_BUILD_TURNS = 10;

/* how many eco-spheres may go before the waiting mines at a time (POINTSRACE_FIRST) */
inline constexpr int32_t POINTSRACE_QUEUE = 2;

/* The turns that are left. \p limit is the last turn of the game, or with \p is_score the points that win it; the
 * team that gets there first sets the end then. Never below 0, and never above \p limit.
 */
[[nodiscard]] int32_t PointsRace_GetTurnsLeft(bool is_score, int32_t limit, int32_t turn, const PointsRaceTeam& own,
                                              const std::vector<PointsRaceTeam>& rivals);

/* The points of \p team in \p turns_left turns with the eco-spheres it has. With \p is_growing it also goes on adding
 * eco-spheres as fast as so far: with one more every n turns, s eco-spheres have given about s * s * n / 2 points.
 */
[[nodiscard]] int64_t PointsRace_GetFinalPoints(const PointsRaceTeam& team, int32_t turns_left, bool is_growing);

/* The number of eco-spheres \p own needs to have more points than every rival at the end when the rivals keep the
 * eco-spheres they have (or with \p is_growing add more), 0 when it is ahead already with the ones it has or when a new one would come too late.
 */
[[nodiscard]] int32_t PointsRace_GetNeed(const PointsRaceTeam& own, const std::vector<PointsRaceTeam>& rivals,
                                         int32_t turns_left, bool is_growing = false);

#endif /* POINTSRACE_HPP */
