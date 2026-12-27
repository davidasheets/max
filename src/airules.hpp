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

#ifndef AIRULES_HPP
#define AIRULES_HPP

#include <cstdint>
#include <string>

/* Game rules (item 366): whether the computer players use a rule of repairupgrade.hpp too. Each one has a setting of
 * its own in OPTIONS, which does nothing while the rule itself is off. They are kept in the save files, custom and hot
 * seat games take them from the settings. All other games and older saves have the defaults, with which the computer
 * players play as they did before these settings.
 */
enum AiRule : int32_t {
    /* repair units of the computer upgrade units ("ai_repair_upgrades", on by default), needs "repair_upgrades" */
    AI_RULE_REPAIR_UPGRADES,
    /* a store fills the builders of the computer at work next to it ("ai_auto_transfer"), needs "auto_transfer" */
    AI_RULE_AUTO_TRANSFER,
    /* supply trucks bring material to builders of the computer at work ("ai_auto_supply"), needs "auto_supply" */
    AI_RULE_AUTO_SUPPLY,
    AI_RULE_COUNT
};

/* the setting of the Rules dialog */
[[nodiscard]] const char* AiRules_GetSettingName(AiRule rule);

/// A new game: the values of the settings where the game can have them.
void AiRules_Init();
void AiRules_InitDefaults();

/// The Rules dialog can change the values in a running custom game.
[[nodiscard]] bool AiRules_IsAvailable();

/* The value the running game has stored, also while the rule itself or the whole set of rules is off. */
[[nodiscard]] int32_t AiRules_GetStoredValue(const std::string& setting);
void AiRules_SetOn(AiRule rule, bool on);

/* How far the team uses the rule: 0 = not at all. A human player uses every rule that is on (1), a computer player
 * those that its setting allows (1) as long as the rule is on. The test switch of a team goes over the setting, not
 * over the rule, and can have values above 1.
 */
[[nodiscard]] int32_t AiRules_GetUse(AiRule rule, uint16_t team);
[[nodiscard]] inline bool AiRules_MayUse(AiRule rule, uint16_t team) { return AiRules_GetUse(rule, team) > 0; }

[[nodiscard]] std::string AiRules_SaveState();
bool AiRules_LoadState(const std::string& text);

#endif /* AIRULES_HPP */
