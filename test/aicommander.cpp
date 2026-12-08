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

TEST(AiCommanderCoreTest, Version2ZeroPolicyAdjustsNothing) {
    AiCommanderPolicy policy{};
    std::string error;

    ASSERT_TRUE(AiCommander_LoadParams(std::vector<float>(AiCommander2_ParamCount, 0.0f), 5, policy, error, 2));
    EXPECT_EQ(policy.version, 2);

    std::vector<float> features(AiCommander2_InputSize, 0.7f);
    const auto out = AiCommander_ForwardAny(policy, features);

    for (float v : out) {
        EXPECT_FLOAT_EQ(v, 0.0f);
    }

    const auto a = AiCommander_DecodeAdjustments(out, false);
    EXPECT_EQ(a.mines_per_factory_delta, 0);
    EXPECT_EQ(a.factory_spare_delta, 0);
    EXPECT_EQ(a.build_speed, -1);
    EXPECT_EQ(a.attack_margin_delta, 0);
    EXPECT_EQ(a.defense_depth_delta, 0);
    EXPECT_EQ(a.mine_cover, -1);
    EXPECT_EQ(a.ecospheres, -1);
    EXPECT_EQ(a.material_priority, -1);
    EXPECT_EQ(a.bias_land_heavy, 100);
    EXPECT_EQ(a.bias_counter, 100);
    EXPECT_EQ(a.research_offense, 100);
    EXPECT_EQ(a.research_defense_cost, 100);
}

TEST(AiCommanderCoreTest, Version2Extremes) {
    std::array<float, AiCommander_OutputSize> hi{};
    std::array<float, AiCommander_OutputSize> lo{};
    hi.fill(1.0f);
    lo.fill(-1.0f);

    const auto a_hi = AiCommander_DecodeAdjustments(hi, false);
    const auto a_lo = AiCommander_DecodeAdjustments(lo, true);

    EXPECT_EQ(a_hi.mines_per_factory_delta, 2);
    EXPECT_EQ(a_lo.mines_per_factory_delta, -2);
    EXPECT_EQ(a_hi.factory_spare_delta, 8);
    EXPECT_EQ(a_hi.attack_margin_delta, 50);
    EXPECT_EQ(a_lo.attack_margin_delta, -50);
    EXPECT_EQ(a_hi.build_speed, AiCommander_BuildSpeedMilitaryX4);
    EXPECT_EQ(a_lo.build_speed, AiCommander_BuildSpeedBySpareMining);
    EXPECT_EQ(a_hi.mine_cover, 1);
    EXPECT_EQ(a_lo.mine_cover, 0);
    EXPECT_EQ(a_hi.ecospheres, 1);
    EXPECT_EQ(a_lo.ecospheres, -1); /* elimination: the eco-sphere output is ignored */
    EXPECT_EQ(a_hi.research_offense, 200);
    EXPECT_EQ(a_lo.research_offense, 50);
}

TEST(AiCommanderCoreTest, LoadParamsChecksTheVersion) {
    AiCommanderPolicy policy{};
    std::string error;

    EXPECT_FALSE(AiCommander_LoadParams(std::vector<float>(AiCommander_ParamCount, 0.0f), 5, policy, error, 2));
    EXPECT_FALSE(AiCommander_LoadParams(std::vector<float>(AiCommander2_ParamCount, 0.0f), 5, policy, error, 1));
    EXPECT_FALSE(AiCommander_LoadParams(std::vector<float>(AiCommander_ParamCount, 0.0f), 5, policy, error, 3));
    EXPECT_TRUE(AiCommander_LoadParams(std::vector<float>(AiCommander_ParamCount, 0.0f), 5, policy, error, 1));
    EXPECT_EQ(policy.version, 1);
}
