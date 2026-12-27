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

#include "gametest.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"

namespace {

/* the rules that a save keeps: the setting and the function that tells whether the rule is on */
struct Rule {
    const char* setting;
    bool (*is_on)();
    bool default_on;
};

constexpr Rule Rules[] = {
    {"repair_upgrades", RepairUpgrade_IsOn, false},
    {"supply_busy_builders", BuilderSupply_IsOn, true},
    {"target_clearing_bulldozers", ClearingTarget_IsOn, true},
    {"line_builders_wait", LineBuilders_IsOn, true},
    {"transport_builders", TransportBuilders_IsOn, true},
    {"mining_spare_capacity", MiningSpare_IsOn, true},
    {"turrets_abort_attack", TurretsAbortAttack_IsOn, false},
    {"turrets_target_buildings", TurretsTargetBuildings_IsOn, false},
    {"units_target_buildings", UnitsTargetBuildings_IsOn, false},
    {"building_attack_button", BuildingAttackButton_IsOn, false},
    {"auto_transfer", AutoTransfer_IsOn, false},
    {"constructor_roads", ConstructorRoads_IsOn, false},
    {"constructor_platforms", ConstructorPlatforms_IsOn, false},
    {"constructor_bridges", ConstructorBridges_IsOn, false},
    {"small_mining_station", SmallMiningStation_IsOn, false},
    {"auto_bulldozers", AutoBulldozers_IsOn, true},
    {"auto_repair", AutoRepair_IsOn, true},
    {"auto_supply", AutoSupply_IsOn, true},
    {"auto_scouting", AutoScouting_IsOn, true},
    {"surveyor_coverage", SurveyorCoverage_IsOn, false},
};

class RulesStateTest : public GameTest {};

TEST_F(RulesStateTest, ASaveWithoutTheRulesHasTheDefaults) {
    ASSERT_TRUE(RepairUpgrade_LoadState("{}"));

    for (const Rule& rule : Rules) {
        EXPECT_EQ(rule.is_on(), rule.default_on) << rule.setting;
    }

    EXPECT_FALSE(OriginalGame_IsOn());
}

TEST_F(RulesStateTest, TheDefaultsOfSavesAndSettingsAreTheSame) {
    for (const Rule& rule : Rules) {
        EXPECT_EQ(ResourceManager_GetSettings()->GetNumericValue(rule.setting) != 0, rule.default_on) << rule.setting;
    }
}

TEST_F(RulesStateTest, EveryRuleIsKeptInASave) {
    /* each rule the other way round than its default */
    ASSERT_TRUE(RepairUpgrade_LoadState("{}"));
    std::string state = RepairUpgrade_SaveState();

    for (const char digit : {'0', '1'}) {
        for (char& c : state) {
            if (c == digit) {
                c = digit == '0' ? 'x' : '0';
            }
        }
    }

    for (char& c : state) {
        if (c == 'x') {
            c = '1';
        }
    }

    ASSERT_TRUE(RepairUpgrade_LoadState(state));
    EXPECT_EQ(RepairUpgrade_SaveState(), state);

    EXPECT_TRUE(OriginalGame_IsOn());
    OriginalGame_SetOn(false);

    for (const Rule& rule : Rules) {
        EXPECT_NE(rule.is_on(), rule.default_on) << rule.setting;
    }
}

TEST_F(RulesStateTest, OriginalGameSwitchesEveryRuleOff) {
    ASSERT_TRUE(RepairUpgrade_LoadState("{}"));
    OriginalGame_SetOn(true);

    for (const Rule& rule : Rules) {
        EXPECT_FALSE(rule.is_on()) << rule.setting;
    }
}

TEST_F(RulesStateTest, ADamagedSaveIsReported) { EXPECT_FALSE(RepairUpgrade_LoadState("{broken")); }

}  // namespace
