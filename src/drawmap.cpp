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

#include "drawmap.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "access.hpp"
#include "autounits.hpp"
#include "cargo.hpp"
#include "color.h"
#include "complex.hpp"
#include "constructorblocks.hpp"
#include "enemyrange.hpp"
#include "factorystate.hpp"
#include "fogmemory.hpp"
#include "game_manager.hpp"
#include "gfx.hpp"
#include "hash.hpp"
#include "ignoredunits.hpp"
#include "quickbuild.hpp"
#include "researchmenu.hpp"
#include "resource_manager.hpp"
#include "sentryfire.hpp"
#include "settings.hpp"
#include "strategicview.hpp"
#include "survey.hpp"
#include "text.hpp"
#include "timer.h"
#include "unit.hpp"
#include "units_manager.hpp"
#include "window_manager.hpp"
#include "world.hpp"

enum {
    OVERLAP_2IN1,
    OVERLAP_1B2_SIDE_IS_LOWER,
    OVERLAP_2B1_SIDE_IS_HIGHER,
    OVERLAP_1IN2,
};

static ObjectArray<Rect> DrawMap_DirtyRectangles;
static struct ImageSimpleHeader* DrawMap_BuildMarkImage;
static int32_t DrawMap_BuildMMarkDelayCounter = 2;
static int32_t DrawMap_BuildMarkImageIndex;
static ResourceID DrawMap_BuildMarkImages[] = {BLDMRK1, BLDMRK2, BLDMRK3, BLDMRK4, BLDMRK5};

static int32_t DrawMap_GetSideOverlap(int32_t lr1, int32_t ul1, int32_t lr2, int32_t ul2);
static void Drawmap_AddDirtyZone(Rect* bounds1, Rect* bounds2, int32_t horizontal_side, int32_t vertical_side);
static void DrawMap_Callback1(int32_t ulx, int32_t uly);
static void DrawMap_RedrawUnit(UnitInfo* unit, void (*callback)(int32_t ulx, int32_t uly));
static void DrawMap_Callback2(int32_t ulx, int32_t uly);
static void DrawMap_RenderWaitBulb(UnitInfo* unit);
static void DrawMap_RenderBarDisplay(WindowInfo* window, int32_t ulx, int32_t uly, int32_t width, int32_t height,
                                     int32_t color);
static void DrawMap_RenderStatusDisplay(UnitInfo* unit, int32_t ulx, int32_t uly, int32_t width, int32_t height);
static void DrawMap_RenderColorsDisplay(int32_t ulx, int32_t uly, int32_t width, int32_t height, uint8_t* buffer,
                                        int32_t color);
static void DrawMap_RenderUnitDisplays(UnitInfoGroup* group, UnitInfo* unit);
static void DrawMap_RenderColorsDisplay(UnitInfo* unit);
static void DrawMap_RenderTextBox(UnitInfo* unit, char* text, int32_t color);
static void DrawMap_RenderNamesDisplay(UnitInfo* unit);
static void DrawMap_RenderMiniMapUnitList(SmartList<UnitInfo>* units);
static void DrawMap_RenderMiniMap();
static void DrawMap_RenderMapTile(int32_t ulx, int32_t uly, Rect bounds, uint8_t* buffer);
static void DrawMap_RenderSimpleGridOverlay(WindowInfo* window, Rect pixel_bounds, const Rect& grid_bounds);
static void DrawMap_RenderComplexGridOverlay(WindowInfo* window, Rect pixel_bounds, int32_t grid_x, int32_t grid_y);
static bool DrawMap_IsScavengeableRubble(UnitInfo* unit);
static bool DrawMap_IsMarkedIdleBuilder(UnitInfo* unit);
static bool DrawMap_IsUpgradableBuilding(UnitInfo* unit);
static bool DrawMap_IsUpgradableUnit(UnitInfo* unit);
static bool DrawMap_HasUpgradeMarker(UnitInfo* unit);
static int32_t DrawMap_GetMarkColor(UnitInfo* unit);
static int32_t DrawMap_GetUnitHalfSize(UnitInfo* unit);
static void DrawMap_GetUnitMapBounds(UnitInfo* unit, Rect& bounds);
static void DrawMap_RenderMarker(UnitInfoGroup* group, UnitInfo* unit, Color color,
                                 const std::vector<uint8_t>* before = nullptr);
static void DrawMap_RenderUpgradeArrow(UnitInfoGroup* group, UnitInfo* unit);
static void DrawMap_RenderTargetMark(UnitInfoGroup* group, UnitInfo* unit);
static void DrawMap_RenderCargoMarks(UnitInfoGroup* group, UnitInfo* unit);
static void DrawMap_RenderUnitSelector(UnitInfoGroup* group, UnitInfo* unit);
static void DrawMap_DrawGridLineVertical(WindowInfo* window, const Rect& pixel_bounds, int32_t x, int32_t y1,
                                         int32_t y2, uint8_t color, bool dotted);
static void DrawMap_DrawGridLineHorizontal(WindowInfo* window, const Rect& pixel_bounds, int32_t y, int32_t x1,
                                           int32_t x2, uint8_t color, bool dotted);

/* The "mark_off_buildings" and "mark_off_generators" preferences: buildings of the player that are switched off get a
 * pulsing red hatch. Generators have their own switch, a base often keeps some of them off on purpose.
 */
static bool DrawMap_MarkOffBuildings;
static bool DrawMap_MarkOffGenerators;

/* The palette indices of the overlays, from the "color_*" preferences (see colorpalette.hpp). They are read together
 * with the switches, a changed color redraws the units that have the overlay.
 */
static int32_t DrawMap_ColorOffBuildings{COLOR_RED};
static int32_t DrawMap_ColorOffGenerators{COLOR_RED};
static int32_t DrawMap_ColorDebris{COLOR_BLUE};
static int32_t DrawMap_ColorIdleBuilders{COLOR_YELLOW};
/* amber, a bright orange, palette index 5 (see colorpalette.hpp) */
static int32_t DrawMap_ColorIdleEngineers{5};
static int32_t DrawMap_ColorIdleSurveyors{45};
static int32_t DrawMap_ColorUpgradable{COLOR_GREEN};
static int32_t DrawMap_ColorUpgradableUnits{COLOR_GREEN};
static int32_t DrawMap_ColorInRange{COLOR_RED};
/* light blue, palette index 48 (see colorpalette.hpp) */
static int32_t DrawMap_ColorHiddenInRange{48};

/* The "storage_bar_buildings", "storage_bar_units", "storage_bar_mining" and "auto_badge" preferences (items 59, 60)
 * and the colors of the bars and the badge. The mining stations show the bar of the cargo the setting picks: 0
 * material, 1 fuel, 2 gold, 3 all three.
 */
static bool DrawMap_StorageBarBuildings;
static bool DrawMap_StorageBarUnits;
/* the "storage_bar_cargo_colors" preference (item 136): the bars take the color of the cargo instead of the color of
 * their row, material tan, fuel green and gold yellow like the bars of the mining stations that show all three
 */
static bool DrawMap_StorageBarCargoColors;
static constexpr int32_t DrawMap_ColorCargoMaterial{0xA2};
static int32_t DrawMap_StorageBarMining{3};
static bool DrawMap_AutoBadge;
static bool DrawMap_BuildCountdown{true};
static int32_t DrawMap_ColorBuildCountdown{COLOR_RED_ORANGE};
static std::map<uint32_t, int32_t> DrawMap_BuildCountdownStates;
static int32_t DrawMap_ColorStorageBuildings{3};
static int32_t DrawMap_ColorStorageUnits{241};
static int32_t DrawMap_ColorAutoBadge{44};
/* item 262: the "i" badge of the ignored units */
static bool DrawMap_IgnoredBadge{true};
static int32_t DrawMap_ColorIgnoredBadge{COLOR_YELLOW};
/* item 260: the U, B or UB badge of the units and turrets of the player on sentry */
static bool DrawMap_SentryBadge{true};
/* the U on turrets too, that is their normal state */
static bool DrawMap_SentryBadgeTurretU{false};
static int32_t DrawMap_ColorSentryBadge{COLOR_GREEN};

/* The "mark_in_selected_enemy_range" and "mark_in_enemy_range" preferences: units of the player that the selected enemy
 * unit, or any known enemy, can fire at blink (stripes in the first half of the pulse, nothing in the second half). The
 * units marked at the last pulse are kept so that the stripes of those that left the range are painted over.
 */
static bool DrawMap_MarkInSelectedEnemyRange;
static bool DrawMap_MarkInEnemyRange;
/* The "mark_hidden_in_enemy_range" preference: units of the player in range of a known enemy that no enemy able to fire
 * at them sees get the mark in their own color, which wins over the color of the two switches above.
 */
static bool DrawMap_MarkHiddenInEnemyRange;
static std::vector<SmartPointer<UnitInfo>> DrawMap_InRangeMarked;

/* The "mark_rubble" preference: rubble that a bulldozer can turn into material gets a pulsing blue hatch. With it the
 * "show_rubble_material" preference shows how much material the rubble holds.
 */
static bool DrawMap_MarkRubble;
static bool DrawMap_ShowRubbleMaterial;

/* The "flash_rubble_bulldozer" preference: marked debris that a bulldozer of the player stands on without clearing it
 * flashes, its hatch and its material number blink with the pulse, so that the waiting bulldozer is easy to spot.
 */
static bool DrawMap_FlashRubble;

/* The "mark_lost_production" and "mark_full_storage" preferences (item 48): a mining station of the player whose
 * complex cannot store what it mines shows an X per cargo at the bottom edge of its picture (material lower left,
 * fuel bottom middle, gold lower right), and the storage buildings of a complex with a full store show a FULL badge.
 * Both are display only, they never change the game.
 */
static bool DrawMap_MarkLostProduction;
static bool DrawMap_MarkFullStorage;
static int32_t DrawMap_ColorFullStorage{COLOR_RED};
static bool DrawMap_ShowUnitNames;
/* set when the resources of a complex were recomputed, the marks of its buildings are drawn again */
static bool DrawMap_CargoMarkersDirty;

/* The "mark_upgradable_buildings" and "mark_upgradable_units" preferences: buildings and units of the player that can
 * be upgraded to the researched values get a small arrow in the upper right corner. The "mark_idle_constructors" and
 * "mark_idle_engineers" preferences give constructors, or engineers, that wait for orders a pulsing hatch, and so does
 * "mark_idle_surveyors" for surveyors that wait for orders and are not on auto survey. The colors
 * are red, blue, yellow and green until the "color_*" preferences change them.
 */
static bool DrawMap_MarkUpgradableBuildings;
static bool DrawMap_MarkUpgradableUnits;
static bool DrawMap_MarkIdleConstructors;
static bool DrawMap_MarkIdleEngineers;
static bool DrawMap_MarkIdleSurveyors;
static bool DrawMap_UpgradeMarkersDirty;
static std::vector<SmartPointer<UnitInfo>> DrawMap_MarkedBuilders;

/* The "grid_emphasis" preference: 0 is off, 1 emphasizes the grid lines of even columns and rows, 2 those of odd ones.
 * It is -1 until the first frame reads the preference.
 */
static int32_t DrawMap_GridEmphasis{-1};

static uint32_t DrawMap_OffBuildingPulseStep;
static uint64_t DrawMap_OffBuildingPulseTime;

/* Width of the stripes in twelfths of their spacing, one step every DrawMap_OffBuildingPulseInterval. The palettes of
 * the planets have too few shades of red for a pulse in brightness, so the stripes swell and thin out instead.
 */
static constexpr uint8_t DrawMap_OffBuildingPulseLevels[] = {2, 3, 4, 5, 6, 5, 4, 3};
static constexpr uint64_t DrawMap_OffBuildingPulseInterval{TIMER_FPS_TO_MS(10)};

/* flashing debris is shown for the first half of the pulse and blanked, or inverted, for the second half */
/* the target mark of units in enemy range blinks twice as fast: on for two pulse steps, off for two */
static bool DrawMap_IsFastBlinkOffPhase() { return (DrawMap_OffBuildingPulseStep / 2) % 2 != 0; }

/* The strategic view (item 339, setting "strategic_view"): whether the units are symbols at this zoom level, and the
 * symbols that are on the map now.
 */
static bool DrawMap_IsStrategicView;
static std::vector<StrategicSymbol> DrawMap_StrategicSymbols;
/* what the colors of the pictures turn into below the frames of the buildings, for each team, and the palette that the
 * tables were made for: every world has its own
 */
static constexpr int32_t DrawMap_StrategicTintPercent{20};
static std::array<std::array<uint8_t, PALETTE_SIZE>, PLAYER_TEAM_MAX> DrawMap_StrategicTints;
static std::vector<uint8_t> DrawMap_StrategicTintPalette;

static bool DrawMap_IsFlashOffPhase() {
    return DrawMap_OffBuildingPulseStep >= std::size(DrawMap_OffBuildingPulseLevels) / 2;
}

DrawMapBuffer::DrawMapBuffer() : buffer(nullptr), bounds({0, 0, 0, 0}) {}

void DrawMapBuffer::Deinit() {
    if (buffer) {
        int32_t width;

        width = bounds.lrx - bounds.ulx;

        for (int32_t i = 0; i < width; ++i) {
            delete[] buffer[i];
        }

        delete[] buffer;

        buffer = nullptr;
    }
}

DrawMapBuffer::~DrawMapBuffer() { Deinit(); }

void DrawMapBuffer::Init(Rect* bounds) {
    int32_t width;
    int32_t height;

    Deinit();

    this->bounds = *bounds;

    width = this->bounds.lrx - this->bounds.ulx;
    height = this->bounds.lry - this->bounds.uly;

    buffer = new (std::nothrow) uint8_t*[width];

    for (int32_t i = 0; i < width; ++i) {
        buffer[i] = new (std::nothrow) uint8_t[height];
        memset(buffer[i], 0, height);
    }
}

uint8_t** DrawMapBuffer::GetBuffer() const { return buffer; }

int32_t DrawMapBuffer::GetWidth() const { return bounds.lrx - bounds.ulx; }

int32_t DrawMapBuffer::GetHeight() const { return bounds.lry - bounds.uly; }

Rect* DrawMapBuffer::GetBounds() { return &bounds; }

int32_t DrawMap_GetSideOverlap(int32_t lr1, int32_t ul1, int32_t lr2, int32_t ul2) {
    int32_t result;

    if (lr1 >= lr2 && ul1 <= ul2) {
        result = OVERLAP_2IN1;

    } else if (lr1 <= lr2 && ul1 >= ul2) {
        result = OVERLAP_1IN2;

    } else if (lr1 >= lr2) {
        result = OVERLAP_2B1_SIDE_IS_HIGHER;

    } else {
        result = OVERLAP_1B2_SIDE_IS_LOWER;
    }

    return result;
}

void Drawmap_AddDirtyZone(Rect* bounds1, Rect* bounds2, int32_t horizontal_side, int32_t vertical_side) {
    if (horizontal_side != OVERLAP_2IN1) {
        if (horizontal_side == OVERLAP_1B2_SIDE_IS_LOWER) {
            if (vertical_side != OVERLAP_2IN1) {
                Rect bounds;

                SDL_assert(vertical_side == OVERLAP_1B2_SIDE_IS_LOWER);

                rect_init(&bounds, bounds1->ulx, bounds1->uly, bounds1->lrx, bounds2->uly);

                bounds1->uly = bounds2->uly;
                bounds1->lrx = bounds2->ulx;

                Drawmap_UpdateDirtyZones(&bounds);

            } else {
                bounds1->lrx = bounds2->ulx;
            }

        } else {
            SDL_assert(horizontal_side == OVERLAP_2B1_SIDE_IS_HIGHER);

            if (vertical_side != OVERLAP_2IN1) {
                Rect bounds;

                SDL_assert(vertical_side == OVERLAP_1B2_SIDE_IS_LOWER);

                rect_init(&bounds, bounds1->ulx, bounds1->uly, bounds1->lrx, bounds2->uly);

                bounds1->uly = bounds2->uly;
                bounds1->ulx = bounds2->lrx;

                Drawmap_UpdateDirtyZones(&bounds);

            } else {
                bounds1->ulx = bounds2->lrx;
            }
        }

    } else {
        if (vertical_side == OVERLAP_2B1_SIDE_IS_HIGHER) {
            bounds1->uly = bounds2->lry;

        } else if (vertical_side == OVERLAP_1IN2) {
            Rect bounds;

            rect_init(&bounds, bounds1->ulx, bounds1->uly, bounds1->lrx, bounds2->uly);

            bounds1->uly = bounds2->lry;

            Drawmap_UpdateDirtyZones(&bounds);

        } else if (vertical_side == OVERLAP_1B2_SIDE_IS_LOWER) {
            bounds1->lry = bounds2->uly;
        }
    }
}

void Drawmap_UpdateDirtyZones(Rect* bounds) {
    Rect local;

    local = *bounds;

    if (Gfx_MapScalingFactor) {
        if (local.ulx < GameManager_MapWindowDrawBounds.ulx) {
            local.ulx = GameManager_MapWindowDrawBounds.ulx;
            GameManager_LastZoomLevel = 0;
        }

        if (local.uly < GameManager_MapWindowDrawBounds.uly) {
            local.uly = GameManager_MapWindowDrawBounds.uly;
            GameManager_LastZoomLevel = 0;
        }

        if (local.lrx > GameManager_MapWindowDrawBounds.lrx) {
            local.lrx = GameManager_MapWindowDrawBounds.lrx + 1;
            GameManager_LastZoomLevel = 0;
        }

        if (local.lry > GameManager_MapWindowDrawBounds.lry) {
            local.lry = GameManager_MapWindowDrawBounds.lry + 1;
            GameManager_LastZoomLevel = 0;
        }

        if (local.lrx > local.ulx && local.lry > local.uly) {
            for (int64_t i = static_cast<int64_t>(DrawMap_DirtyRectangles.GetCount()) - 1; i >= 0; --i) {
                Rect dirty;
                int32_t overlap_x;
                int32_t overlap_y;

                dirty = *DrawMap_DirtyRectangles[i];

                if (local.lrx > dirty.ulx && local.ulx < dirty.lrx && local.lry > dirty.uly && local.uly < dirty.lry) {
                    overlap_x = DrawMap_GetSideOverlap(local.ulx, local.lrx, dirty.ulx, dirty.lrx);
                    overlap_y = DrawMap_GetSideOverlap(local.uly, local.lry, dirty.uly, dirty.lry);

                    if (!overlap_x && !overlap_y) {
                        return;
                    }

                    if (overlap_x == OVERLAP_1IN2 && overlap_y == OVERLAP_1IN2) {
                        DrawMap_DirtyRectangles.Remove(i);

                    } else if (overlap_x == OVERLAP_1IN2 ||
                               (overlap_x && overlap_y && overlap_y != OVERLAP_1B2_SIDE_IS_LOWER)) {
                        Drawmap_AddDirtyZone(DrawMap_DirtyRectangles[i], &local, OVERLAP_1IN2 - overlap_x,
                                             OVERLAP_1IN2 - overlap_y);

                        dirty = *DrawMap_DirtyRectangles[i];

                        if (dirty.lrx <= dirty.ulx || dirty.lry <= dirty.uly) {
                            DrawMap_DirtyRectangles.Remove(i);
                        }

                    } else {
                        Drawmap_AddDirtyZone(&local, DrawMap_DirtyRectangles[i], overlap_x, overlap_y);

                        if (local.lrx <= local.ulx || local.lry <= local.uly) {
                            return;
                        }
                    }

                    if (DrawMap_DirtyRectangles.GetCount() < i) {
                        i = DrawMap_DirtyRectangles.GetCount();
                    }
                }
            }

            for (int32_t i = DrawMap_DirtyRectangles.GetCount() - 1; i >= 0; --i) {
                Rect dirty;

                dirty = *DrawMap_DirtyRectangles[i];

                if (local.ulx == dirty.ulx && local.lrx == dirty.lrx &&
                    (dirty.uly == local.lry || dirty.lry == local.uly)) {
                    DrawMap_DirtyRectangles[i]->uly = std::min(local.uly, dirty.uly);
                    DrawMap_DirtyRectangles[i]->lry = std::max(local.lry, dirty.lry);

                    return;
                }

                if (local.uly == dirty.uly && local.lry == dirty.lry &&
                    (dirty.ulx == local.lrx || dirty.lrx == local.ulx)) {
                    DrawMap_DirtyRectangles[i]->ulx = std::min(local.ulx, dirty.ulx);
                    DrawMap_DirtyRectangles[i]->lrx = std::max(local.lrx, dirty.lrx);

                    return;
                }
            }

            DrawMap_DirtyRectangles.Append(&local);
        }
    }
}

void DrawMap_Callback1(int32_t ulx, int32_t uly) {
    Rect bounds;

    bounds.ulx = ulx * 64;
    bounds.uly = uly * 64;
    bounds.lrx = bounds.ulx + 63;
    bounds.lry = bounds.uly + 63;

    GameManager_AddDrawBounds(&bounds);
}

void DrawMap_RedrawUnit(UnitInfo* unit, void (*callback)(int32_t ulx, int32_t uly)) {
    if (unit->team == GameManager_PlayerTeam) {
        UnitInfo* parent = unit->GetParent();

        if (parent) {
            if ((unit->GetOrder() == ORDER_IDLE ||
                 (unit->GetOrder() == ORDER_BUILD && unit->GetOrderState() == ORDER_STATE_UNIT_READY &&
                  (unit->flags & STATIONARY) == 0)) &&
                parent->GetUnitType() != AIRTRANS) {
                /* items 183, 190: a constructor in its finished block can leave onto the block or next to it */
                if (ConstructorBlocks_IsWaitingInBlock(unit)) {
                    for (int32_t y = parent->grid_y - 1; y <= parent->grid_y + 2; ++y) {
                        for (int32_t x = parent->grid_x - 1; x <= parent->grid_x + 2; ++x) {
                            if (ConstructorBlocks_CanLeaveTo(unit, x, y)) {
                                callback(x, y);
                            }
                        }
                    }

                    return;
                }

                Point point(parent->grid_x - 1, parent->grid_y + 1);
                int32_t limit;

                if (parent->flags & BUILDING) {
                    ++point.y;
                    limit = 3;

                } else {
                    limit = 2;
                }

                for (int32_t i = 0; i < 8; i += 2) {
                    for (int32_t j = 0; j < limit; ++j) {
                        point += DIRECTION_OFFSETS[i];

                        if (Access_IsAccessible(unit->GetUnitType(), GameManager_PlayerTeam, point.x, point.y,
                                                AccessModifier_SameClassBlocks)) {
                            callback(point.x, point.y);
                        }
                    }
                }
            }
        }
    }
}

void DrawMap_Callback2(int32_t ulx, int32_t uly) {
    WindowInfo* window;

    window = WindowManager_GetWindow(WINDOW_MAIN_MAP);

    ulx = ulx * GFX_MAP_TILE_SIZE + GFX_MAP_TILE_SIZE / 2;
    uly = uly * GFX_MAP_TILE_SIZE + GFX_MAP_TILE_SIZE / 2;

    ulx = ((ulx * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx;
    uly = ((uly * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly;

    WindowManager_DecodeSimpleImage(DrawMap_BuildMarkImage, ulx, uly, true, window);
}

void DrawMap_RenderBuildMarker() {
    if (DrawMap_BuildMarkImage) {
        delete[] DrawMap_BuildMarkImage;
        DrawMap_BuildMarkImage = nullptr;
    }

    if (GameManager_SelectedUnit != nullptr) {
        UnitInfo* unit;

        unit = &*GameManager_SelectedUnit;

        if (unit->team == GameManager_PlayerTeam &&
            (unit->GetOrder() == ORDER_IDLE ||
             (unit->GetOrder() == ORDER_BUILD && unit->GetOrderState() == ORDER_STATE_UNIT_READY &&
              !(unit->flags & STATIONARY)))) {
            struct ImageSimpleHeader* image;

            --DrawMap_BuildMMarkDelayCounter;

            if (DrawMap_BuildMMarkDelayCounter == 0) {
                ++DrawMap_BuildMarkImageIndex;

                if (DrawMap_BuildMarkImageIndex == sizeof(DrawMap_BuildMarkImages) / sizeof(ResourceID)) {
                    DrawMap_BuildMarkImageIndex = 0;
                }

                DrawMap_BuildMMarkDelayCounter = 3;
            }

            image = reinterpret_cast<struct ImageSimpleHeader*>(
                ResourceManager_LoadResource(DrawMap_BuildMarkImages[DrawMap_BuildMarkImageIndex]));

            DrawMap_BuildMarkImage = WindowManager_RescaleSimpleImage(image, Gfx_MapScalingFactor);

            DrawMap_RedrawUnit(unit, &DrawMap_Callback1);
        }
    }
}

/* A building of the player whose popup menu offers the Start button, see the UnitsManager_Popup_Init functions: a
 * powered building that is switched off, a factory that was stopped, and a research center or eco-sphere that is not
 * on, which includes one that was just built and waits for orders.
 */
bool DrawMap_IsBuildingOff(UnitInfo* unit) {
    if (unit->team != GameManager_PlayerTeam || !(unit->flags & STATIONARY) || !(unit->flags & SELECTABLE)) {
        return false;
    }

    switch (unit->GetUnitType()) {
        case SHIPYARD:
        case LIGHTPLT:
        case LANDPLT:
        case AIRPLT:
        case TRAINHAL: {
            return unit->IsBuildSuspended();
        }

        case RESEARCH:
        case GREENHSE:
        case COMMTWR:
        case POWERSTN:
        case POWGEN:
        case BARRACKS:
        case DEPOT:
        case HANGAR:
        case DOCK:
        case RECCENTR:
        case MININGST:
        case SMLMINE: {
            return unit->GetOrder() == ORDER_AWAIT && unit->IsSwitchedOff();
        }

        default: {
            return false;
        }
    }
}

/* rubble the player can see that still holds material */
bool DrawMap_IsScavengeableRubble(UnitInfo* unit) {
    return (unit->GetUnitType() == SMLRUBLE || unit->GetUnitType() == LRGRUBLE) && unit->storage > 0 &&
           (unit->IsVisibleToTeam(GameManager_PlayerTeam) || GameManager_MaxSpy);
}

/* scavengeable debris with a bulldozer of the player on one of its squares that is neither clearing nor driving */
static bool DrawMap_IsRubbleAwaitingBulldozer(UnitInfo* unit) {
    if (!DrawMap_IsScavengeableRubble(unit)) {
        return false;
    }

    const int32_t size = unit->GetUnitType() == LRGRUBLE ? 2 : 1;

    for (int32_t dy = 0; dy < size; ++dy) {
        for (int32_t dx = 0; dx < size; ++dx) {
            const auto units = Hash_MapHash[Point(unit->grid_x + dx, unit->grid_y + dy)];

            if (!units) {
                continue;
            }

            for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
                if ((*it).GetUnitType() == BULLDOZR && (*it).team == GameManager_PlayerTeam && (*it).hits > 0 &&
                    (*it).GetOrder() != ORDER_CLEAR && (*it).path == nullptr && !(*it).auto_bulldozer) {
                    return true;
                }
            }
        }
    }

    return false;
}

bool DrawMap_IsUnitOnDebris(UnitInfo* debris) {
    const auto units = Hash_MapHash[Point(debris->grid_x, debris->grid_y)];

    if (units) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            /* a unit that the player does not see must not give itself away */
            if (!((*it).flags & GROUND_COVER) && (*it).hits > 0 && (*it).GetOrder() != ORDER_IDLE &&
                ((*it).IsVisibleToTeam(GameManager_PlayerTeam) || GameManager_MaxSpy)) {
                return true;
            }
        }
    }

    return false;
}

/* a unit on the debris stays clear to see, only the flashing debris under a waiting bulldozer keeps all its marks */
static bool DrawMap_IsRubbleCovered(UnitInfo* unit) {
    return DrawMap_IsUnitOnDebris(unit) && !(DrawMap_FlashRubble && DrawMap_IsRubbleAwaitingBulldozer(unit));
}

/* the hatch of flashing debris is left out, and its number inverted, in the off half of the flash */
static bool DrawMap_IsRubbleFlashedOff(UnitInfo* unit) {
    return DrawMap_FlashRubble && DrawMap_IsFlashOffPhase() && DrawMap_IsRubbleAwaitingBulldozer(unit);
}

/* a constructor, engineer or surveyor of the player that is on the map and waits for orders, not parked on sentry and
 * not a surveyor on auto survey
 */
bool DrawMap_IsIdleBuilder(UnitInfo* unit) {
    return unit->team == GameManager_PlayerTeam &&
           (unit->GetUnitType() == CONSTRCT || unit->GetUnitType() == ENGINEER ||
            (unit->GetUnitType() == SURVEYOR && !unit->auto_survey)) &&
           DrawMap_IsWaitingForOrders(unit);
}

/* a unit of any team that is on the map and waits for orders, not parked on sentry */
bool DrawMap_IsWaitingForOrders(UnitInfo* unit) {
    return unit->hits > 0 && unit->GetOrder() == ORDER_AWAIT && unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER &&
           unit->path == nullptr && !unit->IsOnSentry() && !unit->IsDisabled();
}

/* an idle builder whose kind, constructor, engineer or surveyor, the player wants marked */
bool DrawMap_IsMarkedIdleBuilder(UnitInfo* unit) {
    const ResourceID type = unit->GetUnitType();
    const bool wanted = type == ENGINEER   ? DrawMap_MarkIdleEngineers
                        : type == SURVEYOR ? DrawMap_MarkIdleSurveyors
                                           : DrawMap_MarkIdleConstructors;

    return wanted && DrawMap_IsIdleBuilder(unit);
}

/* a building of the player that the researched values can upgrade */
bool DrawMap_IsUpgradableBuilding(UnitInfo* unit) {
    return unit->team == GameManager_PlayerTeam && (unit->flags & STATIONARY) && (unit->flags & SELECTABLE) &&
           !(unit->flags & (GROUND_COVER | REGENERATING_UNIT)) && unit->hits > 0 && unit->IsUpgradeAvailable();
}

/* a mobile unit of the player that the researched values can upgrade, not one inside a transport or depot */
bool DrawMap_IsUpgradableUnit(UnitInfo* unit) {
    return unit->team == GameManager_PlayerTeam &&
           (unit->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) &&
           !(unit->flags & REGENERATING_UNIT) && unit->hits > 0 &&
           !(unit->GetOrder() == ORDER_IDLE && unit->GetOrderState() == ORDER_STATE_STORE) &&
           unit->HasUpgradeableAttributes();
}

bool DrawMap_HasUpgradeMarker(UnitInfo* unit) {
    return (DrawMap_MarkUpgradableBuildings && DrawMap_IsUpgradableBuilding(unit)) ||
           (DrawMap_MarkUpgradableUnits && DrawMap_IsUpgradableUnit(unit));
}

void DrawMap_InvalidateUpgradeMarkers() { DrawMap_UpgradeMarkersDirty = true; }

/* The resources of a complex changed (production, transfers, allocation), the lost production X marks and the FULL
 * badges of its buildings are drawn again.
 */
void DrawMap_InvalidateCargoMarkers() { DrawMap_CargoMarkersDirty = true; }

/* a unit of the player that an enemy the player knows can fire at, as far as the switches want it marked */
static bool DrawMap_IsHiddenInRangeMarked(UnitInfo* unit) {
    return DrawMap_MarkHiddenInEnemyRange && unit->team == GameManager_PlayerTeam && unit->hits > 0 &&
           !(unit->flags & GROUND_COVER) && EnemyRange_IsThreatenedHidden(unit);
}

/* the stored amount of a cargo of the complex of \p unit against its capacity, false without a complex or an empty
 * one of that cargo
 */
static bool DrawMap_IsComplexCargoFull(UnitInfo* unit, const Unit::CargoType cargo_type) {
    Complex* const complex = unit->GetComplex();
    bool result = false;

    if (complex) {
        Cargo materials;
        Cargo capacity;

        complex->GetCargoInfo(materials, capacity);

        switch (cargo_type) {
            case Unit::CARGO_TYPE_RAW: {
                result = capacity.raw > 0 && materials.raw >= capacity.raw;
            } break;

            case Unit::CARGO_TYPE_FUEL: {
                result = capacity.fuel > 0 && materials.fuel >= capacity.fuel;
            } break;

            case Unit::CARGO_TYPE_GOLD: {
                result = capacity.gold > 0 && materials.gold >= capacity.gold;
            } break;

            default: {
            } break;
        }
    }

    return result;
}

static bool DrawMap_IsCargoOverflowing(UnitInfo* unit, const Unit::CargoType cargo_type) {
    const Cargo cargo = Cargo_GetNetProduction(unit, false);

    switch (cargo_type) {
        case Unit::CARGO_TYPE_RAW: {
            return cargo.raw > 0 && DrawMap_IsComplexCargoFull(unit, Unit::CARGO_TYPE_RAW);
        } break;

        case Unit::CARGO_TYPE_FUEL: {
            return cargo.fuel > 0 && DrawMap_IsComplexCargoFull(unit, Unit::CARGO_TYPE_FUEL);
        } break;

        case Unit::CARGO_TYPE_GOLD: {
            return cargo.gold > 0 && DrawMap_IsComplexCargoFull(unit, Unit::CARGO_TYPE_GOLD);
        } break;

        default: {
            return false;
        } break;
    }
}

/* A mining station of the player with the "mark_lost_production" switch on whose complex cannot store a cargo that
 * the station mines this turn: the net production of the cargo is positive and the store of the complex is full, so
 * production is lost. A store that is drained every turn is not full at the moment of the check and gets no mark.
 */
static bool DrawMap_IsCargoLost(UnitInfo* unit, const Unit::CargoType cargo_type) {
    if (!DrawMap_MarkLostProduction || unit->team != GameManager_PlayerTeam ||
        !UnitsManager_IsMiningStation(unit->GetUnitType())) {
        return false;
    }

    return DrawMap_IsCargoOverflowing(unit, cargo_type);
}

/* The storage buildings that the "mark_full_storage" switch marks: a material storage (ADUMP), a fuel tank (FDUMP) or
 * a gold vault (GOLDSM) of the player whose complex's store of its cargo is full. Only these three building types
 * only store; other buildings of the same cargo type produce or consume as well, a full store does not overflow them.
 */
static bool DrawMap_HasFullStorageMark(UnitInfo* unit) {
    if (!DrawMap_MarkFullStorage || unit->team != GameManager_PlayerTeam) {
        return false;
    }

    const ResourceID type = unit->GetUnitType();
    Unit::CargoType cargo_type;

    if (type == ADUMP) {
        cargo_type = Unit::CARGO_TYPE_RAW;

    } else if (type == FDUMP) {
        cargo_type = Unit::CARGO_TYPE_FUEL;

    } else if (type == GOLDSM) {
        cargo_type = Unit::CARGO_TYPE_GOLD;

    } else {
        return false;
    }

    return DrawMap_IsComplexCargoFull(unit, cargo_type);
}

/* A mining station of the player whose complex cannot store a cargo that the station mines this turn, whatever the
 * "mark_lost_production" switch says: the end of turn checklist (item 50) counts them.
 */
bool DrawMap_IsUnitLosingCargo(UnitInfo* unit) {
    return unit->team == GameManager_PlayerTeam && UnitsManager_IsMiningStation(unit->GetUnitType()) &&
           !IgnoredUnits_IsIgnored(unit) &&
           (DrawMap_IsCargoOverflowing(unit, Unit::CARGO_TYPE_RAW) || DrawMap_IsCargoOverflowing(unit, Unit::CARGO_TYPE_FUEL) ||
            DrawMap_IsCargoOverflowing(unit, Unit::CARGO_TYPE_GOLD));
}

/* The mining stations of the player that lose cargo this turn, in the order of the unit ids, as the end of turn
 * checklist (item 50) goes through them. nullptr if there is none.
 */
UnitInfo* DrawMap_FindLosingCargoUnit(UnitInfo* selected) {
    std::vector<UnitInfo*> found;

    for (auto& unit : UnitsManager_StationaryUnits) {
        if (DrawMap_IsUnitLosingCargo(&unit)) {
            found.push_back(&unit);
        }
    }

    if (found.empty()) {
        return nullptr;
    }

    std::sort(found.begin(), found.end(), [](const UnitInfo* a, const UnitInfo* b) { return a->GetId() < b->GetId(); });

    const auto position = std::find(found.begin(), found.end(), selected);

    if (position == found.end()) {
        return found.front();
    }

    return found[(static_cast<int32_t>(position - found.begin()) + 1) % static_cast<int32_t>(found.size())];
}

/* The 1-based position of \p unit among the mining stations that lose cargo this turn, in the order of the unit ids
 * (the order DrawMap_FindLosingCargoUnit steps through), 0 if it is not one of them.
 */
int32_t DrawMap_GetLosingCargoIndex(UnitInfo* unit) {
    if (unit == nullptr || !DrawMap_IsUnitLosingCargo(unit)) {
        return 0;
    }

    int32_t index = 1;

    for (auto& other : UnitsManager_StationaryUnits) {
        if (&other != unit && DrawMap_IsUnitLosingCargo(&other) && other.GetId() < unit->GetId()) {
            ++index;
        }
    }

    return index;
}

/* the number of the mining stations of the player that lose cargo this turn */
int32_t DrawMap_CountLosingCargoUnits() {
    int32_t count = 0;

    for (auto& unit : UnitsManager_StationaryUnits) {
        if (DrawMap_IsUnitLosingCargo(&unit)) {
            ++count;
        }
    }

    return count;
}

static bool DrawMap_IsInRangeMarked(UnitInfo* unit) {
    return ((DrawMap_MarkInSelectedEnemyRange || DrawMap_MarkInEnemyRange) && unit->team == GameManager_PlayerTeam &&
            unit->hits > 0 && !(unit->flags & GROUND_COVER) &&
            ((DrawMap_MarkInEnemyRange && EnemyRange_IsThreatened(unit)) ||
             (DrawMap_MarkInSelectedEnemyRange && EnemyRange_IsThreatenedBySelected(unit)))) ||
           DrawMap_IsHiddenInRangeMarked(unit);
}

/* the color of the hatch the unit gets, -1 for none */
int32_t DrawMap_GetMarkColor(UnitInfo* unit) {
    if (DrawMap_IsBuildingOff(unit)) {
        const bool is_generator = unit->GetUnitType() == POWGEN || unit->GetUnitType() == POWERSTN;

        if (is_generator) {
            return DrawMap_MarkOffGenerators ? DrawMap_ColorOffGenerators : -1;
        }

        return DrawMap_MarkOffBuildings ? DrawMap_ColorOffBuildings : -1;
    }

    if (DrawMap_MarkRubble && DrawMap_IsScavengeableRubble(unit)) {
        return DrawMap_ColorDebris;
    }

    if (DrawMap_IsMarkedIdleBuilder(unit)) {
        return unit->GetUnitType() == ENGINEER   ? DrawMap_ColorIdleEngineers
               : unit->GetUnitType() == SURVEYOR ? DrawMap_ColorIdleSurveyors
                                                 : DrawMap_ColorIdleBuilders;
    }

    return -1;
}

/* half the size of the unit in map pixels, large rubble and a constructor waiting inside its finished 2x2 block cover
 * four squares like a building
 */
int32_t DrawMap_GetUnitHalfSize(UnitInfo* unit) {
    return ((unit->flags & BUILDING) || unit->GetUnitType() == LRGRUBLE || ConstructorBlocks_IsWaitingInBlock(unit))
               ? 64
               : 32;
}

/* the area of the unit in map pixels, as the dirty zones use them */
void DrawMap_GetUnitMapBounds(UnitInfo* unit, Rect& bounds) {
    const int32_t half_size = DrawMap_GetUnitHalfSize(unit);

    bounds.ulx = unit->x - half_size;
    bounds.uly = unit->y - half_size;
    bounds.lrx = unit->x + half_size - 1;
    bounds.lry = unit->y + half_size - 1;
}

/* Storage bars (item 59) and the auto badge (item 60), drawn on the unit's own picture. A bar runs along the left edge
 * of the picture and fills from the bottom; everything else at the left edge moves right by the width of the bars.
 */
static constexpr int32_t DrawMap_StatusMarkMinTileSize{16};
static constexpr int32_t DrawMap_StatusMarkMargin{2};
static constexpr uint64_t DrawMap_StorageMarkScanInterval{TIMER_FPS_TO_MS(10)};

/* the store and the capacity of a complex, read once for each complex during a scan */
using DrawMap_ComplexCargo = std::map<Complex*, std::pair<Cargo, Cargo>>;

struct DrawMap_StorageBars {
    int32_t count{0};
    int32_t inner_width{0};
    int32_t inner_height{0};
    int32_t fill[3]{};
    int32_t color[3]{};
};

/* the unit states of the last scan that decide how the bars and the badge look: bit 31 bars, bit 30 badge, ten bits of
 * fill in pixels for each of the three bars
 */
static std::map<uint16_t, uint64_t> DrawMap_StorageMarkStates;
static uint64_t DrawMap_StorageMarkScanTime;

static int32_t DrawMap_GetStatusMarkTileSize() {
    return (GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;
}

static int32_t DrawMap_GetBarFill(int32_t amount, int32_t capacity, int32_t height) {
    if (capacity <= 0 || amount <= 0 || height <= 0) {
        return 0;
    }

    return std::clamp((amount * height) / capacity, 1, height);
}

static void DrawMap_GetComplexCargo(UnitInfo* unit, DrawMap_ComplexCargo* cache, Cargo& materials, Cargo& capacity) {
    Complex* const complex = unit->GetComplex();

    materials.Init();
    capacity.Init();

    if (!complex) {
        return;
    }

    if (cache) {
        auto it = cache->find(complex);

        if (it == cache->end()) {
            Cargo complex_materials;
            Cargo complex_capacity;

            complex->GetCargoInfo(complex_materials, complex_capacity);
            it = cache->emplace(complex, std::make_pair(complex_materials, complex_capacity)).first;
        }

        materials = it->second.first;
        capacity = it->second.second;

    } else {
        complex->GetCargoInfo(materials, capacity);
    }
}

/* The bars of a unit of the player, count 0 for none: the material storage, fuel tank, gold vault and mining stations
 * of a complex (against the complex's capacity) and the mobile units that carry material, fuel or gold.
 */
static DrawMap_StorageBars DrawMap_GetStorageBars(UnitInfo* unit, DrawMap_ComplexCargo* cache = nullptr) {
    DrawMap_StorageBars bars;

    if ((!DrawMap_StorageBarBuildings && !DrawMap_StorageBarUnits) || unit->team != GameManager_PlayerTeam ||
        unit->hits <= 0) {
        return bars;
    }

    const int32_t tile_size = DrawMap_GetStatusMarkTileSize();

    if (tile_size < DrawMap_StatusMarkMinTileSize) {
        return bars;
    }

    const int32_t unit_size = (DrawMap_GetUnitHalfSize(unit) * 2 * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;

    bars.inner_width = std::max(2, tile_size / 16);
    bars.inner_height = unit_size - 2 * DrawMap_StatusMarkMargin - 2;

    if (bars.inner_height <= 0) {
        return bars;
    }

    const ResourceID type = unit->GetUnitType();

    const auto add = [&](int32_t amount, int32_t capacity, int32_t color) {
        if (capacity > 0 && bars.count < 3) {
            bars.fill[bars.count] = DrawMap_GetBarFill(amount, capacity, bars.inner_height);
            bars.color[bars.count] = color;
            ++bars.count;
        }
    };

    /* the color of a bar of buildings: the one of the row, or the one of the cargo */
    const auto building_color = [](int32_t cargo_color) {
        return DrawMap_StorageBarCargoColors ? cargo_color : DrawMap_ColorStorageBuildings;
    };

    if (DrawMap_StorageBarBuildings &&
        (type == ADUMP || type == FDUMP || type == GOLDSM || UnitsManager_IsMiningStation(type))) {
        Cargo materials;
        Cargo capacity;

        DrawMap_GetComplexCargo(unit, cache, materials, capacity);

        if (type == ADUMP) {
            add(materials.raw, capacity.raw, building_color(DrawMap_ColorCargoMaterial));

        } else if (type == FDUMP) {
            add(materials.fuel, capacity.fuel, building_color(COLOR_GREEN));

        } else if (type == GOLDSM) {
            add(materials.gold, capacity.gold, building_color(COLOR_YELLOW));

        } else if (type == SMLMINE) {
            /* item 172: a Small Mining Station mines one square, so it only shows the single bar for the resource it is
             * mining (or the deposit beneath it when idle/unallocated)
             */
            const bool is_gold = unit->gold_mining > 0 ||
                                 (unit->total_mining == 0 && unit->gold_mining_max > 0);
            const bool is_fuel = !is_gold &&
                                 (unit->fuel_mining > 0 || (unit->total_mining == 0 && unit->fuel_mining_max > 0));
            const bool is_raw = !is_gold && !is_fuel &&
                                (unit->raw_mining > 0 || (unit->total_mining == 0 && unit->raw_mining_max > 0));
            const auto mine_color = [&](int32_t cargo_color) {
                return DrawMap_StorageBarMining == 3 ? cargo_color : building_color(cargo_color);
            };

            if (is_raw && (DrawMap_StorageBarMining == 0 || DrawMap_StorageBarMining == 3)) {
                add(materials.raw, capacity.raw, mine_color(DrawMap_ColorCargoMaterial));
            } else if (is_fuel && (DrawMap_StorageBarMining == 1 || DrawMap_StorageBarMining == 3)) {
                add(materials.fuel, capacity.fuel, mine_color(COLOR_GREEN));
            } else if (is_gold && (DrawMap_StorageBarMining == 2 || DrawMap_StorageBarMining == 3)) {
                add(materials.gold, capacity.gold, mine_color(COLOR_YELLOW));
            }

        } else if (DrawMap_StorageBarMining == 0) {
            add(materials.raw, capacity.raw, building_color(DrawMap_ColorCargoMaterial));

        } else if (DrawMap_StorageBarMining == 1) {
            add(materials.fuel, capacity.fuel, building_color(COLOR_GREEN));

        } else if (DrawMap_StorageBarMining == 2) {
            add(materials.gold, capacity.gold, building_color(COLOR_YELLOW));

        } else {
            /* all three, in the colors of the FULL badges */
            add(materials.raw, capacity.raw, DrawMap_ColorCargoMaterial);
            add(materials.fuel, capacity.fuel, COLOR_GREEN);
            add(materials.gold, capacity.gold, COLOR_YELLOW);
        }

    } else if (DrawMap_StorageBarUnits && (unit->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) &&
               !(unit->GetOrder() == ORDER_IDLE && unit->GetOrderState() == ORDER_STATE_STORE)) {
        const Unit::CargoType cargo_type = ResourceManager_GetUnit(type).GetCargoType();

        if (cargo_type == Unit::CARGO_TYPE_RAW || cargo_type == Unit::CARGO_TYPE_FUEL ||
            cargo_type == Unit::CARGO_TYPE_GOLD) {
            const int32_t cargo_color = cargo_type == Unit::CARGO_TYPE_RAW    ? DrawMap_ColorCargoMaterial
                                        : cargo_type == Unit::CARGO_TYPE_FUEL ? COLOR_GREEN
                                                                              : COLOR_YELLOW;

            add(unit->storage, unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE),
                DrawMap_StorageBarCargoColors ? cargo_color : DrawMap_ColorStorageUnits);
        }
    }

    return bars;
}

/* the pixels at the left edge of the picture that the bars take, with one pixel of space after them; 0 without bars */
static int32_t DrawMap_GetLeftInset(UnitInfo* unit) {
    const DrawMap_StorageBars bars = DrawMap_GetStorageBars(unit);

    return bars.count > 0 ? bars.count * (bars.inner_width + 2) + 1 : 0;
}

/* a unit of the player on the map that is an auto unit, as far as the switch wants it badged */
int32_t DrawMap_GetBuildTurnsLeft(const UnitInfo* unit) {
    if (unit == nullptr) {
        return 0;
    }

    const UnitInfo* builder = nullptr;

    if (unit->GetUnitType() == LRGTAPE) {
        builder = unit->GetParent();
    } else if (FactoryState_IsFactoryType(unit->GetUnitType())) {
        builder = unit;
    } else if (unit->GetUnitType() == ENGINEER ||
               (unit->GetUnitType() == CONSTRCT &&
                unit->x == unit->grid_x * GFX_MAP_TILE_SIZE + GFX_MAP_TILE_SIZE / 2 &&
                unit->y == unit->grid_y * GFX_MAP_TILE_SIZE + GFX_MAP_TILE_SIZE / 2)) {
        builder = unit;
    } else {
        return 0;
    }

    if (builder == nullptr || builder->team != GameManager_PlayerTeam || builder->hits <= 0 ||
        builder->build_time <= 0) {
        return 0;
    }

    if (builder->GetOrder() != ORDER_BUILD && !builder->IsBuildSuspended()) {
        return 0;
    }

    const uint8_t state = builder->GetOrderState();

    if (state == ORDER_STATE_UNIT_READY || state == ORDER_STATE_SELECT_SITE) {
        return 0;
    }

    const int32_t rate = std::max<int32_t>(1, builder->GetBuildRate());

    /* the turns the status line shows: the build rate steps down when the builder's material runs low (#251) */
    const SmartObjectArray<ResourceID> build_list = builder->GetBuildList();

    if (build_list.GetCount() > 0) {
        int32_t turns_to_build = 0;

        (void)builder->GetTurnsToBuild(*build_list[0], rate, &turns_to_build);

        return turns_to_build;
    }

    return (builder->build_time + rate - 1) / rate;
}

/* item 171: the number on the unit, 0 for none */
static int32_t DrawMap_GetBuildCountdownTurns(const UnitInfo* unit) {
    return DrawMap_BuildCountdown ? DrawMap_GetBuildTurnsLeft(unit) : 0;
}

static void DrawMap_UpdateBuildCountdowns(bool switched) {
    if (!DrawMap_BuildCountdown && DrawMap_BuildCountdownStates.empty()) {
        return;
    }

    std::map<uint32_t, int32_t> states;

    for (auto* list :
         {&UnitsManager_GroundCoverUnits, &UnitsManager_MobileLandSeaUnits, &UnitsManager_StationaryUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            UnitInfo* unit = it->Get();

            /* of the buildings only the factories build */
            if (list == &UnitsManager_StationaryUnits && !FactoryState_IsFactoryType(unit->GetUnitType())) {
                continue;
            }

            const int32_t turns = DrawMap_GetBuildCountdownTurns(unit);
            const auto old = DrawMap_BuildCountdownStates.find(unit->GetId());
            const int32_t old_turns = old == DrawMap_BuildCountdownStates.end() ? 0 : old->second;

            if (turns > 0) {
                states[unit->GetId()] = turns;
            }

            if ((turns != old_turns || (switched && turns > 0)) && GameManager_IsInsideMapView(unit)) {
                Rect bounds;

                DrawMap_GetUnitMapBounds(unit, bounds);
                GameManager_AddDrawBounds(&bounds);
            }
        }
    }

    DrawMap_BuildCountdownStates = std::move(states);
}

static bool DrawMap_HasAutoBadge(UnitInfo* unit) {
    return DrawMap_AutoBadge && unit->team == GameManager_PlayerTeam && unit->hits > 0 &&
           (unit->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) && AutoUnits_IsAuto(unit);
}

static bool DrawMap_HasIgnoredBadge(UnitInfo* unit) {
    return DrawMap_IgnoredBadge && unit->team == GameManager_PlayerTeam && unit->hits > 0 &&
           IgnoredUnits_IsIgnored(unit);
}

std::string_view DrawMap_GetSentryLetters(UnitInfo* unit, bool has_turret_u) {
    if (unit->team != GameManager_PlayerTeam || unit->hits <= 0 || !unit->IsOnSentry() ||
        unit->GetBaseValues()->GetAttribute(ATTRIB_ATTACK) <= 0 || (unit->flags & GROUND_COVER)) {
        return "";
    }

    switch (SentryFire_GetMode(unit)) {
        case SENTRY_MODE_BUILDINGS: {
            return "B";
        }

        case SENTRY_MODE_BOTH: {
            return "UB";
        }

        default: {
            /* the normal state of a turret */
            return (unit->flags & STATIONARY) && !has_turret_u ? "" : "U";
        }
    }
}

/* the letters as the switches want them, empty for none */
static std::string_view DrawMap_GetShownSentryLetters(UnitInfo* unit) {
    return DrawMap_SentryBadge ? DrawMap_GetSentryLetters(unit, DrawMap_SentryBadgeTurretU) : "";
}

static uint64_t DrawMap_GetStorageMarkState(UnitInfo* unit, DrawMap_ComplexCargo* cache) {
    uint64_t state = 0;
    const DrawMap_StorageBars bars = DrawMap_GetStorageBars(unit, cache);

    if (bars.count > 0) {
        state |= 0x80000000u;

        for (int32_t i = 0; i < bars.count; ++i) {
            state |= static_cast<uint64_t>(std::min(bars.fill[i], 1023)) << (10 * i);
        }
    }

    if (DrawMap_HasAutoBadge(unit) && DrawMap_GetStatusMarkTileSize() >= DrawMap_StatusMarkMinTileSize) {
        state |= 0x40000000u;
    }

    if (DrawMap_HasIgnoredBadge(unit) && DrawMap_GetStatusMarkTileSize() >= DrawMap_StatusMarkMinTileSize) {
        state |= uint64_t{1} << 32;
    }

    /* the sentry badge and its letter (bits 33 to 35) */
    if (const std::string_view letters = DrawMap_GetShownSentryLetters(unit);
        !letters.empty() && DrawMap_GetStatusMarkTileSize() >= DrawMap_StatusMarkMinTileSize) {
        state |= uint64_t{letters == "B" ? 2u : letters == "UB" ? 4u : 1u} << 33;
    }

    return state;
}

/* The units with a bar or a badge that changed since the last scan (or all of them after a switch or a color change)
 * are redrawn; a unit that lost its bar or badge is redrawn as well, so that its picture erases them.
 */
static void DrawMap_UpdateStorageMarks(bool switched) {
    const bool wanted =
        DrawMap_StorageBarBuildings || DrawMap_StorageBarUnits || DrawMap_AutoBadge || DrawMap_IgnoredBadge ||
        DrawMap_SentryBadge;

    if (!wanted && DrawMap_StorageMarkStates.empty()) {
        return;
    }

    const uint64_t time = timer_get();

    if (!switched && time - DrawMap_StorageMarkScanTime < DrawMap_StorageMarkScanInterval) {
        return;
    }

    DrawMap_StorageMarkScanTime = time;

    std::map<uint16_t, uint64_t> states;
    DrawMap_ComplexCargo cache;

    for (auto* list : {&UnitsManager_StationaryUnits, &UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            UnitInfo* unit = it->Get();

            if (unit->team != GameManager_PlayerTeam) {
                continue;
            }

            const uint64_t state = wanted ? DrawMap_GetStorageMarkState(unit, &cache) : 0;
            const auto old = DrawMap_StorageMarkStates.find(unit->GetId());
            const uint64_t old_state = old == DrawMap_StorageMarkStates.end() ? 0 : old->second;

            if (state) {
                states[unit->GetId()] = state;
            }

            if ((state != old_state || (switched && state)) && GameManager_IsInsideMapView(unit)) {
                Rect bounds;

                DrawMap_GetUnitMapBounds(unit, bounds);
                GameManager_AddDrawBounds(&bounds);
            }
        }
    }

    DrawMap_StorageMarkStates = std::move(states);
}

void DrawMap_UpdateOffBuildingMarkers() {
    const bool mark_buildings = ResourceManager_GetSettings()->GetNumericValue("mark_off_buildings") != 0;
    const bool mark_generators = ResourceManager_GetSettings()->GetNumericValue("mark_off_generators") != 0;
    const bool mark_rubble = ResourceManager_GetSettings()->GetNumericValue("mark_rubble") != 0;
    const bool show_rubble_material =
        mark_rubble && ResourceManager_GetSettings()->GetNumericValue("show_rubble_material") != 0;
    const bool flash_rubble =
        mark_rubble && ResourceManager_GetSettings()->GetNumericValue("flash_rubble_bulldozer") != 0;

    const bool mark_upgradable_buildings =
        ResourceManager_GetSettings()->GetNumericValue("mark_upgradable_buildings") != 0;
    const bool mark_upgradable_units = ResourceManager_GetSettings()->GetNumericValue("mark_upgradable_units") != 0;
    const bool mark_idle_constructors = ResourceManager_GetSettings()->GetNumericValue("mark_idle_constructors") != 0;
    const bool mark_idle_engineers = ResourceManager_GetSettings()->GetNumericValue("mark_idle_engineers") != 0;
    const bool mark_idle_surveyors = ResourceManager_GetSettings()->GetNumericValue("mark_idle_surveyors") != 0;
    const bool mark_idle_builders = mark_idle_constructors || mark_idle_engineers || mark_idle_surveyors;
    const int32_t grid_emphasis = static_cast<int32_t>(ResourceManager_GetSettings()->GetNumericValue("grid_emphasis"));

    const auto read_color = [](const char* key) {
        return std::clamp<int32_t>(ResourceManager_GetSettings()->GetNumericValue(key), 0, 255);
    };
    const int32_t color_off_buildings = read_color("color_off_buildings");
    const int32_t color_off_generators = read_color("color_off_generators");
    const int32_t color_debris = read_color("color_debris");
    const int32_t color_idle_builders = read_color("color_idle_builders");
    const int32_t color_idle_engineers = read_color("color_idle_engineers");
    const int32_t color_idle_surveyors = read_color("color_idle_surveyors");
    const int32_t color_upgradable = read_color("color_upgradable");
    const int32_t color_upgradable_units = read_color("color_upgradable_units");
    const int32_t color_in_range = read_color("color_in_range");
    const int32_t color_hidden_in_range = read_color("color_hidden_in_range");
    const bool mark_in_selected_enemy_range =
        ResourceManager_GetSettings()->GetNumericValue("mark_in_selected_enemy_range") != 0;
    const bool mark_in_enemy_range = ResourceManager_GetSettings()->GetNumericValue("mark_in_enemy_range") != 0;
    const bool mark_hidden_in_enemy_range =
        ResourceManager_GetSettings()->GetNumericValue("mark_hidden_in_enemy_range") != 0;
    const bool mark_in_range = mark_in_selected_enemy_range || mark_in_enemy_range || mark_hidden_in_enemy_range;
    const bool mark_lost_production = ResourceManager_GetSettings()->GetNumericValue("mark_lost_production") != 0;
    const bool mark_full_storage = ResourceManager_GetSettings()->GetNumericValue("mark_full_storage") != 0;
    const int32_t color_full_storage = read_color("color_full_storage");
    const bool storage_bar_buildings = ResourceManager_GetSettings()->GetNumericValue("storage_bar_buildings") != 0;
    const bool storage_bar_units = ResourceManager_GetSettings()->GetNumericValue("storage_bar_units") != 0;
    const bool storage_bar_cargo_colors =
        ResourceManager_GetSettings()->GetNumericValue("storage_bar_cargo_colors") != 0;
    const int32_t storage_bar_mining =
        std::clamp<int32_t>(ResourceManager_GetSettings()->GetNumericValue("storage_bar_mining", 3), 0, 3);
    const bool auto_badge = ResourceManager_GetSettings()->GetNumericValue("auto_badge", 1) != 0;
    const bool build_countdown = ResourceManager_GetSettings()->GetNumericValue("build_countdown", 1) != 0;
    const int32_t color_build_countdown = read_color("color_build_countdown");
    const bool countdown_switched =
        build_countdown != DrawMap_BuildCountdown || color_build_countdown != DrawMap_ColorBuildCountdown;
    const int32_t color_storage_buildings = read_color("color_storage_buildings");
    const int32_t color_storage_units = read_color("color_storage_units");
    const int32_t color_auto_badge = read_color("color_auto_badge");
    const bool ignored_badge = ResourceManager_GetSettings()->GetNumericValue("ignored_badge", 1) != 0;
    const int32_t color_ignored_badge = read_color("color_ignored_badge");
    const bool sentry_badge = ResourceManager_GetSettings()->GetNumericValue("sentry_badge", 1) != 0;
    const bool sentry_badge_turret_u =
        ResourceManager_GetSettings()->GetNumericValue("sentry_badge_turret_u", 0) != 0;
    const int32_t color_sentry_badge = read_color("color_sentry_badge");
    const bool storage_switched = ignored_badge != DrawMap_IgnoredBadge || sentry_badge != DrawMap_SentryBadge ||
                                  sentry_badge_turret_u != DrawMap_SentryBadgeTurretU ||
                                  color_sentry_badge != DrawMap_ColorSentryBadge ||
                                  color_ignored_badge != DrawMap_ColorIgnoredBadge ||
        storage_bar_buildings != DrawMap_StorageBarBuildings || storage_bar_units != DrawMap_StorageBarUnits ||
        storage_bar_cargo_colors != DrawMap_StorageBarCargoColors || storage_bar_mining != DrawMap_StorageBarMining ||
        auto_badge != DrawMap_AutoBadge || color_storage_buildings != DrawMap_ColorStorageBuildings ||
        color_storage_units != DrawMap_ColorStorageUnits || color_auto_badge != DrawMap_ColorAutoBadge;

    /* a switch that changed adds or removes the marker of every unit that could have one, so does an upgrade that
     * changed which units can be upgraded, and so does a color that changed
     */
    const bool switched =
        color_off_buildings != DrawMap_ColorOffBuildings || color_off_generators != DrawMap_ColorOffGenerators ||
        color_debris != DrawMap_ColorDebris || color_idle_builders != DrawMap_ColorIdleBuilders ||
        color_idle_engineers != DrawMap_ColorIdleEngineers || color_idle_surveyors != DrawMap_ColorIdleSurveyors ||
        color_upgradable != DrawMap_ColorUpgradable ||
        color_upgradable_units != DrawMap_ColorUpgradableUnits || color_in_range != DrawMap_ColorInRange ||
        color_hidden_in_range != DrawMap_ColorHiddenInRange ||
        mark_hidden_in_enemy_range != DrawMap_MarkHiddenInEnemyRange ||
        mark_in_selected_enemy_range != DrawMap_MarkInSelectedEnemyRange ||
        mark_in_enemy_range != DrawMap_MarkInEnemyRange || mark_buildings != DrawMap_MarkOffBuildings ||
        mark_generators != DrawMap_MarkOffGenerators || mark_rubble != DrawMap_MarkRubble ||
        show_rubble_material != DrawMap_ShowRubbleMaterial || flash_rubble != DrawMap_FlashRubble ||
        mark_upgradable_buildings != DrawMap_MarkUpgradableBuildings ||
        mark_upgradable_units != DrawMap_MarkUpgradableUnits ||
        mark_idle_constructors != DrawMap_MarkIdleConstructors || mark_idle_engineers != DrawMap_MarkIdleEngineers ||
        mark_idle_surveyors != DrawMap_MarkIdleSurveyors ||
        mark_lost_production != DrawMap_MarkLostProduction || mark_full_storage != DrawMap_MarkFullStorage ||
        color_full_storage != DrawMap_ColorFullStorage ||
        (DrawMap_CargoMarkersDirty && (mark_lost_production || mark_full_storage)) ||
        (DrawMap_UpgradeMarkersDirty && (mark_upgradable_buildings || mark_upgradable_units));
    bool redraw = false;
    const bool cargo_markers_dirty = DrawMap_CargoMarkersDirty;
    /* an upgrade took the marker from a unit that is not marked any more: its tile is drawn again as well (item 154) */
    const bool upgrade_markers_dirty =
        DrawMap_UpgradeMarkersDirty && (mark_upgradable_buildings || mark_upgradable_units);

    DrawMap_UpgradeMarkersDirty = false;
    DrawMap_CargoMarkersDirty = false;
    DrawMap_ColorOffBuildings = color_off_buildings;
    DrawMap_ColorOffGenerators = color_off_generators;
    DrawMap_ColorDebris = color_debris;
    DrawMap_ColorIdleBuilders = color_idle_builders;
    DrawMap_ColorIdleEngineers = color_idle_engineers;
    DrawMap_ColorIdleSurveyors = color_idle_surveyors;
    DrawMap_ColorUpgradable = color_upgradable;
    DrawMap_ColorUpgradableUnits = color_upgradable_units;
    DrawMap_ColorInRange = color_in_range;
    DrawMap_ColorHiddenInRange = color_hidden_in_range;
    DrawMap_MarkHiddenInEnemyRange = mark_hidden_in_enemy_range;
    DrawMap_MarkInSelectedEnemyRange = mark_in_selected_enemy_range;
    DrawMap_MarkInEnemyRange = mark_in_enemy_range;
    DrawMap_MarkOffBuildings = mark_buildings;
    DrawMap_MarkOffGenerators = mark_generators;
    DrawMap_MarkRubble = mark_rubble;
    DrawMap_ShowRubbleMaterial = show_rubble_material;
    DrawMap_FlashRubble = flash_rubble;
    DrawMap_MarkUpgradableBuildings = mark_upgradable_buildings;
    DrawMap_MarkUpgradableUnits = mark_upgradable_units;
    DrawMap_MarkIdleConstructors = mark_idle_constructors;
    DrawMap_MarkIdleEngineers = mark_idle_engineers;
    DrawMap_MarkIdleSurveyors = mark_idle_surveyors;
    DrawMap_MarkLostProduction = mark_lost_production;
    DrawMap_MarkFullStorage = mark_full_storage;
    DrawMap_ColorFullStorage = color_full_storage;
    DrawMap_StorageBarBuildings = storage_bar_buildings;
    DrawMap_StorageBarUnits = storage_bar_units;
    DrawMap_StorageBarCargoColors = storage_bar_cargo_colors;
    DrawMap_StorageBarMining = storage_bar_mining;
    DrawMap_AutoBadge = auto_badge;
    DrawMap_BuildCountdown = build_countdown;
    DrawMap_ColorBuildCountdown = color_build_countdown;
    DrawMap_ColorStorageBuildings = color_storage_buildings;
    DrawMap_ColorStorageUnits = color_storage_units;
    DrawMap_ColorAutoBadge = color_auto_badge;
    DrawMap_IgnoredBadge = ignored_badge;
    DrawMap_SentryBadge = sentry_badge;
    DrawMap_SentryBadgeTurretU = sentry_badge_turret_u;
    DrawMap_ColorSentryBadge = color_sentry_badge;
    DrawMap_ColorIgnoredBadge = color_ignored_badge;

    DrawMap_UpdateStorageMarks(storage_switched);
    DrawMap_UpdateBuildCountdowns(countdown_switched);

    /* the grid lines are drawn with the map tiles, a change needs the whole map to be drawn again */
    if (grid_emphasis != DrawMap_GridEmphasis) {
        const bool is_first_read = DrawMap_GridEmphasis < 0;

        DrawMap_GridEmphasis = grid_emphasis;

        if (!is_first_read && GameManager_DisplayButtonGrid) {
            GameManager_UpdateDrawBounds();
        }
    }

    if (const bool show_unit_names = ResourceManager_GetSettings()->GetNumericValue("show_unit_names") != 0;
        show_unit_names != DrawMap_ShowUnitNames) {
        DrawMap_ShowUnitNames = show_unit_names;

        GameManager_UpdateDrawBounds();
    }

    if (mark_buildings || mark_generators || mark_rubble || mark_idle_builders || mark_in_range) {
        const uint64_t time = timer_get();

        if (time - DrawMap_OffBuildingPulseTime >= DrawMap_OffBuildingPulseInterval) {
            DrawMap_OffBuildingPulseTime = time;
            DrawMap_OffBuildingPulseStep =
                (DrawMap_OffBuildingPulseStep + 1) % std::size(DrawMap_OffBuildingPulseLevels);

            redraw = true;
        }
    }

    if (switched || redraw) {
        /* The pulse only needs the units that have a hatch, mobile air units never have one. */
        for (auto* list : {&UnitsManager_StationaryUnits, &UnitsManager_GroundCoverUnits,
                           &UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
            if (!switched && !mark_in_range && list == &UnitsManager_MobileAirUnits) {
                continue;
            }

            const bool is_upgrade_list = upgrade_markers_dirty && (list == &UnitsManager_StationaryUnits ||
                                                                   list == &UnitsManager_MobileLandSeaUnits);

            for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
                UnitInfo* unit = it->Get();

                if ((is_upgrade_list ||
                     (switched ? DrawMap_IsBuildingOff(unit) || DrawMap_IsScavengeableRubble(unit) ||
                                     DrawMap_IsIdleBuilder(unit) || DrawMap_IsUpgradableBuilding(unit) ||
                                     DrawMap_IsUpgradableUnit(unit) || DrawMap_IsInRangeMarked(unit)
                               : DrawMap_GetMarkColor(unit) >= 0 || DrawMap_IsInRangeMarked(unit))) &&
                    GameManager_IsInsideMapView(unit)) {
                    Rect bounds;

                    DrawMap_GetUnitMapBounds(unit, bounds);
                    GameManager_AddDrawBounds(&bounds);
                }
            }
        }
    }

    /* An idle builder that was given orders may stay where it is, its last hatch has to be painted over. */
    if (switched || redraw) {
        std::vector<SmartPointer<UnitInfo>> builders;

        if (mark_idle_builders) {
            for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
                 it != it_end; ++it) {
                if (DrawMap_IsMarkedIdleBuilder(it->Get())) {
                    builders.emplace_back(it->Get());
                }
            }
        }

        for (const auto& unit : DrawMap_MarkedBuilders) {
            if (std::find(builders.begin(), builders.end(), unit) == builders.end() &&
                GameManager_IsInsideMapView(unit.Get())) {
                Rect bounds;

                DrawMap_GetUnitMapBounds(unit.Get(), bounds);
                GameManager_AddDrawBounds(&bounds);
            }
        }

        DrawMap_MarkedBuilders = std::move(builders);
    }

    /* the mining stations and storage buildings with the cargo marks are redrawn when a switch changed or a
     * complex's resources were recomputed
     */
    if (switched || (DrawMap_MarkLostProduction || DrawMap_MarkFullStorage)) {
        const bool scan = switched || cargo_markers_dirty;

        if (scan) {
            for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                 it != it_end; ++it) {
                UnitInfo* unit = it->Get();

                if (unit->team == GameManager_PlayerTeam &&
                    (UnitsManager_IsMiningStation(unit->GetUnitType()) || unit->GetUnitType() == ADUMP ||
                     unit->GetUnitType() == FDUMP || unit->GetUnitType() == GOLDSM) &&
                    GameManager_IsInsideMapView(unit)) {
                    Rect bounds;

                    DrawMap_GetUnitMapBounds(unit, bounds);
                    GameManager_AddDrawBounds(&bounds);
                }
            }
        }
    }

    /* A unit that left the range of the enemies keeps its last stripes until it is drawn again. */
    if (switched || redraw) {
        std::vector<SmartPointer<UnitInfo>> in_range;

        if (mark_in_range) {
            for (auto* list :
                 {&UnitsManager_StationaryUnits, &UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
                for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
                    if (DrawMap_IsInRangeMarked(it->Get())) {
                        in_range.emplace_back(it->Get());
                    }
                }
            }
        }

        for (const auto& unit : DrawMap_InRangeMarked) {
            if (std::find(in_range.begin(), in_range.end(), unit) == in_range.end() &&
                GameManager_IsInsideMapView(unit.Get())) {
                Rect bounds;

                DrawMap_GetUnitMapBounds(unit.Get(), bounds);
                GameManager_AddDrawBounds(&bounds);
            }
        }

        DrawMap_InRangeMarked = std::move(in_range);
    }
}

/* The part of the unit's square, in window pixels, that the dirty zone being drawn covers; empty when left >= right. */
struct DrawMap_MarkerArea {
    int32_t ulx;
    int32_t uly;
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
};

static DrawMap_MarkerArea DrawMap_GetMarkerArea(UnitInfoGroup* group, UnitInfo* unit) {
    const int32_t half_size = DrawMap_GetUnitHalfSize(unit);
    const int32_t ulx = (((unit->x - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx;
    const int32_t uly = (((unit->y - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly;
    const int32_t size = (half_size * 2 * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;
    const Rect* zone = group->GetBounds2();

    return {ulx,
            uly,
            std::max({ulx, zone->ulx, 0}),
            std::max({uly, zone->uly, 0}),
            std::min({ulx + size, zone->lrx, static_cast<int32_t>(WindowManager_MapWidth)}),
            std::min({uly + size, zone->lry, static_cast<int32_t>(WindowManager_MapHeight)})};
}

/* The pixels of the area before the unit is drawn, row by row; compared afterwards they tell which pixels are the
 * unit's own picture.
 */
static std::vector<uint8_t> DrawMap_SaveMarkerArea(const DrawMap_MarkerArea& area) {
    std::vector<uint8_t> pixels;

    if (area.left < area.right && area.top < area.bottom) {
        WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
        const int32_t width = area.right - area.left;

        pixels.resize(static_cast<size_t>(width) * (area.bottom - area.top));

        for (int32_t y = area.top; y < area.bottom; ++y) {
            memcpy(&pixels[static_cast<size_t>(y - area.top) * width], &window->buffer[y * window->width + area.left],
                   width);
        }
    }

    return pixels;
}

/* Diagonal stripes over the unit, kept to the dirty zone being drawn. The stripes are laid out from the corner of the
 * unit so that partial redraws line up. With \p before (DrawMap_SaveMarkerArea) only the pixels the unit's picture
 * changed get stripes, the ground around the unit stays clear.
 */
void DrawMap_RenderMarker(UnitInfoGroup* group, UnitInfo* unit, Color color, const std::vector<uint8_t>* before) {
    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const DrawMap_MarkerArea area = DrawMap_GetMarkerArea(group, unit);
    const int32_t ulx = area.ulx;
    const int32_t uly = area.uly;
    const int32_t left = area.left;
    const int32_t top = area.top;
    const int32_t right = area.right;
    const int32_t bottom = area.bottom;

    if (left >= right || top >= bottom) {
        return;
    }

    const int32_t area_width = right - left;

    if (before && before->size() != static_cast<size_t>(area_width) * (bottom - top)) {
        before = nullptr;
    }

    /* about five stripes across a tile at every zoom level */
    const int32_t period = std::max(4, (GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor / 5);
    const int32_t thickness = std::max(1, (period * DrawMap_OffBuildingPulseLevels[DrawMap_OffBuildingPulseStep]) / 12);

    for (int32_t y = top; y < bottom; ++y) {
        uint8_t* line = &window->buffer[y * window->width];
        const uint8_t* saved = before ? before->data() + static_cast<size_t>(y - top) * area_width : nullptr;
        const int32_t offset = y - uly - ulx;

        for (int32_t x = left; x < right; ++x) {
            if ((x + offset) % period < thickness && (!saved || saved[x - left] != line[x])) {
                line[x] = color;
            }
        }
    }
}

/* A small up-arrow in the color of upgradable buildings or units with a black outline in the upper right corner of the unit, kept to the dirty zone being
 * drawn. It is about a fifth of a square, left out where a square is too small for it to be recognized.
 */
void DrawMap_RenderUpgradeArrow(UnitInfoGroup* group, UnitInfo* unit) {
    constexpr int32_t DrawMap_UpgradeArrowMinTileSize = 16;
    constexpr int32_t DrawMap_UpgradeArrowMinSize = 5;
    constexpr int32_t DrawMap_UpgradeArrowMargin = 2;

    const int32_t tile_size = (GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;

    if (tile_size < DrawMap_UpgradeArrowMinTileSize) {
        return;
    }

    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const auto color =
        static_cast<uint8_t>((unit->flags & STATIONARY) ? DrawMap_ColorUpgradable : DrawMap_ColorUpgradableUnits);
    const int32_t half_size = DrawMap_GetUnitHalfSize(unit);
    const int32_t unit_ulx =
        (((unit->x - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx;
    const int32_t unit_uly =
        (((unit->y - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly;
    const int32_t unit_size = (half_size * 2 * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;
    const Rect* zone = group->GetBounds2();

    /* the arrow is width x height with an odd width, the head is a triangle and the stem a third of the width */
    const int32_t width = std::max(DrawMap_UpgradeArrowMinSize, tile_size / 5) | 1;
    const int32_t head_height = (width + 1) / 2;
    const int32_t height = head_height + std::max(2, width / 2);
    const int32_t center = width / 2;
    const int32_t stem_half = (width / 3) / 2;
    const int32_t ulx = unit_ulx + unit_size - DrawMap_UpgradeArrowMargin - 1 - width;
    const int32_t uly = unit_uly + DrawMap_UpgradeArrowMargin + 1;

    const auto is_arrow = [&](int32_t x, int32_t y) {
        if (x < 0 || y < 0 || x >= width || y >= height) {
            return false;
        }

        if (y < head_height) {
            return std::abs(x - center) <= (y * center) / std::max(1, head_height - 1);
        }

        return std::abs(x - center) <= stem_half;
    };

    const int32_t left = std::max({ulx - 1, zone->ulx, 0});
    const int32_t top = std::max({uly - 1, zone->uly, 0});
    const int32_t right = std::min({ulx + width + 1, zone->lrx, static_cast<int32_t>(WindowManager_MapWidth)});
    const int32_t bottom = std::min({uly + height + 1, zone->lry, static_cast<int32_t>(WindowManager_MapHeight)});

    for (int32_t y = top; y < bottom; ++y) {
        uint8_t* line = &window->buffer[y * window->width];

        for (int32_t x = left; x < right; ++x) {
            const int32_t arrow_x = x - ulx;
            const int32_t arrow_y = y - uly;

            if (is_arrow(arrow_x, arrow_y)) {
                line[x] = color;

            } else if (is_arrow(arrow_x - 1, arrow_y) || is_arrow(arrow_x + 1, arrow_y) ||
                       is_arrow(arrow_x, arrow_y - 1) || is_arrow(arrow_x, arrow_y + 1) ||
                       is_arrow(arrow_x - 1, arrow_y - 1) || is_arrow(arrow_x + 1, arrow_y - 1) ||
                       is_arrow(arrow_x - 1, arrow_y + 1) || is_arrow(arrow_x + 1, arrow_y + 1)) {
                line[x] = COLOR_BLACK;
            }
        }
    }
}

/* A small target mark (a circle with a vertical and a horizontal line through its center) with a black outline in
 * the upper left corner of the unit, in the "In Enemy Range" colour or, for a unit no enemy that can fire at it sees,
 * the "Hidden In Range" colour, kept to the dirty zone being drawn. Same size
 * rules as the upgrade arrow in the upper right corner.
 */
void DrawMap_RenderTargetMark(UnitInfoGroup* group, UnitInfo* unit) {
    const int32_t color = DrawMap_IsHiddenInRangeMarked(unit) ? DrawMap_ColorHiddenInRange : DrawMap_ColorInRange;
    constexpr int32_t DrawMap_TargetMarkMinTileSize = 16;
    constexpr int32_t DrawMap_TargetMarkMinSize = 7;
    constexpr int32_t DrawMap_TargetMarkMargin = 2;

    const int32_t tile_size = (GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;

    if (tile_size < DrawMap_TargetMarkMinTileSize) {
        return;
    }

    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const int32_t half_size = DrawMap_GetUnitHalfSize(unit);
    const int32_t unit_ulx =
        (((unit->x - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx;
    const int32_t unit_uly =
        (((unit->y - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly;
    const Rect* zone = group->GetBounds2();

    /* an odd size so that the lines go through the middle pixel; the ring is one pixel wide */
    const int32_t size = std::max(DrawMap_TargetMarkMinSize, tile_size / 5) | 1;
    const int32_t center = size / 2;
    const int32_t outer = center * center + center;
    const int32_t inner = (center - 1) * (center - 1) + (center - 1);
    const int32_t ulx = unit_ulx + DrawMap_TargetMarkMargin + 1 + DrawMap_GetLeftInset(unit);
    const int32_t uly = unit_uly + DrawMap_TargetMarkMargin + 1;

    const auto is_mark = [&](int32_t x, int32_t y) {
        if (x < 0 || y < 0 || x >= size || y >= size) {
            return false;
        }

        const int32_t dx = x - center;
        const int32_t dy = y - center;
        const int32_t distance = dx * dx + dy * dy;

        if (distance > outer) {
            return false;
        }

        return distance > inner || dx == 0 || dy == 0;
    };

    const int32_t left = std::max({ulx - 1, zone->ulx, 0});
    const int32_t top = std::max({uly - 1, zone->uly, 0});
    const int32_t right = std::min({ulx + size + 1, zone->lrx, static_cast<int32_t>(WindowManager_MapWidth)});
    const int32_t bottom = std::min({uly + size + 1, zone->lry, static_cast<int32_t>(WindowManager_MapHeight)});

    for (int32_t y = top; y < bottom; ++y) {
        uint8_t* line = &window->buffer[y * window->width];

        for (int32_t x = left; x < right; ++x) {
            const int32_t mark_x = x - ulx;
            const int32_t mark_y = y - uly;

            if (is_mark(mark_x, mark_y)) {
                line[x] = static_cast<uint8_t>(color);

            } else if (is_mark(mark_x - 1, mark_y) || is_mark(mark_x + 1, mark_y) || is_mark(mark_x, mark_y - 1) ||
                       is_mark(mark_x, mark_y + 1) || is_mark(mark_x - 1, mark_y - 1) ||
                       is_mark(mark_x + 1, mark_y - 1) || is_mark(mark_x - 1, mark_y + 1) ||
                       is_mark(mark_x + 1, mark_y + 1)) {
                line[x] = COLOR_BLACK;
            }
        }
    }
}

void DrawMap_RenderWaitBulb(UnitInfo* unit) {
    if (Gfx_ZoomLevel >= 8) {
        WindowInfo* window;
        struct ImageSimpleHeader* image;
        int32_t unit_size;
        int32_t unit_size2;
        int32_t ulx;
        int32_t uly;

        window = WindowManager_GetWindow(WINDOW_MAIN_MAP);

        if (unit->flags & BUILDING) {
            unit_size = 64;

        } else {
            unit_size = 32;
        }

        unit_size = (unit_size * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;

        ulx = ((unit->x * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx + 1 - unit_size;
        uly = ((unit->y * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly + 1 - unit_size;

        image = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(BULB));

        if (Gfx_ZoomLevel != 64) {
            image = WindowManager_RescaleSimpleImage(image, Gfx_MapScalingFactor);
        }

        WindowManager_DecodeSimpleImage(image, ulx + unit_size, uly + unit_size, true, window);

        if (Gfx_ZoomLevel != 64) {
            delete[] image;
        }
    }
}

void DrawMap_RenderBarDisplay(WindowInfo* window, int32_t ulx, int32_t uly, int32_t width, int32_t height,
                              int32_t color) {
    ulx = std::max(0, ulx);
    uly = std::max(0, uly);
    width = std::min(width, static_cast<int32_t>(WindowManager_MapWidth) - 1);
    height = std::min(height, static_cast<int32_t>(WindowManager_MapHeight) - 1);

    width = width - ulx + 1;
    height = height - uly + 1;

    if (width > 0 && height > 0) {
        buf_fill(&window->buffer[uly * window->width + ulx], width, height, window->width, color);
    }
}

void DrawMap_RenderStatusDisplay(UnitInfo* unit, int32_t ulx, int32_t uly, int32_t width, int32_t height) {
    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);

    if (unit->IsDisabled()) {
        struct ImageSimpleHeader* image;

        image = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(IL_DSBLD));

        if (image->width <= width - ulx && image->height <= height - uly) {
            WindowManager_DecodeSimpleImage(image, (width + ulx - image->width) / 2, (height + uly - image->height) / 2,
                                            true, window);
        }

    } else if (unit->speed || unit->shots > 0) {
        struct ImageSimpleHeader* image_speed;
        struct ImageSimpleHeader* image_shots;

        image_speed = nullptr;
        image_shots = nullptr;

        width -= ulx;

        if (unit->speed) {
            image_speed = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(IL_SPEED));

            if (image_speed->height > height - uly) {
                return;
            }

            width -= image_speed->width;
        }

        if (width >= 0) {
            if (unit->shots > 0) {
                image_shots = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(IL_SHOTS));

                if (image_shots->height > height - uly) {
                    return;
                }

                width -= image_shots->width;
            }
        }

        if (width >= 0) {
            if (unit->shots > 0 && unit->speed) {
                width /= 3;

            } else {
                width /= 2;
            }

            if (unit->speed) {
                WindowManager_DecodeSimpleImage(image_speed, width + ulx, height - image_speed->height - 1, true,
                                                window);

                width = width * 2 + image_speed->width;
            }

            if (unit->shots > 0) {
                WindowManager_DecodeSimpleImage(image_shots, width + ulx, height - image_shots->height - 1, true,
                                                window);
            }
        }
    }
}

void DrawMap_RenderColorsDisplay(int32_t ulx, int32_t uly, int32_t width, int32_t height, uint8_t* buffer,
                                 int32_t color) {
    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);

    int32_t ulx_max;
    int32_t uly_max;
    int32_t width_min;
    int32_t height_min;

    ulx_max = std::max(0, ulx);
    uly_max = std::max(0, uly);

    width_min = std::min(width, WindowManager_MapWidth - 1);
    height_min = std::min(height, WindowManager_MapHeight - 1);

    if (uly >= 0 && uly < WindowManager_MapHeight) {
        draw_line(buffer, window->width, ulx_max, uly, width_min, uly, color);
    }

    if (width >= 0 && width < WindowManager_MapWidth) {
        draw_line(buffer, window->width, width, uly_max, width, height_min, color);
    }

    if (height >= 0 && height < WindowManager_MapHeight) {
        draw_line(buffer, window->width, ulx_max, height, width_min, height, color);
    }

    if (ulx >= 0 && ulx < WindowManager_MapWidth) {
        draw_line(buffer, window->width, ulx, uly_max, ulx, height_min, color);
    }
}

void DrawMap_RenderUnitDisplays(UnitInfoGroup* group, UnitInfo* unit) {
    WindowInfo* window;
    int32_t unit_size;
    int32_t ulx;
    int32_t uly;
    int32_t lrx;
    int32_t lry;

    window = WindowManager_GetWindow(WINDOW_MAIN_MAP);

    const bool is_large = (unit->flags & BUILDING) || ConstructorBlocks_IsWaitingInBlock(unit);

    if (is_large) {
        unit_size = 64;

    } else {
        unit_size = 32;
    }

    ulx = unit->x - unit_size;
    ulx = ((ulx * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx + 1;

    uly = unit->y - unit_size;
    uly = ((uly * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly + 1;

    if (is_large) {
        unit_size = 128;

    } else {
        unit_size = 64;
    }

    unit_size = (unit_size * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - 2;

    lrx = ulx + unit_size;
    lry = uly + unit_size;

    if (lrx >= 0 && lry >= 0 && ulx < WindowManager_MapWidth && uly < WindowManager_MapHeight) {
        int32_t color;

        if (GameManager_DisplayButtonColors && !(unit->flags & STATIONARY)) {
            color = ResourceManager_GetTeamDisplayColor(unit->team);

            DrawMap_RenderColorsDisplay(ulx, uly, lrx, lry, window->buffer, color);
        }

        if (GameManager_DisplayButtonStatus) {
            DrawMap_RenderStatusDisplay(unit, ulx - 1, uly - 1, lrx + 2, lry + 2);
        }

        if (Gfx_ZoomLevel > 8 && (GameManager_DisplayButtonHits || GameManager_DisplayButtonAmmo)) {
            int32_t display_size;
            int32_t value_max;
            int32_t value_actual;

            display_size = unit_size / 8;

            if (display_size < 3) {
                display_size = 3;
            }

            unit_size -= 0x100000 / Gfx_MapScalingFactor;
            ulx += 0x80000 / Gfx_MapScalingFactor;
            uly += 0x60000 / Gfx_MapScalingFactor;
            lrx = ulx + unit_size - 1;
            lry = uly + display_size - 1;

            for (int32_t i = 0; i < 2; ++i) {
                value_max = 0;

                switch (i) {
                    case 0: {
                        if (GameManager_DisplayButtonHits) {
                            value_max = unit->GetBaseValues()->GetAttribute(ATTRIB_HITS);
                        }

                        value_actual = std::min(static_cast<int32_t>(unit->hits), value_max);
                    } break;

                    case 1: {
                        if (GameManager_DisplayButtonAmmo && unit->team == GameManager_PlayerTeam) {
                            value_max = unit->GetBaseValues()->GetAttribute(ATTRIB_AMMO);
                        }

                        value_actual = std::min(static_cast<int32_t>(unit->ammo), value_max);
                    } break;
                }

                if (value_max) {
                    int32_t width;

                    DrawMap_RenderBarDisplay(window, ulx, uly, lrx, lry, COLOR_BLACK);

                    width = ((unit_size - 2) * value_actual) / value_max;

                    if (width > 0) {
                        if (value_actual > (value_max / 4)) {
                            if (value_actual > (value_max / 2)) {
                                color = COLOR_GREEN;

                            } else {
                                color = COLOR_YELLOW;
                            }

                        } else {
                            color = COLOR_RED;
                        }

                        DrawMap_RenderBarDisplay(window, ulx + 1, uly + 1, ulx + width, lry - 1, color);
                    }
                }

                uly += display_size - 1;
                lry = uly + display_size - 1;
            }
        }
    }
}

void DrawMap_RenderColorsDisplay(UnitInfo* unit) {
    WindowInfo* window;
    int32_t ulx;
    int32_t uly;
    int32_t size;

    window = WindowManager_GetWindow(WINDOW_MAIN_MAP);

    ulx = ((unit->x - 32) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx + 1;
    uly = ((unit->y - 32) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly + 1;

    size = Gfx_ZoomLevel - 2;

    if ((ulx + size) >= 0 && (uly + size) >= 0 && ulx < WindowManager_MapWidth && uly < WindowManager_MapHeight) {
        DrawMap_RenderColorsDisplay(ulx, uly, ulx + size, uly + size, window->buffer, COLOR_YELLOW);
    }
}

void DrawMap_RenderTextBox(UnitInfo* unit, char* text, int32_t color) {
    WindowInfo* window;
    int32_t unit_size;
    Rect text_area;
    Rect draw_area;

    window = WindowManager_GetWindow(WINDOW_MAIN_MAP);

    const bool is_large = (unit->flags & BUILDING) || ConstructorBlocks_IsWaitingInBlock(unit);

    if (is_large) {
        unit_size = 128;

    } else {
        unit_size = 64;
    }

    text_area.ulx = ((unit->x - (unit_size / 2)) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx + 4;
    text_area.uly = ((unit->y - (unit_size / 2)) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly + 4;
    text_area.lrx = text_area.ulx + (unit_size * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - 8;
    text_area.lry = text_area.uly + (unit_size * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - 8;

    if (text_area.ulx < text_area.lrx && text_area.uly < text_area.lry) {
        const auto font_index = Text_GetFont();
        uint32_t zoom_level;

        zoom_level = Gfx_ZoomLevel;

        if (!is_large) {
            zoom_level /= 2;
        }

        draw_area.ulx = 0;
        draw_area.uly = 0;
        draw_area.lrx =
            ((GameManager_MapWindowDrawBounds.lrx - GameManager_MapWindowDrawBounds.ulx) * GFX_SCALE_DENOMINATOR) /
            Gfx_MapScalingFactor;
        draw_area.lry =
            ((GameManager_MapWindowDrawBounds.lry - GameManager_MapWindowDrawBounds.uly) * GFX_SCALE_DENOMINATOR) /
            Gfx_MapScalingFactor;

        if (zoom_level >= 42) {
            Text_SetFont(GNW_TEXT_FONT_1);

        } else if (zoom_level >= 24) {
            Text_SetFont(GNW_TEXT_FONT_5);

        } else {
            Text_SetFont(GNW_TEXT_FONT_2);
        }

        Text_AutofitTextBox(window->buffer, window->width, text, &text_area, &draw_area, color, true);

        Text_SetFont(font_index);
    }
}

void DrawMap_RenderNamesDisplay(UnitInfo* unit) {
    char text[400];
    const char* const ResearchMenu_TopicLabels[] = {_(4cd5), _(7382), _(86bc), _(a592),
                                                    _(07f9), _(5857), _(920c), _(dbae)};
    const char* const DrawMap_UnitCompletionLabels[] = {_(d7d0), _(2ec0), _(7c23)};

    if (unit->GetUnitType() == RESEARCH && unit->IsSwitchedOn() &&
        UnitsManager_TeamInfo[unit->team].research_topics[unit->research_topic].turns_to_complete == 0) {
        sprintf(text, _(e3a4), ResearchMenu_TopicLabels[unit->research_topic]);
        DrawMap_RenderTextBox(unit, text, GNW_TEXT_OUTLINE | 0x1F);

    } else if (unit->GetOrderState() == ORDER_STATE_UNIT_READY) {
        UnitInfo* parent = unit->GetParent();

        if (unit->IsHoldingFinishedUnit()) {
            sprintf(text, DrawMap_UnitCompletionLabels[ResourceManager_GetUnit(parent->GetUnitType()).GetGender()],
                    ResourceManager_GetUnit(parent->GetUnitType()).GetSingularName().data());

            if ((parent->flags & STATIONARY) && !ConstructorBlocks_IsWaitingInBlock(unit)) {
                unit = parent;
            }

            DrawMap_RenderTextBox(unit, text, GNW_TEXT_OUTLINE | 0x1F);
        }

    } else if (DrawMap_ShowUnitNames && (unit->flags & SELECTABLE) && unit->GetUnitType() != LRGTAPE &&
               unit->GetUnitType() != SMLTAPE) {
        unit->GetDisplayName(text, sizeof(text));
        DrawMap_RenderTextBox(unit, text, GNW_TEXT_OUTLINE | COLOR_YELLOW);
    }
}

void DrawMap_RenderAirShadow(UnitInfoGroup* group, UnitInfo* unit) {
    if (!DrawMap_IsStrategicView) {
        unit->RenderAirShadow(group->GetBounds2());
    }
}

void DrawMap_RenderFullBadge(WindowInfo* window, int32_t square_ulx, int32_t square_uly, int32_t square_size,
                             int32_t left_inset, uint8_t color, const Rect& clip) {
    /* F, U, L and L, the narrow ones are for small squares */
    static constexpr uint8_t wide_letters[4][5] = {
        {0xF, 0x8, 0xE, 0x8, 0x8}, {0x9, 0x9, 0x9, 0x9, 0x6}, {0x8, 0x8, 0x8, 0x8, 0xF}, {0x8, 0x8, 0x8, 0x8, 0xF}};
    static constexpr uint8_t narrow_letters[4][5] = {
        {0x7, 0x4, 0x6, 0x4, 0x4}, {0x5, 0x5, 0x5, 0x5, 0x7}, {0x4, 0x4, 0x4, 0x4, 0x7}, {0x4, 0x4, 0x4, 0x4, 0x7}};
    constexpr int32_t letter_count = 4;
    constexpr int32_t letter_height = 5;

    const bool is_narrow = square_size < 28;
    const int32_t letter_width = is_narrow ? 3 : 4;
    const int32_t scale = std::max(1, square_size / GFX_MAP_TILE_SIZE);
    /* from the edge of the box to the letters: the frame of one pixel and the black around the letters */
    const int32_t padding = is_narrow ? 1 : (square_size < 44 ? 2 : 3);
    const int32_t stride = (letter_width + 1) * scale;
    const int32_t text_width = letter_count * stride - scale;
    const int32_t text_height = letter_height * scale;
    const int32_t width = text_width + 2 * padding;
    const int32_t height = text_height + 2 * std::max(padding, 2);
    const int32_t margin = is_narrow ? 0 : DrawMap_StatusMarkMargin;

    /* right of the storage bars, but never beyond the square */
    const int32_t ulx = square_ulx + std::max(0, std::min(margin + left_inset, square_size - width));
    const int32_t uly = square_uly + square_size - margin - height;

    const auto is_letter = [&](int32_t x, int32_t y) {
        if (x < 0 || y < 0 || x >= text_width || y >= text_height || x % stride >= letter_width * scale) {
            return false;
        }

        const auto& letter = is_narrow ? narrow_letters[x / stride] : wide_letters[x / stride];

        return ((letter[y / scale] >> (letter_width - 1 - (x % stride) / scale)) & 1) != 0;
    };

    const int32_t left = std::max({ulx, clip.ulx, 0});
    const int32_t top = std::max({uly, clip.uly, 0});
    const int32_t right =
        std::min({ulx + width, square_ulx + square_size, clip.lrx, static_cast<int32_t>(WindowManager_MapWidth)});
    const int32_t bottom = std::min({uly + height, clip.lry, static_cast<int32_t>(WindowManager_MapHeight)});

    for (int32_t y = top; y < bottom; ++y) {
        uint8_t* line = &window->buffer[y * window->width];

        for (int32_t x = left; x < right; ++x) {
            /* the smallest box has no room for a frame at its sides */
            const bool is_frame =
                y == uly || y == uly + height - 1 || (!is_narrow && (x == ulx || x == ulx + width - 1));

            line[x] = is_frame || is_letter(x - ulx - padding, y - uly - (height - text_height) / 2) ? color
                                                                                                     : COLOR_BLACK;
        }
    }
}

/* The X marks of lost production and the FULL badges of item 48, both along the bottom edge of the picture, kept to
 * the dirty zone being drawn and with a black outline, like the upgrade arrow. The X marks are about a fifth of a
 * square wide and are left out where a square is too small for them to be recognized.
 */
static void DrawMap_RenderCargoMarks(UnitInfoGroup* group, UnitInfo* unit) {
    constexpr int32_t DrawMap_CargoMarkMinTileSize = 16;
    constexpr int32_t DrawMap_CargoMarkMinSize = 5;
    constexpr int32_t DrawMap_CargoMarkMargin = 2;

    const int32_t tile_size = (GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;

    if (tile_size < DrawMap_CargoMarkMinTileSize) {
        return;
    }

    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const int32_t half_size = DrawMap_GetUnitHalfSize(unit);
    const int32_t unit_ulx =
        (((unit->x - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx;
    const int32_t unit_uly =
        (((unit->y - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly;
    const int32_t unit_size = (half_size * 2 * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;
    const Rect* zone = group->GetBounds2();

    /* draws an X mark of size x size with an outline at the given offset of the unit */
    const auto render_x_mark = [&](int32_t offset_x, int32_t color) {
        const int32_t size = std::max(DrawMap_CargoMarkMinSize, tile_size / 5);
        const int32_t ulx = unit_ulx + offset_x;
        const int32_t uly = unit_uly + unit_size - DrawMap_CargoMarkMargin - size;

        const auto is_mark = [&](int32_t x, int32_t y) {
            if (x < 0 || y < 0 || x >= size || y >= size) {
                return false;
            }

            return x == y || x == size - 1 - y;
        };

        const int32_t left = std::max({ulx - 1, zone->ulx, 0});
        const int32_t top = std::max({uly - 1, zone->uly, 0});
        const int32_t right = std::min({ulx + size + 1, zone->lrx, static_cast<int32_t>(WindowManager_MapWidth)});
        const int32_t bottom = std::min({uly + size + 1, zone->lry, static_cast<int32_t>(WindowManager_MapHeight)});

        for (int32_t y = top; y < bottom; ++y) {
            uint8_t* line = &window->buffer[y * window->width];

            for (int32_t x = left; x < right; ++x) {
                const int32_t mark_x = x - ulx;
                const int32_t mark_y = y - uly;

                if (is_mark(mark_x, mark_y)) {
                    line[x] = static_cast<uint8_t>(color);

                } else {
                    bool outline = false;

                    for (int32_t dy = -1; dy <= 1 && !outline; ++dy) {
                        for (int32_t dx = -1; dx <= 1; ++dx) {
                            if ((dx || dy) && is_mark(mark_x + dx, mark_y + dy)) {
                                outline = true;
                                break;
                            }
                        }
                    }

                    if (outline) {
                        line[x] = COLOR_BLACK;
                    }
                }
            }
        }
    };

    if (UnitsManager_IsMiningStation(unit->GetUnitType())) {
        const int32_t size = std::max(DrawMap_CargoMarkMinSize, tile_size / 5);
        const int32_t offsets[3] = {DrawMap_CargoMarkMargin + DrawMap_GetLeftInset(unit), (unit_size - size) / 2,
                                    unit_size - DrawMap_CargoMarkMargin - size};
        const int32_t colors[3] = {COLOR_BLACK, COLOR_GREEN, COLOR_YELLOW};
        const int32_t cargo_types[3] = {Unit::CARGO_TYPE_RAW, Unit::CARGO_TYPE_FUEL, Unit::CARGO_TYPE_GOLD};

        /* material lower left, fuel bottom middle, gold lower right, one X per lost cargo */
        for (int32_t i = 0; i < 3; ++i) {
            if (DrawMap_IsCargoLost(unit, static_cast<Unit::CargoType>(cargo_types[i]))) {
                render_x_mark(offsets[i], colors[i]);
            }
        }

    }
}

void DrawMap_RenderFullStorageMark(UnitInfoGroup* group, UnitInfo* unit) {
    if (DrawMap_IsStrategicView || DrawMap_GetStatusMarkTileSize() < DrawMap_StatusMarkMinTileSize ||
        !DrawMap_HasFullStorageMark(unit)) {
        return;
    }

    const int32_t half_size = DrawMap_GetUnitHalfSize(unit);
    const int32_t unit_ulx =
        (((unit->x - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx;
    const int32_t unit_uly =
        (((unit->y - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly;

    DrawMap_RenderFullBadge(WindowManager_GetWindow(WINDOW_MAIN_MAP), unit_ulx, unit_uly,
                            (half_size * 2 * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor, DrawMap_GetLeftInset(unit),
                            static_cast<uint8_t>(DrawMap_ColorFullStorage), *group->GetBounds2());

    /* the frame of the selected unit stays on top */
    if (GameManager_SelectedUnit == unit) {
        DrawMap_RenderUnitSelector(group, unit);
    }
}

/* fills a rectangle of the map window, kept to the dirty zone being drawn and to the map window */
static void DrawMap_FillClipped(UnitInfoGroup* group, int32_t ulx, int32_t uly, int32_t width, int32_t height,
                                uint8_t color) {
    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const Rect* zone = group->GetBounds2();
    const int32_t left = std::max({ulx, zone->ulx, 0});
    const int32_t top = std::max({uly, zone->uly, 0});
    const int32_t right = std::min({ulx + width, zone->lrx, static_cast<int32_t>(WindowManager_MapWidth)});
    const int32_t bottom = std::min({uly + height, zone->lry, static_cast<int32_t>(WindowManager_MapHeight)});

    for (int32_t y = top; y < bottom; ++y) {
        if (left < right) {
            memset(&window->buffer[y * window->width + left], color, right - left);
        }
    }
}

/* The storage bars of item 59: a black frame with the fill inside, like the hits bar but vertical along the left edge
 * of the picture, filling from the bottom. Three bars (a mining station with all three cargos) touch frame to frame,
 * material, fuel, gold from left to right.
 */
static void DrawMap_RenderStorageBars(UnitInfoGroup* group, UnitInfo* unit) {
    const DrawMap_StorageBars bars = DrawMap_GetStorageBars(unit);

    if (bars.count == 0) {
        return;
    }

    const int32_t half_size = DrawMap_GetUnitHalfSize(unit);
    const int32_t unit_ulx =
        (((unit->x - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx;
    const int32_t unit_uly =
        (((unit->y - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly;
    const int32_t top = unit_uly + DrawMap_StatusMarkMargin;

    for (int32_t i = 0; i < bars.count; ++i) {
        const int32_t left = unit_ulx + i * (bars.inner_width + 2);

        DrawMap_FillClipped(group, left, top, bars.inner_width + 2, bars.inner_height + 2, COLOR_BLACK);

        if (bars.fill[i] > 0) {
            DrawMap_FillClipped(group, left + 1, top + 1 + bars.inner_height - bars.fill[i], bars.inner_width,
                                bars.fill[i], static_cast<uint8_t>(bars.color[i]));
        }
    }
}

/* The auto badge of item 60: a small "A" as a bitmap glyph with a black outline at the bottom left of the picture,
 * right of the storage bars.
 */
static constexpr uint8_t DrawMap_AutoBadgeGlyph[7] = {0x04, 0x0A, 0x11, 0x11, 0x1F, 0x11, 0x11};
/* item 262: the "i" of the ignored badge */
static constexpr uint8_t DrawMap_IgnoredBadgeGlyph[7] = {0x04, 0x00, 0x0C, 0x04, 0x04, 0x04, 0x0E};
static constexpr int32_t DrawMap_BadgeGlyphWidth{5};

/* \p slot: 0 at the place of the auto badge, 1 right of it */
static void DrawMap_RenderBadge(UnitInfoGroup* group, UnitInfo* unit, const uint8_t (&glyph)[7], int32_t slot,
                                int32_t color) {
    constexpr int32_t glyph_width = DrawMap_BadgeGlyphWidth;
    constexpr int32_t glyph_height = 7;

    const int32_t tile_size = DrawMap_GetStatusMarkTileSize();

    if (tile_size < DrawMap_StatusMarkMinTileSize) {
        return;
    }

    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const int32_t half_size = DrawMap_GetUnitHalfSize(unit);
    const int32_t unit_ulx =
        (((unit->x - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx;
    const int32_t unit_uly =
        (((unit->y - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly;
    const int32_t unit_size = (half_size * 2 * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;
    const Rect* zone = group->GetBounds2();
    const int32_t scale = std::max(1, tile_size / 32);
    const int32_t width = glyph_width * scale;
    const int32_t height = glyph_height * scale;
    const int32_t ulx = unit_ulx + DrawMap_StatusMarkMargin + DrawMap_GetLeftInset(unit) + slot * (width + 3);
    const int32_t uly = unit_uly + unit_size - DrawMap_StatusMarkMargin - height;

    const auto is_mark = [&](int32_t x, int32_t y) {
        if (x < 0 || y < 0 || x >= width || y >= height) {
            return false;
        }

        return ((glyph[y / scale] >> (glyph_width - 1 - x / scale)) & 1) != 0;
    };

    const int32_t left = std::max({ulx - 1, zone->ulx, 0});
    const int32_t top = std::max({uly - 1, zone->uly, 0});
    const int32_t right = std::min({ulx + width + 1, zone->lrx, static_cast<int32_t>(WindowManager_MapWidth)});
    const int32_t bottom = std::min({uly + height + 1, zone->lry, static_cast<int32_t>(WindowManager_MapHeight)});

    for (int32_t y = top; y < bottom; ++y) {
        uint8_t* line = &window->buffer[y * window->width];

        for (int32_t x = left; x < right; ++x) {
            const int32_t mark_x = x - ulx;
            const int32_t mark_y = y - uly;

            if (is_mark(mark_x, mark_y)) {
                line[x] = static_cast<uint8_t>(color);

            } else if (is_mark(mark_x - 1, mark_y) || is_mark(mark_x + 1, mark_y) || is_mark(mark_x, mark_y - 1) ||
                       is_mark(mark_x, mark_y + 1) || is_mark(mark_x - 1, mark_y - 1) ||
                       is_mark(mark_x + 1, mark_y - 1) || is_mark(mark_x - 1, mark_y + 1) ||
                       is_mark(mark_x + 1, mark_y + 1)) {
                line[x] = COLOR_BLACK;
            }
        }
    }
}

/* Crisp 4x5 bitmaps for the compact numbers and letters in the lower corners of units and squares (item 171) */
static constexpr int32_t DrawMap_DigitWidth{4};
static constexpr int32_t DrawMap_DigitHeight{5};
static constexpr uint8_t DrawMap_Digits[10][DrawMap_DigitHeight] = {
    {0x6, 0x9, 0x9, 0x9, 0x6},  // 0
    {0x2, 0x6, 0x2, 0x2, 0x7},  // 1
    {0x6, 0x9, 0x2, 0x4, 0xF},  // 2
    {0xE, 0x1, 0x6, 0x1, 0xE},  // 3
    {0x9, 0x9, 0xF, 0x1, 0x1},  // 4
    {0xF, 0x8, 0xE, 0x1, 0xE},  // 5
    {0x6, 0x8, 0xE, 0x9, 0x6},  // 6
    {0xF, 0x1, 0x2, 0x4, 0x4},  // 7
    {0x6, 0x9, 0x6, 0x9, 0x6},  // 8
    {0x6, 0x9, 0x7, 0x1, 0x6},  // 9
};
/* item 260: U and B of the sentry badge (sentry on units, on buildings, UB on both) */
static constexpr uint8_t DrawMap_LetterU[DrawMap_DigitHeight] = {0x9, 0x9, 0x9, 0x9, 0x6};
static constexpr uint8_t DrawMap_LetterB[DrawMap_DigitHeight] = {0xE, 0x9, 0xE, 0x9, 0xE};

static const uint8_t* DrawMap_GetSmallGlyph(char character) {
    switch (character) {
        case 'U': {
            return DrawMap_LetterU;
        }

        case 'B': {
            return DrawMap_LetterB;
        }

        default: {
            return DrawMap_Digits[character - '0'];
        }
    }
}

/* the pixels of the window for each pixel of the digits */
static int32_t DrawMap_GetCornerNumberScale() { return std::max(1, DrawMap_GetStatusMarkTileSize() / 32); }

/* digits and the letters U and B, see DrawMap_RenderCornerNumber() */
static void DrawMap_RenderSmallText(WindowInfo* window, const std::string& text, int32_t lrx, int32_t lry,
                                    int32_t scale, uint8_t color, bool has_box, const Rect& clip) {
    const int32_t length = static_cast<int32_t>(text.size());
    const int32_t stride = (DrawMap_DigitWidth + 1) * scale;
    const int32_t width = length * stride - scale;
    const int32_t height = DrawMap_DigitHeight * scale;
    const int32_t ulx = lrx - width;
    const int32_t uly = lry - height;

    const auto is_mark = [&](int32_t x, int32_t y) {
        if (x < 0 || y < 0 || x >= width || y >= height || x % stride >= DrawMap_DigitWidth * scale) {
            return false;
        }

        const uint8_t line = DrawMap_GetSmallGlyph(text[x / stride])[y / scale];

        return ((line >> (DrawMap_DigitWidth - 1 - (x % stride) / scale)) & 1) != 0;
    };

    /* the outline and the edge of the box are one pixel wide */
    const int32_t left = std::max({ulx - 1, clip.ulx, 0});
    const int32_t top = std::max({uly - 1, clip.uly, 0});
    const int32_t right = std::min({lrx + 1, clip.lrx, static_cast<int32_t>(WindowManager_MapWidth)});
    const int32_t bottom = std::min({lry + 1, clip.lry, static_cast<int32_t>(WindowManager_MapHeight)});

    for (int32_t y = top; y < bottom; ++y) {
        uint8_t* line = &window->buffer[y * window->width];

        for (int32_t x = left; x < right; ++x) {
            const int32_t dx = x - ulx;
            const int32_t dy = y - uly;

            if (is_mark(dx, dy)) {
                line[x] = color;

            } else if (has_box || is_mark(dx - 1, dy) || is_mark(dx + 1, dy) || is_mark(dx, dy - 1) ||
                       is_mark(dx, dy + 1)) {
                line[x] = COLOR_BLACK;
            }
        }
    }
}

void DrawMap_RenderCornerNumber(WindowInfo* window, int32_t value, int32_t lrx, int32_t lry, int32_t scale,
                                uint8_t color, bool has_box, const Rect& clip) {
    DrawMap_RenderSmallText(window, std::to_string(std::max(value, 0)), lrx, lry, scale, color, has_box, clip);
}

void DrawMap_RenderLineNumber(WindowInfo* window, int32_t value, int32_t lrx, int32_t uly, uint8_t color) {
    const int32_t tile_size = DrawMap_GetStatusMarkTileSize();

    if (tile_size < DrawMap_StatusMarkMinTileSize) {
        return;
    }

    /* inside of the frames of the squares, which are up to three map pixels from the edge */
    const int32_t margin = DrawMap_StatusMarkMargin + 1 + tile_size / 16;
    const int32_t scale = DrawMap_GetCornerNumberScale();

    DrawMap_RenderCornerNumber(window, value, lrx - margin, uly + margin + DrawMap_DigitHeight * scale, scale, color,
                               false, Rect{0, 0, WindowManager_MapWidth, WindowManager_MapHeight});
}

/* The sentry letters in the lower left corner of the unit, in the size of the turns left; \p slot counts the larger
 * badges left of it, see DrawMap_RenderBadge().
 */
static void DrawMap_RenderSentryLetters(UnitInfoGroup* group, UnitInfo* unit, std::string_view letters, int32_t slot) {
    if (DrawMap_GetStatusMarkTileSize() < DrawMap_StatusMarkMinTileSize) {
        return;
    }

    const int32_t half_size = DrawMap_GetUnitHalfSize(unit);
    const int32_t unit_ulx =
        (((unit->x - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx;
    const int32_t unit_uly =
        (((unit->y - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly;
    const int32_t unit_size = (half_size * 2 * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;
    const int32_t scale = DrawMap_GetCornerNumberScale();
    const int32_t ulx = unit_ulx + DrawMap_StatusMarkMargin + DrawMap_GetLeftInset(unit) +
                        slot * (DrawMap_BadgeGlyphWidth * scale + 3);
    const int32_t width = (static_cast<int32_t>(letters.size()) * (DrawMap_DigitWidth + 1) - 1) * scale;

    DrawMap_RenderSmallText(WindowManager_GetWindow(WINDOW_MAIN_MAP), std::string(letters),
                            ulx + width, unit_uly + unit_size - DrawMap_StatusMarkMargin, scale,
                            static_cast<uint8_t>(DrawMap_ColorSentryBadge), false, *group->GetBounds2());
}

static void DrawMap_RenderBuildCountdown(UnitInfoGroup* group, UnitInfo* unit, int32_t turns) {
    if (DrawMap_GetStatusMarkTileSize() < DrawMap_StatusMarkMinTileSize) {
        return;
    }

    const int32_t half_size = DrawMap_GetUnitHalfSize(unit);
    const int32_t unit_ulx =
        (((unit->x - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx;
    const int32_t unit_uly =
        (((unit->y - half_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly;
    const int32_t unit_size = (half_size * 2 * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;
    const int32_t margin = DrawMap_StatusMarkMargin + 1;

    DrawMap_RenderCornerNumber(WindowManager_GetWindow(WINDOW_MAIN_MAP), turns, unit_ulx + unit_size - margin,
                               unit_uly + unit_size - margin, DrawMap_GetCornerNumberScale(),
                               static_cast<uint8_t>(DrawMap_ColorBuildCountdown), false, *group->GetBounds2());
}

bool DrawMap_HasCountdownInCorner(int32_t grid_x, int32_t grid_y) {
    const auto units = Hash_MapHash[Point(grid_x, grid_y)];

    if (!units) {
        return false;
    }

    for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
        UnitInfo* const unit = it->Get();

        if (DrawMap_GetBuildCountdownTurns(unit) > 0) {
            Rect bounds;

            DrawMap_GetUnitMapBounds(unit, bounds);

            if (bounds.lrx / GFX_MAP_TILE_SIZE == grid_x && bounds.lry / GFX_MAP_TILE_SIZE == grid_y) {
                return true;
            }
        }
    }

    return false;
}

/* The enemy buildings and mines that the player remembers (items 322 and 357, fogmemory.hpp), as they are drawn now. */
struct DrawMap_FogPicture {
    /* first, so that the mines are drawn first: they can lie below a connector */
    bool is_building{true};
    FogMark mark;
    int32_t shade{0};

    auto operator<=>(const DrawMap_FogPicture& other) const = default;
};

static std::vector<DrawMap_FogPicture> DrawMap_FogPictures;

/* the picture of a building may stand out of its squares, in map pixels */
static constexpr int32_t DrawMap_FogMargin{GFX_MAP_TILE_SIZE / 2};

static bool DrawMap_IsFogConnector(const FogMark& mark) {
    return ResourceManager_GetUnit(mark.unit_type).GetFlags() & CONNECTOR_UNIT;
}

static Rect DrawMap_GetFogBounds(const FogMark& mark) {
    return {mark.grid_x * GFX_MAP_TILE_SIZE - DrawMap_FogMargin, mark.grid_y * GFX_MAP_TILE_SIZE - DrawMap_FogMargin,
            (mark.grid_x + mark.size) * GFX_MAP_TILE_SIZE + DrawMap_FogMargin,
            (mark.grid_y + mark.size) * GFX_MAP_TILE_SIZE + DrawMap_FogMargin};
}

void DrawMap_UpdateFogMarks() {
    struct State {
        uint32_t version{0};
        int32_t team{-1};
        int32_t turn{-1};
        bool buildings{false};
        bool mines{false};

        bool operator==(const State& other) const = default;
    };

    static State last;

    const auto settings = ResourceManager_GetSettings();
    /* everything is on the map as it is when the player sees all of it */
    const bool is_hidden =
        GameManager_AllVisible || GameManager_MaxSpy || GameManager_GameState == GAME_STATE_7_SITE_SELECT;
    const State state{FogMemory_GetVersion(), GameManager_PlayerTeam, GameManager_TurnCounter,
                      !is_hidden && settings->GetNumericValue("fog_memory", 0) != 0,
                      !is_hidden && settings->GetNumericValue("fog_memory_mines", 0) != 0};

    if (state == last) {
        return;
    }

    last = state;

    std::vector<DrawMap_FogPicture> pictures;

    if (state.buildings || state.mines) {
        for (const FogMark& mark : FogMemory_Get(GameManager_PlayerTeam)) {
            const bool is_mine = mark.IsMine();

            if ((is_mine ? state.mines : state.buildings) && mark.grid_x + mark.size <= ResourceManager_MapSize.x &&
                mark.grid_y + mark.size <= ResourceManager_MapSize.y) {
                pictures.push_back(
                    {!is_mine, mark, is_mine ? FogMemory_GetShade(mark.turn, GameManager_TurnCounter) : 0});
            }
        }

        std::sort(pictures.begin(), pictures.end());
    }

    std::vector<DrawMap_FogPicture> changes;

    std::set_symmetric_difference(DrawMap_FogPictures.begin(), DrawMap_FogPictures.end(), pictures.begin(),
                                  pictures.end(), std::back_inserter(changes));

    for (const DrawMap_FogPicture& picture : changes) {
        Rect bounds = DrawMap_GetFogBounds(picture.mark);

        GameManager_AddDrawBounds(&bounds);
    }

    if (!changes.empty()) {
        GameManager_RenderMinimapDisplay = true;
    }

    DrawMap_FogPictures = std::move(pictures);
}

const FogMark* DrawMap_FindFogMark(Point square) {
    const FogMark* result = nullptr;

    /* the last one lies on top */
    for (const DrawMap_FogPicture& picture : DrawMap_FogPictures) {
        if (picture.mark.Covers(square)) {
            result = &picture.mark;
        }
    }

    return result;
}

/* The picture as it was last seen, darker and with every second pixel left out, so that nobody takes it for a building
 * in sight. An old mine loses the color of its team, a very old one gets darker still.
 */
static void DrawMap_RenderFogMark(const DrawMap_FogPicture& picture, const Rect& zone, bool has_connectors) {
    const FogMark& mark = picture.mark;
    WindowInfo* const window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const Rect map_bounds = DrawMap_GetFogBounds(mark);
    const auto get_pixel = [](int32_t position, int32_t offset) {
        return (position * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - offset;
    };
    Rect area;

    area.ulx = std::max({get_pixel(map_bounds.ulx, Gfx_MapWindowUlx), zone.ulx, 0});
    area.uly = std::max({get_pixel(map_bounds.uly, Gfx_MapWindowUly), zone.uly, 0});
    area.lrx = std::min(
        {get_pixel(map_bounds.lrx, Gfx_MapWindowUlx), zone.lrx, static_cast<int32_t>(WindowManager_MapWidth)});
    area.lry = std::min(
        {get_pixel(map_bounds.lry, Gfx_MapWindowUly), zone.lry, static_cast<int32_t>(WindowManager_MapHeight)});

    if (area.ulx >= area.lrx || area.uly >= area.lry || !UnitsManager_TeamInfo[mark.team].team_units) {
        return;
    }

    const int32_t width = area.lrx - area.ulx;
    std::vector<uint8_t> before(static_cast<size_t>(width) * (area.lry - area.uly));

    for (int32_t y = area.uly; y < area.lry; ++y) {
        memcpy(&before[static_cast<size_t>(y - area.uly) * width], &window->buffer[y * window->width + area.ulx],
               width);
    }

    ColorIndex* const colors = picture.shade > 0 ? ResourceManager_TeamGrayColorIndexTable
                                                 : UnitsManager_TeamInfo[mark.team].team_units->color_index_table;
    const Point center((mark.grid_x * 2 + mark.size) * GFX_MAP_TILE_SIZE / 2,
                       (mark.grid_y * 2 + mark.size) * GFX_MAP_TILE_SIZE / 2);
    const auto render = [&](Point point, int32_t image) {
        /* a save of a game with other pictures must not read outside of them */
        const auto* const sprite =
            reinterpret_cast<ImageMultiHeader*>(ResourceManager_GetUnit(mark.unit_type).GetSpriteData());

        if (sprite && image >= 0 && image < sprite->image_count) {
            UnitInfo::RenderPicture(mark.unit_type, mark.team, colors, UINT8_MAX, 0, point, image, &area);
        }
    };

    render(center, mark.image);

    /* the pictures of the connectors as in UnitInfo::RenderWithConnectors() */
    static constexpr std::pair<int32_t, int32_t> connector_images[] = {
        {CONNECTOR_NORTH_LEFT, 0}, {CONNECTOR_NORTH_RIGHT, 4}, {CONNECTOR_SOUTH_LEFT, 2}, {CONNECTOR_SOUTH_RIGHT, 6},
        {CONNECTOR_EAST_TOP, 1},   {CONNECTOR_EAST_BOTTOM, 5}, {CONNECTOR_WEST_TOP, 3},   {CONNECTOR_WEST_BOTTOM, 7}};

    for (const auto& [connector, image] : connector_images) {
        if (has_connectors && (mark.connectors & connector)) {
            render(center, mark.connector_image + image);
        }
    }

    if (mark.turret_image >= 0) {
        render(Point(center.x + mark.turret_x, center.y + mark.turret_y), mark.turret_image);
    }

    for (int32_t y = area.uly; y < area.lry; ++y) {
        uint8_t* const line = &window->buffer[y * window->width];
        const uint8_t* const saved = &before[static_cast<size_t>(y - area.uly) * width];

        for (int32_t x = area.ulx; x < area.lrx; ++x) {
            if (saved[x - area.ulx] == line[x]) {
                continue;
            }

            /* by the place on the map, so that zones drawn at different times fit together */
            if ((x + Gfx_MapWindowUlx + y + Gfx_MapWindowUly) & 1) {
                line[x] = saved[x - area.ulx];

            } else {
                line[x] = ResourceManager_DarkeningColorIndexTable[line[x]];

                if (picture.shade > 1) {
                    line[x] = ResourceManager_DarkeningColorIndexTable[line[x]];
                }
            }
        }
    }
}

static StrategicSymbol DrawMap_GetStrategicSymbol(const FogMark& mark);
static Rect DrawMap_GetStrategicPictureZone(const StrategicSymbol& symbol, const Rect& zone);

void DrawMap_RenderFogMarks(UnitInfoGroup* group) {
    for (const DrawMap_FogPicture& picture : DrawMap_FogPictures) {
        const bool is_mine = picture.mark.IsMine();

        /* far out mines are not drawn at all and buildings are symbols, as those in sight */
        if (is_mine ? Gfx_ZoomLevel >= 8 : !DrawMap_IsStrategicView) {
            DrawMap_RenderFogMark(picture, *group->GetBounds2(), true);

        } else if (!is_mine && !DrawMap_IsFogConnector(picture.mark)) {
            const StrategicSymbol symbol = DrawMap_GetStrategicSymbol(picture.mark);

            if (StrategicView_HasPicture(symbol.kind, DrawMap_GetStatusMarkTileSize())) {
                DrawMap_RenderFogMark(picture, DrawMap_GetStrategicPictureZone(symbol, *group->GetBounds2()), false);
            }
        }
    }
}

/* a unit, building or connector that the strategic view does not draw as a picture; roads, rubble, mines, shots and the
 * like stay as they are
 */
static bool DrawMap_IsStrategicUnit(const UnitInfo* unit) {
    return DrawMap_IsStrategicView && unit != QuickBuild_PreviewUnit &&
           !(unit->flags & (GROUND_COVER | MISSILE_UNIT)) &&
           (unit->flags & (STATIONARY | MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT));
}

static StrategicKind DrawMap_GetStrategicBuildingKind(ResourceID unit_type, bool is_armed) {
    return is_armed                                    ? STRATEGIC_KIND_TURRET
           : UnitsManager_IsMiningStation(unit_type) ? STRATEGIC_KIND_MINE
                                                       : STRATEGIC_KIND_BUILDING;
}

static StrategicKind DrawMap_GetStrategicKind(UnitInfo* unit) {
    const ResourceID unit_type = unit->GetUnitType();
    const bool is_armed = unit->GetBaseValues()->GetAttribute(ATTRIB_ATTACK) > 0;

    if (unit->flags & STATIONARY) {
        return DrawMap_GetStrategicBuildingKind(unit_type, is_armed);
    }

    if (unit->flags & MOBILE_AIR_UNIT) {
        return STRATEGIC_KIND_AIR;
    }

    return unit_type == CONSTRCT || unit_type == ENGINEER ? STRATEGIC_KIND_BUILDER
           : is_armed                                     ? STRATEGIC_KIND_ARMY
                                                          : STRATEGIC_KIND_OTHER;
}

static StrategicSymbol DrawMap_GetStrategicSymbol(UnitInfo* unit) {
    return {DrawMap_GetStrategicKind(unit), unit->team, unit->x, unit->y, DrawMap_GetUnitHalfSize(unit) / 32, 1};
}

static StrategicSymbol DrawMap_GetStrategicSymbol(const FogMark& mark) {
    return {DrawMap_GetStrategicBuildingKind(mark.unit_type, mark.attack > 0), mark.team,
            mark.grid_x * GFX_MAP_TILE_SIZE + mark.size * GFX_MAP_TILE_SIZE / 2,
            mark.grid_y * GFX_MAP_TILE_SIZE + mark.size * GFX_MAP_TILE_SIZE / 2, mark.size, 1, true};
}

/* The frame of a building that keeps its picture, see StrategicView_DrawFrame(). Its sides come from the map, so that
 * the right side of a building is always the left side of the next one.
 */
static Rect DrawMap_GetStrategicFrame(const StrategicSymbol& symbol) {
    const auto get_grid = [&](int32_t middle) {
        /* the middle of a large building is not exactly on the corner of its squares */
        return (middle - symbol.squares * GFX_MAP_TILE_SIZE / 2 + GFX_MAP_TILE_SIZE / 2) / GFX_MAP_TILE_SIZE;
    };
    const auto get_pixel = [](int32_t grid, int32_t offset) {
        return (grid * GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - offset;
    };
    const int32_t grid_x = get_grid(symbol.x);
    const int32_t grid_y = get_grid(symbol.y);

    return {get_pixel(grid_x, Gfx_MapWindowUlx), get_pixel(grid_y, Gfx_MapWindowUly),
            get_pixel(grid_x + symbol.squares, Gfx_MapWindowUlx) + 1,
            get_pixel(grid_y + symbol.squares, Gfx_MapWindowUly) + 1};
}

/* the part of the zone in the frame of a building: its picture ends there */
static Rect DrawMap_GetStrategicPictureZone(const StrategicSymbol& symbol, const Rect& zone) {
    const Rect frame = DrawMap_GetStrategicFrame(symbol);

    return {std::max(frame.ulx, zone.ulx), std::max(frame.uly, zone.uly), std::min(frame.lrx, zone.lrx),
            std::min(frame.lry, zone.lry)};
}

/* true when the tables had to be made, for the first time or for the palette of another world */
static bool DrawMap_UpdateStrategicTints() {
    std::vector<uint8_t> palette(WindowManager_ColorPalette,
                                 WindowManager_ColorPalette + PALETTE_STRIDE * PALETTE_SIZE);

    /* the animated colors change all the time, Color_MapColor() does not pick them either */
    std::fill(palette.begin() + 9 * PALETTE_STRIDE, palette.begin() + 32 * PALETTE_STRIDE, 0);
    std::fill(palette.begin() + 96 * PALETTE_STRIDE, palette.begin() + 128 * PALETTE_STRIDE, 0);

    if (palette == DrawMap_StrategicTintPalette) {
        return false;
    }

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX; ++team) {
        const uint8_t* const team_color =
            &WindowManager_ColorPalette[ResourceManager_GetTeamDisplayColor(team) * PALETTE_STRIDE];

        for (int32_t i = 0; i < PALETTE_SIZE; ++i) {
            const uint8_t* const color = &WindowManager_ColorPalette[i * PALETTE_STRIDE];
            const auto mix = [&](int32_t channel) {
                return static_cast<Color>((color[channel] * (100 - DrawMap_StrategicTintPercent) +
                                           team_color[channel] * DrawMap_StrategicTintPercent) /
                                          100);
            };

            DrawMap_StrategicTints[team][i] =
                Color_MapColor(WindowManager_ColorPalette, mix(0), mix(1), mix(2), false);
        }
    }

    DrawMap_StrategicTintPalette = std::move(palette);

    return true;
}

void DrawMap_UpdateStrategicView() {
    const int32_t tile_size = DrawMap_GetStatusMarkTileSize();
    const bool is_on = GameManager_GameState != GAME_STATE_7_SITE_SELECT && tile_size <= STRATEGICVIEW_TILE_SIZE &&
                       ResourceManager_GetSettings()->GetNumericValue("strategic_view", 1) != 0;
    std::vector<StrategicSymbol> units;

    if (is_on != DrawMap_IsStrategicView) {
        /* a new zoom level draws the whole map anyway, the switch of the setting does not */
        DrawMap_IsStrategicView = is_on;
        GameManager_UpdateDrawBounds();
    }

    if (is_on) {
        if (DrawMap_UpdateStrategicTints()) {
            GameManager_UpdateDrawBounds();
        }

        for (auto* list :
             {&UnitsManager_StationaryUnits, &UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
            for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
                UnitInfo* unit = it->Get();

                /* as UnitInfoGroup::IsRelevant() */
                if (DrawMap_IsStrategicUnit(unit) && !(unit->flags & CONNECTOR_UNIT) &&
                    unit->GetOrder() != ORDER_IDLE &&
                    (unit->IsVisibleToTeam(GameManager_PlayerTeam) || GameManager_MaxSpy)) {
                    units.push_back(DrawMap_GetStrategicSymbol(unit));
                }
            }
        }

        for (const DrawMap_FogPicture& picture : DrawMap_FogPictures) {
            if (!picture.mark.IsMine() && !DrawMap_IsFogConnector(picture.mark)) {
                units.push_back(DrawMap_GetStrategicSymbol(picture.mark));
            }
        }
    }

    std::vector<StrategicSymbol> symbols = StrategicView_GetSymbols(std::move(units), tile_size);

    for (const StrategicSymbol& symbol : StrategicView_GetChanges(DrawMap_StrategicSymbols, symbols)) {
        const Rect area = StrategicView_GetBounds(symbol, tile_size);
        Rect bounds;

        /* one pixel more on each side for the rounding between map and screen, and the last line of a frame */
        bounds.ulx = symbol.x + ((area.ulx - 1) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR;
        bounds.uly = symbol.y + ((area.uly - 1) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR;
        bounds.lrx = symbol.x + ((area.lrx + 2) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR;
        bounds.lry = symbol.y + ((area.lry + 2) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR;

        GameManager_AddDrawBounds(&bounds);
    }

    DrawMap_StrategicSymbols = std::move(symbols);
}

/* the symbols over one dirty zone */
static void DrawMap_RenderStrategicSymbols(UnitInfoGroup* group) {
    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const int32_t tile_size = DrawMap_GetStatusMarkTileSize();
    Rect clip = *group->GetBounds2();

    clip.ulx = std::max(clip.ulx, 0);
    clip.uly = std::max(clip.uly, 0);
    clip.lrx = std::min(clip.lrx, static_cast<int32_t>(WindowManager_MapWidth));
    clip.lry = std::min(clip.lry, static_cast<int32_t>(WindowManager_MapHeight));

    for (const StrategicSymbol& symbol : DrawMap_StrategicSymbols) {
        const int32_t x = (symbol.x * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx;
        const int32_t y = (symbol.y * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly;
        const ColorIndex team_color = ResourceManager_GetTeamDisplayColor(symbol.team);
        const ColorIndex color =
            symbol.is_memory ? ResourceManager_DarkeningColorIndexTable[team_color] : team_color;

        if (StrategicView_HasPicture(symbol.kind, tile_size)) {
            StrategicView_DrawFrame(DrawMap_GetStrategicFrame(symbol), window->buffer, window->width, clip, color,
                                    DrawMap_StrategicTints[symbol.team].data());

        } else {
            StrategicView_Draw(symbol, tile_size, window->buffer, window->width, clip, x, y, color, COLOR_BLACK);
        }
    }
}

static void DrawMap_RenderUnitSelector(UnitInfoGroup* group, UnitInfo* unit) {
    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const bool is_large = (unit->flags & BUILDING) || ConstructorBlocks_IsWaitingInBlock(unit);
    const int32_t unit_size = is_large ? 64 : 32;

    GameManager_DrawUnitSelector(
        window->buffer, window->width,
        ((unit->x - unit_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx + 1,
        ((unit->y - unit_size) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly + 1,
        group->GetBounds2()->ulx, group->GetBounds2()->uly, group->GetBounds2()->lrx - 1, group->GetBounds2()->lry - 1,
        Gfx_MapScalingFactor, is_large, true);
}

void DrawMap_RenderUnit(UnitInfoGroup* group, UnitInfo* unit, bool mode) {
    if (DrawMap_IsStrategicUnit(unit)) {
        /* drawn by DrawMap_RenderStrategicSymbols(), only the picture of a building and the selection stay */
        if ((unit->flags & STATIONARY) && !(unit->flags & CONNECTOR_UNIT)) {
            const StrategicSymbol symbol = DrawMap_GetStrategicSymbol(unit);

            if (StrategicView_HasPicture(symbol.kind, DrawMap_GetStatusMarkTileSize())) {
                Rect zone = DrawMap_GetStrategicPictureZone(symbol, *group->GetBounds2());

                if (zone.ulx < zone.lrx && zone.uly < zone.lry) {
                    unit->Render(&zone);
                }
            }
        }

        if ((unit->flags & SELECTABLE) && GameManager_IsInsideMapView(unit) && GameManager_SelectedUnit != nullptr &&
            GameManager_SelectedUnit->GetUnitList() &&
            unit->GetUnitList() == GameManager_SelectedUnit->GetUnitList()) {
            DrawMap_RenderColorsDisplay(unit);
        }

        if (GameManager_SelectedUnit == unit) {
            DrawMap_RenderUnitSelector(group, unit);
        }

        return;
    }

    const int32_t mark_color = DrawMap_GetMarkColor(unit);
    /* an idle builder gets its stripes on its own picture only, not on the whole square */
    const bool mark_picture_only = mark_color >= 0 && DrawMap_IsIdleBuilder(unit);
    std::vector<uint8_t> before;

    if (mark_picture_only) {
        /* the shadow goes first and counts as background, so that only the unit itself gets the stripes */
        if (mode) {
            unit->RenderOwnShadow(group->GetBounds2());
        }

        before = DrawMap_SaveMarkerArea(DrawMap_GetMarkerArea(group, unit));

        unit->Render(group->GetBounds2());

    } else if (mode) {
        unit->RenderWithConnectors(group->GetBounds2());

    } else {
        unit->Render(group->GetBounds2());
    }

    /* the hatch of large debris shows beside the unit that stands on one of its squares */
    const bool is_covered = mark_color >= 0 && unit->GetUnitType() == SMLRUBLE && DrawMap_IsRubbleCovered(unit);

    if (mark_color >= 0 && !is_covered && !DrawMap_IsRubbleFlashedOff(unit)) {
        DrawMap_RenderMarker(group, unit, static_cast<Color>(mark_color), mark_picture_only ? &before : nullptr);
    }

    if ((DrawMap_MarkUpgradableBuildings || DrawMap_MarkUpgradableUnits) && DrawMap_HasUpgradeMarker(unit)) {
        DrawMap_RenderUpgradeArrow(group, unit);
    }

    /* in range of an enemy: a blinking target mark in the upper left corner */
    if (DrawMap_IsInRangeMarked(unit) && !DrawMap_IsFastBlinkOffPhase()) {
        DrawMap_RenderTargetMark(group, unit);
    }

    /* lost production on a mining station (item 48) */
    if (DrawMap_MarkLostProduction) {
        DrawMap_RenderCargoMarks(group, unit);
    }

    /* storage bars (item 59) and the auto badge (item 60) */
    if (DrawMap_StorageBarBuildings || DrawMap_StorageBarUnits) {
        DrawMap_RenderStorageBars(group, unit);
    }

    const bool has_auto_badge = DrawMap_AutoBadge && DrawMap_HasAutoBadge(unit);

    if (has_auto_badge) {
        DrawMap_RenderBadge(group, unit, DrawMap_AutoBadgeGlyph, 0, DrawMap_ColorAutoBadge);
    }

    const bool has_ignored_badge = DrawMap_HasIgnoredBadge(unit);

    if (has_ignored_badge) {
        DrawMap_RenderBadge(group, unit, DrawMap_IgnoredBadgeGlyph, has_auto_badge ? 1 : 0, DrawMap_ColorIgnoredBadge);
    }

    if (const std::string_view letters = DrawMap_GetShownSentryLetters(unit); !letters.empty()) {
        DrawMap_RenderSentryLetters(group, unit, letters, (has_auto_badge ? 1 : 0) + (has_ignored_badge ? 1 : 0));
    }

    if (const int32_t countdown = DrawMap_GetBuildCountdownTurns(unit); countdown > 0) {
        DrawMap_RenderBuildCountdown(group, unit, countdown);
    }

    if ((unit->flags & SELECTABLE) && GameManager_IsInsideMapView(unit)) {
        if (unit->team == GameManager_PlayerTeam &&
            (unit->GetOrderState() == ORDER_STATE_NEW_ORDER ||
             unit->GetOrderState() == ORDER_STATE_MOVE_GETTING_PATH) &&
            unit->path == nullptr) {
            DrawMap_RenderWaitBulb(unit);
        }

        if (GameManager_DisplayButtonColors || GameManager_DisplayButtonStatus || GameManager_DisplayButtonHits ||
            GameManager_DisplayButtonAmmo) {
            DrawMap_RenderUnitDisplays(group, unit);
        }

        if (GameManager_SelectedUnit != nullptr && GameManager_SelectedUnit->GetUnitList()) {
            if (unit->GetUnitList() == GameManager_SelectedUnit->GetUnitList()) {
                DrawMap_RenderColorsDisplay(unit);
            }
        }
    }

    if (unit->team == GameManager_PlayerTeam) {
        DrawMap_RenderNamesDisplay(unit);
    }

    if (GameManager_SelectedUnit == unit) {
        DrawMap_RenderUnitSelector(group, unit);
    }
}

void DrawMap_RenderMiniMapUnitList(SmartList<UnitInfo>* units) {
    for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
        if (((*it).IsVisibleToTeam(GameManager_PlayerTeam) || GameManager_MaxSpy) &&
            (Gfx_ZoomLevel > 4 || !((*it).flags & GROUND_COVER)) && (*it).GetOrder() != ORDER_IDLE &&
            ((*it).flags & SELECTABLE) &&
            (!GameManager_DisplayButtonMinimapTnt || ((*it).flags & (HAS_FIRING_SPRITE | FIRES_MISSILES)))) {
            const int32_t color = ResourceManager_GetTeamDisplayColor((*it).team);

            int32_t grid_x{(*it).grid_x};
            int32_t grid_y{(*it).grid_y};

            if (GameManager_DisplayButtonMinimap2x && !((*it).flags & BUILDING)) {
                SDL_assert(grid_x >= 0 && grid_x < ResourceManager_MapSize.x);
                SDL_assert(grid_y >= 0 && grid_y < ResourceManager_MapSize.y);

                ResourceManager_MinimapUnits[grid_y * ResourceManager_MapSize.x + grid_x] = color;

            } else {
                grid_x = std::min<int32_t>(grid_x, ResourceManager_MapSize.x - 2);
                grid_y = std::min<int32_t>(grid_y, ResourceManager_MapSize.y - 2);

                SDL_assert(grid_x >= 0 && grid_y >= 0);

                ResourceManager_MinimapUnits[grid_y * ResourceManager_MapSize.x + grid_x] = color;
                ResourceManager_MinimapUnits[grid_y * ResourceManager_MapSize.x + grid_x + 1] = color;
                ResourceManager_MinimapUnits[(grid_y + 1) * ResourceManager_MapSize.x + grid_x] = color;
                ResourceManager_MinimapUnits[(grid_y + 1) * ResourceManager_MapSize.x + grid_x + 1] = color;
            }
        }
    }
}

/* a remembered building is one dark dot, below the units */
static void DrawMap_RenderMiniMapFogMarks() {
    for (const DrawMap_FogPicture& picture : DrawMap_FogPictures) {
        const FogMark& mark = picture.mark;

        if (!DrawMap_IsFogConnector(mark) &&
            (!GameManager_DisplayButtonMinimapTnt ||
             (ResourceManager_GetUnit(mark.unit_type).GetFlags() & (HAS_FIRING_SPRITE | FIRES_MISSILES)))) {
            ResourceManager_MinimapUnits[mark.grid_y * ResourceManager_MapSize.x + mark.grid_x] =
                ResourceManager_DarkeningColorIndexTable[ResourceManager_GetTeamDisplayColor(mark.team)];
        }
    }
}

void DrawMap_RenderMiniMap() {
    DrawMap_RenderMiniMapFogMarks();
    DrawMap_RenderMiniMapUnitList(&UnitsManager_StationaryUnits);
    DrawMap_RenderMiniMapUnitList(&UnitsManager_MobileLandSeaUnits);
    DrawMap_RenderMiniMapUnitList(&UnitsManager_MobileAirUnits);

    GameManager_RenderMinimapAttackMarkers();
}

void DrawMap_RenderUnits() {
    UnitInfoGroup group;
    WindowInfo* window;

    window = WindowManager_GetWindow(WINDOW_MAIN_MAP);

    Gfx_MapWindowBuffer = window->buffer;

    for (int32_t i = DrawMap_DirtyRectangles.GetCount() - 1; i >= 0; --i) {
        group.ProcessDirtyZone(DrawMap_DirtyRectangles[i]);

        if (DrawMap_IsStrategicView) {
            DrawMap_RenderStrategicSymbols(&group);
        }
    }

    if (GameManager_RenderMinimapDisplay) {
        DrawMap_RenderMiniMap();
    }
}

void DrawMap_RenderMapTile(int32_t ulx, int32_t uly, Rect bounds, uint8_t* buffer) {
    const int32_t position_x = (bounds.ulx * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx;
    const int32_t position_y = (bounds.uly * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly;

    Gfx_MapWindowBuffer =
        &buffer[position_y * WindowManager_GetWidth(WindowManager_GetWindow(WINDOW_MAIN_WINDOW)) + position_x];

    if (ResourceManager_DisableEnhancedGraphics) {
        Gfx_DecodeMapTile(&bounds, GFX_MAP_TILE_SIZE / 2, ResourceManager_MapSize.x * uly + ulx, 10);

    } else {
        Gfx_DecodeMapTile(&bounds, GFX_MAP_TILE_SIZE, ResourceManager_MapSize.x * uly + ulx, 12);
    }
}

/* a grid line is emphasized when the column or row it starts is of the parity that the preference picks, by the map
 * position so that the pattern stays put while scrolling
 */
static bool DrawMap_IsGridLineEmphasized(int32_t grid_position) {
    return DrawMap_GridEmphasis > 0 && (grid_position & 1) == DrawMap_GridEmphasis - 1;
}

/* emphasized lines are two pixels thick once a square is at least 32 pixels wide */
static int32_t DrawMap_GetGridLineThickness(bool is_emphasized) {
    return (is_emphasized && Gfx_ZoomLevel >= 32) ? 2 : 1;
}

/* While the grid emphasis is on, the lines that are not emphasized are dotted, one pixel on and one off, so that the
 * two kinds are easy to tell apart. The dots follow the map position, not the window, so that the pieces of a line
 * that dirty zones draw at different times still line up and the pattern stays put while scrolling.
 */
static bool DrawMap_IsGridLineDotted(bool is_emphasized) { return DrawMap_GridEmphasis > 0 && !is_emphasized; }

/* a vertical grid line kept to the pixel bounds being drawn */
void DrawMap_DrawGridLineVertical(WindowInfo* window, const Rect& pixel_bounds, int32_t x, int32_t y1, int32_t y2,
                                  uint8_t color, bool dotted) {
    y1 = std::max(y1, pixel_bounds.uly);
    y2 = std::min(y2, pixel_bounds.lry);

    if (x >= pixel_bounds.ulx && x <= pixel_bounds.lrx && y1 <= y2) {
        if (dotted) {
            for (int32_t y = y1; y <= y2; ++y) {
                if (((y + Gfx_MapWindowUly) & 1) == 0) {
                    window->buffer[y * window->width + x] = color;
                }
            }

        } else {
            draw_line(window->buffer, window->width, x, y1, x, y2, color);
        }
    }
}

/* a horizontal grid line kept to the pixel bounds being drawn */
void DrawMap_DrawGridLineHorizontal(WindowInfo* window, const Rect& pixel_bounds, int32_t y, int32_t x1, int32_t x2,
                                    uint8_t color, bool dotted) {
    x1 = std::max(x1, pixel_bounds.ulx);
    x2 = std::min(x2, pixel_bounds.lrx);

    if (y >= pixel_bounds.uly && y <= pixel_bounds.lry && x1 <= x2) {
        if (dotted) {
            for (int32_t x = x1; x <= x2; ++x) {
                if (((x + Gfx_MapWindowUlx) & 1) == 0) {
                    window->buffer[y * window->width + x] = color;
                }
            }

        } else {
            draw_line(window->buffer, window->width, x1, y, x2, y, color);
        }
    }
}

void DrawMap_RenderSimpleGridOverlay(WindowInfo* window, Rect pixel_bounds, const Rect& grid_bounds) {
    pixel_bounds.ulx = (pixel_bounds.ulx * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx;
    pixel_bounds.uly = (pixel_bounds.uly * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly;
    pixel_bounds.lrx = ((pixel_bounds.lrx - 1) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx;
    pixel_bounds.lry = ((pixel_bounds.lry - 1) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly;

    const int32_t width = grid_bounds.lrx - grid_bounds.ulx;
    const int32_t height = grid_bounds.lry - grid_bounds.uly;

    int32_t position_x =
        ((grid_bounds.ulx * GFX_MAP_TILE_SIZE) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx;
    int32_t position_y =
        ((grid_bounds.uly * GFX_MAP_TILE_SIZE) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly;

    const World* world = ResourceManager_GetActiveWorld();
    const uint8_t color = world ? world->GetGridOverlayColor(SURFACE_TYPE_LAND) : 37;
    const uint8_t emphasis_color = world ? world->GetGridEmphasisColor(SURFACE_TYPE_LAND) : COLOR_BLACK;

    for (int32_t j = 0; j < width; ++j) {
        const bool is_emphasized = DrawMap_IsGridLineEmphasized(grid_bounds.ulx + j);

        for (int32_t i = 0; i < DrawMap_GetGridLineThickness(is_emphasized); ++i) {
            DrawMap_DrawGridLineVertical(window, pixel_bounds, position_x + i, pixel_bounds.uly, pixel_bounds.lry,
                                         is_emphasized ? emphasis_color : color,
                                         DrawMap_IsGridLineDotted(is_emphasized));
        }

        position_x += Gfx_ZoomLevel;
    }

    for (int32_t j = 0; j < height; ++j) {
        const bool is_emphasized = DrawMap_IsGridLineEmphasized(grid_bounds.uly + j);

        for (int32_t i = 0; i < DrawMap_GetGridLineThickness(is_emphasized); ++i) {
            DrawMap_DrawGridLineHorizontal(window, pixel_bounds, position_y + i, pixel_bounds.ulx, pixel_bounds.lrx,
                                           is_emphasized ? emphasis_color : color,
                                           DrawMap_IsGridLineDotted(is_emphasized));
        }

        position_y += Gfx_ZoomLevel;
    }
}

void DrawMap_RenderComplexGridOverlay(WindowInfo* window, Rect pixel_bounds, int32_t grid_x, int32_t grid_y) {
    pixel_bounds.ulx = (pixel_bounds.ulx * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx;
    pixel_bounds.uly = (pixel_bounds.uly * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly;
    pixel_bounds.lrx = ((pixel_bounds.lrx - 1) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx;
    pixel_bounds.lry = ((pixel_bounds.lry - 1) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly;

    const World* world = ResourceManager_GetActiveWorld();

    if (!world) {
        return;
    }

    const uint8_t surface_type = world->GetSurfaceType(grid_x, grid_y);
    const uint8_t color = world->GetGridOverlayColor(surface_type);
    const uint8_t emphasis_color = world->GetGridEmphasisColor(surface_type);

    // Calculate the top-left pixel position of this grid cell
    const int32_t position_x =
        ((grid_x * GFX_MAP_TILE_SIZE) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx;
    const int32_t position_y =
        ((grid_y * GFX_MAP_TILE_SIZE) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly;

    // Draw the top horizontal line
    const bool is_row_emphasized = DrawMap_IsGridLineEmphasized(grid_y);

    for (int32_t i = 0; i < DrawMap_GetGridLineThickness(is_row_emphasized); ++i) {
        DrawMap_DrawGridLineHorizontal(
            window, pixel_bounds, position_y + i, position_x, position_x + static_cast<int32_t>(Gfx_ZoomLevel),
            is_row_emphasized ? emphasis_color : color, DrawMap_IsGridLineDotted(is_row_emphasized));
    }

    // Draw the left vertical line
    const bool is_column_emphasized = DrawMap_IsGridLineEmphasized(grid_x);

    for (int32_t i = 0; i < DrawMap_GetGridLineThickness(is_column_emphasized); ++i) {
        DrawMap_DrawGridLineVertical(
            window, pixel_bounds, position_x + i, position_y, position_y + static_cast<int32_t>(Gfx_ZoomLevel),
            is_column_emphasized ? emphasis_color : color, DrawMap_IsGridLineDotted(is_column_emphasized));
    }
}

void DrawMap_RenderMapTiles(DrawMapBuffer* drawmap, bool display_button_grid) {
    int32_t index;

    index = DrawMap_DirtyRectangles.GetCount();

    if (index > 0) {
        WindowInfo* window{WindowManager_GetWindow(WINDOW_MAIN_MAP)};
        Rect dirty;
        Point point;
        uint8_t** buffer;

        --index;
        dirty = *DrawMap_DirtyRectangles[index];

        for (--index; index >= 0; --index) {
            Rect pixel_bounds = *DrawMap_DirtyRectangles[index];

            dirty.ulx = std::min(dirty.ulx, pixel_bounds.ulx);
            dirty.uly = std::min(dirty.uly, pixel_bounds.uly);
            dirty.lrx = std::max(dirty.lrx, pixel_bounds.lrx);
            dirty.lry = std::max(dirty.lry, pixel_bounds.lry);
        }

        dirty.ulx /= GFX_MAP_TILE_SIZE;
        dirty.uly /= GFX_MAP_TILE_SIZE;
        dirty.lrx =
            std::min<int32_t>((dirty.lrx + GFX_MAP_TILE_SIZE - 1) / GFX_MAP_TILE_SIZE, ResourceManager_MapSize.x);
        dirty.lry =
            std::min<int32_t>((dirty.lry + GFX_MAP_TILE_SIZE - 1) / GFX_MAP_TILE_SIZE, ResourceManager_MapSize.y);

        drawmap->Init(&dirty);

        buffer = drawmap->GetBuffer();

        for (int32_t i = DrawMap_DirtyRectangles.GetCount() - 1; i >= 0; --i) {
            Rect pixel_bounds = *DrawMap_DirtyRectangles[i];
            Rect grid_bounds;

            grid_bounds.ulx = pixel_bounds.ulx / GFX_MAP_TILE_SIZE;
            grid_bounds.uly = pixel_bounds.uly / GFX_MAP_TILE_SIZE;
            grid_bounds.lrx = (pixel_bounds.lrx + GFX_MAP_TILE_SIZE - 1) / GFX_MAP_TILE_SIZE;
            grid_bounds.lry = (pixel_bounds.lry + GFX_MAP_TILE_SIZE - 1) / GFX_MAP_TILE_SIZE;

            grid_bounds.lrx = std::min(grid_bounds.lrx, dirty.lrx);
            grid_bounds.lry = std::min(grid_bounds.lry, dirty.lry);

            for (point.x = grid_bounds.ulx; point.x < grid_bounds.lrx; ++point.x) {
                memset(&buffer[point.x - dirty.ulx][grid_bounds.uly - dirty.uly], 1, grid_bounds.lry - grid_bounds.uly);
            }

            DrawMap_RenderMapTile(grid_bounds.ulx, grid_bounds.uly, pixel_bounds, window->buffer);

            if (display_button_grid) {
                if (ResourceManager_GetSettings()->GetNumericValue("complex_grid_overlay")) {
                    for (point.y = grid_bounds.uly; point.y < grid_bounds.lry; ++point.y) {
                        for (point.x = grid_bounds.ulx; point.x < grid_bounds.lrx; ++point.x) {
                            DrawMap_RenderComplexGridOverlay(window, pixel_bounds, point.x, point.y);
                        }
                    }
                } else {
                    DrawMap_RenderSimpleGridOverlay(window, pixel_bounds, grid_bounds);
                }
            }
        }
    }
}

void DrawMap_RenderSurveyDisplay(DrawMapBuffer* drawmap) {
    Point point;
    Rect bounds;
    uint8_t** buffer;
    int32_t width;
    int32_t height;
    int32_t start_x;

    bounds = *drawmap->GetBounds();
    buffer = drawmap->GetBuffer();
    width = drawmap->GetWidth();
    height = drawmap->GetHeight();

    for (point.y = 0; point.y < height; ++point.y) {
        for (point.x = 0; point.x < width; ++point.x) {
            while (point.x < width && buffer[point.x][point.y] == 0) {
                ++point.x;
            }

            if (point.x < width) {
                start_x = point.x;

                while (point.x < width && buffer[point.x][point.y] == 1) {
                    ++point.x;
                }

                Survey_RenderMarkers(GameManager_PlayerTeam, bounds.ulx + start_x, bounds.uly + point.y,
                                     bounds.ulx + point.x);
            }
        }
    }
}

/* the circle behind the material of debris: the diameter in pixels of a 64 pixel square, and the width of its ring */
static constexpr int32_t DrawMap_RubbleCircleSize{38};
static constexpr int32_t DrawMap_RubbleRingWidth{2};

/* the same for the survey numbers (item 134), and the ring of their Corner style */
static constexpr int32_t DrawMap_SurveyCircleSize{38};
static constexpr int32_t DrawMap_SurveyRingWidth{2};
static constexpr int32_t DrawMap_SurveyThinRingWidth{1};

/* Draws a text with its drawn pixels (not the font box, which has room for descenders below the digits) centered on
 * (center_x, center_y) of the window, with a black outline of one pixel around every pixel of the glyphs (all eight
 * neighbours), clipped to the window. \p scale makes every pixel of the glyphs and of the outline \p scale pixels wide.
 */
static void DrawMap_RenderCenteredOutlinedText(WindowInfo* window, const char* text, double center_x, double center_y,
                                               uint8_t text_color, uint8_t outline_color, int32_t scale = 1) {
    const int32_t text_width = Text_GetWidth(text) + 2;
    const int32_t text_height = Text_GetHeight() + 2;
    /* the glyphs are drawn in one color on a background of another one, the drawn pixels are those that differ */
    const uint8_t background = text_color == 1 ? 2 : 1;
    std::vector<uint8_t> glyphs(static_cast<size_t>(text_width) * text_height, background);

    Text_Blit(&glyphs[text_width + 1], text, text_width - 2, text_width, text_color);

    int32_t min_x = text_width;
    int32_t min_y = text_height;
    int32_t max_x = -1;
    int32_t max_y = -1;

    for (int32_t y = 0; y < text_height; ++y) {
        for (int32_t x = 0; x < text_width; ++x) {
            if (glyphs[y * text_width + x] != background) {
                min_x = std::min(min_x, x);
                max_x = std::max(max_x, x);
                min_y = std::min(min_y, y);
                max_y = std::max(max_y, y);
            }
        }
    }

    if (max_x < 0) {
        return;
    }

    /* x and y are in pixels of the drawing, the glyphs are \p scale times as large as in the font */
    const auto is_glyph = [&](int32_t x, int32_t y) {
        if (x < 0 || y < 0) {
            return false;
        }

        x /= scale;
        y /= scale;

        return x < text_width && y < text_height && glyphs[y * text_width + x] != background;
    };

    const int32_t scaled_min_x = min_x * scale;
    const int32_t scaled_min_y = min_y * scale;
    const int32_t scaled_max_x = (max_x + 1) * scale - 1;
    const int32_t scaled_max_y = (max_y + 1) * scale - 1;

    /* the upper left pixel of the drawn glyphs on the window, so that their middle is at the center */
    const int32_t left = static_cast<int32_t>(std::lround(center_x - (scaled_max_x - scaled_min_x + 1) / 2.0));
    const int32_t top = static_cast<int32_t>(std::lround(center_y - (scaled_max_y - scaled_min_y + 1) / 2.0));
    const int32_t window_width = WindowManager_MapWidth;
    const int32_t window_height = WindowManager_MapHeight;

    /* the outline and the glyphs, \p scale pixels around the box of the glyphs */
    for (int32_t y = scaled_min_y - scale; y <= scaled_max_y + scale; ++y) {
        const int32_t screen_y = top + y - scaled_min_y;

        if (screen_y < 0 || screen_y >= window_height) {
            continue;
        }

        for (int32_t x = scaled_min_x - scale; x <= scaled_max_x + scale; ++x) {
            const int32_t screen_x = left + x - scaled_min_x;

            if (screen_x < 0 || screen_x >= window_width) {
                continue;
            }

            uint8_t* const pixel = &window->buffer[screen_y * window->width + screen_x];

            if (is_glyph(x, y)) {
                *pixel = text_color;
                continue;
            }

            /* a glyph pixel within the outline width, in the eight directions at the width of the outline */
            bool is_outline = false;

            for (int32_t dy = -1; dy <= 1 && !is_outline; ++dy) {
                for (int32_t dx = -1; dx <= 1; ++dx) {
                    if ((dx != 0 || dy != 0) && is_glyph(x + dx * scale, y + dy * scale)) {
                        is_outline = true;

                        break;
                    }
                }
            }

            if (is_outline) {
                *pixel = outline_color;
            }
        }
    }
}

void DrawMap_RenderRing(WindowInfo* window, int32_t ulx, int32_t uly, int32_t diameter, int32_t ring_width,
                        uint8_t color) {
    const int32_t inner = diameter - 2 * ring_width;

    /* the pixels are tested at their centers in doubled coordinates */
    for (int32_t y = std::max(0, -uly); y < diameter && uly + y < WindowManager_MapHeight; ++y) {
        uint8_t* line = &window->buffer[(uly + y) * window->width];

        for (int32_t x = std::max(0, -ulx); x < diameter && ulx + x < WindowManager_MapWidth; ++x) {
            const int32_t dx = 2 * x + 1 - diameter;
            const int32_t dy = 2 * y + 1 - diameter;
            const int32_t distance = dx * dx + dy * dy;

            if (distance <= diameter * diameter && distance > inner * inner) {
                line[ulx + x] = color;
            }
        }
    }
}

void DrawMap_RenderSurveyNumber(WindowInfo* window, int32_t grid_x, int32_t grid_y, int32_t value, uint8_t color) {
    const int32_t tile_size = (GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;
    const double center_x = ((((grid_x * 64 + 32) << 16) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx);
    const double center_y = ((((grid_y * 64 + 32) << 16) / Gfx_MapScalingFactor) - Gfx_MapWindowUly);

    /* the map is drawn behind open dialogs too, which go on with their own font */
    const auto font_index = Text_GetFont();

    /* a large font, the biggest that fits the square, drawn twice as large on the big squares */
    Text_SetFont(Gfx_ZoomLevel >= 48 ? GNW_TEXT_FONT_1 : (Gfx_ZoomLevel >= 32 ? GNW_TEXT_FONT_5 : GNW_TEXT_FONT_2));

    const int32_t scale = Gfx_ZoomLevel >= 48 ? 2 : 1;
    const std::string text = std::to_string(value);
    const int32_t text_width = Text_GetWidth(text.c_str()) * scale;
    const int32_t text_height = Text_GetHeight() * scale;

    /* the ring is about the size of the big survey markers (38 of 64 pixels) and holds the number; it is open inside so
     * that the unit or building on the square stays visible
     */
    const int32_t diameter =
        std::min(tile_size - 2, std::max((DrawMap_SurveyCircleSize * tile_size) / GFX_MAP_TILE_SIZE,
                                         static_cast<int32_t>(std::ceil(std::hypot(text_width, text_height))) + 4));
    const int32_t left = static_cast<int32_t>(std::lround(center_x - diameter / 2.0));
    const int32_t top = static_cast<int32_t>(std::lround(center_y - diameter / 2.0));

    DrawMap_RenderRing(window, left, top, diameter, DrawMap_SurveyRingWidth, color);
    DrawMap_RenderCenteredOutlinedText(window, text.c_str(), center_x, center_y, color, COLOR_BLACK, scale);
    Text_SetFont(font_index);
}

void DrawMap_RenderSurveyCornerNumber(WindowInfo* window, int32_t grid_x, int32_t grid_y, int32_t value,
                                      uint8_t color) {
    const int32_t tile_size = DrawMap_GetStatusMarkTileSize();
    const int32_t ulx =
        ((grid_x * GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx;
    const int32_t uly =
        ((grid_y * GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly;
    const int32_t diameter = (DrawMap_SurveyCircleSize * tile_size) / GFX_MAP_TILE_SIZE;
    const int32_t scale = DrawMap_GetCornerNumberScale();
    const int32_t margin = DrawMap_StatusMarkMargin + 1;
    int32_t lry = uly + tile_size - margin;

    DrawMap_RenderRing(window, ulx + (tile_size - diameter) / 2, uly + (tile_size - diameter) / 2, diameter,
                       DrawMap_SurveyThinRingWidth, color);

    /* the turns left on a building site or a factory stand in the same corner, the number goes above them */
    if (DrawMap_HasCountdownInCorner(grid_x, grid_y)) {
        lry -= DrawMap_DigitHeight * scale + 3;
    }

    DrawMap_RenderCornerNumber(window, value, ulx + tile_size - margin, lry, scale, color, true,
                               Rect{0, 0, WindowManager_MapWidth, WindowManager_MapHeight});
}

void DrawMap_RenderRubbleMaterial(DrawMapBuffer* drawmap, bool survey_displayed) {
    /* like the numbers of the survey markers, only when zoomed in far enough */
    if (!DrawMap_ShowRubbleMaterial || Gfx_ZoomLevel <= 16 || !drawmap->GetBuffer()) {
        return;
    }

    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const Rect* bounds = drawmap->GetBounds();
    uint8_t** buffer = drawmap->GetBuffer();
    const int32_t tile_size = (GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;

    const auto font_index = Text_GetFont();

    /* about the size of the numbers of the survey markers */
    Text_SetFont(Gfx_ZoomLevel >= 48 ? GNW_TEXT_FONT_1 : (Gfx_ZoomLevel >= 32 ? GNW_TEXT_FONT_5 : GNW_TEXT_FONT_2));

    for (auto it = UnitsManager_GroundCoverUnits.Begin(), it_end = UnitsManager_GroundCoverUnits.End(); it != it_end;
         ++it) {
        UnitInfo* unit = it->Get();

        if (!DrawMap_IsScavengeableRubble(unit)) {
            continue;
        }

        /* the number goes on the upper left square of large rubble */
        const int32_t grid_x = unit->grid_x;
        const int32_t grid_y = unit->grid_y;

        if (grid_x < bounds->ulx || grid_x >= bounds->lrx || grid_y < bounds->uly || grid_y >= bounds->lry ||
            !buffer[grid_x - bounds->ulx][grid_y - bounds->uly]) {
            continue;
        }

        /* A survey marker that shows a value on the square wins. The survey display also marks surveyed squares that
         * hold nothing with an empty circle of the size of the debris circle, which the debris circle replaces.
         */
        if (survey_displayed && Survey_IsMarkerShown(GameManager_PlayerTeam, grid_x, grid_y) &&
            (ResourceManager_CargoMap[ResourceManager_MapSize.x * grid_y + grid_x] & CARGO_MASK) > 0) {
            continue;
        }

        int32_t ulx = ((grid_x * GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx;
        int32_t uly = ((grid_y * GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly;

        /* Text cannot be clipped, a square only partly in view keeps its number until it is fully in view. The
         * squares at the right and bottom edge of the map never are, by the rounding of the zoom they reach a pixel or
         * two past the window even when the view is scrolled as far as it goes: those few pixels move the number in.
         */
        constexpr int32_t rounding_slack{3};

        if (ulx < -rounding_slack || uly < -rounding_slack ||
            ulx + tile_size > WindowManager_MapWidth + rounding_slack ||
            uly + tile_size > WindowManager_MapHeight + rounding_slack || tile_size > WindowManager_MapWidth ||
            tile_size > WindowManager_MapHeight) {
            continue;
        }

        ulx = std::clamp(ulx, 0, WindowManager_MapWidth - tile_size);
        uly = std::clamp(uly, 0, WindowManager_MapHeight - tile_size);

        /* the number is small and in the corner, without the ring */
        if (DrawMap_IsRubbleCovered(unit)) {
            const int32_t margin = DrawMap_StatusMarkMargin + 1;

            DrawMap_RenderCornerNumber(window, unit->storage, ulx + tile_size - margin, uly + tile_size - margin,
                                       DrawMap_GetCornerNumberScale(), static_cast<uint8_t>(DrawMap_ColorDebris), true,
                                       Rect{0, 0, WindowManager_MapWidth, WindowManager_MapHeight});

            continue;
        }

        const std::string text = std::to_string(unit->storage);

        const int32_t text_width = Text_GetWidth(text.c_str());
        const int32_t text_height = Text_GetHeight();

        /* In the size of a big survey marker (RAWMSK0 is 38 pixels of a 64 pixel square), centered on the square, but
         * large enough for the number to fit.
         */
        const int32_t diameter =
            std::min(tile_size, std::max((DrawMap_RubbleCircleSize * tile_size) / GFX_MAP_TILE_SIZE,
                                         static_cast<int32_t>(std::ceil(std::hypot(text_width, text_height))) + 4));
        const int32_t circle_ulx = ulx + (tile_size - diameter) / 2;
        const int32_t circle_uly = uly + (tile_size - diameter) / 2;

        /* in the off half of a flash the number turns black with an outline in the debris color */
        const bool inverted = DrawMap_IsRubbleFlashedOff(unit);
        const uint8_t outline_color = inverted ? static_cast<uint8_t>(DrawMap_ColorDebris) : COLOR_BLACK;
        const uint8_t text_color = inverted ? COLOR_BLACK : static_cast<uint8_t>(DrawMap_ColorDebris);

        /* a ring in the debris color, open inside so that the units on the debris stay visible */
        DrawMap_RenderRing(window, circle_ulx, circle_uly, diameter, DrawMap_RubbleRingWidth,
                           static_cast<uint8_t>(DrawMap_ColorDebris));

        DrawMap_RenderCenteredOutlinedText(window, text.c_str(), circle_ulx + diameter / 2.0,
                                           circle_uly + diameter / 2.0, text_color, outline_color);
    }

    Text_SetFont(font_index);
}

void DrawMap_RedrawDirtyZones() {
    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    Rect bounds;

    if (GameManager_SelectedUnit != nullptr) {
        DrawMap_RedrawUnit(&*GameManager_SelectedUnit, &DrawMap_Callback2);
    }

    for (int32_t i = DrawMap_DirtyRectangles.GetCount() - 1; i >= 0; --i) {
        bounds = *DrawMap_DirtyRectangles[i];

        bounds.ulx = (bounds.ulx * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx;
        bounds.uly = (bounds.uly * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly;
        bounds.lrx = ((bounds.lrx - 1) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx;
        bounds.lry = ((bounds.lry - 1) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly;

        bounds.ulx += window->window.ulx;
        bounds.uly += window->window.uly;
        bounds.lrx += window->window.ulx;
        bounds.lry += window->window.uly;

        SDL_assert(bounds.ulx >= 0 && bounds.uly >= 0 &&
                   bounds.lrx < WindowManager_GetWidth(WindowManager_GetWindow(WINDOW_MAIN_WINDOW)) &&
                   bounds.lry < WindowManager_GetHeight(WindowManager_GetWindow(WINDOW_MAIN_WINDOW)));
        SDL_assert(bounds.ulx <= bounds.lrx && bounds.uly <= bounds.lry);

        win_draw_rect(window->id, &bounds);
    }

    DrawMap_DirtyRectangles.Clear();

    const int32_t map_width = ResourceManager_MapSize.x * Gfx_ZoomLevel;
    const int32_t map_height = ResourceManager_MapSize.y * Gfx_ZoomLevel;

    if (GameManager_LastZoomLevel != Gfx_ZoomLevel) {
        if (WindowManager_MapWidth > map_width) {
            bounds.ulx = map_width;
            bounds.uly = 0;
            bounds.lrx = WindowManager_MapWidth - 1;
            bounds.lry = WindowManager_MapHeight - 1;

            buf_to_buf(&ResourceManager_MainmapBgImage[map_width], WindowManager_MapWidth - map_width,
                       WindowManager_MapHeight, WindowManager_MapWidth, &window->buffer[bounds.ulx], window->width);

            bounds.ulx += window->window.ulx;
            bounds.uly += window->window.uly;
            bounds.lrx += window->window.ulx;
            bounds.lry += window->window.uly;

            win_draw_rect(window->id, &bounds);
        }

        if (WindowManager_MapHeight > map_height) {
            bounds.ulx = 0;
            bounds.uly = map_height;
            bounds.lrx = WindowManager_MapWidth - 1;
            bounds.lry = WindowManager_MapHeight - 1;

            buf_to_buf(&ResourceManager_MainmapBgImage[map_height * WindowManager_MapWidth], WindowManager_MapWidth,
                       WindowManager_MapHeight - map_height, WindowManager_MapWidth,
                       &window->buffer[bounds.uly * window->width], window->width);

            bounds.ulx += window->window.ulx;
            bounds.uly += window->window.uly;
            bounds.lrx += window->window.ulx;
            bounds.lry += window->window.uly;

            win_draw_rect(window->id, &bounds);
        }

        GameManager_LastZoomLevel = Gfx_ZoomLevel;
    }
}

bool DrawMap_IsInsideBounds(Rect* bounds) {
    Rect dirty;

    for (int32_t i = DrawMap_DirtyRectangles.GetCount() - 1; i >= 0; --i) {
        dirty = *DrawMap_DirtyRectangles[i];

        if (bounds->lrx > dirty.ulx && bounds->ulx < dirty.lrx && bounds->lry > dirty.uly && bounds->uly < dirty.lry) {
            return 1;
        }
    }

    return false;
}

void DrawMap_ClearDirtyZones() { DrawMap_DirtyRectangles.Clear(); }
