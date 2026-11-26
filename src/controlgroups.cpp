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

#include "controlgroups.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <nlohmann/json.hpp>

static std::array<std::array<std::vector<uint16_t>, CONTROL_GROUP_COUNT>, CONTROL_GROUP_TEAM_COUNT>
    ControlGroups_Groups;

static bool ControlGroups_IsValid(int32_t team, int32_t group) {
    return team >= 0 && team < CONTROL_GROUP_TEAM_COUNT && group >= 1 && group <= CONTROL_GROUP_COUNT;
}

static std::vector<uint16_t>& ControlGroups_Slot(int32_t team, int32_t group) {
    return ControlGroups_Groups[team][group - 1];
}

void ControlGroups_Clear() {
    for (auto& team_groups : ControlGroups_Groups) {
        for (auto& group : team_groups) {
            group.clear();
        }
    }
}

int32_t ControlGroups_Store(int32_t team, int32_t group, const std::vector<uint16_t>& units) {
    if (!ControlGroups_IsValid(team, group)) {
        return 0;
    }

    auto& slot = ControlGroups_Slot(team, group);

    slot.clear();

    for (const uint16_t unit : units) {
        if (std::find(slot.begin(), slot.end(), unit) == slot.end()) {
            slot.push_back(unit);
        }
    }

    return static_cast<int32_t>(slot.size());
}

std::vector<uint16_t> ControlGroups_Get(int32_t team, int32_t group) {
    return ControlGroups_IsValid(team, group) ? ControlGroups_Slot(team, group) : std::vector<uint16_t>{};
}

std::vector<uint16_t> ControlGroups_Resolve(int32_t team, int32_t group,
                                            const std::function<ControlGroupUnitState(uint16_t)>& get_state) {
    std::vector<uint16_t> ready;

    if (!ControlGroups_IsValid(team, group)) {
        return ready;
    }

    auto& slot = ControlGroups_Slot(team, group);
    std::vector<uint16_t> kept;

    for (const uint16_t unit : slot) {
        const auto state = get_state(unit);

        if (state != CONTROL_GROUP_UNIT_GONE) {
            kept.push_back(unit);

            if (state == CONTROL_GROUP_UNIT_READY) {
                ready.push_back(unit);
            }
        }
    }

    slot = kept;

    return ready;
}

std::string ControlGroups_SaveState() {
    nlohmann::json state = nlohmann::json::array();

    for (int32_t team = 0; team < CONTROL_GROUP_TEAM_COUNT; ++team) {
        for (int32_t group = 1; group <= CONTROL_GROUP_COUNT; ++group) {
            const auto& slot = ControlGroups_Slot(team, group);

            if (!slot.empty()) {
                state.push_back({team, group, slot});
            }
        }
    }

    return state.dump();
}

void ControlGroups_LoadState(const std::string& text) {
    ControlGroups_Clear();

    try {
        const auto json = nlohmann::json::parse(text);

        for (const auto& entry : json) {
            const int32_t team = entry.at(0).get<int32_t>();
            const int32_t group = entry.at(1).get<int32_t>();
            std::vector<uint16_t> units;

            for (const auto& unit : entry.at(2)) {
                units.push_back(unit.get<uint16_t>());
            }

            (void)ControlGroups_Store(team, group, units);
        }

    } catch (const std::exception& e) {
        SDL_Log("Control groups: the groups in the save file are damaged (%s).", e.what());

        ControlGroups_Clear();
    }
}
