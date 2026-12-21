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

#include <cstdint>
#include <vector>

#include "aienemymodel.hpp"

/* Set AL (item 301): pure force-against-force exchange evaluator using simultaneous discrete multi-round attrition.
 * Shared input for local force (303), siege and turret responses (304). Depends only on plain value structs and
 * standard headers so unit tests run standalone.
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
