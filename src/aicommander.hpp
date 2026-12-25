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

#ifndef AICOMMANDER_HPP
#define AICOMMANDER_HPP

#include <array>
#include <cstdint>
#include <optional>

#include "aicommander_core.hpp"
#include "aieconomy.hpp"
#include "airesearch.hpp"
#include "enums.hpp"
#include "resource_manager.hpp"

/* Stage 3b (#170): Hierarchical Macro-Commander runtime integration.
 * Evaluates a team's learned MLP policy every policy.interval turns on 32 live game-state features and applies
 * its decoded economy, unit-class production, and research directives. Zero overhead when no policy is attached.
 */
void AiCommander_SetTeamPolicy(int32_t team, const std::optional<AiCommanderPolicy>& policy);
void AiCommander_ClearAll();
[[nodiscard]] bool AiCommander_IsActive(int32_t team);

/* the team's policy is of version 2: its outputs adjust the team's own values (after its phases) */
[[nodiscard]] bool AiCommander_IsRelative(int32_t team);

/* combat counters for the version 2 inputs, called where an attack takes hit points (UnitInfo::AttackUnit) */
class UnitInfo;
void AiCommander_RecordDamage(const UnitInfo* target, int32_t damage);
void AiCommander_RecordKill(uint16_t attacker_team, const UnitInfo* target);

/* Called at the start of a computer team's turn (AiPlayer::BeginTurn). */
void AiCommander_BeginTurn(uint16_t team);

/* Live directive query hooks for AiEconomy_Get, AiResearch_Get, and AiPlayer::GetFilteredWeightTable. */
[[nodiscard]] int32_t AiCommander_GetEconomyOverride(int32_t team, int32_t value_id, int32_t base_value);
[[nodiscard]] int32_t AiCommander_GetResearchOverride(int32_t team, int32_t topic_id, int32_t base_value);
[[nodiscard]] int32_t AiCommander_GetUnitWeightPercent(int32_t team, ResourceID unit_type);

/* The production class of a unit type for the unit weight outputs: 0 land heavy, 1 land light, 2 air, 3 sea, 4 counter
 * units, -1 none of them.
 */
[[nodiscard]] int32_t AiCommander_GetUnitClass(ResourceID unit_type);

/* For the test metrics: how often each of the 16 outputs of a version 2 policy was read by the AI and how often it
 * changed the value read (economy and research values, unit weights), since the start of the game.
 */
struct AiCommanderUse {
    int64_t reads{0};
    int64_t changed{0};
};
[[nodiscard]] std::array<AiCommanderUse, AiCommander_OutputSize> AiCommander_GetUse(int32_t team);

/* Built-in evolved/trained AI strategy profiles (Vanguard, Apex, Sovereign, and Evolved Auto). */
[[nodiscard]] bool AiCommander_IsEvolvedStrategy(int32_t strategy);
/* Builder and the Creeper, which plays as Builder and pushes a chain of towers toward the enemy (towerchain.hpp) */
[[nodiscard]] bool AiCommander_IsBuilderStrategy(int32_t strategy);
void AiCommander_ApplyStrategyProfile(int32_t team, int32_t strategy, bool update_team_configs = true);
void AiCommander_ApplyStrategySettings(int32_t team, int32_t strategy);

/* The settings a shipped evolved strategy (Vanguard, Apex, Sovereign, Builder) plays with, as
 * AiCommander_ApplyStrategyProfile() applies them: economy and research values, game-phase overrides and the
 * Commander policy (Apex and Sovereign). False for any other strategy.
 */
struct AiStrategyProfile {
    AiEconomyConfig economy;
    AiResearchConfig research;
    AiEconomyPhaseConfig phases;
    std::optional<AiCommanderPolicy> policy;
};
[[nodiscard]] bool AiCommander_GetStrategyProfile(int32_t strategy, AiStrategyProfile& profile);

#endif /* AICOMMANDER_HPP */
