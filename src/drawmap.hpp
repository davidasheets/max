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
void DrawMap_RenderUnit(UnitInfoGroup* group, UnitInfo* unit, bool mode = true);
void DrawMap_RenderUnits();
void DrawMap_RenderMapTiles(DrawMapBuffer* drawmap, bool display_button_grid);
void DrawMap_RenderSurveyDisplay(DrawMapBuffer* drawmap);
/* The material of debris in a circle, on the debris squares in \p drawmap, skipping squares where \p survey_displayed
 * and the survey display shows a marker with a value.
 */
void DrawMap_RenderRubbleMaterial(DrawMapBuffer* drawmap, bool survey_displayed);
/* the clear style of the survey numbers (item 134): the amount of the square \p value in the color \p color on a dark
 * disc with a ring, centered on the square; for the zoom levels where the markers of the original game show a number
 * (more than 16 pixels per square)
 */
constexpr int32_t DRAWMAP_CLEAR_SURVEY_MIN_ZOOM{17};
void DrawMap_RenderSurveyNumber(WindowInfo* window, int32_t grid_x, int32_t grid_y, int32_t value, uint8_t color);
void DrawMap_RedrawDirtyZones();
bool DrawMap_IsInsideBounds(Rect* bounds);
void DrawMap_ClearDirtyZones();

/* A constructor, engineer or surveyor of the player that is on the map and waits for orders, not parked on sentry and
 * not a surveyor on auto survey.
 */
bool DrawMap_IsIdleBuilder(UnitInfo* unit);
bool DrawMap_IsWaitingForOrders(UnitInfo* unit);

/* A building of the player whose popup menu offers the Start button (switched off, stopped or not running). */
bool DrawMap_IsBuildingOff(UnitInfo* unit);

#endif /* DRAWMAP_HPP */
