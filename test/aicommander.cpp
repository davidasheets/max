/* Copyright (c) 2026 M.A.X. Port Team */

#include "aicommander_core.hpp"

#include <gtest/gtest.h>

TEST(AiCommanderCoreTest, ZeroWeightsProduceNeutralOutputs) {
    AiCommanderPolicy policy{};
    std::array<float, AiCommander_InputSize> features{};
    features[0] = 0.5f;
    features[8] = 1.0f;

    const auto out = AiCommander_Forward(policy, features);
    for (float v : out) {
        EXPECT_FLOAT_EQ(v, 0.0f);
    }

    const auto d = AiCommander_DecodeDirectives(out, false);
    EXPECT_EQ(d.bias_land_heavy, 100);
    EXPECT_EQ(d.bias_air, 100);
    EXPECT_EQ(d.bias_sea, 100);
    EXPECT_EQ(d.points_chase, 1);
    EXPECT_EQ(d.ecospheres_early, 0);
}

TEST(AiCommanderCoreTest, EliminationSuppressesEcosphereDirectives) {
    std::array<float, AiCommander_OutputSize> out{};
    out[6] = 1.0f; /* strong eco-sphere push */

    const auto normal = AiCommander_DecodeDirectives(out, false);
    EXPECT_EQ(normal.points_chase, 1);
    EXPECT_EQ(normal.ecospheres_early, 1);
    EXPECT_EQ(normal.ecosphere_cover, 1);

    const auto elim = AiCommander_DecodeDirectives(out, true);
    EXPECT_EQ(elim.points_chase, 0);
    EXPECT_EQ(elim.ecospheres_early, 0);
    EXPECT_EQ(elim.ecosphere_cover, 0);
}

TEST(AiCommanderCoreTest, LoadParamsValidatesSizeAndFiniteness) {
    AiCommanderPolicy policy{};
    std::string error;

    std::vector<float> bad_size(10, 0.0f);
    EXPECT_FALSE(AiCommander_LoadParams(bad_size, 5, policy, error));

    std::vector<float> good(AiCommander_ParamCount, 0.1f);
    EXPECT_TRUE(AiCommander_LoadParams(good, 5, policy, error));
    EXPECT_EQ(policy.interval, 5);
    EXPECT_FLOAT_EQ(policy.params[0], 0.1f);
}

TEST(AiCommanderCoreTest, BiasPercentAndResearchBounds) {
    std::array<float, AiCommander_OutputSize> lo{};
    std::array<float, AiCommander_OutputSize> hi{};
    lo.fill(-1.0f);
    hi.fill(1.0f);

    const auto d_lo = AiCommander_DecodeDirectives(lo, false);
    const auto d_hi = AiCommander_DecodeDirectives(hi, false);

    EXPECT_GE(d_lo.bias_land_heavy, 25);
    EXPECT_LE(d_lo.bias_land_heavy, 40);
    EXPECT_EQ(d_hi.bias_land_heavy, 300);
    EXPECT_EQ(d_lo.research_offense, 50);
    EXPECT_EQ(d_hi.research_offense, 200);
}
