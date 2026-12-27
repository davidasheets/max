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


#include "ailoadout.hpp"

#include <fstream>

#include "gametest.hpp"
#include "loadout.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "teammissionsupplies.hpp"
#include "units_manager.hpp"
#include "unitvalues.hpp"

/* What a computer player with a saved loadout starts with. A tank costs 12, a constructor 24, 5 material cost 1. */

namespace {

class ComputerLoadoutTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        std::filesystem::create_directories(Loadout_GetFolder());
        ResourceManager_GetSettings()->SetStringValue(AiLoadout_GetSettingKey(Team), "test.json");
        UnitsManager_TeamInfo[Team].stats_gold_spent_on_upgrades = 0;

        /* the mission hands out an empty engineer */
        Add(ENGINEER, 0);
    }

    void Add(ResourceID unit_type, uint16_t cargo) {
        supplies.units.PushBack(&unit_type);
        supplies.cargos.PushBack(&cargo);
    }

    bool Apply(const std::string& contents, uint16_t gold) {
        std::ofstream(Loadout_GetFolder() / "test.json") << "{\"version\": 1, " << contents << "}";
        supplies.team_gold = gold;

        return AiLoadout_Apply(Team, supplies);
    }

    static int32_t GetTankAttack() {
        return UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[Team], TANK)->GetAttribute(ATTRIB_ATTACK);
    }

    static constexpr uint16_t Team{PLAYER_TEAM_GREEN};
    TeamMissionSupplies supplies;
};

TEST_F(ComputerLoadoutTest, EveryTeamHasASettingOfItsOwn) {
    EXPECT_EQ(AiLoadout_GetSettingKey(PLAYER_TEAM_RED), "red_team_computer_loadout");
    EXPECT_EQ(AiLoadout_GetSettingKey(PLAYER_TEAM_GREEN), "green_team_computer_loadout");
    EXPECT_EQ(AiLoadout_GetSettingKey(-1), "");
    EXPECT_EQ(AiLoadout_GetSelected(PLAYER_TEAM_RED), "");
    EXPECT_EQ(AiLoadout_GetSelected(PLAYER_TEAM_GREEN), "test.json");
}

TEST_F(ComputerLoadoutTest, CargoOfTheFreeUnitsThenUnitsThenUpgrades) {
    ASSERT_TRUE(Apply(R"("units": [{"type": "ENGINEER", "cargo": 20, "free": true}, {"type": "TANK"},
                                   {"type": "CONSTRCT", "cargo": 30}], "upgrades": {"TANK": {"attack": 18}})",
                      200));

    ASSERT_EQ(supplies.units.GetCount(), 3u);
    EXPECT_EQ(*supplies.cargos[0], 20);
    EXPECT_EQ(*supplies.units[1], TANK);
    EXPECT_EQ(*supplies.units[2], CONSTRCT);
    EXPECT_EQ(*supplies.cargos[2], 30);
    EXPECT_EQ(GetTankAttack(), 18);

    /* 4 for the cargo, 12 for the tank, 30 for the constructor and its cargo, the rest for the upgrade */
    const auto upgrade_cost = static_cast<int32_t>(UnitsManager_TeamInfo[Team].stats_gold_spent_on_upgrades);

    EXPECT_GT(upgrade_cost, 0);
    EXPECT_EQ(supplies.team_gold, 200 - 4 - 12 - 30 - upgrade_cost);
}

TEST_F(ComputerLoadoutTest, WithoutTheMoneyItStopsThere) {
    ASSERT_TRUE(Apply(R"("units": [{"type": "TANK"}, {"type": "TANK"}, {"type": "SCOUT"}],
                         "upgrades": {"TANK": {"attack": 18}})",
                      20));

    /* the scout and the upgrade come after the tank that was too much */
    EXPECT_EQ(supplies.units.GetCount(), 2u);
    EXPECT_EQ(supplies.team_gold, 8);
    EXPECT_EQ(GetTankAttack(), 16);
}

TEST_F(ComputerLoadoutTest, TheLastUnitGetsTheCargoThatIsLeft) {
    ASSERT_TRUE(Apply(R"("units": [{"type": "CONSTRCT", "cargo": 60}])", 30));
    ASSERT_EQ(supplies.units.GetCount(), 2u);
    EXPECT_EQ(*supplies.cargos[1], 30);
    EXPECT_EQ(supplies.team_gold, 0);
}

TEST_F(ComputerLoadoutTest, NotInNetworkGamesOrWithoutTheFile) {
    const std::string units = R"("units": [{"type": "TANK"}])";

    Remote_IsNetworkGame = true;
    EXPECT_FALSE(Apply(units, 100));

    Remote_IsNetworkGame = false;
    ResourceManager_GetSettings()->SetStringValue(AiLoadout_GetSettingKey(Team), "missing.json");
    EXPECT_FALSE(Apply(units, 100));

    ResourceManager_GetSettings()->SetStringValue(AiLoadout_GetSettingKey(Team), "");
    EXPECT_FALSE(Apply(units, 100));

    EXPECT_EQ(supplies.units.GetCount(), 1u);
    EXPECT_EQ(supplies.team_gold, 100);
}

}  // namespace
