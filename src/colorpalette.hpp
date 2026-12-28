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

#ifndef COLORPALETTE_HPP
#define COLORPALETTE_HPP

#include <array>
#include <cstdint>

#include "color.h"

/* The colors of the map overlays and the colors on offer for them. A color is a palette index kept in a setting of the
 * PREFERENCES section; the Displays dialog (aisettingsmenu.cpp) has a color button on each row that has a color, it
 * opens the grid of ColorPalette_Colors.
 */

/* One overlay: the setting that holds its palette index and the index it has by default. */
struct OverlayColor {
    const char* setting_key;
    int32_t default_color;
};

/* the overlays in the order of ColorPalette_Overlays */
enum OverlayColorIndex : int32_t {
    OVERLAY_COLOR_OFF_BUILDINGS,
    OVERLAY_COLOR_OFF_GENERATORS,
    OVERLAY_COLOR_DEBRIS,
    OVERLAY_COLOR_IDLE_BUILDERS,
    OVERLAY_COLOR_IDLE_ENGINEERS,
    OVERLAY_COLOR_IDLE_SURVEYORS,
    OVERLAY_COLOR_UPGRADABLE_BUILDINGS,
    OVERLAY_COLOR_UPGRADABLE_UNITS,
    OVERLAY_COLOR_IN_RANGE,
    OVERLAY_COLOR_HIDDEN_IN_RANGE,
    OVERLAY_COLOR_STORAGE_BUILDINGS,
    OVERLAY_COLOR_STORAGE_UNITS,
    OVERLAY_COLOR_AUTO_BADGE,
    OVERLAY_COLOR_AUTO_AREA,
    OVERLAY_COLOR_FOLLOW_LINE,
    OVERLAY_COLOR_RALLY_POINT,
    OVERLAY_COLOR_ATTACK_MARKERS,
    OVERLAY_COLOR_RANGE_OWN_GROUND,
    OVERLAY_COLOR_RANGE_OWN_AIR,
    OVERLAY_COLOR_RANGE_OWN_SCAN,
    OVERLAY_COLOR_RANGE_ENEMY_GROUND,
    OVERLAY_COLOR_RANGE_ENEMY_AIR,
    OVERLAY_COLOR_RANGE_ENEMY_SCAN,
    OVERLAY_COLOR_IGNORED_BADGE,
    OVERLAY_COLOR_SENTRY_BADGE,
    OVERLAY_COLOR_BUILD_COUNTDOWN,
    OVERLAY_COLOR_FULL_STORAGE,
    OVERLAY_COLOR_BUILD_LINES,
    OVERLAY_COLOR_COUNT
};

inline constexpr std::array<OverlayColor, OVERLAY_COLOR_COUNT> ColorPalette_Overlays{{
    {"color_off_buildings", COLOR_RED},
    {"color_off_generators", COLOR_RED},
    {"color_debris", COLOR_BLUE},
    {"color_idle_builders", COLOR_YELLOW}, /* idle constructors, the name of the setting is older */
    {"color_idle_engineers", 5},           /* amber, a bright orange */
    {"color_idle_surveyors", 45},          /* purple */
    {"color_upgradable", COLOR_GREEN}, /* upgradable buildings, the name of the setting is older */
    {"color_upgradable_units", COLOR_GREEN},
    {"color_in_range", COLOR_RED},  /* units in range of an enemy, they blink */
    {"color_hidden_in_range", 48},  /* light blue, units in range of an enemy that does not see them */
    {"color_storage_buildings", 3}, /* blue, the storage bars of buildings */
    {"color_storage_units", 241},   /* lavender, the storage bars of units */
    {"color_auto_badge", 44},       /* white, the A on auto units */
    /* the work area outline of an auto unit and the line from a follower to the unit it follows */
    {"color_auto_area", COLOR_YELLOW},
    {"color_follow_line", COLOR_YELLOW},
    {"color_rally_point", 44},           /* white, the line to the rally point of a factory and its flag */
    {"color_attack_markers", COLOR_RED}, /* the "under attack" marks of the minimap */
    /* the range circles of your units held with their keys, and those of the Range and Scan buttons of the panel */
    {"color_range_own_ground", COLOR_RED},
    {"color_range_own_air", COLOR_CHROME_YELLOW},
    {"color_range_own_scan", COLOR_YELLOW},
    /* The enemy circles differ from yours. The grid color that is farthest from the terrain of all four planets
     * (measured against the tile pixels of GREEN_1, DESERT_1, SNOW_1 and CRATER_1): 43 is a deep red that stays apart
     * from the bright red of yours, 45 a purple that no terrain has, 51 a teal blue; the lighter blues 48 and 49 are
     * almost the color of snow and of desert shadows.
     */
    {"color_range_enemy_ground", 43},
    {"color_range_enemy_air", 45},
    {"color_range_enemy_scan", 51},
    {"color_ignored_badge", COLOR_YELLOW}, /* the i on ignored units (item 262) */
    {"color_sentry_badge", COLOR_GREEN},   /* the U, B or UB on units and turrets on sentry (item 260) */
    /* The turns left on building sites and factories. Of the colors on offer red orange is the farthest from the tan,
     * green and yellow of the survey numbers, which can stand on the same square; the blues are too dark on concrete.
     */
    {"color_build_countdown", COLOR_RED_ORANGE},
    {"color_full_storage", COLOR_RED},  /* the FULL badge of the stores */
    {"color_build_lines", COLOR_GREEN}, /* the squares and sites a builder still has to build and their numbers */
}};

/* The colors on offer, 32 bright and distinct palette indices: pure and warm colors first, then greens, blues and
 * purples, then browns and pinks, then white, greys, black and tans.
 *
 * Only palette entries that look the same everywhere can be offered. The planet palettes of the WRL files replace the
 * entries 64 to 159 (see World::LoadTilesAndMetadata), the entries 9 to 31 are colour cycled (water, lava, lights, see
 * World::InitColorCycles) and 96 to 127 of the planets cycle as well. The fixed range of the palette of the game
 * screens is therefore 0 to 8, 32 to 63 and 160 to 255, which is also where the colors of the teams come from. All
 * entries below are in it.
 */
inline constexpr std::array<uint8_t, 32> ColorPalette_Colors{
    1,   7,   5,   4,  8,   2,   32,  47, /* red, red orange, amber, yellow, pale yellow, green, lime */
    233, 235, 48,  3,  51,  243, 241, 45, /* pale green, green, light blue, blue, dark blue, indigo, lavender, purple */
    56,  225, 229, 43, 42,  41,  40,  49, /* salmon, pink, brick, orange, rust, gold, olive, steel blue */
    44,  6,   216, 0,  188, 164, 212, 223}; /* white, blue grey, grey, black, tan, pale tan, dark grey, brown */

#endif /* COLORPALETTE_HPP */
