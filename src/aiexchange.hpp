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

#ifndef AIEXCHANGE_HPP
#define AIEXCHANGE_HPP

#include <array>
#include <cstdint>
#include <vector>

#include "aienemymodel.hpp"

/* Set AL (item 301): pure force-against-force exchange evaluator using simultaneous discrete multi-round attrition.
 * Shared input for counter-building (302), upgrades/research (302), local force (303), siege (304) and turret
 * responses (304). Depends only on plain value structs and standard headers so unit tests run standalone.
 */

struct AiExchangeParams {
    float stand_off_leak{0.1f};
    float first_volley{0.3f};
    float max_exchange{8.0f};
    int32_t sim_rounds{24};
    float sim_dt{0.25f};
    float loss_floor_share{0.05f};
};

/* Exchange ratio E(A, B) = clamp((lost_B + eps) / (lost_A + eps), 0, max_exchange).
 * > 1 favors A; 1.0 is even; 0 means A destroys nothing (or A is empty while B is not).
 */
[[nodiscard]] float AiExchange_Value(const std::vector<AiForceEntry>& a, const std::vector<AiForceEntry>& b,
                                     bool a_has_spotter = true, const AiExchangeParams& params = {});

/* Change in E per material when one unit of \p candidate joins A (with B material-matched to A). */
[[nodiscard]] float AiExchange_MarginalValue(const std::vector<AiForceEntry>& a, const std::vector<AiForceEntry>& b,
                                             const AiUnitCombatStats& candidate, bool a_has_spotter = true,
                                             const AiExchangeParams& params = {});

struct AiUpgradeCandidate {
    ResourceID unit_type{INVALID_ID};
    int32_t research_topic{0};
    int32_t step{0};
    int32_t gold_cost{0};
};

/* Change in E per gold when every unit of \p type in A gets \p step more of \p research_topic
 * (with B material-matched to A). Unmodeled topics return 0.
 */
[[nodiscard]] float AiExchange_UpgradeValue(const std::vector<AiForceEntry>& a, const std::vector<AiForceEntry>& b,
                                            ResourceID type, int32_t research_topic, int32_t step, int32_t gold_cost,
                                            bool a_has_spotter = true, const AiExchangeParams& params = {});

/* Set AL (item 302): counter-building multipliers clamped to [70, 175] and shrunk toward 100 by \p confidence.
 * Unarmed candidates (attack <= 0 or shots <= 0) always stay at 100.
 */
[[nodiscard]] std::vector<int32_t> AiExchange_ComputeCounterMultipliers(
    const std::vector<AiForceEntry>& own, const std::vector<AiForceEntry>& enemy_mix,
    const std::vector<AiUnitCombatStats>& candidates, float confidence, bool a_has_spotter = true,
    const AiExchangeParams& params = {});

/* Set AL (item 302): upgrade multipliers clamped to [70, 175] and shrunk toward 100 by \p confidence.
 * Unmodeled topics (SPEED, COST, SCAN when scan >= range) and unfielded unit types stay at 100.
 */
[[nodiscard]] std::vector<int32_t> AiExchange_ComputeUpgradeMultipliers(
    const std::vector<AiForceEntry>& own_all, const std::vector<AiForceEntry>& enemy_mix,
    const std::vector<AiUpgradeCandidate>& candidates, float confidence, const AiExchangeParams& params = {});

/* Set AL (item 302): per-topic research multipliers clamped to [70, 175] and shrunk toward 100 by \p confidence,
 * summed over fielded unit types with count >= 3. SPEED and COST always stay at 100.
 */
[[nodiscard]] std::array<int32_t, RESEARCH_TOPIC_COUNT> AiExchange_ComputeResearchMultipliers(
    const std::vector<AiForceEntry>& own_all, const std::vector<AiForceEntry>& enemy_mix, float confidence,
    const AiExchangeParams& params = {});

/* Set AL (item 303): required exchange margin that grows as local intel goes stale. */
[[nodiscard]] float AiExchange_RequiredCommitExchange(float base_commit, float local_confidence);

/* Set AL (item 303): attack material share that brings E(scaled own force, defense) to \p target_exchange,
 * solved by bisection and clamped to [\p min_share, \p max_share]. Returns \p min_share on empty or domain-mismatch.
 */
[[nodiscard]] int32_t AiExchange_ComputeScaledShare(const std::vector<AiForceEntry>& own_force,
                                                    const std::vector<AiForceEntry>& defense, float target_exchange,
                                                    int32_t min_share, int32_t max_share, bool a_has_spotter = true,
                                                    const AiExchangeParams& params = {});

/* Set AL (item 306): trip-value repair decision balancing danger and missing-HP floor against round-trip downtime. */
[[nodiscard]] bool AiExchange_ShouldRepairByTripValue(int32_t hits, int32_t base_hits, int32_t unit_material,
                                                      int32_t damage_potential, int32_t trip_turns, bool is_lead_unit,
                                                      bool has_reachable_site);

#endif /* AIEXCHANGE_HPP */
