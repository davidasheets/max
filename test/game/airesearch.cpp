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


#include "airesearch.hpp"

#include "aiteams.hpp"
#include "gametest.hpp"

namespace {

class AiResearchTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        AiResearch_InitDefaults();
    }

    void TearDown() override {
        AiResearch_InitDefaults();
        GameTest::TearDown();
    }
};

/* 100% for all but cost, which the original computer player never researches */
TEST_F(AiResearchTest, TheDefaultsAreTheOriginalGame) {
    const AiResearchConfig config = AiResearch_GetDefaultConfig();

    for (int32_t topic = 0; topic < AI_RESEARCH_COUNT; ++topic) {
        EXPECT_EQ(config.values[topic], topic == RESEARCH_TOPIC_COST ? 0 : 100) << topic;
        EXPECT_EQ(AiResearch_Get(PLAYER_TEAM_GREEN, topic), config.values[topic]) << topic;
    }

    EXPECT_EQ(AiResearch_GetSettingsConfig(), config);
    EXPECT_EQ(AiResearch_FindPreset(config), AI_RESEARCH_PRESET_BALANCED);
}

TEST_F(AiResearchTest, EveryPresetIsFoundAgain) {
    for (int32_t preset = 0; preset < AI_RESEARCH_PRESET_COUNT; ++preset) {
        const AiResearchConfig config = AiResearch_GetPresetConfig(preset);

        EXPECT_EQ(AiResearch_FindPreset(config), preset);
        EXPECT_EQ(AiResearch_Clamp(config), config) << preset;
    }

    AiResearchConfig config = AiResearch_GetDefaultConfig();

    config.values[RESEARCH_TOPIC_RANGE] = 125;
    EXPECT_EQ(AiResearch_FindPreset(config), -1);
}

TEST_F(AiResearchTest, ValuesStayInTheirLimits) {
    AiResearchConfig config;

    config.values.fill(100000);
    config.values[0] = -5;
    config = AiResearch_Clamp(config);

    EXPECT_EQ(config.values[0], AiResearch_GetValueInfo(0).minimum);
    EXPECT_EQ(config.values[1], AiResearch_GetValueInfo(1).maximum);
}

TEST_F(AiResearchTest, ATeamCanHaveSettingsOfItsOwn) {
    const AiResearchConfig range = AiResearch_GetPresetConfig(AI_RESEARCH_PRESET_LONG_RANGE);

    EXPECT_FALSE(AiResearch_HasSettingsTeamConfig(PLAYER_TEAM_GREEN));
    AiResearch_SetSettingsConfig(range, PLAYER_TEAM_GREEN);
    EXPECT_TRUE(AiResearch_HasSettingsTeamConfig(PLAYER_TEAM_GREEN));
    EXPECT_EQ(AiResearch_GetSettingsConfig(PLAYER_TEAM_GREEN), range);
    EXPECT_EQ(AiResearch_GetSettingsConfig(PLAYER_TEAM_BLUE), AiResearch_GetDefaultConfig());

    AiResearch_ClearSettingsTeamConfig(PLAYER_TEAM_GREEN);
    EXPECT_EQ(AiResearch_GetSettingsConfig(PLAYER_TEAM_GREEN), AiResearch_GetDefaultConfig());
}

TEST_F(AiResearchTest, SaveAndLoadWithTheValuesOfATeam) {
    AiResearchTeamConfigs configs;

    configs.all = AiResearch_GetPresetConfig(AI_RESEARCH_PRESET_MOBILE);
    configs.teams[PLAYER_TEAM_GREEN] = AiResearch_GetPresetConfig(AI_RESEARCH_PRESET_ARMOURED);
    AiResearch_SetTeamConfigs(configs);

    const std::string state = AiResearch_SaveState();

    AiResearch_InitDefaults();
    EXPECT_TRUE(AiResearch_LoadState(state));
    EXPECT_EQ(AiResearch_GetConfig(), configs.all);
    EXPECT_EQ(AiResearch_GetConfig(PLAYER_TEAM_GREEN), *configs.teams[PLAYER_TEAM_GREEN]);
    EXPECT_EQ(AiResearch_GetConfig(PLAYER_TEAM_BLUE), configs.all);
}

}  // namespace
