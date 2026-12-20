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

/* Change in E per gold when every unit of \p type in A gets \p step more of \p research_topic
 * (with B material-matched to A). Unmodeled topics return 0.
 */
[[nodiscard]] float AiExchange_UpgradeValue(const std::vector<AiForceEntry>& a, const std::vector<AiForceEntry>& b,
                                            ResourceID type, int32_t research_topic, int32_t step, int32_t gold_cost,
                                            bool a_has_spotter = true, const AiExchangeParams& params = {});

#endif /* AIEXCHANGE_HPP */
