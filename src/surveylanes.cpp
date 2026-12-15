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

#include "surveylanes.hpp"

#include <algorithm>
#include <cstdlib>

SurveyLaneMap::SurveyLaneMap(int32_t width, int32_t height)
    : width(std::max(0, width)), height(std::max(0, height)), flags(static_cast<size_t>(this->width * this->height)) {}

uint8_t SurveyLaneMap::Get(int32_t x, int32_t y) const {
    return Contains(x, y) ? flags[static_cast<size_t>(y * width + x)] : 0;
}

void SurveyLaneMap::Add(int32_t x, int32_t y, uint8_t added) {
    if (Contains(x, y)) {
        flags[static_cast<size_t>(y * width + x)] |= added;
    }
}

bool SurveyLaneMap::IsDrivable(int32_t x, int32_t y) const {
    const uint8_t value = Get(x, y);

    return (value & PASSABLE) && !(value & (CLAIMED | FORBIDDEN));
}

bool SurveyLaneMap::IsNew(int32_t x, int32_t y) const {
    return Contains(x, y) && !(Get(x, y) & (SURVEYED | CLAIMED | FORBIDDEN));
}

namespace {

/* east, south, west, north, then the diagonals */
constexpr Point SurveyLanes_Steps[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1}, {-1, -1}, {1, -1}};

constexpr int32_t SurveyLanes_Scale = 256;

/* what turning into a new lane costs, in squares driven: it keeps a short lane next to the surveyor, whose first square
 * reveals 9 squares instead of the 3 of the others, from beating a long lane
 */
constexpr int32_t SurveyLanes_TurnCost = 4;

struct Candidate {
    SurveyLane lane;
    int32_t score{0};
    int32_t direction{0};
};

int32_t SurveyLanes_BaseDistance(Point square, Point anchor) {
    return std::max(std::abs(square.x - anchor.x), std::abs(square.y - anchor.y));
}

/* the square is within the ring the options allow (item 258) */
bool SurveyLanes_InRing(Point square, const SurveyLaneOptions& options) {
    return !options.use_base_anchor || options.max_base_distance < 0 ||
           SurveyLanes_BaseDistance(square, options.base_anchor) <= options.max_base_distance;
}

/* the new squares that a straight lane square \p position leaves beside the band in a strip of 1 or 2 squares in the
 * direction \p side (item 258)
 */
int32_t SurveyLanes_GapAt(const SurveyLaneMap& map, Point position, Point side) {
    const Point first(position.x + 2 * side.x, position.y + 2 * side.y);
    const Point second(position.x + 3 * side.x, position.y + 3 * side.y);
    const Point third(position.x + 4 * side.x, position.y + 4 * side.y);

    if (!map.IsNew(first.x, first.y)) {
        return 0;
    }

    if (!map.IsNew(second.x, second.y)) {
        return 1;
    }

    return map.IsNew(third.x, third.y) ? 0 : 2;
}

/* the lane that starts on \p start and runs in the direction of \p step as far as the squares allow; \p stamps marks
 * the squares of the band that are counted already (a square is counted once per lane)
 */
bool SurveyLanes_Walk(const SurveyLaneMap& map, Point start, Point step, const SurveyLaneOptions& options,
                      std::vector<uint32_t>& stamps, uint32_t stamp, SurveyLane& lane) {
    const int32_t max_length = options.max_length;
    const bool straight = (step.x != 0) != (step.y != 0);
    int32_t length = 0;
    int32_t new_squares = 0;
    int32_t gap_squares = 0;
    int32_t best_length = 0;
    int32_t best_new = 0;
    int32_t best_gaps = 0;
    Point position = start;

    while (length < max_length && map.IsDrivable(position.x, position.y) && SurveyLanes_InRing(position, options)) {
        int32_t gained = 0;

        for (int32_t y = position.y - 1; y <= position.y + 1; ++y) {
            for (int32_t x = position.x - 1; x <= position.x + 1; ++x) {
                if (map.IsNew(x, y)) {
                    uint32_t& mark = stamps[static_cast<size_t>(y * map.GetWidth() + x)];

                    if (mark != stamp) {
                        mark = stamp;
                        ++gained;
                    }
                }
            }
        }

        ++length;
        new_squares += gained;

        if (options.avoid_gaps && straight) {
            gap_squares += SurveyLanes_GapAt(map, position, Point(-step.y, step.x)) +
                           SurveyLanes_GapAt(map, position, Point(step.y, -step.x));
        }

        /* the lane ends on the last square that revealed something */
        if (gained > 0) {
            best_length = length;
            best_new = new_squares;
            best_gaps = gap_squares;
        }

        position += step;
    }

    if (best_length == 0) {
        return false;
    }

    lane.start = start;
    lane.step = step;
    lane.end = Point(start.x + step.x * (best_length - 1), start.y + step.y * (best_length - 1));
    lane.length = best_length;
    lane.new_squares = best_new;
    lane.gap_squares = best_gaps;

    return true;
}

/* the new squares of the lane that count for its score: the gaps it leaves count against it (item 258) */
int32_t SurveyLanes_GetValue(const SurveyLane& lane) { return std::max(1, lane.new_squares - 2 * lane.gap_squares); }

/* the base distance of the middle of the lane */
int32_t SurveyLanes_MiddleBaseDistance(const SurveyLane& lane, Point anchor) {
    return SurveyLanes_BaseDistance(Point((lane.start.x + lane.end.x) / 2, (lane.start.y + lane.end.y) / 2), anchor);
}

}  // namespace

int32_t SurveyLanes_GetFrontier(const SurveyLaneMap& map, Point anchor) {
    int32_t frontier = -1;

    for (int32_t y = 0; y < map.GetHeight(); ++y) {
        for (int32_t x = 0; x < map.GetWidth(); ++x) {
            if (!map.IsNew(x, y)) {
                continue;
            }

            const int32_t distance = SurveyLanes_BaseDistance(Point(x, y), anchor);

            if (frontier >= 0 && distance >= frontier) {
                continue;
            }

            bool reachable = false;

            for (int32_t dy = -1; dy <= 1 && !reachable; ++dy) {
                for (int32_t dx = -1; dx <= 1 && !reachable; ++dx) {
                    reachable = map.IsDrivable(x + dx, y + dy);
                }
            }

            if (reachable) {
                frontier = distance;
            }
        }
    }

    return frontier;
}

std::optional<SurveyLane> SurveyLanes_Plan(const SurveyLaneMap& map, Point from, const SurveyLaneOptions& options) {
    const int32_t directions = options.diagonals ? 8 : 4;
    const int32_t x_min = std::max(0, from.x - options.search_radius);
    const int32_t x_max = std::min(map.GetWidth() - 1, from.x + options.search_radius);
    const int32_t y_min = std::max(0, from.y - options.search_radius);
    const int32_t y_max = std::min(map.GetHeight() - 1, from.y + options.search_radius);

    std::vector<uint32_t> stamps(static_cast<size_t>(map.GetWidth() * map.GetHeight()), 0);
    uint32_t stamp = 0;
    std::optional<Candidate> best;

    for (int32_t y = y_min; y <= y_max; ++y) {
        for (int32_t x = x_min; x <= x_max; ++x) {
            if (!map.IsDrivable(x, y) || !SurveyLanes_InRing(Point(x, y), options)) {
                continue;
            }

            /* a lane starts where the band of its first square has something new */
            bool has_new = false;

            for (int32_t dy = -1; dy <= 1 && !has_new; ++dy) {
                for (int32_t dx = -1; dx <= 1 && !has_new; ++dx) {
                    has_new = map.IsNew(x + dx, y + dy);
                }
            }

            if (!has_new) {
                continue;
            }

            const int32_t approach = std::max(std::abs(x - from.x), std::abs(y - from.y));

            for (int32_t direction = 0; direction < directions; ++direction) {
                Candidate candidate;

                ++stamp;

                if (!SurveyLanes_Walk(map, Point(x, y), SurveyLanes_Steps[direction], options, stamps, stamp,
                                      candidate.lane) ||
                    candidate.lane.length < options.min_length ||
                    candidate.lane.new_squares < options.min_new_squares) {
                    continue;
                }

                candidate.lane.approach = approach;
                candidate.direction = direction;

                int32_t base_penalty = 0;

                if (options.use_base_anchor) {
                    const int32_t base_dist = SurveyLanes_MiddleBaseDistance(candidate.lane, options.base_anchor);

                    /* item 258: the ring limit keeps the lanes near the base, the penalty only orders them */
                    base_penalty = options.max_base_distance >= 0 ? base_dist : base_dist / 2;
                }

                const int32_t value =
                    options.avoid_gaps ? SurveyLanes_GetValue(candidate.lane) : candidate.lane.new_squares;

                candidate.score = value * SurveyLanes_Scale /
                                  (approach + candidate.lane.length + SurveyLanes_TurnCost + base_penalty);

                /* better score, then the nearer start, then more new squares; the scan order breaks the rest */
                const bool is_better =
                    !best || candidate.score > best->score ||
                    (candidate.score == best->score &&
                     (approach < best->lane.approach ||
                      (approach == best->lane.approach && candidate.lane.new_squares > best->lane.new_squares)));

                if (is_better) {
                    best = candidate;
                }
            }
        }
    }

    if (!best) {
        return std::nullopt;
    }

    return best->lane;
}

std::optional<SurveyLane> SurveyLanes_PlanNext(const SurveyLaneMap& map, Point from, const SurveyLane& previous,
                                               const SurveyLaneOptions& options) {
    const Point step = previous.step;

    if ((step.x != 0) != (step.y != 0)) {
        std::vector<uint32_t> stamps(static_cast<size_t>(map.GetWidth() * map.GetHeight()), 0);
        uint32_t stamp = 0;
        std::optional<SurveyLane> best;

        for (const Point side : {Point(-step.y, step.x), Point(step.y, -step.x)}) {
            const Point start(previous.end.x + 3 * side.x, previous.end.y + 3 * side.y);
            SurveyLane lane;

            ++stamp;

            if (SurveyLanes_Walk(map, start, Point(-step.x, -step.y), options, stamps, stamp, lane) &&
                lane.length >= options.min_length && lane.new_squares >= options.min_new_squares &&
                lane.new_squares >= 2 * lane.length) {
                lane.approach = std::max(std::abs(start.x - from.x), std::abs(start.y - from.y));

                bool prefer = !best;

                if (!prefer && options.use_base_anchor) {
                    const int32_t cur_dist = SurveyLanes_MiddleBaseDistance(lane, options.base_anchor);
                    const int32_t best_dist = SurveyLanes_MiddleBaseDistance(*best, options.base_anchor);

                    prefer = (cur_dist != best_dist) ? (cur_dist < best_dist) : (lane.new_squares > best->new_squares);

                } else if (!prefer) {
                    prefer = lane.new_squares > best->new_squares;
                }

                if (prefer) {
                    best = lane;
                }
            }
        }

        if (best) {
            return best;
        }
    }

    return SurveyLanes_Plan(map, from, options);
}

std::vector<Point> SurveyLanes_GetLaneSquares(Point start, Point end) {
    const Point step(std::clamp<int32_t>(end.x - start.x, -1, 1), std::clamp<int32_t>(end.y - start.y, -1, 1));
    const int32_t count = std::max(std::abs(end.x - start.x), std::abs(end.y - start.y)) + 1;
    std::vector<Point> squares;

    squares.reserve(static_cast<size_t>(count));

    for (int32_t index = 0; index < count; ++index) {
        squares.emplace_back(start.x + step.x * index, start.y + step.y * index);
    }

    return squares;
}

std::vector<Point> SurveyLanes_GetBand(Point start, Point end) {
    std::vector<Point> band;

    for (const Point& square : SurveyLanes_GetLaneSquares(start, end)) {
        for (int32_t y = square.y - 1; y <= square.y + 1; ++y) {
            for (int32_t x = square.x - 1; x <= square.x + 1; ++x) {
                const Point point(x, y);

                if (std::find(band.begin(), band.end(), point) == band.end()) {
                    band.push_back(point);
                }
            }
        }
    }

    return band;
}
