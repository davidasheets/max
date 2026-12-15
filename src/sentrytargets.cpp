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

#include "sentrytargets.hpp"

#include <algorithm>

#include "factorystate.hpp"

SentryTargetClass SentryTargets_GetBuildingClass(ResourceID type, bool armed, bool threatens, bool splits_complex) {
    if (armed) {
        return threatens ? SENTRY_TARGET_THREAT : SENTRY_TARGET_ARMED;
    }

    if (type == CNCT_4W) {
        return splits_complex ? SENTRY_TARGET_SPLIT : SENTRY_TARGET_CONNECTOR;
    }

    if (FactoryState_IsFactoryType(type)) {
        return SENTRY_TARGET_FACTORY;
    }

    if (type == MININGST || type == SMLMINE) {
        return SENTRY_TARGET_MINING;
    }

    if (type == POWERSTN || type == POWGEN || type == COMMTWR) {
        return SENTRY_TARGET_POWER;
    }

    return SENTRY_TARGET_OTHER;
}

SentryTargetClass SentryTargets_GetUnitClass(bool armed, bool threatens) {
    return armed && threatens ? SENTRY_TARGET_THREAT : SENTRY_TARGET_UNIT;
}

/* the share of its hits a target has left, in thousandths: a lower value is a more damaged target */
static int32_t SentryTargets_GetHealth(const SentryCandidate& candidate) {
    return candidate.max_hits > 0 ? candidate.hits * 1000 / candidate.max_hits : 1000;
}

bool SentryTargets_IsBefore(const SentryCandidate& first, const SentryCandidate& second) {
    if (first.target_class != second.target_class) {
        return first.target_class < second.target_class;
    }

    if (first.can_destroy != second.can_destroy) {
        return first.can_destroy;
    }

    const int32_t first_health = SentryTargets_GetHealth(first);
    const int32_t second_health = SentryTargets_GetHealth(second);

    if (first_health != second_health) {
        return first_health < second_health;
    }

    if (first.distance_squared != second.distance_squared) {
        return first.distance_squared < second.distance_squared;
    }

    return first.id < second.id;
}

int32_t SentryTargets_Choose(const std::vector<SentryCandidate>& candidates) {
    int32_t best = -1;

    for (size_t index = 0; index < candidates.size(); ++index) {
        if (best < 0 || SentryTargets_IsBefore(candidates[index], candidates[static_cast<size_t>(best)])) {
            best = static_cast<int32_t>(index);
        }
    }

    return best;
}

bool SentryTargets_SplitsGraph(const std::vector<std::vector<size_t>>& neighbours, size_t node) {
    if (node >= neighbours.size() || neighbours[node].size() < 2) {
        return false;
    }

    /* the pieces that the neighbours of the node are in once it is gone: one flood fill from the first neighbour,
     * the node is split off when another neighbour was not reached
     */
    std::vector<bool> seen(neighbours.size(), false);
    std::vector<size_t> open;

    seen[node] = true;
    seen[neighbours[node].front()] = true;
    open.push_back(neighbours[node].front());

    while (!open.empty()) {
        const size_t current = open.back();

        open.pop_back();

        for (const size_t next : neighbours[current]) {
            if (next < seen.size() && !seen[next]) {
                seen[next] = true;
                open.push_back(next);
            }
        }
    }

    for (const size_t neighbour : neighbours[node]) {
        if (neighbour < seen.size() && !seen[neighbour]) {
            return true;
        }
    }

    return false;
}

int32_t SentryTargets_GetCutOffWeight(const std::vector<std::vector<size_t>>& neighbours,
                                      const std::vector<int32_t>& weights, size_t node) {
    if (node >= neighbours.size() || weights.size() != neighbours.size()) {
        return 0;
    }

    /* the pieces without the node, by flood fill; all of them but the heaviest are cut off */
    std::vector<int32_t> piece(neighbours.size(), -1);
    std::vector<int32_t> piece_weights;
    int32_t total = 0;

    piece[node] = -2;

    for (size_t start = 0; start < neighbours.size(); ++start) {
        if (piece[start] != -1) {
            continue;
        }

        const int32_t id = static_cast<int32_t>(piece_weights.size());
        std::vector<size_t> open{start};
        int32_t weight = 0;

        piece[start] = id;

        while (!open.empty()) {
            const size_t current = open.back();

            open.pop_back();
            weight += weights[current];

            for (const size_t next : neighbours[current]) {
                if (next < piece.size() && piece[next] == -1) {
                    piece[next] = id;
                    open.push_back(next);
                }
            }
        }

        piece_weights.push_back(weight);
        total += weight;
    }

    if (piece_weights.size() < 2) {
        return 0;
    }

    return total - *std::max_element(piece_weights.begin(), piece_weights.end());
}

bool SentryTargets_IsLargeSplit(int32_t cut_off_weight, int32_t total_weight) {
    return cut_off_weight >= 3 && cut_off_weight * 5 >= total_weight;
}
