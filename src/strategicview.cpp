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

#include "strategicview.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>

static constexpr int32_t StrategicView_SquareSize{64};
/* the pictures of mobile units and turrets: X is the edge, # the color of the team */
static constexpr int32_t StrategicView_GlyphSize{9};

using StrategicGlyph = const char* const[StrategicView_GlyphSize];

static constexpr StrategicGlyph StrategicView_Turret = {"XXXXXXXXX", "X.......X", "X...#...X", "X...#...X", "X.#####.X",
                                                        "X...#...X", "X...#...X", "X.......X", "XXXXXXXXX"};
static constexpr StrategicGlyph StrategicView_Army = {"....X....", "...X#X...", "..X###X..", ".X#####X.", "X#######X",
                                                      ".X#####X.", "..X###X..", "...X#X...", "....X...."};
static constexpr StrategicGlyph StrategicView_Builder = {"..XXXXX..", ".X#####X.", "X##XXX##X",
                                                         "X#X...X#X", "X#X...X#X", "X#X...X#X",
                                                         "X##XXX##X", ".X#####X.", "..XXXXX.."};
static constexpr StrategicGlyph StrategicView_Air = {"....X....", "...X#X...", "...X#X...", "..X###X..", "..X###X..",
                                                     ".X##X##X.", ".X#X.X#X.", "X#X...X#X", "XXX...XXX"};
static constexpr StrategicGlyph StrategicView_Other = {".........", ".........", "..XXXXX..", "..X###X..", "..X###X..",
                                                       "..X###X..", "..XXXXX..", ".........", "........."};

/* digits of 3 x 5 pixels, a row in three bits */
static constexpr uint8_t StrategicView_Digits[10][5] = {{7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7},
                                                        {7, 1, 3, 1, 7}, {5, 5, 7, 1, 1}, {7, 4, 7, 1, 7},
                                                        {7, 4, 7, 5, 7}, {7, 1, 2, 2, 2}, {7, 5, 7, 5, 7},
                                                        {7, 5, 7, 1, 7}};
static constexpr int32_t StrategicView_DigitWidth{3};
static constexpr int32_t StrategicView_DigitHeight{5};

static bool StrategicView_IsMobile(StrategicKind kind) { return kind >= STRATEGIC_KIND_OTHER; }

static int32_t StrategicView_GetSize(const StrategicSymbol& symbol, int32_t tile_size) {
    return StrategicView_IsMobile(symbol.kind) ? StrategicView_GlyphSize : symbol.squares * tile_size;
}

static int32_t StrategicView_GetCountWidth(int32_t count) {
    return count > 1 ? static_cast<int32_t>(std::to_string(count).size()) * (StrategicView_DigitWidth + 1) + 1 : 0;
}

std::vector<StrategicSymbol> StrategicView_GetSymbols(std::vector<StrategicSymbol> units, int32_t tile_size) {
    std::vector<StrategicSymbol> result;

    if (tile_size >= STRATEGICVIEW_SINGLE_TILE_SIZE) {
        result = std::move(units);

    } else {
        /* symbols that would lie on each other: the first unit of a group decides who is close enough, in a fixed
         * order and by the place on the map, so that the groups stay when the map scrolls
         */
        const int32_t distance = StrategicView_GlyphSize * StrategicView_SquareSize / std::max(tile_size, 1);

        struct Group {
            StrategicSymbol first;
            int64_t x;
            int64_t y;
            int32_t count;
        };

        std::vector<Group> groups;
        /* the first group of the same kind and team */
        size_t begin = 0;

        std::sort(units.begin(), units.end());

        for (const StrategicSymbol& unit : units) {
            if (!StrategicView_IsMobile(unit.kind)) {
                result.push_back(unit);

                continue;
            }

            if (groups.size() > begin &&
                (groups[begin].first.kind != unit.kind || groups[begin].first.team != unit.team)) {
                begin = groups.size();
            }

            const auto group = std::find_if(groups.begin() + begin, groups.end(), [&](const Group& other) {
                return std::abs(other.first.x - unit.x) < distance && std::abs(other.first.y - unit.y) < distance;
            });

            if (group != groups.end()) {
                group->x += unit.x;
                group->y += unit.y;
                ++group->count;

            } else {
                groups.push_back({unit, unit.x, unit.y, 1});
            }
        }

        for (const Group& group : groups) {
            StrategicSymbol symbol = group.first;

            symbol.x = static_cast<int32_t>(group.x / group.count);
            symbol.y = static_cast<int32_t>(group.y / group.count);
            symbol.count = group.count;

            result.push_back(symbol);
        }
    }

    std::sort(result.begin(), result.end());

    return result;
}

std::vector<StrategicSymbol> StrategicView_GetChanges(const std::vector<StrategicSymbol>& left,
                                                      const std::vector<StrategicSymbol>& right) {
    std::vector<StrategicSymbol> result;

    std::set_symmetric_difference(left.begin(), left.end(), right.begin(), right.end(), std::back_inserter(result));

    return result;
}

Rect StrategicView_GetBounds(const StrategicSymbol& symbol, int32_t tile_size) {
    const int32_t size = StrategicView_GetSize(symbol, tile_size);
    const int32_t begin = -size / 2;
    Rect result{begin, begin, begin + size, begin + size};

    if (symbol.count > 1) {
        /* the count hangs over the lower right corner */
        result.ulx = std::min(result.ulx, result.lrx - 2);
        result.lrx += StrategicView_GetCountWidth(symbol.count) - 2;
        result.lry += 2;
        result.uly = std::min(result.uly, result.lry - (StrategicView_DigitHeight + 2));
    }

    return result;
}

bool StrategicView_HasPicture(StrategicKind kind, int32_t tile_size) {
    return (kind == STRATEGIC_KIND_BUILDING || kind == STRATEGIC_KIND_MINE) &&
           tile_size >= STRATEGICVIEW_PICTURE_TILE_SIZE;
}

void StrategicView_DrawFrame(const Rect& frame, uint8_t* buffer, int32_t pitch, const Rect& clip, uint8_t color,
                             const uint8_t* tint) {
    for (int32_t y = std::max(frame.uly, clip.uly); y < std::min(frame.lry, clip.lry); ++y) {
        for (int32_t x = std::max(frame.ulx, clip.ulx); x < std::min(frame.lrx, clip.lrx); ++x) {
            uint8_t& pixel = buffer[y * pitch + x];
            const bool is_line = x == frame.ulx || x == frame.lrx - 1 || y == frame.uly || y == frame.lry - 1;

            pixel = is_line ? color : tint[pixel];
        }
    }
}

void StrategicView_Draw(const StrategicSymbol& symbol, int32_t tile_size, uint8_t* buffer, int32_t pitch,
                        const Rect& clip, int32_t x, int32_t y, uint8_t color, uint8_t edge_color) {
    const auto fill = [&](int32_t ulx, int32_t uly, int32_t width, int32_t height, uint8_t value) {
        const int32_t left = std::max(ulx, clip.ulx);
        const int32_t right = std::min(ulx + width, clip.lrx);

        for (int32_t row = std::max(uly, clip.uly); row < std::min(uly + height, clip.lry); ++row) {
            if (left < right) {
                memset(&buffer[row * pitch + left], value, right - left);
            }
        }
    };

    const int32_t size = StrategicView_GetSize(symbol, tile_size);
    const int32_t ulx = x - size / 2;
    const int32_t uly = y - size / 2;

    if (symbol.kind == STRATEGIC_KIND_BUILDING || symbol.kind == STRATEGIC_KIND_MINE) {
        if (size >= 6) {
            fill(ulx, uly, size, size, edge_color);
            fill(ulx + 1, uly + 1, size - 2, size - 2, color);

        } else {
            /* the edge only where the next building begins, two edges would leave next to nothing */
            fill(ulx, uly, size, size, edge_color);
            fill(ulx, uly, std::max(size - 1, 1), std::max(size - 1, 1), color);
        }

        if (symbol.kind == STRATEGIC_KIND_MINE && size >= 6) {
            const int32_t dot = std::max(2, size / 5);

            fill(ulx + (size - dot) / 2, uly + (size - dot) / 2, dot, dot, edge_color);
        }

    } else if (symbol.kind == STRATEGIC_KIND_TURRET && size < StrategicView_GlyphSize) {
        /* dark with a small cross, or a spot where there is no room for one */
        const int32_t spot = size >= 7 ? 1 : std::min(size, 2);
        const int32_t offset = (size - spot) / 2;

        fill(ulx, uly, size, size, edge_color);
        fill(ulx + offset, uly + offset, spot, spot, color);

        if (size >= 7) {
            fill(ulx + 1, uly + offset, size - 2, spot, color);
            fill(ulx + offset, uly + 1, spot, size - 2, color);
        }

    } else {
        const auto& glyph = symbol.kind == STRATEGIC_KIND_TURRET    ? StrategicView_Turret
                            : symbol.kind == STRATEGIC_KIND_BUILDER ? StrategicView_Builder
                            : symbol.kind == STRATEGIC_KIND_ARMY    ? StrategicView_Army
                            : symbol.kind == STRATEGIC_KIND_AIR     ? StrategicView_Air
                                                                    : StrategicView_Other;
        const int32_t offset = (size - StrategicView_GlyphSize) / 2;

        for (int32_t row = 0; row < StrategicView_GlyphSize; ++row) {
            for (int32_t column = 0; column < StrategicView_GlyphSize; ++column) {
                if (glyph[row][column] != '.') {
                    fill(ulx + offset + column, uly + offset + row, 1, 1,
                         glyph[row][column] == '#' ? color : edge_color);
                }
            }
        }
    }

    if (symbol.count > 1) {
        const std::string count = std::to_string(symbol.count);
        const int32_t count_ulx = ulx + size - 2;
        const int32_t count_uly = uly + size + 2 - (StrategicView_DigitHeight + 2);

        fill(count_ulx, count_uly, StrategicView_GetCountWidth(symbol.count), StrategicView_DigitHeight + 2,
             edge_color);

        for (size_t i = 0; i < count.size(); ++i) {
            const int32_t digit_ulx = count_ulx + 1 + static_cast<int32_t>(i) * (StrategicView_DigitWidth + 1);

            for (int32_t row = 0; row < StrategicView_DigitHeight; ++row) {
                for (int32_t column = 0; column < StrategicView_DigitWidth; ++column) {
                    if (StrategicView_Digits[count[i] - '0'][row] & (4 >> column)) {
                        fill(digit_ulx + column, count_uly + 1 + row, 1, 1, color);
                    }
                }
            }
        }
    }
}
