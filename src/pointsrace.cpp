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

#include "pointsrace.hpp"

#include <algorithm>

int32_t PointsRace_GetTurnsLeft(bool is_score, int32_t limit, int32_t turn, const PointsRaceTeam& own,
                                const std::vector<PointsRaceTeam>& rivals) {
    if (!is_score) {
        return std::max(0, limit - turn);
    }

    int32_t result = std::max(0, limit);

    const auto look_at = [limit, &result](const PointsRaceTeam& team) {
        if (team.spheres > 0) {
            result = std::min(result, std::max(0, limit - team.points + team.spheres - 1) / team.spheres);
        }
    };

    look_at(own);
    std::for_each(rivals.begin(), rivals.end(), look_at);

    return result;
}

int64_t PointsRace_GetFinalPoints(const PointsRaceTeam& team, int32_t turns_left, bool is_growing) {
    /* a new eco-sphere every 10 turns at most: the first points say little about the speed */
    static constexpr int64_t FASTEST{10};

    const int64_t turns = turns_left;
    const int64_t spheres = team.spheres;
    int64_t result = team.points + spheres * turns;

    if (is_growing && spheres > 0) {
        const int64_t turns_each = std::max(FASTEST, 2 * static_cast<int64_t>(team.points) / (spheres * spheres));

        result += turns * turns / (2 * turns_each);
    }

    return result;
}

int32_t PointsRace_GetNeed(const PointsRaceTeam& own, const std::vector<PointsRaceTeam>& rivals, int32_t turns_left,
                           bool is_growing) {
    const int32_t turns = turns_left - POINTSRACE_BUILD_TURNS;

    if (turns <= 0) {
        return 0;
    }

    int64_t goal{-1};

    for (const PointsRaceTeam& rival : rivals) {
        if (rival.spheres > 0 || rival.points > 0) {
            goal = std::max(goal, PointsRace_GetFinalPoints(rival, turns_left, is_growing));
        }
    }

    const int64_t gap = goal - PointsRace_GetFinalPoints(own, turns_left, false);

    /* one more than the gap is worth: at the same points nobody has won */
    return goal < 0 || gap < 0 ? 0 : own.spheres + static_cast<int32_t>(gap / turns) + 1;
}
