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

#include "airules.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <nlohmann/json.hpp>

#include "ai.hpp"
#include "autoplay.hpp"
#include "enums.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

namespace {

struct RuleData {
    const char* setting;
    bool default_on;
    /* the rule itself, false while Original game is on */
    bool (*is_rule_on)();
    AutoplaySwitch autoplay_switch;
};

constexpr std::array<RuleData, AI_RULE_COUNT> AiRules_Data{{
    {"ai_repair_upgrades", true, RepairUpgrade_IsOn, AUTOPLAY_SWITCH_AI_REPAIR},
    {"ai_auto_transfer", false, AutoTransfer_IsOn, AUTOPLAY_SWITCH_AI_TRANSFER},
    {"ai_auto_supply", false, AutoSupply_IsOn, AUTOPLAY_SWITCH_AI_SUPPLY},
}};

[[nodiscard]] constexpr std::array<bool, AI_RULE_COUNT> GetDefaults() {
    std::array<bool, AI_RULE_COUNT> result{};

    for (int32_t i = 0; i < AI_RULE_COUNT; ++i) {
        result[i] = AiRules_Data[i].default_on;
    }

    return result;
}

std::array<bool, AI_RULE_COUNT> AiRules_On{GetDefaults()};

}  // namespace

const char* AiRules_GetSettingName(AiRule rule) { return AiRules_Data[rule].setting; }

void AiRules_InitDefaults() { AiRules_On = GetDefaults(); }

void AiRules_Init() {
    AiRules_InitDefaults();

    if (AiRules_IsAvailable()) {
        for (int32_t i = 0; i < AI_RULE_COUNT; ++i) {
            AiRules_On[i] = ResourceManager_GetSettings()->GetNumericValue(AiRules_Data[i].setting,
                                                                           AiRules_Data[i].default_on ? 1 : 0) != 0;
        }
    }
}

bool AiRules_IsAvailable() { return !Remote_IsNetworkGame && Ai_IsCustomGameSetup(); }

int32_t AiRules_GetStoredValue(const std::string& setting) {
    for (int32_t i = 0; i < AI_RULE_COUNT; ++i) {
        if (setting == AiRules_Data[i].setting) {
            return AiRules_On[i] ? 1 : 0;
        }
    }

    return 0;
}

void AiRules_SetOn(AiRule rule, bool on) { AiRules_On[rule] = on; }

int32_t AiRules_GetUse(AiRule rule, uint16_t team) {
    const RuleData& data = AiRules_Data[rule];

    if (!data.is_rule_on()) {
        return 0;
    }

    if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_COMPUTER) {
        return 1;
    }

    return Autoplay_GetSwitch(team, data.autoplay_switch, AiRules_On[rule] ? 1 : 0);
}

std::string AiRules_SaveState() {
    json data = json::object();

    for (int32_t i = 0; i < AI_RULE_COUNT; ++i) {
        data[AiRules_Data[i].setting] = AiRules_On[i] ? 1 : 0;
    }

    return data.dump();
}

bool AiRules_LoadState(const std::string& text) {
    AiRules_InitDefaults();

    try {
        const json data = json::parse(text);

        if (!data.is_object()) {
            return false;
        }

        /* a setting that the save does not have yet keeps its default */
        for (int32_t i = 0; i < AI_RULE_COUNT; ++i) {
            AiRules_On[i] = data.value(AiRules_Data[i].setting, AiRules_On[i] ? 1 : 0) != 0;
        }

        return true;

    } catch (const std::exception& e) {
        SDL_Log("The rules of the computer players are damaged (%s).", e.what());

        AiRules_InitDefaults();

        return false;
    }
}
