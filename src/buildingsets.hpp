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

#ifndef BUILDINGSETS_HPP
#define BUILDINGSETS_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "resourcetable.hpp"

class UnitInfo;

/* Custom Building Sets / Blueprints (item 191):
 * - Press HOTKEY_BUILDING_SET (F10 by default) on the map to start recording; select friendly buildings in order;
 *   press the hotkey again to prompt for a name and save the set persistently to <pref>/building_sets.json.
 * - On a builder's build screen, the "Sets" button to the right of the up/down arrows toggles between normal buildings
 *   and saved sets for that builder type (ENGINEER or CONSTRCT).
 * - Choosing a set (via Done, Path, or Square) constructs the buildings in recorded order with the first building at
 *   the builder's current square and subsequent buildings at their recorded relative offsets, skipping any blocked
 *   building and continuing the rest.
 */

struct BuildingSetItem {
    ResourceID unit_type;
    int32_t dx;
    int32_t dy;
};

struct BuildingSet {
    std::string name;
    ResourceID builder_type; /* ENGINEER or CONSTRCT */
    std::vector<BuildingSetItem> items;
};

/* Returns all saved building sets for \p builder_type (ENGINEER or CONSTRCT), loading from disk on first call. */
[[nodiscard]] std::vector<BuildingSet> BuildingSets_GetForBuilder(ResourceID builder_type);

/* Recording mode toggled by HOTKEY_BUILDING_SET on the map. */
[[nodiscard]] bool BuildingSets_IsRecording();
void BuildingSets_ToggleRecording(UnitInfo* selected_unit);
void BuildingSets_OnUnitSelected(UnitInfo* unit);
void BuildingSets_CancelRecording();

/* Starts building \p set with \p unit at its current square, with \p build_rate and \p build_mode (0=Done, 1=Path,
 * 2=Square). Returns true if at least one building was queued.
 */
bool BuildingSets_Begin(UnitInfo* unit, const BuildingSet& set, int32_t build_rate, int32_t build_mode);
void BuildingSets_End(const UnitInfo* unit);
[[nodiscard]] bool BuildingSets_IsActive(const UnitInfo* unit);

/* item 245: the buildings the unit's building set still has to start (upper left square, 1 or 2 squares wide), not the
 * one it builds now; empty when the unit has no set under way
 */
struct BuildingSetSite {
    int32_t x;
    int32_t y;
    int32_t size;
};

[[nodiscard]] std::vector<BuildingSetSite> BuildingSets_GetRemainingSites(const UnitInfo* unit);

/* Advances active building-set jobs each game tick. */
void BuildingSets_Tick();

/* Save/load/clear of active in-progress building-set jobs (extensions["building_sets_active"]). */
void BuildingSets_ClearActive();
[[nodiscard]] std::string BuildingSets_SaveState();
bool BuildingSets_LoadState(const std::string& text);

#endif /* BUILDINGSETS_HPP */
