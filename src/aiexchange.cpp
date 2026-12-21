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

#include "aiexchange.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

int32_t EffectiveRange(const AiUnitCombatStats& stats, bool has_spotter) {
    return has_spotter ? static_cast<int32_t>(stats.range)
                       : static_cast<int32_t>(std::min<int16_t>(stats.range, stats.scan));
}

float ReachFactor(const AiUnitCombatStats& attacker, int32_t attacker_range, const AiUnitCombatStats& target,
                  int32_t target_range, const AiExchangeParams& params) {
    if (attacker.is_stationary && !target.is_stationary) {
        const float leak = std::clamp(params.stand_off_leak, 0.0f, 1.0f);
        const int32_t target_adv = target_range - attacker_range;
        if (target_adv >= 2) {
            return leak;
        }
        if (target_adv == 1) {
            return std::lerp(1.0f, leak, 0.75f);
        }
        if (target_adv == 0) {
            return std::lerp(1.0f, leak, 0.12f);
        }
        if (target_adv == -1) {
            return std::lerp(1.0f, leak, 0.05f);
        }
        return 1.0f;
    }

    if (!attacker.is_stationary && !target.is_stationary) {
        const int32_t adv = attacker_range - target_range;
        if (adv > 0) {
            return 1.0f + std::max(0.0f, params.first_volley) * std::min(1.0f, static_cast<float>(adv) / 2.0f);
        }
    }

    return 1.0f;
}

float KillRatePerTurn(const AiUnitCombatStats& attacker, int32_t attacker_range, const AiUnitCombatStats& target,
                      int32_t target_range, const AiExchangeParams& params) {
    if (attacker.attack <= 0 || attacker.shots <= 0) {
        return 0.0f;
    }

    const uint32_t valid_targets = AiEnemyModel_ValidTargetDomain(attacker.unit_type);
    const uint32_t target_domain = AiEnemyModel_UnitDomain(target.unit_type, target.is_stationary);
    if ((valid_targets & target_domain) == 0) {
        return 0.0f;
    }

    int32_t eff_attack = attacker.attack;
    if (target.unit_type == SUBMARNE && (attacker.unit_type == BOMBER || attacker.unit_type == ALNPLANE)) {
        eff_attack /= 2;
    }

    const int32_t dmg = std::max<int32_t>(1, eff_attack - target.armor);
    const float hits = static_cast<float>(std::max<int16_t>(1, target.hits));
    const float kill_per_shot = std::min(1.0f, static_cast<float>(dmg) / hits);
    const float reach = ReachFactor(attacker, attacker_range, target, target_range, params);

    return static_cast<float>(attacker.shots) * kill_per_shot * reach;
}

float TotalMaterial(const std::vector<AiForceEntry>& force) {
    float total = 0.0f;
    for (const AiForceEntry& entry : force) {
        if (entry.count > 0.0f) {
            total += entry.count * static_cast<float>(AiEnemyModel_MaterialCost(entry.stats));
        }
    }
    return total;
}

std::vector<AiForceEntry> ScaleForce(const std::vector<AiForceEntry>& force, float scale) {
    std::vector<AiForceEntry> out;
    out.reserve(force.size());
    for (const AiForceEntry& entry : force) {
        if (entry.count > 0.0f) {
            out.push_back(AiForceEntry{entry.stats, entry.count * scale});
        }
    }
    return out;
}

bool ApplyUpgradeStep(AiUnitCombatStats& stats, int32_t research_topic, int32_t step) {
    auto add_clamped = [step](int16_t& field) {
        const int32_t next = std::clamp<int32_t>(static_cast<int32_t>(field) + step, 0, std::numeric_limits<int16_t>::max());
        field = static_cast<int16_t>(next);
    };

    switch (research_topic) {
        case RESEARCH_TOPIC_ATTACK:
            add_clamped(stats.attack);
            return true;
        case RESEARCH_TOPIC_SHOTS:
            add_clamped(stats.shots);
            return true;
        case RESEARCH_TOPIC_RANGE:
            add_clamped(stats.range);
            return true;
        case RESEARCH_TOPIC_ARMOR:
            add_clamped(stats.armor);
            return true;
        case RESEARCH_TOPIC_HITS:
            add_clamped(stats.hits);
            return true;
        case RESEARCH_TOPIC_SCAN:
            add_clamped(stats.scan);
            return true;
        default:
            return false;
    }
}

bool IsModeledUpgradeTopic(int32_t research_topic) {
    switch (research_topic) {
        case RESEARCH_TOPIC_ATTACK:
        case RESEARCH_TOPIC_SHOTS:
        case RESEARCH_TOPIC_RANGE:
        case RESEARCH_TOPIC_ARMOR:
        case RESEARCH_TOPIC_HITS:
        case RESEARCH_TOPIC_SCAN:
            return true;
        default:
            return false;
    }
}

}  // namespace

float AiExchange_Value(const std::vector<AiForceEntry>& a, const std::vector<AiForceEntry>& b, bool a_has_spotter,
                       const AiExchangeParams& params) {
    const size_t na = a.size();
    const size_t nb = b.size();

    std::vector<float> mat_a(na, 0.0f);
    std::vector<float> rem_a(na, 0.0f);
    std::vector<int32_t> range_a(na, 0);
    float start_mat_a = 0.0f;

    for (size_t i = 0; i < na; ++i) {
        mat_a[i] = static_cast<float>(AiEnemyModel_MaterialCost(a[i].stats));
        rem_a[i] = std::max(0.0f, a[i].count);
        range_a[i] = EffectiveRange(a[i].stats, a_has_spotter);
        start_mat_a += rem_a[i] * mat_a[i];
    }

    std::vector<float> mat_b(nb, 0.0f);
    std::vector<float> rem_b(nb, 0.0f);
    std::vector<int32_t> range_b(nb, 0);
    float start_mat_b = 0.0f;

    for (size_t j = 0; j < nb; ++j) {
        mat_b[j] = static_cast<float>(AiEnemyModel_MaterialCost(b[j].stats));
        rem_b[j] = std::max(0.0f, b[j].count);
        range_b[j] = EffectiveRange(b[j].stats, true);
        start_mat_b += rem_b[j] * mat_b[j];
    }

    if (start_mat_b <= 0.0f) {
        return start_mat_a > 0.0f ? params.max_exchange : 1.0f;
    }
    if (start_mat_a <= 0.0f) {
        return 0.0f;
    }

    std::vector<float> rate_ab(na * nb, 0.0f);
    std::vector<float> rate_ba(nb * na, 0.0f);
    std::vector<float> reach_ab(na * nb, 1.0f);
    std::vector<float> reach_ba(nb * na, 1.0f);

    for (size_t i = 0; i < na; ++i) {
        for (size_t j = 0; j < nb; ++j) {
            reach_ab[i * nb + j] = ReachFactor(a[i].stats, range_a[i], b[j].stats, range_b[j], params);
            reach_ba[j * na + i] = ReachFactor(b[j].stats, range_b[j], a[i].stats, range_a[i], params);
            rate_ab[i * nb + j] = KillRatePerTurn(a[i].stats, range_a[i], b[j].stats, range_b[j], params);
            rate_ba[j * na + i] = KillRatePerTurn(b[j].stats, range_b[j], a[i].stats, range_a[i], params);
        }
    }

    std::vector<float> dmg_a(na, 0.0f);
    std::vector<float> dmg_b(nb, 0.0f);
    const int32_t rounds = std::max(1, params.sim_rounds);
    const float dt = std::max(0.01f, params.sim_dt);

    for (int32_t round = 0; round < rounds; ++round) {
        std::fill(dmg_a.begin(), dmg_a.end(), 0.0f);
        std::fill(dmg_b.begin(), dmg_b.end(), 0.0f);
        float total_dmg = 0.0f;

        for (size_t i = 0; i < na; ++i) {
            if (rem_a[i] <= 0.0f) {
                continue;
            }
            float exposed_b = 0.0f;
            for (size_t j = 0; j < nb; ++j) {
                if (rem_b[j] > 0.0f && rate_ab[i * nb + j] > 0.0f) {
                    exposed_b += rem_b[j] * mat_b[j] * reach_ab[i * nb + j];
                }
            }
            if (exposed_b <= 0.0f) {
                continue;
            }
            for (size_t j = 0; j < nb; ++j) {
                const float rate = rate_ab[i * nb + j];
                if (rem_b[j] > 0.0f && rate > 0.0f) {
                    const float share = (rem_b[j] * mat_b[j] * reach_ab[i * nb + j]) / exposed_b;
                    const float loss = rem_a[i] * share * rate * dt;
                    dmg_b[j] += loss;
                    total_dmg += loss;
                }
            }
        }

        for (size_t j = 0; j < nb; ++j) {
            if (rem_b[j] <= 0.0f) {
                continue;
            }
            float exposed_a = 0.0f;
            for (size_t i = 0; i < na; ++i) {
                if (rem_a[i] > 0.0f && rate_ba[j * na + i] > 0.0f) {
                    exposed_a += rem_a[i] * mat_a[i] * reach_ba[j * na + i];
                }
            }
            if (exposed_a <= 0.0f) {
                continue;
            }
            for (size_t i = 0; i < na; ++i) {
                const float rate = rate_ba[j * na + i];
                if (rem_a[i] > 0.0f && rate > 0.0f) {
                    const float share = (rem_a[i] * mat_a[i] * reach_ba[j * na + i]) / exposed_a;
                    const float loss = rem_b[j] * share * rate * dt;
                    dmg_a[i] += loss;
                    total_dmg += loss;
                }
            }
        }

        if (total_dmg <= 1e-6f) {
            break;
        }

        for (size_t i = 0; i < na; ++i) {
            rem_a[i] = std::max(0.0f, rem_a[i] - dmg_a[i]);
        }
        for (size_t j = 0; j < nb; ++j) {
            rem_b[j] = std::max(0.0f, rem_b[j] - dmg_b[j]);
        }
    }

    float end_mat_a = 0.0f;
    for (size_t i = 0; i < na; ++i) {
        end_mat_a += rem_a[i] * mat_a[i];
    }

    float end_mat_b = 0.0f;
    for (size_t j = 0; j < nb; ++j) {
        end_mat_b += rem_b[j] * mat_b[j];
    }

    const float lost_a = std::max(0.0f, start_mat_a - end_mat_a);
    const float lost_b = std::max(0.0f, start_mat_b - end_mat_b);
    if (lost_b <= 1e-6f) {
        return 0.0f;
    }

    const float eps = std::max(1e-4f, std::max(0.0f, params.loss_floor_share) * start_mat_b);
    return std::clamp((lost_b + eps) / (lost_a + eps), 0.0f, params.max_exchange);
}

float AiExchange_MarginalValue(const std::vector<AiForceEntry>& a, const std::vector<AiForceEntry>& b,
                               const AiUnitCombatStats& candidate, bool a_has_spotter, const AiExchangeParams& params) {
    const float cand_mat = static_cast<float>(AiEnemyModel_MaterialCost(candidate));
    if (b.empty() || cand_mat <= 0.0f) {
        return 0.0f;
    }

    const float mat_a = TotalMaterial(a);
    const float mat_b = TotalMaterial(b);
    if (mat_b <= 0.0f) {
        return 0.0f;
    }

    const float target_mat = (mat_a > 0.0f) ? mat_a : cand_mat;
    const std::vector<AiForceEntry> b_scaled = ScaleForce(b, target_mat / mat_b);

    if (mat_a <= 0.0f) {
        const float e_after =
            AiExchange_Value({AiForceEntry{candidate, 1.0f}}, b_scaled, a_has_spotter, params);
        return e_after / cand_mat;
    }

    const float e_before = AiExchange_Value(a, b_scaled, a_has_spotter, params);
    std::vector<AiForceEntry> a_plus = a;
    AiEnemyModel_MergeForceEntry(a_plus, candidate, 1.0f);
    const float e_after = AiExchange_Value(a_plus, b_scaled, a_has_spotter, params);

    return (e_after - e_before) / cand_mat;
}

float AiExchange_UpgradeValue(const std::vector<AiForceEntry>& a, const std::vector<AiForceEntry>& b, ResourceID type,
                              int32_t research_topic, int32_t step, int32_t gold_cost, bool a_has_spotter,
                              const AiExchangeParams& params) {
    if (a.empty() || b.empty() || step <= 0 || gold_cost <= 0 || !IsModeledUpgradeTopic(research_topic)) {
        return 0.0f;
    }

    const float mat_a = TotalMaterial(a);
    const float mat_b = TotalMaterial(b);
    if (mat_a <= 0.0f || mat_b <= 0.0f) {
        return 0.0f;
    }

    bool has_type = false;
    for (const AiForceEntry& entry : a) {
        if (entry.stats.unit_type == type && entry.count > 0.0f) {
            has_type = true;
            break;
        }
    }
    if (!has_type) {
        return 0.0f;
    }

    const std::vector<AiForceEntry> b_scaled = ScaleForce(b, mat_a / mat_b);
    const float e_before = AiExchange_Value(a, b_scaled, a_has_spotter, params);

    std::vector<AiForceEntry> a_up = a;
    for (AiForceEntry& entry : a_up) {
        if (entry.stats.unit_type == type && entry.count > 0.0f) {
            ApplyUpgradeStep(entry.stats, research_topic, step);
        }
    }

    const float e_after = AiExchange_Value(a_up, b_scaled, a_has_spotter, params);
    return (e_after - e_before) / static_cast<float>(gold_cost);
}

namespace {

int32_t ShrinkMultiplier(float ratio, float confidence) {
    const int32_t raw = std::clamp(static_cast<int32_t>(std::lround(100.0f * ratio)), 70, 175);
    const float c = std::clamp(confidence, 0.0f, 1.0f);
    return static_cast<int32_t>(std::lround(100.0f + c * static_cast<float>(raw - 100)));
}

bool HasScanLimitedEntry(const std::vector<AiForceEntry>& force, ResourceID unit_type) {
    for (const AiForceEntry& entry : force) {
        if (entry.stats.unit_type == unit_type && entry.count > 0.0f && entry.stats.scan < entry.stats.range) {
            return true;
        }
    }
    return false;
}

bool HasFieldedEntry(const std::vector<AiForceEntry>& force, ResourceID unit_type) {
    for (const AiForceEntry& entry : force) {
        if (entry.stats.unit_type == unit_type && entry.count > 0.0f) {
            return true;
        }
    }
    return false;
}

}  // namespace

std::vector<int32_t> AiExchange_ComputeCounterMultipliers(const std::vector<AiForceEntry>& own,
                                                          const std::vector<AiForceEntry>& enemy_mix,
                                                          const std::vector<AiUnitCombatStats>& candidates,
                                                          float confidence, bool a_has_spotter,
                                                          const AiExchangeParams& params) {
    std::vector<int32_t> mults(candidates.size(), 100);
    if (candidates.empty() || enemy_mix.empty() || confidence <= 0.0f) {
        return mults;
    }

    std::vector<float> scores(candidates.size(), 0.0f);
    std::vector<bool> is_armed(candidates.size(), false);
    float sum = 0.0f;
    int32_t armed_count = 0;

    for (size_t k = 0; k < candidates.size(); ++k) {
        if (candidates[k].attack <= 0 || candidates[k].shots <= 0) {
            continue;
        }
        is_armed[k] = true;
        scores[k] = std::max(0.0f, AiExchange_MarginalValue(own, enemy_mix, candidates[k], a_has_spotter, params));
        sum += scores[k];
        ++armed_count;
    }

    if (armed_count == 0) {
        return mults;
    }
    const float mean = sum / static_cast<float>(armed_count);
    if (mean <= 1e-6f) {
        return mults;
    }

    for (size_t k = 0; k < candidates.size(); ++k) {
        if (is_armed[k]) {
            mults[k] = ShrinkMultiplier(scores[k] / mean, confidence);
        }
    }

    return mults;
}

std::vector<int32_t> AiExchange_ComputeUpgradeMultipliers(const std::vector<AiForceEntry>& own_all,
                                                          const std::vector<AiForceEntry>& enemy_mix,
                                                          const std::vector<AiUpgradeCandidate>& candidates,
                                                          float confidence, const AiExchangeParams& params) {
    std::vector<int32_t> mults(candidates.size(), 100);
    if (candidates.empty() || own_all.empty() || enemy_mix.empty() || confidence <= 0.0f) {
        return mults;
    }

    std::vector<float> scores(candidates.size(), 0.0f);
    std::vector<bool> modeled(candidates.size(), false);
    float sum = 0.0f;
    int32_t modeled_count = 0;

    for (size_t k = 0; k < candidates.size(); ++k) {
        const AiUpgradeCandidate& cand = candidates[k];
        if (!IsModeledUpgradeTopic(cand.research_topic) || !HasFieldedEntry(own_all, cand.unit_type)) {
            continue;
        }
        if (cand.research_topic == RESEARCH_TOPIC_SCAN && !HasScanLimitedEntry(own_all, cand.unit_type)) {
            continue;
        }
        modeled[k] = true;
        const bool has_spotter = (cand.research_topic != RESEARCH_TOPIC_SCAN);
        scores[k] = std::max(0.0f, AiExchange_UpgradeValue(own_all, enemy_mix, cand.unit_type, cand.research_topic,
                                                           cand.step, cand.gold_cost, has_spotter, params));
        sum += scores[k];
        ++modeled_count;
    }

    if (modeled_count == 0) {
        return mults;
    }
    const float mean = sum / static_cast<float>(modeled_count);
    if (mean <= 1e-7f) {
        return mults;
    }

    for (size_t k = 0; k < candidates.size(); ++k) {
        if (modeled[k]) {
            mults[k] = ShrinkMultiplier(scores[k] / mean, confidence);
        }
    }

    return mults;
}

std::array<int32_t, RESEARCH_TOPIC_COUNT> AiExchange_ComputeResearchMultipliers(
    const std::vector<AiForceEntry>& own_all, const std::vector<AiForceEntry>& enemy_mix, float confidence,
    const AiExchangeParams& params) {
    std::array<int32_t, RESEARCH_TOPIC_COUNT> mults{};
    mults.fill(100);

    if (own_all.empty() || enemy_mix.empty() || confidence <= 0.0f) {
        return mults;
    }

    std::map<ResourceID, float> type_counts;
    for (const AiForceEntry& entry : own_all) {
        if (entry.count > 0.0f) {
            type_counts[entry.stats.unit_type] += entry.count;
        }
    }

    std::vector<ResourceID> eligible_types;
    for (const auto& [type, cnt] : type_counts) {
        if (cnt >= 3.0f) {
            eligible_types.push_back(type);
        }
    }
    if (eligible_types.empty()) {
        return mults;
    }

    static constexpr int32_t kTopics[] = {RESEARCH_TOPIC_ATTACK, RESEARCH_TOPIC_SHOTS, RESEARCH_TOPIC_RANGE,
                                          RESEARCH_TOPIC_ARMOR,  RESEARCH_TOPIC_HITS,  RESEARCH_TOPIC_SCAN};
    std::array<float, RESEARCH_TOPIC_COUNT> scores{};
    std::array<bool, RESEARCH_TOPIC_COUNT> modeled{};
    float sum = 0.0f;
    int32_t modeled_count = 0;

    for (const int32_t topic : kTopics) {
        float topic_score = 0.0f;
        bool any_type = false;
        const bool has_spotter = (topic != RESEARCH_TOPIC_SCAN);

        for (const ResourceID type : eligible_types) {
            if (topic == RESEARCH_TOPIC_SCAN && !HasScanLimitedEntry(own_all, type)) {
                continue;
            }
            any_type = true;
            topic_score +=
                std::max(0.0f, AiExchange_UpgradeValue(own_all, enemy_mix, type, topic, 1, 1, has_spotter, params));
        }

        if (any_type) {
            modeled[topic] = true;
            scores[topic] = topic_score;
            sum += topic_score;
            ++modeled_count;
        }
    }

    if (modeled_count == 0) {
        return mults;
    }
    const float mean = sum / static_cast<float>(modeled_count);
    if (mean <= 1e-7f) {
        return mults;
    }

    for (const int32_t topic : kTopics) {
        if (modeled[topic]) {
            mults[topic] = ShrinkMultiplier(scores[topic] / mean, confidence);
        }
    }

    return mults;
}

float AiExchange_RequiredCommitExchange(float base_commit, float local_confidence) {
    const float c = std::clamp(local_confidence, 0.0f, 1.0f);
    return base_commit * (1.0f + 0.5f * (1.0f - c));
}

int32_t AiExchange_ComputeScaledShare(const std::vector<AiForceEntry>& own_force,
                                      const std::vector<AiForceEntry>& defense, float target_exchange,
                                      int32_t min_share, int32_t max_share, bool a_has_spotter,
                                      const AiExchangeParams& params) {
    if (max_share <= min_share || own_force.empty() || defense.empty()) {
        return min_share;
    }

    const float own_mat = TotalMaterial(own_force);
    if (own_mat <= 0.0f) {
        return min_share;
    }

    const float lo_scale = static_cast<float>(min_share) / own_mat;
    const float hi_scale = static_cast<float>(max_share) / own_mat;

    const float e_hi = AiExchange_Value(ScaleForce(own_force, hi_scale), defense, a_has_spotter, params);
    if (e_hi <= 1e-6f) {
        // Own force cannot hit this defense's domain; avoid uselessly pinning share to max_share.
        return min_share;
    }
    if (e_hi < target_exchange) {
        return max_share;
    }

    const float e_lo = AiExchange_Value(ScaleForce(own_force, lo_scale), defense, a_has_spotter, params);
    if (e_lo >= target_exchange) {
        return min_share;
    }

    float lo = lo_scale;
    float hi = hi_scale;
    for (int32_t iter = 0; iter < 10; ++iter) {
        const float mid = 0.5f * (lo + hi);
        const float e_mid = AiExchange_Value(ScaleForce(own_force, mid), defense, a_has_spotter, params);
        if (e_mid >= target_exchange) {
            hi = mid;
        } else {
            lo = mid;
        }
    }

    return std::clamp(static_cast<int32_t>(std::lround(hi * own_mat)), min_share, max_share);
}

bool AiExchange_ShouldRepairByTripValue(int32_t hits, int32_t base_hits, int32_t unit_material,
                                        int32_t damage_potential, int32_t trip_turns, bool is_lead_unit,
                                        bool has_reachable_site) {
    if (base_hits <= 0) {
        return false;
    }

    // Hard floor: critically damaged units always seek repair even on a safe square.
    if (hits < base_hits / 4 || (is_lead_unit && hits < base_hits / 2)) {
        return true;
    }

    if (!has_reachable_site || hits >= base_hits || hits * 4 >= base_hits * 3) {
        return false;
    }

    const float missing_frac = 1.0f - static_cast<float>(hits) / static_cast<float>(base_hits);
    const float threat_p = (hits > 0) ? std::min(1.0f, static_cast<float>(std::max(0, damage_potential)) /
                                                           static_cast<float>(hits))
                                      : 1.0f;
    const float p_die = std::max(threat_p, missing_frac * (is_lead_unit ? 0.55f : 0.40f));
    const float bias = is_lead_unit ? 0.35f : 0.25f;
    const float round_trip_turns = static_cast<float>(std::max(1, trip_turns * 2 + 1));
    const float mat = static_cast<float>(std::max(1, unit_material));
    const float trip_cost = round_trip_turns * 0.015f * mat;

    return (mat * p_die * bias) > trip_cost;
}
