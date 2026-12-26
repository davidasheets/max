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


#include "aiautostrategy.hpp"

#include <algorithm>

#include "enums.hpp"

AiMapShape AiAutoStrategy_MeasureMap(const std::vector<bool>& passable, int32_t width, int32_t height) {
    AiMapShape shape;

    if (width <= 0 || height <= 0 || passable.size() < static_cast<size_t>(width * height)) {
        return shape;
    }

    std::vector<bool> seen(static_cast<size_t>(width * height), false);
    std::vector<int32_t> queue;

    for (int32_t start = 0; start < width * height; ++start) {
        if (seen[start] || !passable[start]) {
            continue;
        }

        int32_t size = 0;

        queue.clear();
        queue.push_back(start);
        seen[start] = true;

        while (!queue.empty()) {
            const int32_t index = queue.back();
            const int32_t x = index % width;
            const int32_t y = index / width;

            queue.pop_back();
            ++size;

            for (int32_t dy = -1; dy <= 1; ++dy) {
                for (int32_t dx = -1; dx <= 1; ++dx) {
                    const int32_t nx = x + dx;
                    const int32_t ny = y + dy;

                    if (nx >= 0 && nx < width && ny >= 0 && ny < height) {
                        const int32_t next = nx + ny * width;

                        if (!seen[next] && passable[next]) {
                            seen[next] = true;
                            queue.push_back(next);
                        }
                    }
                }
            }
        }

        shape.land_squares += size;

        if (size > shape.largest_region) {
            shape.largest_region = size;
        }

        if (size >= 200) {
            ++shape.regions;
        }
    }

    return shape;
}

AiMapKind AiAutoStrategy_GetMapKind(const AiMapShape& shape) {
    if (shape.land_squares <= 0) {
        return AI_MAP_KIND_ISLANDS;
    }

    /* largest / land >= 0.65 and <= 0.45, in whole numbers */
    if (shape.largest_region * 100 >= shape.land_squares * 65) {
        return AI_MAP_KIND_CONTINENT;
    }

    if (shape.largest_region * 100 <= shape.land_squares * 45) {
        return AI_MAP_KIND_ISLANDS;
    }

    return AI_MAP_KIND_MIXED;
}

const char* AiAutoStrategy_GetMapKindName(AiMapKind kind) {
    switch (kind) {
        case AI_MAP_KIND_CONTINENT:
            return "continent";
        case AI_MAP_KIND_MIXED:
            return "mixed";
        default:
            return "islands";
    }
}

uint16_t AiAutoStrategy_GetWeight(AiMapKind kind, int32_t strategy, bool map_allows) {
    if (!map_allows || strategy <= AI_STRATEGY_RANDOM || strategy >= AI_STRATEGY_MAX ||
        strategy == AI_STRATEGY_EVOLVED_RANDOM) {
        return 0;
    }

    /* points share + asset share of 4-team games at 150 turns, 2.0 is an average team (ai-auto-strategy-193.md):
     * continent: combined arms 2.49, fast attack 2.43, missiles 2.34, vanguard 2.24, sovereign 2.22, apex 2.13;
     * islands: vanguard 2.71, combined arms 2.31, air 2.16, apex 2.15, fortress 2.13;
     * mixed (few maps): the average of both
     * test plan 8 (AI version 32): Sovereign dropped (below an average Auto team on every kind of map and resource
     * setting), combined arms dropped on islands (0.65-0.73 points share)
     */
    switch (kind) {
        case AI_MAP_KIND_CONTINENT: {
            switch (strategy) {
                case AI_STRATEGY_COMBINED_ARMS:
                    return 10;
                case AI_STRATEGY_FAST_ATTACK:
                    return 9;
                case AI_STRATEGY_MISSILES:
                    return 8;
                case AI_STRATEGY_VANGUARD:
                    return 6;
                case AI_STRATEGY_APEX:
                    return 5;
                default:
                    break;
            }
        } break;

        case AI_MAP_KIND_MIXED: {
            switch (strategy) {
                case AI_STRATEGY_COMBINED_ARMS:
                    return 8;
                case AI_STRATEGY_VANGUARD:
                    return 7;
                case AI_STRATEGY_APEX:
                    return 6;
                case AI_STRATEGY_FAST_ATTACK:
                    return 5;
                case AI_STRATEGY_MISSILES:
                    return 4;
                default:
                    break;
            }
        } break;

        case AI_MAP_KIND_ISLANDS: {
            switch (strategy) {
                case AI_STRATEGY_VANGUARD:
                    return 10;
                case AI_STRATEGY_AIR:
                case AI_STRATEGY_APEX:
                    return 5;
                case AI_STRATEGY_FORTRESS:
                    return 4;
                default:
                    break;
            }
        } break;
    }

    /* the other strategies did clearly worse on that kind of map (a player can still choose them) */
    return 0;
}

/* a map of this many squares is large */
static constexpr int32_t AiAutoStrategy_LargeMap{128 * 128};

uint16_t AiAutoStrategy_GetApexWeight(uint16_t weight, AiMapKind kind, int32_t map_squares, int32_t victory_type) {
    /* Test Plan 35, elimination on continents of 144x144: Apex ends with 0.64 of the assets of an average team (0.47 with
     * rich resources), every other strategy of Auto with 0.90 or more
     */
    if (victory_type == VICTORY_TYPE_ELIMINATION && kind == AI_MAP_KIND_CONTINENT &&
        map_squares >= AiAutoStrategy_LargeMap) {
        return std::min<uint16_t>(weight, 1);
    }

    return weight;
}

uint16_t AiAutoStrategy_GetCreeperWeight(AiMapKind kind, int32_t map_squares, int32_t victory_type) {
    /* one Creeper against three Auto teams, assets with 1.00 as an average team (docs/plans/ai-range.md): elimination
     * on continents of 144x144 1.39, of 112x112 0.91 with fewer survivors, on islands 1.28, on mixed maps 1.20; in
     * games for points only 0.42 of an even share of the points
     */
    if (victory_type != VICTORY_TYPE_ELIMINATION) {
        return 0;
    }

    switch (kind) {
        case AI_MAP_KIND_CONTINENT:
            return map_squares >= AiAutoStrategy_LargeMap ? 15 : 0;
        case AI_MAP_KIND_MIXED:
            return 12;
        default:
            return 10;
    }
}

uint16_t AiAutoStrategy_GetCreeperPointsWeight(AiMapKind kind, int32_t map_squares, int32_t victory_type,
                                               int32_t victory_limit) {
    /* one Creeper against three Auto teams (docs/plans/ai-points-race.md): 1.13 of an even share of the points in 200
     * turns, 0.98 in 150, 0.6 in 100; with a score limit 1.05 at 400, 0.98 at 200. On small continents it is no better
     * than Auto and dies more often.
     */
    const bool is_long = (victory_type == VICTORY_TYPE_DURATION && victory_limit >= 200) ||
                         (victory_type == VICTORY_TYPE_SCORE && victory_limit >= 400);

    if (!is_long) {
        return 0;
    }

    if (kind == AI_MAP_KIND_CONTINENT) {
        return map_squares >= AiAutoStrategy_LargeMap ? 10 : 0;
    }

    return 7;
}

static int32_t AiAutoStrategy_ContinentWeight(int32_t raw, int32_t strategy) {
    switch (raw) {
        case 0: /* poor */
            switch (strategy) {
                case AI_STRATEGY_FAST_ATTACK: return 13;
                case AI_STRATEGY_VANGUARD: return 10;
                case AI_STRATEGY_APEX: return 10;
                case AI_STRATEGY_AIR: return 7;
                case AI_STRATEGY_MISSILES: return 5;
                case AI_STRATEGY_COMBINED_ARMS: return 3;
                default: return 0;
            }
        case 1: /* standard */
            switch (strategy) {
                case AI_STRATEGY_COMBINED_ARMS: return 10;
                case AI_STRATEGY_VANGUARD: return 9;
                case AI_STRATEGY_MISSILES: return 8;
                case AI_STRATEGY_FAST_ATTACK: return 7;
                case AI_STRATEGY_APEX: return 6;
                default: return 0;
            }
        default: /* rich */
            switch (strategy) {
                case AI_STRATEGY_MISSILES: return 14;
                case AI_STRATEGY_FAST_ATTACK: return 11;
                case AI_STRATEGY_COMBINED_ARMS: return 7;
                case AI_STRATEGY_AIR: return 6;
                case AI_STRATEGY_VANGUARD: return 5;
                case AI_STRATEGY_APEX: return 4;
                default: return 0;
            }
    }
}

static int32_t AiAutoStrategy_IslandsWeight(int32_t raw, int32_t strategy) {
    switch (raw) {
        case 0: /* poor */
            switch (strategy) {
                case AI_STRATEGY_FORTRESS: return 14;
                case AI_STRATEGY_VANGUARD: return 9;
                case AI_STRATEGY_APEX: return 9;
                case AI_STRATEGY_AIR: return 7;
                default: return 0;
            }
        case 1: /* standard */
            switch (strategy) {
                case AI_STRATEGY_FORTRESS: return 10;
                case AI_STRATEGY_VANGUARD: return 9;
                case AI_STRATEGY_APEX: return 9;
                case AI_STRATEGY_AIR: return 6;
                default: return 0;
            }
        default: /* rich */
            switch (strategy) {
                case AI_STRATEGY_VANGUARD: return 11;
                case AI_STRATEGY_APEX: return 11;
                case AI_STRATEGY_FORTRESS: return 10;
                case AI_STRATEGY_AIR: return 8;
                case AI_STRATEGY_MISSILES: return 5;
                default: return 0;
            }
    }
}

uint16_t AiAutoStrategy_GetWeightForGame(AiMapKind kind, int32_t strategy, bool map_allows,
                                         const AiAutoStrategyContext& ctx) {
    if (!map_allows || strategy <= AI_STRATEGY_RANDOM || strategy >= AI_STRATEGY_MAX ||
        strategy == AI_STRATEGY_EVOLVED_RANDOM) {
        return 0;
    }

    const int32_t raw = std::clamp(ctx.raw_resource, 0, 2);
    int32_t w = 0;

    switch (kind) {
        case AI_MAP_KIND_CONTINENT:
            w = AiAutoStrategy_ContinentWeight(raw, strategy);
            break;
        case AI_MAP_KIND_ISLANDS:
            w = AiAutoStrategy_IslandsWeight(raw, strategy);
            break;
        case AI_MAP_KIND_MIXED:
            w = (AiAutoStrategy_ContinentWeight(raw, strategy) + AiAutoStrategy_IslandsWeight(raw, strategy)) / 2;
            break;
    }

    if (w == 0) {
        return 0;
    }

    if (ctx.start_gold >= 225 &&
        (strategy == AI_STRATEGY_MISSILES || strategy == AI_STRATEGY_AIR || strategy == AI_STRATEGY_COMBINED_ARMS)) {
        w += 2;
    }

    if (ctx.victory_type == VICTORY_TYPE_ELIMINATION) {
        if (strategy == AI_STRATEGY_FORTRESS || strategy == AI_STRATEGY_APEX) {
            w = std::max(1, w / 2);
        } else if (strategy == AI_STRATEGY_COMBINED_ARMS || strategy == AI_STRATEGY_MISSILES ||
                   strategy == AI_STRATEGY_FAST_ATTACK) {
            w += 3;
        }
    }

    return static_cast<uint16_t>(w);
}
