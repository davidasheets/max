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
#include "idlecost.hpp"

#include <SDL3/SDL.h>

#include <algorithm>

#include "autoplay.hpp"
#include "complex.hpp"
#include "drawmap.hpp"
#include "economyreport.hpp"
#include "factorystate.hpp"
#include "ignoredunits.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "teamunits.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

IdleCost IdleCost_Count(uint16_t team) {
    IdleCost result;

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        UnitInfo* const unit = it->Get();

        if (unit->team == team && (unit->GetUnitType() == CONSTRCT || unit->GetUnitType() == ENGINEER) &&
            DrawMap_IsWaitingForOrders(unit) && !IgnoredUnits_IsIgnored(unit)) {
            ++result.builders;
        }
    }

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        UnitInfo* const unit = it->Get();

        if (unit->team == team && !unit->IsDisabled() &&
            FactoryState_IsIdle(unit->GetUnitType(), unit->hits, static_cast<UnitOrderType>(unit->GetOrder()),
                                static_cast<UnitOrderStateType>(unit->GetOrderState())) &&
            !IgnoredUnits_IsIgnored(unit)) {
            ++result.factories;
        }
    }

    return result;
}

void IdleCost_RecordLoss(uint16_t team, int32_t ended_turn) {
    const auto& complexes = UnitsManager_TeamInfo[team].team_units->GetComplexes();
    int32_t raw = 0;
    int32_t fuel = 0;

    for (auto it = complexes.Begin(), it_end = complexes.End(); it != it_end; ++it) {
        raw += std::max<int32_t>(0, (*it).material);
        fuel += std::max<int32_t>(0, (*it).fuel);
    }

    EconomyReport_SetLoss(team, ended_turn, raw, fuel);
}

std::string IdleCost_GetMessage(uint16_t team, int32_t turn) {
    if (Autoplay_IsOn() || !ResourceManager_GetSettings()->GetNumericValue("idle_cost_message", 1)) {
        return {};
    }

    const auto& history = EconomyReport_GetHistory(team);

    if (history.empty() || history.back().turn != turn) {
        return {};
    }

    const EconomyStats& stats = history.back().stats;
    std::string parts;
    char text[200];

    const auto add = [&parts, &text](const char* format, int32_t value) {
        if (value > 0) {
            SDL_snprintf(text, sizeof(text), format, value);

            parts += parts.empty() ? "" : ", ";
            parts += text;
        }
    };

    add(_(dfb9), stats[ECONOMY_IDLE_BUILDERS]);
    add(_(dfba), stats[ECONOMY_IDLE_FACTORIES]);
    add(_(dfbb), stats[ECONOMY_RAW_LOST]);

    if (parts.empty()) {
        return {};
    }

    SDL_snprintf(text, sizeof(text), _(dfb8), parts.c_str());

    return std::string(text) + "\n";
}
