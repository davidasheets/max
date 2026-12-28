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

#ifndef STRATEGICVIEW_HPP
#define STRATEGICVIEW_HPP

#include <compare>
#include <cstdint>
#include <vector>

#include "rect.h"

/* The strategic view (item 339): zoomed far out, the units on the main map are simple symbols in the colors of their
 * teams instead of pictures of a few pixels. Farther out than a symbol has room for, mobile units close together become
 * one symbol with their count. Unarmed buildings keep their pictures as long as these can be told apart, with a frame
 * and a light tint in the color of the team. This part knows nothing of the game, drawmap.cpp brings the units and
 * draws the symbols.
 */

/* the map is drawn with symbols up to this many pixels per square */
constexpr int32_t STRATEGICVIEW_TILE_SIZE{12};
/* mobile units stand alone from this many pixels per square on, below they are counted together */
constexpr int32_t STRATEGICVIEW_SINGLE_TILE_SIZE{8};

/* unarmed buildings keep their pictures from this many pixels per square on, below they are filled squares */
constexpr int32_t STRATEGICVIEW_PICTURE_TILE_SIZE{8};

/* in the order in which they are drawn */
enum StrategicKind : uint8_t {
    STRATEGIC_KIND_BUILDING,
    STRATEGIC_KIND_MINE,
    STRATEGIC_KIND_TURRET,
    /* without weapons, e.g. scanners, trucks and surveyors */
    STRATEGIC_KIND_OTHER,
    STRATEGIC_KIND_BUILDER,
    STRATEGIC_KIND_ARMY,
    STRATEGIC_KIND_AIR
};

struct StrategicSymbol {
    StrategicKind kind{STRATEGIC_KIND_BUILDING};
    int32_t team{0};
    /* the middle, in map pixels (64 for each square) */
    int32_t x{0};
    int32_t y{0};
    /* the squares that a building covers in each direction */
    int32_t squares{1};
    /* the units that the symbol stands for */
    int32_t count{1};
    /* a building that the player remembers but does not see (item 322) */
    bool is_memory{false};

    auto operator<=>(const StrategicSymbol& other) const = default;
};

/* The symbols of the map for \p units, one for each unit, sorted in the order in which they are drawn.
 *
 * \param tile_size pixels per square on the screen
 */
[[nodiscard]] std::vector<StrategicSymbol> StrategicView_GetSymbols(std::vector<StrategicSymbol> units,
                                                                    int32_t tile_size);

/* the symbols of the sorted lists \p left and \p right that are in one of them only: what has to be drawn again */
[[nodiscard]] std::vector<StrategicSymbol> StrategicView_GetChanges(const std::vector<StrategicSymbol>& left,
                                                                    const std::vector<StrategicSymbol>& right);

/* the area of the symbol with its count around its middle, in pixels of the screen (lrx and lry are outside) */
[[nodiscard]] Rect StrategicView_GetBounds(const StrategicSymbol& symbol, int32_t tile_size);

/* The symbol is a frame around the picture of the building, which has to be drawn first. */
[[nodiscard]] bool StrategicView_HasPicture(StrategicKind kind, int32_t tile_size);

/* Draws the frame of a building that has a picture, one pixel wide, and tints the picture in it. \p frame ends with the
 * first line of the next square, so buildings side by side share a line. Nothing is drawn outside of \p clip (lrx and
 * lry are outside in both).
 *
 * \param tint the color that each of the 256 colors of the picture turns into
 */
void StrategicView_DrawFrame(const Rect& frame, uint8_t* buffer, int32_t pitch, const Rect& clip, uint8_t color,
                             const uint8_t* tint);

/* Draws the symbol with its middle at \p x, \p y of \p buffer, only inside of \p clip (lrx and lry are outside). */
void StrategicView_Draw(const StrategicSymbol& symbol, int32_t tile_size, uint8_t* buffer, int32_t pitch,
                        const Rect& clip, int32_t x, int32_t y, uint8_t color, uint8_t edge_color);

#endif /* STRATEGICVIEW_HPP */
