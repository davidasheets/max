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

#include "openingrules.hpp"

#include <algorithm>

/* one square of way weighs as much as this much priority, half the step between two kinds of buildings or less */
static constexpr int32_t Opening_PointsPerSquare{100};

/* mines first: until the team has this many, but no longer than until this turn */
static constexpr int32_t Opening_FirstMines{3};
static constexpr int32_t Opening_FirstMinesEnd{45};

/* good mines: until this turn a mine needs this yield */
static constexpr int32_t Opening_GoodYield{6};
static constexpr int32_t Opening_GoodYieldEnd{80};

/* good mines: until this turn one mine more per this many turns */
static constexpr int32_t Opening_MinePace{5};
static constexpr int32_t Opening_MinePaceEnd{120};

/* close sites: the points a site loses per square, a mine yields up to 16 of each resource */
static constexpr int32_t Opening_PointsPerSiteSquare{3};

/* cover first */
static constexpr int32_t Opening_CoverEnd{100};
static constexpr int32_t Opening_CoverUnits{6};
static constexpr int32_t Opening_CoverPace{4};
static constexpr int32_t Opening_AlarmTurns{12};

/* first cover */
static constexpr int32_t Opening_FirstCoverEnd{40};
static constexpr int32_t Opening_FirstGunTurrets{2};

/* fast mines: until the team has this many, the one of the start included */
static constexpr int32_t Opening_FastMines{4};

/* shelter: this far behind the turret, and no farther from it than this */
static constexpr int32_t Opening_ShelterDepth{2};
static constexpr int32_t Opening_ShelterRange{4};

static constexpr int32_t Opening_BuilderTurns{5};
static constexpr int32_t Opening_BuilderTurnsAlarm{15};

int32_t Opening_GetJobScore(int32_t priority, int32_t squares) { return priority + squares * Opening_PointsPerSquare; }

bool Opening_IsMinesFirst(int32_t rules, int32_t turn, int32_t mines, bool needs_cover) {
    return (rules & OPENING_MINES_FIRST) && !needs_cover && turn < Opening_FirstMinesEnd && mines < Opening_FirstMines;
}

bool Opening_IsDelayed(ResourceID unit_type, int32_t light_plants) {
    switch (unit_type) {
        case LIGHTPLT:
            return light_plants > 0;

        case LANDPLT:
        case AIRPLT:
        case SHIPYARD:
        case TRAINHAL:
        case RESEARCH:
        case HABITAT:
        case DEPOT:
        case GREENHSE:
            return true;

        default:
            return false;
    }
}

int32_t Opening_GetLeastYield(int32_t rules, int32_t turn) {
    return (rules & OPENING_GOOD_MINES) && turn < Opening_GoodYieldEnd ? Opening_GoodYield : OPENING_LEAST_YIELD;
}

int32_t Opening_GetMineGoal(int32_t rules, int32_t turn, bool needs_cover) {
    return (rules & OPENING_GOOD_MINES) && !needs_cover && turn < Opening_MinePaceEnd ? 1 + turn / Opening_MinePace : 0;
}

int32_t Opening_GetSitePenalty(int32_t rules, int32_t squares) {
    return (rules & OPENING_CLOSE_SITES) ? squares * Opening_PointsPerSiteSquare : 0;
}

int32_t Opening_GetBuilderTurns(int32_t rules, int32_t normal, bool needs_cover) {
    if (normal <= 0) {
        return normal;
    }

    if (needs_cover) {
        return std::max(normal, Opening_BuilderTurnsAlarm);
    }

    return (rules & OPENING_MORE_BUILDERS) ? std::min(normal, Opening_BuilderTurns) : normal;
}

bool Opening_IsAlarm(int32_t turn, int32_t alarm_turn) { return turn - alarm_turn <= Opening_AlarmTurns; }

bool Opening_NeedsCover(int32_t rules, int32_t turn, int32_t alarm_turn, int32_t enemies, int32_t armed) {
    if (!(rules & OPENING_COVER_FIRST) || turn > Opening_CoverEnd) {
        return false;
    }

    const bool is_alarm = Opening_IsAlarm(turn, alarm_turn);

    return (is_alarm && armed < std::max(Opening_CoverUnits, enemies * 2)) || armed < turn / Opening_CoverPace;
}

int32_t Opening_GetFirstCoverRate(int32_t rules, int32_t turn, ResourceID unit_type, int32_t owned) {
    if (!(rules & OPENING_FIRST_COVER) || turn > Opening_FirstCoverEnd) {
        return 0;
    }

    switch (unit_type) {
        case GUNTURRT:
            return owned < Opening_FirstGunTurrets ? 4 : 0;

        case ANTIMSSL:
        case RADAR:
            return owned < 1 ? 2 : 0;

        default:
            return 0;
    }
}

bool Opening_IsFastMine(int32_t rules, int32_t turn, int32_t mines) {
    return (rules & OPENING_FAST_MINES) && turn < Opening_FirstMinesEnd && mines < Opening_FastMines;
}

Point Opening_GetShelter(Point turret, Point enemy) {
    const int32_t dx = turret.x - enemy.x;
    const int32_t dy = turret.y - enemy.y;
    const int32_t length = std::max({std::abs(dx), std::abs(dy), 1});
    /* rounded to the nearest square on both sides of 0 */
    const auto step = [length](int32_t delta) {
        return (delta * Opening_ShelterDepth * 2 + (delta < 0 ? -length : length)) / (length * 2);
    };

    return Point(turret.x + step(dx), turret.y + step(dy));
}

bool Opening_IsSheltered(Point builder, Point turret, Point enemy) {
    const auto squares = [](Point a, Point b) { return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)); };

    return squares(builder, turret) <= Opening_ShelterRange && squares(builder, enemy) >= squares(turret, enemy);
}

int32_t Opening_GetStartLoad(int32_t rules, ResourceID unit_type) {
    const bool is_full = (rules & OPENING_FULL_LOADS) != 0;

    return unit_type == CONSTRCT ? (is_full ? 60 : 40) : (is_full ? 40 : 25);
}
