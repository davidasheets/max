/* Copyright (c) 2021 M.A.X. Port Team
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

#ifndef DRAWMAP_HPP
#define DRAWMAP_HPP

#include <string_view>

#include "gnw.h"
#include "point.hpp"
#include "unitinfogroup.hpp"

struct FogMark;

class DrawMapBuffer {
    uint8_t** buffer;
    Rect bounds;

    void Deinit();

public:
    DrawMapBuffer();
    ~DrawMapBuffer();

    void Init(Rect* bounds);

    uint8_t** GetBuffer() const;
    int32_t GetWidth() const;
    int32_t GetHeight() const;
    Rect* GetBounds();
};

void Drawmap_UpdateDirtyZones(Rect* bounds);
void DrawMap_RenderBuildMarker();
void DrawMap_UpdateOffBuildingMarkers();

/* The symbols of the strategic view (strategicview.hpp) before the map is drawn: the ones that moved, came or went are
 * drawn again.
 */
void DrawMap_UpdateStrategicView();

/* The enemy buildings and mines that the player remembers (fogmemory.hpp) before the map is drawn, ahead of
 * DrawMap_UpdateStrategicView(): the ones that came, went or aged are drawn again.
 */
void DrawMap_UpdateFogMarks();

/* the remembered building or mine that is drawn on the square, nullptr for none; valid until the next update */
[[nodiscard]] const FogMark* DrawMap_FindFogMark(Point square);

/* the remembered ones in the zone of the group, below its units */
void DrawMap_RenderFogMarks(UnitInfoGroup* group);

/* The values that decide which units can be upgraded changed (research, upgrade purchase, unit upgrade), the markers
 * of upgradable buildings and units are drawn again.
 */
void DrawMap_InvalidateUpgradeMarkers();

/* The resources of a complex changed (production, transfers, allocation), the lost production X marks and the FULL
 * badges of item 48 on its buildings are drawn again.
 */
void DrawMap_InvalidateCargoMarkers();
bool DrawMap_IsUnitLosingCargo(UnitInfo* unit);
UnitInfo* DrawMap_FindLosingCargoUnit(UnitInfo* selected);
int32_t DrawMap_CountLosingCargoUnits();
int32_t DrawMap_GetLosingCargoIndex(UnitInfo* unit);
void DrawMap_RenderAirShadow(UnitInfoGroup* group, UnitInfo* unit);
/* the FULL badge of a store that is full, drawn after all buildings so that no shadow of a neighbour falls on it */
void DrawMap_RenderFullStorageMark(UnitInfoGroup* group, UnitInfo* unit);
void DrawMap_RenderUnit(UnitInfoGroup* group, UnitInfo* unit, bool mode = true);
void DrawMap_RenderUnits();
void DrawMap_RenderMapTiles(DrawMapBuffer* drawmap, bool display_button_grid);
void DrawMap_RenderSurveyDisplay(DrawMapBuffer* drawmap);
/* The material of debris in a circle, on the debris squares in \p drawmap, skipping squares where \p survey_displayed
 * and the survey display shows a marker with a value.
 */
void DrawMap_RenderRubbleMaterial(DrawMapBuffer* drawmap, bool survey_displayed);
/* a ring that is open inside in the main map window, cut off at the edges of the map */
void DrawMap_RenderRing(WindowInfo* window, int32_t ulx, int32_t uly, int32_t diameter, int32_t ring_width,
                        uint8_t color);
/* the clear style of the survey numbers (item 134): the amount of the square \p value with a dark outline in an open
 * ring, both in the color \p color, centered on the square; for the zoom levels where the markers of the original game
 * show a number (more than 16 pixels per square)
 */
constexpr int32_t DRAWMAP_CLEAR_SURVEY_MIN_ZOOM{17};
void DrawMap_RenderSurveyNumber(WindowInfo* window, int32_t grid_x, int32_t grid_y, int32_t value, uint8_t color);
/* the same with a thin ring and the number small on a black box in the lower right corner of the square, or above the
 * turns left when a building site or a factory shows them there
 */
void DrawMap_RenderSurveyCornerNumber(WindowInfo* window, int32_t grid_x, int32_t grid_y, int32_t value, uint8_t color);
/* A small number that ends left of \p lrx and above \p lry, every pixel of its digits \p scale pixels wide: on a black
 * box that is one pixel larger than the number, or with a black outline. Nothing is drawn outside of \p clip and the
 * map.
 */
void DrawMap_RenderCornerNumber(WindowInfo* window, int32_t value, int32_t lrx, int32_t lry, int32_t scale,
                                uint8_t color, bool has_box, const Rect& clip);
/* The number of a builder's line in the upper right corner of its last square or site, which ends right at \p lrx and
 * begins at \p uly, in the size of the turns left; none where the squares are too small for it.
 */
void DrawMap_RenderLineNumber(WindowInfo* window, int32_t value, int32_t lrx, int32_t uly, uint8_t color);
/* The letters of the sentry badge for a unit of the player on sentry: U fires at units, B at buildings, UB at both,
 * empty for none. U is the normal state of a turret, there it is left out unless \p has_turret_u.
 */
[[nodiscard]] std::string_view DrawMap_GetSentryLetters(UnitInfo* unit, bool has_turret_u);
/* The badge of a full store: FULL in small letters on a black box with a thin frame, in the lower left corner of the
 * square of the building, right of its storage bars (\p left_inset pixels). It never leaves the square.
 */
void DrawMap_RenderFullBadge(WindowInfo* window, int32_t square_ulx, int32_t square_uly, int32_t square_size,
                             int32_t left_inset, uint8_t color, const Rect& clip);
/* whether the turns left (Build countdown) stand in the lower right corner of the square */
[[nodiscard]] bool DrawMap_HasCountdownInCorner(int32_t grid_x, int32_t grid_y);
void DrawMap_RedrawDirtyZones();
bool DrawMap_IsInsideBounds(Rect* bounds);
void DrawMap_ClearDirtyZones();

/* A constructor, engineer or surveyor of the player that is on the map and waits for orders, not parked on sentry and
 * not a surveyor on auto survey.
 */
bool DrawMap_IsIdleBuilder(UnitInfo* unit);
bool DrawMap_IsWaitingForOrders(UnitInfo* unit);

/* The turns that the building site (the tape of a constructor, an engineer) or the factory \p unit of the player still
 * needs for what it builds, 0 when it builds nothing or has finished. A stopped build keeps its turns.
 */
[[nodiscard]] int32_t DrawMap_GetBuildTurnsLeft(const UnitInfo* unit);

/* A unit that the player sees stands on the (upper left) square of \p debris: the value of the debris makes room. */
[[nodiscard]] bool DrawMap_IsUnitOnDebris(UnitInfo* debris);

/* A building of the player whose popup menu offers the Start button (switched off, stopped or not running). */
bool DrawMap_IsBuildingOff(UnitInfo* unit);

#endif /* DRAWMAP_HPP */
