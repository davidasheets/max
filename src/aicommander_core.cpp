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

#include "aicommander_core.hpp"

#include <algorithm>
#include <cmath>

namespace {

int32_t PickBucket(float v, const int32_t* choices, size_t count) {
    const float clamped = std::clamp(v, -1.0f, 1.0f);
    const float u = (clamped + 1.0f) * 0.5f; /* [0, 1] */
    const size_t idx = std::min(count - 1, static_cast<size_t>(u * static_cast<float>(count)));
    return choices[idx];
}

int32_t BiasPercent(float v) {
    /* Smooth exponential multiplier: -1 -> 25%, 0 -> 100%, +1 -> 300% */
    const float clamped = std::clamp(v, -1.0f, 1.0f);
    const float mult = std::pow(3.0f, clamped);
    return std::clamp(static_cast<int32_t>(std::lround(mult * 100.0f)), 25, 300);
}

int32_t ResearchWeight(float v) {
    /* -1 -> 50, 0 -> 125, +1 -> 200 */
    const float clamped = std::clamp(v, -1.0f, 1.0f);
    return std::clamp(static_cast<int32_t>(std::lround(125.0f + clamped * 75.0f)), 50, 200);
}

}  // namespace

std::array<float, AiCommander_OutputSize> AiCommander_Forward(
    const AiCommanderPolicy& policy, const std::array<float, AiCommander_InputSize>& features) {
    std::array<float, AiCommander_InputSize> x{};
    for (size_t i = 0; i < AiCommander_InputSize; ++i) {
        x[i] = std::isfinite(features[i]) ? std::clamp(features[i], -2.0f, 2.0f) : 0.0f;
    }

    const float* w1 = policy.params.data();
    const float* b1 = w1 + AiCommander_W1Size;
    const float* w2 = b1 + AiCommander_B1Size;
    const float* b2 = w2 + AiCommander_W2Size;

    std::array<float, AiCommander_HiddenSize> h{};
    for (size_t j = 0; j < AiCommander_HiddenSize; ++j) {
        float acc = b1[j];
        const float* row = w1 + j * AiCommander_InputSize;
        for (size_t i = 0; i < AiCommander_InputSize; ++i) {
            acc += row[i] * x[i];
        }
        h[j] = std::tanh(acc);
    }

    std::array<float, AiCommander_OutputSize> y{};
    for (size_t k = 0; k < AiCommander_OutputSize; ++k) {
        float acc = b2[k];
        const float* row = w2 + k * AiCommander_HiddenSize;
        for (size_t j = 0; j < AiCommander_HiddenSize; ++j) {
            acc += row[j] * h[j];
        }
        y[k] = std::tanh(acc);
    }

    return y;
}

AiCommanderDirectives AiCommander_DecodeDirectives(const std::array<float, AiCommander_OutputSize>& out,
                                                   bool is_elimination) {
    static constexpr int32_t kMpfChoices[] = {0, 1, 2, 3};
    static constexpr int32_t kSpareChoices[] = {0, 4, 8, 12, 16};
    /* AI_BUILD_SPEED_ORIGINAL=1, BY_NEED=3, PREFER_X4=4, EARLY_RUSH=5, MILITARY_X4=6, BY_SPARE_MINING=7 */
    static constexpr int32_t kSpeedChoices[] = {1, 3, 7, 6, 4, 5};
    static constexpr int32_t kBuildersChoices[] = {0, 1, 2, 3};
    static constexpr int32_t kDefenseChoices[] = {0, 1, 2, 3};

    AiCommanderDirectives d;
    d.mines_per_factory = PickBucket(out[0], kMpfChoices, std::size(kMpfChoices));
    d.factory_spare = PickBucket(out[1], kSpareChoices, std::size(kSpareChoices));
    d.build_speed = PickBucket(out[2], kSpeedChoices, std::size(kSpeedChoices));
    d.builders = PickBucket(out[3], kBuildersChoices, std::size(kBuildersChoices));
    d.defense_depth = PickBucket(out[4], kDefenseChoices, std::size(kDefenseChoices));
    d.mine_cover = out[5] > 0.0f ? 1 : 0;

    if (!is_elimination) {
        if (out[6] > 0.35f) {
            d.points_chase = 1;
            d.ecospheres_early = 1;
            d.ecosphere_cover = 1;
        } else if (out[6] > -0.20f) {
            d.points_chase = 1;
            d.ecospheres_early = 0;
            d.ecosphere_cover = 1;
        } else {
            d.points_chase = 0;
            d.ecospheres_early = 0;
            d.ecosphere_cover = 0;
        }
    }

    d.material_priority = out[7] > 0.0f ? 1 : 0;

    d.bias_land_heavy = BiasPercent(out[8]);
    d.bias_land_light = BiasPercent(out[9]);
    d.bias_air = BiasPercent(out[10]);
    d.bias_sea = BiasPercent(out[11]);
    d.bias_counter = BiasPercent(out[12]);

    d.research_offense = ResearchWeight(out[13]);
    d.research_range_scan = ResearchWeight(out[14]);
    d.research_defense_cost = ResearchWeight(out[15]);

    return d;
}

bool AiCommander_LoadParams(const std::vector<float>& flat, int32_t interval, AiCommanderPolicy& out,
                            std::string& error) {
    if (flat.size() != AiCommander_ParamCount) {
        error = "expected " + std::to_string(AiCommander_ParamCount) + " floats, got " + std::to_string(flat.size());
        return false;
    }

    for (size_t i = 0; i < AiCommander_ParamCount; ++i) {
        if (!std::isfinite(flat[i])) {
            error = "non-finite parameter at index " + std::to_string(i);
            return false;
        }
        out.params[i] = flat[i];
    }

    out.interval = std::clamp(interval, 1, 50);
    return true;
}
