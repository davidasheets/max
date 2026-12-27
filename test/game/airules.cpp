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

#include "airules.hpp"

#include "gametest.hpp"
#include "repairupgrade.hpp"

namespace {

class AiRulesTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        AiRules_InitDefaults();
    }

    void TearDown() override {
        AiRules_InitDefaults();
        GameTest::TearDown();
    }
};

TEST_F(AiRulesTest, NobodyUsesARuleThatIsOff) {
    AiRules_SetOn(AI_RULE_AUTO_TRANSFER, true);

    EXPECT_FALSE(AiRules_MayUse(AI_RULE_AUTO_TRANSFER, PLAYER_TEAM_RED));
    EXPECT_FALSE(AiRules_MayUse(AI_RULE_AUTO_TRANSFER, PLAYER_TEAM_GREEN));
}

TEST_F(AiRulesTest, ComputerPlayersNeedTheirOwnSwitch) {
    AutoTransfer_SetOn(true);

    EXPECT_TRUE(AiRules_MayUse(AI_RULE_AUTO_TRANSFER, PLAYER_TEAM_RED));
    EXPECT_FALSE(AiRules_MayUse(AI_RULE_AUTO_TRANSFER, PLAYER_TEAM_GREEN));

    AiRules_SetOn(AI_RULE_AUTO_TRANSFER, true);
    EXPECT_TRUE(AiRules_MayUse(AI_RULE_AUTO_TRANSFER, PLAYER_TEAM_GREEN));
}

TEST_F(AiRulesTest, OriginalGameSwitchesThemOff) {
    RepairUpgrade_SetOn(true);
    EXPECT_TRUE(AiRules_MayUse(AI_RULE_REPAIR_UPGRADES, PLAYER_TEAM_GREEN));

    OriginalGame_SetOn(true);
    EXPECT_FALSE(AiRules_MayUse(AI_RULE_REPAIR_UPGRADES, PLAYER_TEAM_GREEN));
    EXPECT_FALSE(AiRules_MayUse(AI_RULE_REPAIR_UPGRADES, PLAYER_TEAM_RED));
}

TEST_F(AiRulesTest, SaveAndLoad) {
    AiRules_SetOn(AI_RULE_AUTO_SUPPLY, true);
    AiRules_SetOn(AI_RULE_REPAIR_UPGRADES, false);

    const std::string state = AiRules_SaveState();

    AiRules_InitDefaults();
    EXPECT_EQ(AiRules_GetStoredValue("ai_auto_supply"), 0);
    EXPECT_EQ(AiRules_GetStoredValue("ai_repair_upgrades"), 1);

    EXPECT_TRUE(AiRules_LoadState(state));
    EXPECT_EQ(AiRules_GetStoredValue("ai_auto_supply"), 1);
    EXPECT_EQ(AiRules_GetStoredValue("ai_repair_upgrades"), 0);
}

TEST_F(AiRulesTest, OldAndDamagedSavesHaveTheDefaults) {
    AiRules_SetOn(AI_RULE_AUTO_SUPPLY, true);
    EXPECT_TRUE(AiRules_LoadState("{}"));
    EXPECT_EQ(AiRules_GetStoredValue("ai_auto_supply"), 0);
    EXPECT_EQ(AiRules_GetStoredValue("ai_repair_upgrades"), 1);

    AiRules_SetOn(AI_RULE_AUTO_SUPPLY, true);
    EXPECT_FALSE(AiRules_LoadState("{broken"));
    EXPECT_EQ(AiRules_GetStoredValue("ai_auto_supply"), 0);
}

}  // namespace
