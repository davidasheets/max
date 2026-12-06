/* Copyright (c) 2022 M.A.X. Port Team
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

#include "builder.hpp"

#include <algorithm>

#include "missionmanager.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "units_manager.hpp"

static bool Builder_IsSmallMineAllowed(uint16_t team) {
    return SmallMiningStation_IsOn() && team < PLAYER_TEAM_MAX &&
           UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_COMPUTER &&
           ResourceManager_GetMissionManager()->GetGameRulesHandler()->IsBuildable(team, MININGST);
}

ResourceID Builder_GetBuilderType(uint16_t team, ResourceID unit_type) {
    if (unit_type == SMLMINE) {
        return Builder_IsSmallMineAllowed(team) ? CONSTRCT : INVALID_ID;
    }

    return ResourceManager_GetMissionManager()->GetGameRulesHandler()->GetBuilderType(team, unit_type);
}

bool Builder_IsBuildable(uint16_t team, ResourceID unit_type) {
    if (unit_type == SMLMINE) {
        return Builder_IsSmallMineAllowed(team);
    }

    return ResourceManager_GetMissionManager()->GetGameRulesHandler()->IsBuildable(team, unit_type);
}

std::vector<ResourceID> Builder_GetBuildableUnits(uint16_t team, ResourceID unit_type) {
    std::vector<ResourceID> result =
        ResourceManager_GetMissionManager()->GetGameRulesHandler()->GetBuildableUnits(team, unit_type);

    if (unit_type == CONSTRCT && Builder_IsSmallMineAllowed(team) &&
        std::find(result.begin(), result.end(), SMLMINE) == result.end()) {
        const auto it = std::find(result.begin(), result.end(), MININGST);

        if (it != result.end()) {
            result.insert(it + 1, SMLMINE);
        } else {
            result.push_back(SMLMINE);
        }
    }

    return result;
}
