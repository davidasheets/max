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

#include "fillarrival.hpp"

#include <SDL3/SDL.h>

#include <map>
#include <nlohmann/json.hpp>

#include "buildingsets.hpp"
#include "constructorseries.hpp"
#include "game_manager.hpp"
#include "pathchain.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"
#include "waypoints.hpp"

/* the builders with a choice of their own */
static std::map<uint16_t, bool> FillOnArrival_Choices;

/* the square each builder has stopped at and was looked after */
static std::map<uint16_t, Point> FillOnArrival_Squares;

/* a new or loaded game: the builders are where they were, none of them has arrived */
static bool FillOnArrival_IsFresh{true};

static int32_t FillOnArrival_GetMode() {
    return ResourceManager_GetSettings()->GetNumericValue("fill_on_arrival", FILL_ON_ARRIVAL_CHOSEN);
}

bool FillOnArrival_IsAvailable(const UnitInfo* unit) {
    return unit && (unit->GetUnitType() == ENGINEER || unit->GetUnitType() == CONSTRCT) && !Remote_IsNetworkGame &&
           UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER &&
           FillOnArrival_GetMode() != FILL_ON_ARRIVAL_OFF;
}

bool FillOnArrival_IsOn(const UnitInfo* unit) {
    if (!FillOnArrival_IsAvailable(unit)) {
        return false;
    }

    const auto it = FillOnArrival_Choices.find(unit->GetId());

    return it != FillOnArrival_Choices.end() ? it->second : FillOnArrival_GetMode() == FILL_ON_ARRIVAL_ALL;
}

void FillOnArrival_Toggle(const UnitInfo* unit) {
    if (FillOnArrival_IsAvailable(unit)) {
        FillOnArrival_Choices[unit->GetId()] = !FillOnArrival_IsOn(unit);
        FillOnArrival_Squares[unit->GetId()] = Point(-1, -1);
    }
}

/* the builder stands still and nothing is going to move it on */
static bool FillOnArrival_HasStopped(const UnitInfo* unit) {
    return unit->GetOrder() == ORDER_AWAIT && unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER &&
           unit->hits > 0 && !Waypoints_Has(unit) && !PathChain_IsActive(unit) && !ConstructorSeries_IsActive(unit) &&
           !BuildingSets_IsActive(unit);
}

/* a transfer of the team has not been carried out yet: the next builder waits, both could count on the same material */
static bool FillOnArrival_IsTransferPending(uint16_t team) {
    for (auto* const units : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_StationaryUnits}) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            if ((*it).team == team && (*it).GetOrder() == ORDER_TRANSFER) {
                return true;
            }
        }
    }

    return false;
}

void FillOnArrival_Tick() {
    const uint16_t team = GameManager_PlayerTeam;

    if (GameManager_GameState != GAME_STATE_8_IN_GAME || Remote_IsNetworkGame || team >= PLAYER_TEAM_MAX ||
        UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_PLAYER ||
        (GameManager_PlayMode == PLAY_MODE_TURN_BASED && GameManager_ActiveTurnTeam != team) ||
        FillOnArrival_GetMode() == FILL_ON_ARRIVAL_OFF) {
        return;
    }

    const bool is_fresh = FillOnArrival_IsFresh;

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        UnitInfo* const unit = it->Get();

        if (!FillOnArrival_IsAvailable(unit)) {
            continue;
        }

        const Point square(unit->grid_x, unit->grid_y);

        if (is_fresh) {
            FillOnArrival_Squares[unit->GetId()] = square;

            continue;
        }

        if (unit->team != team || !FillOnArrival_HasStopped(unit)) {
            continue;
        }

        const auto stop = FillOnArrival_Squares.find(unit->GetId());

        if (stop != FillOnArrival_Squares.end() && stop->second == square) {
            continue;
        }

        if (FillOnArrival_IsOn(unit)) {
            int32_t amount;
            UnitInfo* const storage = GameManager_GetFillEmptyStorage(unit, true, amount);

            if (storage && amount > 0) {
                if (FillOnArrival_IsTransferPending(team)) {
                    return;
                }

                if (GameManager_SelectedUnit == unit) {
                    GameManager_DeinitPopupButtons(true);
                }

                unit->SetParent(storage);

                GameManager_StartTransfer(unit, -amount);
            }
        }

        FillOnArrival_Squares[unit->GetId()] = square;
    }

    FillOnArrival_IsFresh = false;
}

void FillOnArrival_Clear() {
    FillOnArrival_Choices.clear();
    FillOnArrival_Squares.clear();
    FillOnArrival_IsFresh = true;
}

std::string FillOnArrival_SaveState() {
    nlohmann::json data = nlohmann::json::array();

    for (const auto& [id, is_on] : FillOnArrival_Choices) {
        data.push_back({id, is_on});
    }

    return data.dump();
}

void FillOnArrival_LoadState(const std::string& text) {
    FillOnArrival_Clear();

    try {
        for (const auto& value : nlohmann::json::parse(text)) {
            FillOnArrival_Choices[value.at(0).get<uint16_t>()] = value.at(1).get<bool>();
        }

    } catch (const std::exception& e) {
        SDL_Log("Fill on arrival: the saved state is damaged (%s).", e.what());

        FillOnArrival_Clear();
    }
}
