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

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>

#include "ai.hpp"
#include "aidifficulty.hpp"
#include "aieconomy.hpp"
#include "aifavorite.hpp"
#include "aiopening.hpp"
#include "airesearch.hpp"
#include "airules.hpp"
#include "autohistory.hpp"
#include "autotransfer.hpp"
#include "autounits.hpp"
#include "behaviordefaults.hpp"
#include "buildingsets.hpp"
#include "constructorblocks.hpp"
#include "constructorseries.hpp"
#include "controlgroups.hpp"
#include "economyreport.hpp"
#include "elimination.hpp"
#include "factoryrally.hpp"
#include "fillarrival.hpp"
#include "gamerecord.hpp"
#include "gametest.hpp"
#include "ignoredunits.hpp"
#include "maxmaterial.hpp"
#include "pathchain.hpp"
#include "repairupgrade.hpp"
#include "reportmenu.hpp"
#include "researchbalance.hpp"
#include "sentryfire.hpp"
#include "surveycoordination.hpp"
#include "taskautobulldozer.hpp"
#include "taskautorepair.hpp"
#include "taskautoscout.hpp"
#include "taskautosupply.hpp"
#include "taskfollow.hpp"
#include "turnsummary.hpp"
#include "waypoints.hpp"

/* Every feature that keeps something in the save files (the "extensions" of saveload.cpp). A new one belongs in this
 * list too.
 */

namespace {

struct SavedState {
    const char* key;
    std::string (*save)();
    void (*load)(const std::string& text);
};

/* some features tell whether the state was fine, others do not */
template <auto LoadState>
void Load(const std::string& text) {
    (void)LoadState(text);
}

const SavedState SavedStates[] = {
    {"ai_difficulty", AiDifficulty_SaveState, Load<AiDifficulty_LoadState>},
    {"ai_economy", AiEconomy_SaveState, Load<AiEconomy_LoadState>},
    {"ai_favorite", AiFavorite_SaveState, Load<AiFavorite_LoadState>},
    {"ai_opening", AiOpening_SaveState, Load<AiOpening_LoadState>},
    {"ai_research", AiResearch_SaveState, Load<AiResearch_LoadState>},
    {"ai_rules", AiRules_SaveState, Load<AiRules_LoadState>},
    {"attack_history", AutoHistory_SaveState, Load<AutoHistory_LoadState>},
    {"auto_areas", AutoUnits_AreaSaveState, Load<AutoUnits_AreaLoadState>},
    {"auto_bulldozers", AutoBulldozer_SaveState, Load<AutoBulldozer_LoadState>},
    {"auto_repair", AutoRepair_SaveState, Load<AutoRepair_LoadState>},
    {"auto_road_bridge", AutoRoadBridge_SaveState, Load<AutoRoadBridge_LoadState>},
    {"auto_scouts", AutoScout_SaveState, Load<AutoScout_LoadState>},
    {"auto_supply", AutoSupply_SaveState, Load<AutoSupply_LoadState>},
    {"auto_transfer", AutoTransfer_SaveState, Load<AutoTransfer_LoadState>},
    {"behavior_defaults", BehaviorDefaults_SaveState, Load<BehaviorDefaults_LoadState>},
    {"building_sets_active", BuildingSets_SaveState, Load<BuildingSets_LoadState>},
    {"constructor_series", ConstructorSeries_SaveState, Load<ConstructorSeries_LoadState>},
    {"control_groups", ControlGroups_SaveState, Load<ControlGroups_LoadState>},
    {"economy_history", EconomyReport_SaveState, Load<EconomyReport_LoadState>},
    {"elimination", Elimination_SaveState, Load<Elimination_LoadState>},
    {"factory_rally", FactoryRally_SaveState, Load<FactoryRally_LoadState>},
    {"fill_on_arrival", FillOnArrival_SaveState, Load<FillOnArrival_LoadState>},
    {"follow", Follow_SaveState, Load<Follow_LoadState>},
    {"game_record", GameRecord_SaveState, Load<GameRecord_LoadState>},
    {"ignored_units", IgnoredUnits_SaveState, Load<IgnoredUnits_LoadState>},
    {"max_material", MaxMaterial_SaveState, Load<MaxMaterial_LoadState>},
    {"path_chains", PathChain_SaveState, Load<PathChain_LoadState>},
    {"repair_upgrades", RepairUpgrade_SaveState, Load<RepairUpgrade_LoadState>},
    {"report_menu", ReportMenu_SaveState, Load<ReportMenu_LoadState>},
    {"research_balance", ResearchBalance_SaveState, Load<ResearchBalance_LoadState>},
    {"sentry_buildings", SentryFire_SaveState, Load<SentryFire_LoadState>},
    {"survey_claims", SurveyCoordination_SaveState, Load<SurveyCoordination_LoadState>},
    {"turn_summaries", TurnSummary_SaveState, Load<TurnSummary_LoadState>},
    {"waypoints", Waypoints_SaveState, Load<Waypoints_LoadState>},
};

class SavedStateTest : public GameTest, public ::testing::WithParamInterface<SavedState> {
protected:
    void SetUp() override {
        GameTest::SetUp();
        before = GetParam().save();
    }

    void TearDown() override {
        GetParam().load(before);
        GameTest::TearDown();
    }

    std::string before;
};

/* saveload.cpp parses what it gets, a state that is no JSON would lose the whole save */
TEST_P(SavedStateTest, IsJson) { EXPECT_TRUE(nlohmann::json::accept(before)) << before; }

TEST_P(SavedStateTest, IsTheSameAfterALoad) {
    GetParam().load(before);
    EXPECT_EQ(GetParam().save(), before);
}

/* an exception would leave out all the states behind this one */
TEST_P(SavedStateTest, ForeignDataDoesNoHarm) {
    for (const char* const text :
         {"", "{broken", "null", "5", "-1", "\"text\"", "[]", "{}", "[null]", "[5]", "[\"text\"]", "[[]]", "[[1]]",
          "[[-1, \"x\", null]]", "[{}]", "[{\"unit\": \"x\"}]", "[{\"unit\": 1, \"points\": 5}]",
          "[{\"id\": -1, \"x\": null}]", "{\"teams\": 5}", "{\"teams\": [5, null, {}]}",
          "{\"units\": [null, {\"id\": \"x\"}], \"on\": \"x\"}"}) {
        EXPECT_NO_THROW(GetParam().load(text)) << text;
        EXPECT_NO_THROW((void)GetParam().save()) << text;
    }
}

INSTANTIATE_TEST_SUITE_P(Extensions, SavedStateTest, ::testing::ValuesIn(SavedStates),
                         [](const auto& state) { return std::string(state.param.key); });

/* What belongs to the units of a game goes by their numbers, which start again in the next game: a new game must begin
 * without it. The engineers of a new game went on with the lines of the game before.
 */
TEST_F(GameTest, ANewGameStartsWithoutTheOrdersOfTheLast) {
    const std::pair<const char*, const char*> orders[] = {
        {"auto_road_bridge", "[1]"},
        {"auto_transfer", "[1]"},
        {"building_sets_active", R"([{"unit": 1, "rate": 1, "index": 1, "waiting": true, "leaving": false,
                                      "queue": [{"t": 0, "x": 10, "y": 10}, {"t": 0, "x": 12, "y": 10}]}])"},
        {"constructor_series", R"([{"unit": 1, "type": 0, "rate": 1, "current": 0, "leaving": false,
                                    "sites": [[10, 10], [12, 10]]}])"},
        {"control_groups", "[[0, 1, [1, 2]]]"},
        {"fill_on_arrival", "[[1, true]]"},
        {"ignored_units", R"({"ids": [1]})"},
        {"path_chains", R"([{"unit": 1, "type": 0, "rate": 1, "current": 0, "stage": 0,
                             "ends": [[14, 10], [14, 14]]}])"},
        {"survey_claims", "[[1, 0, 10, 10]]"},
        {"waypoints", R"([{"unit": 1, "points": [{"x": 10, "y": 10}]}])"},
    };

    LoadGameData();
    Ai_Init();

    for (const auto& [key, text] : orders) {
        const std::string name = key;
        const auto state = std::find_if(std::begin(SavedStates), std::end(SavedStates),
                                        [&name](const SavedState& entry) { return entry.key == name; });

        ASSERT_NE(state, std::end(SavedStates)) << key;

        const std::string empty = state->save();

        state->load(text);
        EXPECT_NE(state->save(), empty) << key;
        Ai_Init();
        EXPECT_EQ(state->save(), empty) << key;
    }
}

/* the Auto modes and the follow order of units are in the save */
TEST_F(GameTest, AutoModesSurviveASave) {
    const auto bulldozer = AddUnit(BULLDOZR, PLAYER_TEAM_RED, 1);
    const auto repair = AddUnit(REPAIR, PLAYER_TEAM_RED, 2);
    const auto truck = AddUnit(SPLYTRCK, PLAYER_TEAM_RED, 3);
    const auto scout = AddUnit(SCOUT, PLAYER_TEAM_RED, 4);
    const auto other = AddUnit(SCOUT, PLAYER_TEAM_RED, 5);
    const auto enemy = AddUnit(SCOUT, PLAYER_TEAM_GREEN, 6);

    bulldozer->auto_bulldozer = true;
    repair->auto_upgrade = true;
    truck->auto_supply = true;
    scout->auto_scout = true;

    const std::string bulldozers = AutoBulldozer_SaveState();
    const std::string repairs = AutoRepair_SaveState();
    const std::string trucks = AutoSupply_SaveState();
    const std::string scouts = AutoScout_SaveState();

    for (const auto& unit : {bulldozer, repair, truck, scout}) {
        unit->auto_bulldozer = unit->auto_upgrade = unit->auto_supply = unit->auto_scout = false;
    }

    EXPECT_TRUE(AutoBulldozer_LoadState(bulldozers));
    EXPECT_TRUE(AutoRepair_LoadState(repairs));
    EXPECT_TRUE(AutoSupply_LoadState(trucks));
    EXPECT_TRUE(AutoScout_LoadState(scouts));

    EXPECT_TRUE(bulldozer->auto_bulldozer);
    EXPECT_TRUE(repair->auto_upgrade);
    EXPECT_FALSE(repair->auto_repair);
    EXPECT_TRUE(truck->auto_supply);
    EXPECT_TRUE(scout->auto_scout);
    EXPECT_FALSE(other->auto_scout);

    /* never a unit of a computer player */
    EXPECT_TRUE(AutoScout_LoadState("{\"scouts\": [6]}"));
    EXPECT_FALSE(enemy->auto_scout);
}

/* a save goes on in the record it names, a game restarted from a record leaves that record alone */
TEST_F(GameTest, ARestartedGameGetsItsOwnRecord) {
    const auto get_name = [] {
        return nlohmann::json::parse(GameRecord_SaveState())["name"].get<std::string>();
    };
    const std::filesystem::path restart = GameRecord_GetRestartPath();
    const std::filesystem::path save = restart.parent_path() / "save1.dta";

    std::filesystem::create_directories(restart.parent_path());
    std::ofstream(restart) << "a";
    std::ofstream(save) << "b";

    EXPECT_TRUE(GameRecord_LoadState("{\"on\": 1, \"name\": \"old.maxrec\"}"));
    EXPECT_EQ(get_name(), "old.maxrec");

    GameRecord_LoadedFrom(save);
    EXPECT_EQ(get_name(), "old.maxrec");

    GameRecord_LoadedFrom(restart);
    EXPECT_EQ(get_name(), "");
    EXPECT_TRUE(GameRecord_IsOn());

    GameRecord_Init();
}

}  // namespace
