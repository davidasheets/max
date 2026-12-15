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

#ifndef SURVEYLANES_HPP
#define SURVEYLANES_HPP

#include <cstdint>
#include <optional>
#include <vector>

#include "point.hpp"

/* Lanes for the auto surveyors of the human player (rule "surveyor_coverage", item 151). A surveyor reveals the 3 x 3
 * squares around it, so a straight drive of it reveals a band 3 squares wide. With the rule on an auto surveyor plans a
 * lane (a long straight run whose band has the most squares that the team has not surveyed yet), drives it, and
 * continues in the lane next to it (3 squares aside, like mowing a lawn) while that one is mostly unsurveyed.
 *
 * This file is the planning only, a pure function of a small map of flags: the game fills the map for the window
 * around the surveyor (taskautosurvey.cpp) and the tests fill it by hand. Coordinates are those of the map.
 */

/* the squares of a window of the map */
class SurveyLaneMap {
public:
    enum : uint8_t {
        /* the surveyor can drive on the square and reach it */
        PASSABLE = 1,
        /* the team has surveyed the square (or it cannot be surveyed: air) */
        SURVEYED = 2,
        /* the square is in the band of the lane of another surveyor: not driven on, and not counted as new */
        CLAIMED = 4,
        /* the surveyor may not drive on it (outside of its work area, in enemy fire) and it is not counted as new */
        FORBIDDEN = 8
    };

    SurveyLaneMap(int32_t width, int32_t height);

    [[nodiscard]] int32_t GetWidth() const { return width; }
    [[nodiscard]] int32_t GetHeight() const { return height; }
    [[nodiscard]] bool Contains(int32_t x, int32_t y) const { return x >= 0 && y >= 0 && x < width && y < height; }

    /* the flags of the square, 0 outside of the map */
    [[nodiscard]] uint8_t Get(int32_t x, int32_t y) const;
    void Add(int32_t x, int32_t y, uint8_t flags);
    void Add(Point square, uint8_t flags) { Add(square.x, square.y, flags); }

    /* a square of a lane: on the map, passable and neither claimed nor forbidden */
    [[nodiscard]] bool IsDrivable(int32_t x, int32_t y) const;

    /* a square that a drive would reveal now: on the map and not surveyed, claimed or forbidden */
    [[nodiscard]] bool IsNew(int32_t x, int32_t y) const;

private:
    int32_t width;
    int32_t height;
    std::vector<uint8_t> flags;
};

struct SurveyLane {
    /* the first and the last square of the drive, in a straight line with the step */
    Point start;
    Point end;
    Point step;
    /* squares of the lane (start and end included) */
    int32_t length{0};
    /* squares of the band that are new */
    int32_t new_squares{0};
    /* squares from the surveyor to the start (the larger of the two distances) */
    int32_t approach{0};
    /* new squares that the lane leaves in strips of 1 or 2 squares between its band and squares that are not new
     * (surveyed, claimed, forbidden or off the map): a later lane would have to come back for them (item 258)
     */
    int32_t gap_squares{0};
};

struct SurveyLaneOptions {
    /* the four straight directions, or the four diagonal ones as well */
    bool diagonals{false};
    /* the shortest lane, and the fewest new squares that a lane must reveal */
    int32_t min_length{4};
    int32_t min_new_squares{8};
    /* the longest lane and how far from the surveyor a lane may start */
    int32_t max_length{40};
    int32_t search_radius{12};
    /* item 175: when set, prefer lanes closer to the player's base so surveyors spiral outward from it */
    bool use_base_anchor{false};
    Point base_anchor{0, 0};
    /* item 258: with the base anchor, the lanes stay within this many squares of it (the larger of the two distances),
     * so that the surveyors work round the base ring after ring; -1 for no limit
     */
    int32_t max_base_distance{-1};
    /* item 258: a lane that leaves strips of 1 or 2 new squares beside its band counts these squares twice against
     * its new squares, so that the lanes lie close to the surveyed area and to each other without gaps
     */
    bool avoid_gaps{false};
};

/* item 258: the ring of the frontier, the least distance (the larger of the two) from \p anchor of a square that is new
 * and next to a passable square, that is a square a lane can reveal; -1 when there is none
 */
[[nodiscard]] int32_t SurveyLanes_GetFrontier(const SurveyLaneMap& map, Point anchor);

/* The best lane for a surveyor on \p from: the one with the most new squares per square driven (the way to its start
 * and the lane itself, and 4 squares for the turn into the lane), then the nearer start, then more new squares, then
 * the order of the directions (east, south, west, north, then the diagonals). The lane stops where the run ends (a
 * square that is not drivable, the edge of the map or the maximum length) and does not end on squares that reveal
 * nothing. std::nullopt when no lane has the length and the new squares the options ask for.
 */
[[nodiscard]] std::optional<SurveyLane> SurveyLanes_Plan(const SurveyLaneMap& map, Point from,
                                                         const SurveyLaneOptions& options = {});

/* The next lane of a surveyor that has just driven \p previous and stands at its end (item 151): the lane 3 squares
 * aside (on either side), driven back the way it came, as in mowing a lawn, when it is mostly unsurveyed (at least 2
 * new squares for every square of the lane, and the length and new squares the options ask for); the side with more new
 * squares wins. Else, and after a diagonal lane, the best lane of SurveyLanes_Plan().
 */
[[nodiscard]] std::optional<SurveyLane> SurveyLanes_PlanNext(const SurveyLaneMap& map, Point from,
                                                             const SurveyLane& previous,
                                                             const SurveyLaneOptions& options = {});

/* the squares of the lane from its start to its end (a straight or diagonal line) */
[[nodiscard]] std::vector<Point> SurveyLanes_GetLaneSquares(Point start, Point end);

/* the squares of the band of the lane: the 3 x 3 squares around the squares of the lane, each once */
[[nodiscard]] std::vector<Point> SurveyLanes_GetBand(Point start, Point end);

#endif /* SURVEYLANES_HPP */
