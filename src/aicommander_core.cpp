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

/* the network of any input size: params = W1 (hidden x inputs), b1, W2 (outputs x hidden), b2 */
std::array<float, AiCommander_OutputSize> ForwardSized(const std::vector<float>& params, const float* features,
                                                       size_t input_size) {
    std::array<float, AiCommander_OutputSize> y{};

    if (params.size() != input_size * AiCommander_HiddenSize + AiCommander_HiddenSize +
                             AiCommander_HiddenSize * AiCommander_OutputSize + AiCommander_OutputSize) {
        return y;
    }

    std::vector<float> x(input_size);
    for (size_t i = 0; i < input_size; ++i) {
        x[i] = std::isfinite(features[i]) ? std::clamp(features[i], -2.0f, 2.0f) : 0.0f;
    }

    const float* w1 = params.data();
    const float* b1 = w1 + input_size * AiCommander_HiddenSize;
    const float* w2 = b1 + AiCommander_HiddenSize;
    const float* b2 = w2 + AiCommander_HiddenSize * AiCommander_OutputSize;

    std::array<float, AiCommander_HiddenSize> h{};
    for (size_t j = 0; j < AiCommander_HiddenSize; ++j) {
        float acc = b1[j];
        const float* row = w1 + j * input_size;
        for (size_t i = 0; i < input_size; ++i) {
            acc += row[i] * x[i];
        }
        h[j] = std::tanh(acc);
    }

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

/* -1..1 to a whole number of steps of \p step, at most \p steps either way; 0 stays 0 */
int32_t Steps(float v, int32_t steps, int32_t step) {
    const float clamped = std::clamp(v, -1.0f, 1.0f);

    return static_cast<int32_t>(std::lround(clamped * static_cast<float>(steps))) * step;
}

/* on (1) above 0.5, off (0) below -0.5, else the team's own value (-1) */
int32_t OnOffOrKeep(float v) { return v > 0.5f ? 1 : (v < -0.5f ? 0 : -1); }

/* research multiplier: -1 -> 50%, 0 -> 100%, +1 -> 200% */
int32_t ResearchPercent(float v) {
    const float clamped = std::clamp(v, -1.0f, 1.0f);

    return std::clamp(static_cast<int32_t>(std::lround(100.0f * std::pow(2.0f, clamped))), 50, 200);
}

}  // namespace

size_t AiCommander_GetInputSize(int32_t version) {
    return version == 2 ? AiCommander2_InputSize : AiCommander_InputSize;
}

size_t AiCommander_GetParamCount(int32_t version) {
    return version == 2 ? AiCommander2_ParamCount : AiCommander_ParamCount;
}

std::array<float, AiCommander_OutputSize> AiCommander_Forward(
    const AiCommanderPolicy& policy, const std::array<float, AiCommander_InputSize>& features) {
    return ForwardSized(policy.params, features.data(), AiCommander_InputSize);
}

std::array<float, AiCommander_OutputSize> AiCommander_ForwardAny(const AiCommanderPolicy& policy,
                                                                 const std::vector<float>& features) {
    const size_t input_size = AiCommander_GetInputSize(policy.version);

    if (features.size() != input_size) {
        return {};
    }

    return ForwardSized(policy.params, features.data(), input_size);
}

AiCommanderAdjustments AiCommander_DecodeAdjustments(const std::array<float, AiCommander_OutputSize>& out,
                                                     bool is_elimination) {
    AiCommanderAdjustments a;

    a.mines_per_factory_delta = Steps(out[0], 2, 1);
    a.factory_spare_delta = Steps(out[1], 4, 2);

    /* build speed: the team's mode in the middle, two faster and two slower modes at the ends */
    if (out[2] > 0.6f) {
        a.build_speed = AiCommander_BuildSpeedMilitaryX4;
    } else if (out[2] > 0.2f) {
        a.build_speed = AiCommander_BuildSpeedPreferX4;
    } else if (out[2] < -0.6f) {
        a.build_speed = AiCommander_BuildSpeedBySpareMining;
    } else if (out[2] < -0.2f) {
        a.build_speed = AiCommander_BuildSpeedByNeed;
    }

    /* version 1 decoded output 3 as the builders value, which never binds (plan 1); here it moves the attack margin */
    a.attack_margin_delta = Steps(out[3], 2, 25);
    a.defense_depth_delta = Steps(out[4], 2, 1);
    a.mine_cover = OnOffOrKeep(out[5]);
    a.ecospheres = is_elimination ? -1 : OnOffOrKeep(out[6]);
    a.material_priority = OnOffOrKeep(out[7]);

    a.bias_land_heavy = BiasPercent(out[8]);
    a.bias_land_light = BiasPercent(out[9]);
    a.bias_air = BiasPercent(out[10]);
    a.bias_sea = BiasPercent(out[11]);
    a.bias_counter = BiasPercent(out[12]);

    a.research_offense = ResearchPercent(out[13]);
    a.research_range_scan = ResearchPercent(out[14]);
    a.research_defense_cost = ResearchPercent(out[15]);

    return a;
}

AiCommanderDirectives AiCommander_DecodeDirectives(const std::array<float, AiCommander_OutputSize>& out,
                                                   bool is_elimination) {
    static constexpr int32_t kMpfChoices[] = {0, 1, 2, 3};
    static constexpr int32_t kSpareChoices[] = {0, 4, 8, 12, 16};
    /* version 1 keeps its choices as trained: Original (1), By need (3), Military x4 (7), Early rush (6), Prefer x4
     * (4), By surplus (5). The comment that came with them named 7 By spare mining and 6 Military x4, but the values
     * are those of AiEconomyBuildSpeed in aieconomy.hpp, which are the modes listed here.
     */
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
                            std::string& error, int32_t version) {
    if (version != 1 && version != 2) {
        error = "unknown policy version " + std::to_string(version) + " (1 or 2)";
        return false;
    }

    const size_t count = AiCommander_GetParamCount(version);

    if (flat.size() != count) {
        error = "expected " + std::to_string(count) + " floats for version " + std::to_string(version) + ", got " +
                std::to_string(flat.size());
        return false;
    }

    out.version = version;
    out.params.assign(count, 0.0f);

    for (size_t i = 0; i < count; ++i) {
        if (!std::isfinite(flat[i])) {
            error = "non-finite parameter at index " + std::to_string(i);
            return false;
        }
        out.params[i] = flat[i];
    }

    out.interval = std::clamp(interval, 1, 50);
    return true;
}
