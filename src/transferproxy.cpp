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

#include "transferproxy.hpp"

#include <algorithm>

#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

bool TransferProxy_IsCargo(Unit::CargoType cargo_type) {
    return cargo_type >= Unit::CargoType::CARGO_TYPE_RAW && cargo_type <= Unit::CargoType::CARGO_TYPE_GOLD;
}

Unit::CargoType TransferProxy_GetCargoType(const UnitInfo* unit) {
    return ResourceManager_GetUnit(unit->GetUnitType()).GetCargoType();
}

/* a unit that could take part in a transfer itself and does not drive */
bool TransferProxy_CanPassOn(const UnitInfo* unit) {
    if (!UnitsManager_IsLiving(unit) || unit->IsDisabled()) {
        return false;
    }

    switch (unit->GetOrder()) {
        case ORDER_IDLE:
        case ORDER_CLEAR: {
            return false;
        }

        case ORDER_BUILD: {
            return unit->IsTransferringBuilder();
        }

        case ORDER_MOVE:
        case ORDER_MOVE_TO_UNIT:
        case ORDER_MOVE_TO_ATTACK: {
            return unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER;
        }

        default: {
            return true;
        }
    }
}

}  // namespace

bool TransferProxy_IsOnFor(const UnitInfo* unit) {
    return unit->team < PLAYER_TEAM_MAX && UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER &&
           !Remote_IsNetworkGame && ResourceManager_GetSettings()->GetNumericValue("transfer_proxy", 1) != 0;
}

std::vector<UnitInfo*> TransferProxy_GetChain(const UnitInfo* unit, Unit::CargoType cargo_type) {
    std::vector<UnitInfo*> chain;

    if (!TransferProxy_IsCargo(cargo_type) || !TransferProxy_IsOnFor(unit)) {
        return chain;
    }

    std::vector<UnitInfo*> candidates;

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if (it->Get() != unit && (*it).team == unit->team && TransferProxy_GetCargoType(it->Get()) == cargo_type &&
            TransferProxy_CanPassOn(it->Get())) {
            candidates.push_back(it->Get());
        }
    }

    const auto take_neighbours = [&chain, &candidates](const UnitInfo* from) {
        const auto rest = std::stable_partition(
            candidates.begin(), candidates.end(),
            [from](const UnitInfo* candidate) { return !UnitsManager_IsWithinReach(from, candidate); });

        chain.insert(chain.end(), rest, candidates.end());
        candidates.erase(rest, candidates.end());
    };

    take_neighbours(unit);

    for (size_t index = 0; index < chain.size() && !candidates.empty(); ++index) {
        take_neighbours(chain[index]);
    }

    return chain;
}

bool TransferProxy_Reaches(const UnitInfo* unit, const UnitInfo* target) {
    if (unit == target || unit->team != target->team || !TransferProxy_IsOnFor(unit)) {
        return false;
    }

    Unit::CargoType cargo_type = TransferProxy_GetCargoType(unit);

    /* a connector passes on what the target carries */
    if (!TransferProxy_IsCargo(cargo_type)) {
        cargo_type = TransferProxy_GetCargoType(target);
    }

    /* the search from a unit is quicker than the one from a complex */
    if (unit->GetComplex() && !target->GetComplex()) {
        std::swap(unit, target);
    }

    const auto chain = TransferProxy_GetChain(unit, cargo_type);

    return std::any_of(chain.begin(), chain.end(), [target](const UnitInfo* proxy) {
        return proxy == target || UnitsManager_IsWithinReach(proxy, target);
    });
}
