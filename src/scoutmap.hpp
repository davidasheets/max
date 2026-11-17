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

#ifndef SCOUTMAP_HPP
#define SCOUTMAP_HPP

#include <cstdint>
#include <vector>

#include "point.hpp"

/* The last seen map of auto scouts (item 76) and the scoring of their destinations. This file knows nothing of the
 * game state: a map is a grid of the game turn in which each square was last in scan range of the team, filled by the
 * caller, and the functions rank destinations from it. See taskautoscout.hpp for how the game fills the map.
 */

/* the area a scout has claimed with its destination: its scan circle at the destination */
struct ScoutClaim {
    Point center;
    int32_t radius;
};

/* a rectangle of squares, the corners inclusive */
struct ScoutArea {
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
};

struct ScoutCandidate {
    Point square;
    /* the summed weight of the squares in scan range around the square */
    int64_t gain;
    /* gain divided by (1 + distance / 10): nearby gains win */
    double score;
};

class ScoutMap {
    int32_t width;
    int32_t height;
    /* the turn each square was last seen in, 0 = never */
    std::vector<uint16_t> last_seen;

public:
    ScoutMap(int32_t width, int32_t height);

    [[nodiscard]] int32_t GetWidth() const { return width; }
    [[nodiscard]] int32_t GetHeight() const { return height; }

    /* every square counts as never seen */
    void Clear();

    [[nodiscard]] uint16_t GetLastSeen(int32_t x, int32_t y) const;

    /* \p turn 0 is stored as 1 (0 means never), turns beyond 65535 as 65535 */
    void MarkSeen(int32_t x, int32_t y, int32_t turn);

    /* how much a square is worth to look at in \p turn: never seen = turns played + 10, otherwise the turns since it
     * was seen, 0 when it was seen this turn
     */
    [[nodiscard]] static int64_t GetWeight(uint16_t last_seen, int32_t turn);

    /* the summed weight of the squares within \p radius of \p center that are inside the map and \p area; straight
     * sum, the reference of RankCandidates
     */
    [[nodiscard]] int64_t GetGain(Point center, int32_t radius, int32_t turn, const ScoutArea& area) const;

    /* The destinations on a grid of \p step squares (the first at step / 2 from the corner of the area) with a gain,
     * best first (ties: lower y, then lower x). Only squares inside \p area are destinations and count for the gain,
     * a scout with a work area looks at nothing else. A destination whose scan circle overlaps a claim by more than
     * half is left out, so is the square \p from. Row sums make a grid of 255x255 squares cheap.
     */
    [[nodiscard]] std::vector<ScoutCandidate> RankCandidates(Point from, int32_t radius, int32_t turn, int32_t step,
                                                             const std::vector<ScoutClaim>& claims,
                                                             const ScoutArea& area) const;

    /* the whole map as the area */
    [[nodiscard]] ScoutArea GetFullArea() const { return {0, 0, width - 1, height - 1}; }
};

/* the overlap of the two circles is more than half of the smaller one */
[[nodiscard]] bool ScoutMap_OverlapsMoreThanHalf(Point center1, int32_t radius1, Point center2, int32_t radius2);

#endif /* SCOUTMAP_HPP */
