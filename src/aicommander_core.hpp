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

#ifndef AICOMMANDER_CORE_HPP
#define AICOMMANDER_CORE_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

/* Pure, zero-dependency MLP inference & directive decoding for the Stage 3b (#170) Hierarchical Macro-Commander AI.
 * Kept independent of game globals so it can be unit-tested directly in max_tests.
 */
static constexpr size_t AiCommander_InputSize = 32;
static constexpr size_t AiCommander_HiddenSize = 24;
static constexpr size_t AiCommander_OutputSize = 16;

static constexpr size_t AiCommander_W1Size = AiCommander_InputSize * AiCommander_HiddenSize;   /* 768 */
static constexpr size_t AiCommander_B1Size = AiCommander_HiddenSize;                           /* 24 */
static constexpr size_t AiCommander_W2Size = AiCommander_HiddenSize * AiCommander_OutputSize;  /* 384 */
static constexpr size_t AiCommander_B2Size = AiCommander_OutputSize;                           /* 16 */
static constexpr size_t AiCommander_ParamCount =
    AiCommander_W1Size + AiCommander_B1Size + AiCommander_W2Size + AiCommander_B2Size;         /* 1192 */

/* Decoded macro/military directives produced by the commander policy every N turns. */
struct AiCommanderDirectives {
    /* Economy overrides */
    int32_t mines_per_factory{0};
    int32_t factory_spare{0};
    int32_t build_speed{0};      /* AiEconomyBuildSpeed */
    int32_t builders{0};
    int32_t defense_depth{0};
    int32_t mine_cover{0};
    int32_t points_chase{0};
    int32_t ecospheres_early{0};
    int32_t ecosphere_cover{0};
    int32_t material_priority{0};

    /* Live unit-class production weight multipliers in percent (25..300, 100 = neutral) */
    int32_t bias_land_heavy{100};
    int32_t bias_land_light{100};
    int32_t bias_air{100};
    int32_t bias_sea{100};
    int32_t bias_counter{100};

    /* Live research weight overrides (50..200, 100 = neutral) */
    int32_t research_offense{100};
    int32_t research_range_scan{100};
    int32_t research_defense_cost{100};
};

struct AiCommanderPolicy {
    int32_t interval{5};
    std::array<float, AiCommander_ParamCount> params{};
};

/* Runs a deterministic 2-layer tanh MLP forward pass: out = tanh(W2 * tanh(W1 * clamp(in, -2, 2) + b1) + b2). */
[[nodiscard]] std::array<float, AiCommander_OutputSize> AiCommander_Forward(
    const AiCommanderPolicy& policy, const std::array<float, AiCommander_InputSize>& features);

/* Maps raw [-1, 1] network outputs into concrete economy, unit-class production, and research directives.
 * When is_elimination is true, eco-sphere directives are forced off.
 */
[[nodiscard]] AiCommanderDirectives AiCommander_DecodeDirectives(
    const std::array<float, AiCommander_OutputSize>& out, bool is_elimination);

/* Parses a flat parameter vector (length AiCommander_ParamCount) into a policy; returns false if length mismatches. */
[[nodiscard]] bool AiCommander_LoadParams(const std::vector<float>& flat, int32_t interval, AiCommanderPolicy& out,
                                          std::string& error);

#endif /* AICOMMANDER_CORE_HPP */
