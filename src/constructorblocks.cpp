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

#include "constructorblocks.hpp"

#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "unit.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

bool ConstructorBlocks_IsBlockType(ResourceID unit_type) {
    return (unit_type == ROAD && ConstructorRoads_IsOn()) || (unit_type == WTRPLTFM && ConstructorPlatforms_IsOn());
}

bool ConstructorBlocks_IsBlock(const UnitInfo* builder, ResourceID unit_type) {
    return builder->GetUnitType() == CONSTRCT && ConstructorBlocks_IsBlockType(unit_type) &&
           UnitsManager_TeamInfo[builder->team].team_type == TEAM_TYPE_PLAYER;
}

int32_t ConstructorBlocks_GetTurnsFactor(ResourceID builder_type, ResourceID unit_type, uint16_t team) {
    return builder_type == CONSTRCT && ConstructorBlocks_IsBlockType(unit_type) &&
                   UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER
               ? CONSTRUCTORBLOCKS_SQUARES
               : 1;
}

bool ConstructorBlocks_IsLargeSite(const UnitInfo* builder, ResourceID unit_type) {
    return (ResourceManager_GetUnit(unit_type).GetFlags() & BUILDING) || ConstructorBlocks_IsBlock(builder, unit_type);
}
