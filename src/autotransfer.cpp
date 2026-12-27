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

#include "autotransfer.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>

#include "access.hpp"
#include "builderseries.hpp"
#include "game_manager.hpp"
#include "repairupgrade.hpp"
#include "units_manager.hpp"

/* the ids of the builders that have switched their auto transfer off */
static std::set<uint16_t> AutoTransfer_Off;

bool AutoTransfer_GetUnitSwitch(const UnitInfo* builder) { return !AutoTransfer_Off.contains(builder->GetId()); }

void AutoTransfer_SetUnitSwitch(const UnitInfo* builder, bool on) {
    if (on) {
        AutoTransfer_Off.erase(builder->GetId());

    } else {
        AutoTransfer_Off.insert(builder->GetId());
    }
}

bool AutoTransfer_IsEnabledFor(const UnitInfo* builder) {
    if (!AutoTransfer_IsOn() || !builder ||
        (builder->GetUnitType() != ENGINEER && builder->GetUnitType() != CONSTRCT) ||
        UnitsManager_TeamInfo[builder->team].team_type != TEAM_TYPE_PLAYER) {
        return false;
    }

    return !AutoTransferButton_IsOn() || AutoTransfer_GetUnitSwitch(builder);
}

int32_t AutoTransfer_GetItemCost(UnitInfo* builder, ResourceID unit_type) {
    int32_t turns;

    /* with material for all of it: the cost the build rate asks for, not what the builder could pay now; a large
     * building at x4 costs more than a constructor holds (72 of 60), a full one starts it at x4 and ends it slower
     * (bug report 004)
     */
    return std::min<int32_t>(builder->GetTurnsToBuild(unit_type, builder->GetBuildRate(), &turns, INT16_MAX),
                             builder->GetBaseValues()->GetAttribute(ATTRIB_STORAGE));
}

/* A finished building next to the builder or the site joins the complex of its neighbours when it has grown on the map,
 * a few ticks after its builder left it; until then it is alone, without stores. When it is the only link to the
 * stores, a builder that goes straight on to its next site asks before that (bug report 004).
 */
static bool AutoTransfer_IsNeighbourJoining(const UnitInfo* builder, const Footprint* site) {
    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team != builder->team || (*it).hits <= 0) {
            continue;
        }

        const Footprint area = Access_GetUnitFootprint(it->Get());
        bool is_joining = (*it).GetOrder() == ORDER_AWAIT_SCALING && (*it).GetOrderState() == ORDER_STATE_EXPAND;

        if ((*it).GetOrder() == ORDER_IDLE && (*it).GetOrderState() == ORDER_STATE_BUILDING_READY) {
            /* only the one this builder has just left: another builder may stay in its building for long */
            is_joining = (*it).GetParent() == builder &&
                         !Footprint_Contains(area, builder->grid_x, builder->grid_y);
        }

        if (is_joining && (Access_IsNextToUnit(it->Get(), builder) || (site && Footprint_AreNext(area, *site)))) {
            return true;
        }
    }

    return false;
}

AutoTransferResult AutoTransfer_Request(UnitInfo* builder, int32_t cost, const Footprint* site) {
    if (!AutoTransfer_IsEnabledFor(builder)) {
        return AUTO_TRANSFER_NONE;
    }

    /* a transfer for this builder that has not been carried out yet (the storage building has the order) */
    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetOrder() == ORDER_TRANSFER && (*it).GetParent() == builder) {
            return AUTO_TRANSFER_PENDING;
        }
    }

    int32_t available;
    UnitInfo* const storage = GameManager_GetFillEmptyStorage(builder, true, available, site);

    if (!storage) {
        return AutoTransfer_IsNeighbourJoining(builder, site) ? AUTO_TRANSFER_PENDING : AUTO_TRANSFER_NONE;
    }

    /* the storage is giving to another builder this tick: a second order would keep the first one as the order to go
     * back to and the storage would never be done with it, so the builder asks again on the next tick
     */
    if (storage->GetOrder() == ORDER_TRANSFER) {
        return AUTO_TRANSFER_PENDING;
    }

    const int32_t amount = AutoTransfer_GetAmount(cost, builder->storage,
                                                  builder->GetBaseValues()->GetAttribute(ATTRIB_STORAGE), available);

    if (amount <= 0) {
        return AutoTransfer_IsNeighbourJoining(builder, site) ? AUTO_TRANSFER_PENDING : AUTO_TRANSFER_NONE;
    }

    /* the order of the X-fer dialog for a builder at work: the storage building gives, the builder is its parent */
    GameManager_StartTransfer(storage, builder, amount);

    return AUTO_TRANSFER_PENDING;
}

void AutoTransfer_Clear() { AutoTransfer_Off.clear(); }

std::string AutoTransfer_SaveState() {
    nlohmann::json data = nlohmann::json::array();

    for (const uint16_t id : AutoTransfer_Off) {
        data.push_back(id);
    }

    return data.dump();
}

bool AutoTransfer_LoadState(const std::string& text) {
    AutoTransfer_Clear();

    try {
        const auto data = nlohmann::json::parse(text);

        for (const auto& value : data) {
            AutoTransfer_Off.insert(value.get<uint16_t>());
        }

    } catch (const std::exception& e) {
        SDL_Log("Auto transfer: the saved state is damaged (%s).", e.what());

        AutoTransfer_Clear();

        return false;
    }

    return true;
}
