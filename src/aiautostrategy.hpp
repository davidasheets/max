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


#ifndef AIAUTOSTRATEGY_HPP
#define AIAUTOSTRATEGY_HPP

#include <cstdint>
#include <vector>

/* Item 193: the strategy an "Auto" computer team picks depends on the shape of the map. The map is one of three kinds,
 * by the share of all land squares (land and coast) in its largest connected land region:
 *  - continent: one land mass holds at least 65% of the land,
 *  - islands: the largest land mass holds at most 45% of the land,
 *  - mixed: in between.
 * Each kind has its own weights for the random choice among the five or six strategies that did best on that kind of map
 * in a strategy-by-map test of 336 games (docs/plans/ai-auto-strategy-193.md); the others get weight 0.
 */
enum AiMapKind : uint8_t {
    AI_MAP_KIND_CONTINENT,
    AI_MAP_KIND_MIXED,
    AI_MAP_KIND_ISLANDS,
};

struct AiMapShape {
    int32_t land_squares{0};
    int32_t largest_region{0};
    int32_t regions{0}; /* land regions of 200 squares or more */
};

/* passable[x + y * width] is true for land and coast squares; regions are 8-connected */
AiMapShape AiAutoStrategy_MeasureMap(const std::vector<bool>& passable, int32_t width, int32_t height);

AiMapKind AiAutoStrategy_GetMapKind(const AiMapShape& shape);

const char* AiAutoStrategy_GetMapKindName(AiMapKind kind);

/* the weight of strategy (an AI_STRATEGY_* value) on that kind of map; map_allows is false when the map rules the
 * strategy out (no map score for it), and the weight is then 0
 */
uint16_t AiAutoStrategy_GetWeight(AiMapKind kind, int32_t strategy, bool map_allows);

/* the weight of the Creeper (item 320), about two teams in seven while no other team plays it: only in elimination
 * games, and on a continent only when the map has at least 128x128 squares; map_squares is width x height
 */
uint16_t AiAutoStrategy_GetCreeperWeight(AiMapKind kind, int32_t map_squares, int32_t victory_type);

/* two rules for what Auto picks (item 363, Test Plan 36), a sum of these (test switch "auto_picks") */
enum AiAutoPicks : int32_t {
    AI_AUTO_PICKS_NONE = 0,
    /* Apex only rarely in elimination games on continents of at least 128x128 squares */
    AI_AUTO_PICKS_LESS_APEX = 1,
    /* the Creeper in long games with a turn limit too */
    AI_AUTO_PICKS_CREEPER_FOR_POINTS = 2,
    AI_AUTO_PICKS_ALL = 3,
};

/* the weight of Apex with AI_AUTO_PICKS_LESS_APEX, \p weight is the one of AiAutoStrategy_GetWeight() */
uint16_t AiAutoStrategy_GetApexWeight(uint16_t weight, AiMapKind kind, int32_t map_squares, int32_t victory_type);

/* the weight of the Creeper in games for points with AI_AUTO_PICKS_CREEPER_FOR_POINTS: 0 under 200 turns
 * (\p victory_limit), with a score limit, on continents under 128x128 and in elimination games
 * (AiAutoStrategy_GetCreeperWeight())
 */
uint16_t AiAutoStrategy_GetCreeperPointsWeight(AiMapKind kind, int32_t map_squares, int32_t victory_type,
                                               int32_t victory_limit);

struct AiAutoStrategyContext {
    int32_t raw_resource{1};  /* 0 poor, 1 standard, 2 rich */
    int32_t start_gold{150};  /* 150 normal, 250 too much */
    int32_t victory_type{0};  /* VICTORY_TYPE_DURATION / SCORE / ELIMINATION */
};

/* Item 295: map-kind weights refined by resource richness (from Plan 8, docs/plans/ai-auto-strategy-193.md),
 * starting credits, and victory type.
 */
uint16_t AiAutoStrategy_GetWeightForGame(AiMapKind kind, int32_t strategy, bool map_allows,
                                         const AiAutoStrategyContext& ctx);

#endif /* AIAUTOSTRATEGY_HPP */
