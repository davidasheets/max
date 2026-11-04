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

#include "savequeue.hpp"

#include <SDL3/SDL.h>

#include <cstdio>

#include "game_manager.hpp"
#include "message_manager.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "saveloadmenu.hpp"
#include "settings.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

struct PendingSave {
    bool active{false};
    std::string file_name;
    std::string save_name;
    bool play_voice{false};
    /* when the save started to wait for units only, 0 while computer players still play */
    uint64_t units_wait_since{0};
};

/* how long a waiting save waits for units that keep moving, in milliseconds */
constexpr uint64_t SaveQueue_UnitWaitLimit{5000};

PendingSave SaveQueue_Pending;

bool SaveQueue_IsComputerPlaying() {
    if (GameManager_PlayMode == PLAY_MODE_UNKNOWN || GameManager_GameState != GAME_STATE_8_IN_GAME) {
        return true;
    }

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
            if (GameManager_PlayMode == PLAY_MODE_TURN_BASED ? GameManager_ActiveTurnTeam == team
                                                             : !UnitsManager_TeamInfo[team].finished_turn) {
                return true;
            }
        }
    }

    return false;
}

bool SaveQueue_IsUnitActive(SmartList<UnitInfo>& units) {
    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        const auto order = (*it).GetOrder();
        const auto state = (*it).GetOrderState();

        /* a unit between two squares is listed on both, and loading resets it to its square */
        if ((*it).IsInTransit()) {
            return true;
        }

        if ((order == ORDER_MOVE || order == ORDER_MOVE_TO_UNIT || order == ORDER_MOVE_TO_ATTACK) &&
            (state == ORDER_STATE_IN_PROGRESS || state == ORDER_STATE_IN_TRANSITION)) {
            return true;
        }

        if (order == ORDER_FIRE || order == ORDER_EXPLODE || state == ORDER_STATE_DESTROY) {
            return true;
        }
    }

    return false;
}

}  // namespace

static bool SaveQueue_AreUnitsActive() {
    return UnitsManager_PendingAttacks.GetCount() > 0 || UnitsManager_ParticleUnits.GetCount() > 0 ||
           SaveQueue_IsUnitActive(UnitsManager_MobileLandSeaUnits) ||
           SaveQueue_IsUnitActive(UnitsManager_MobileAirUnits) || SaveQueue_IsUnitActive(UnitsManager_StationaryUnits);
}

bool SaveQueue_IsOn() {
    return !Remote_IsNetworkGame && ResourceManager_GetSettings()->GetNumericValue("safe_save") != 0;
}

bool SaveQueue_IsSafeToSave() {
    if (!SaveQueue_IsOn()) {
        return true;
    }

    return !SaveQueue_IsComputerPlaying() && !SaveQueue_AreUnitsActive();
}

bool SaveQueue_Save(const char* file_name, const char* save_name, bool play_voice) {
    if (SaveQueue_IsSafeToSave()) {
        SaveQueue_Cancel();

        SaveLoadMenu_Save(file_name, save_name, play_voice);

        return true;
    }

    SaveQueue_Pending.active = true;
    SaveQueue_Pending.file_name = file_name;
    SaveQueue_Pending.save_name = save_name;
    SaveQueue_Pending.play_voice = play_voice;
    SaveQueue_Pending.units_wait_since = 0;

    SDL_Log("Save: \"%s\" waits until the computer players and the units are done.", save_name);

    MessageManager_DrawMessage(_(d84c), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

    return false;
}

static void SaveQueue_WritePending() {
    const PendingSave request = SaveQueue_Pending;

    SaveQueue_Cancel();

    SDL_Log("Save: writing \"%s\" now.", request.save_name.c_str());

    SaveLoadMenu_Save(request.file_name.c_str(), request.save_name.c_str(), request.play_voice);

    MessageManager_DrawMessage(_(f640), MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);
}

void SaveQueue_Process() {
    if (!SaveQueue_Pending.active) {
        return;
    }

    if (SaveQueue_IsComputerPlaying()) {
        SaveQueue_Pending.units_wait_since = 0;

        return;
    }

    if (!SaveQueue_AreUnitsActive()) {
        SaveQueue_WritePending();

        return;
    }

    const uint64_t now = SDL_GetTicks();

    if (SaveQueue_Pending.units_wait_since == 0) {
        SaveQueue_Pending.units_wait_since = now;

    } else if (now - SaveQueue_Pending.units_wait_since > SaveQueue_UnitWaitLimit) {
        SDL_Log("Save: units are still busy after %i ms, saving anyway.",
                static_cast<int32_t>(SaveQueue_UnitWaitLimit));

        SaveQueue_WritePending();
    }
}

void SaveQueue_ProcessAtTurnStart() {
    if (SaveQueue_Pending.active) {
        SaveQueue_WritePending();
    }
}

bool SaveQueue_HasPending() { return SaveQueue_Pending.active; }

std::string SaveQueue_GetPendingName() { return SaveQueue_Pending.save_name; }

void SaveQueue_Cancel() { SaveQueue_Pending = PendingSave{}; }
