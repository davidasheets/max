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

#include <algorithm>
#include <format>

#include "ai.hpp"
#include "enums.hpp"
#include "game_manager.hpp"
#include "hash.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "units_manager.hpp"

void GameTest::SetUp() {
    const auto* const info = ::testing::UnitTest::GetInstance()->current_test_info();
    std::string name = std::format("max_game_tests_{}_{}", info->test_suite_name(), info->name());

    std::replace(name.begin(), name.end(), '/', '_');

    folder = std::filesystem::temp_directory_path() / name;

    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);

    ResourceManager_InitForTests(folder);

    Remote_IsNetworkGame = false;
    GameManager_PlayMode = PLAY_MODE_TURN_BASED;
    GameManager_GameState = GAME_STATE_8_IN_GAME;
    GameManager_ActiveTurnTeam = PLAYER_TEAM_RED;
    GameManager_PlayerTeam = PLAYER_TEAM_RED;
    GameManager_TurnCounter = 1;

    for (int32_t team = 0; team < PLAYER_TEAM_MAX; ++team) {
        UnitsManager_TeamInfo[team].team_type = team == PLAYER_TEAM_RED ? TEAM_TYPE_PLAYER : TEAM_TYPE_COMPUTER;
    }

    RepairUpgrade_InitOff();
}

void GameTest::TearDown() {
    UnitsManager_MobileLandSeaUnits.Clear();
    UnitsManager_StationaryUnits.Clear();
    Hash_UnitHash.Clear();
    Hash_MapHash.Clear();

    for (int32_t team = 0; team < PLAYER_TEAM_MAX; ++team) {
        UnitsManager_TeamInfo[team].team_type = TEAM_TYPE_NONE;
    }

    std::error_code ec;

    std::filesystem::remove_all(folder, ec);
}

SmartPointer<UnitInfo> GameTest::MakeUnit(ResourceID unit_type, uint16_t team, uint32_t id, int32_t grid_x,
                                          int32_t grid_y) {
    SmartPointer<UnitInfo> unit(new (std::nothrow) UnitInfo());

    unit->SetUnitType(unit_type);
    unit->SetId(id);
    unit->team = team;
    unit->grid_x = grid_x;
    unit->grid_y = grid_y;
    unit->hits = 10;
    unit->speed = 5;
    unit->SetOrder(ORDER_AWAIT);
    unit->SetOrderState(ORDER_STATE_EXECUTING_ORDER);

    return unit;
}

SmartPointer<UnitInfo> GameTest::AddUnit(ResourceID unit_type, uint16_t team, uint32_t id, int32_t grid_x,
                                         int32_t grid_y) {
    SmartPointer<UnitInfo> unit = MakeUnit(unit_type, team, id, grid_x, grid_y);

    UnitsManager_MobileLandSeaUnits.PushBack(*unit);

    return unit;
}

SmartPointer<UnitInfo> GameTest::AddBuilding(ResourceID unit_type, uint16_t team, uint32_t id, int32_t grid_x,
                                             int32_t grid_y) {
    SmartPointer<UnitInfo> unit = MakeUnit(unit_type, team, id, grid_x, grid_y);

    unit->flags |= STATIONARY | SELECTABLE;
    UnitsManager_StationaryUnits.PushBack(*unit);

    return unit;
}

void GameTest::LoadGameData() {
    ASSERT_TRUE(ResourceManager_LoadDataForTests(
        MAX_TESTS_PATCHES, std::filesystem::path(MAX_TESTS_SOURCE_DIR) / "src/assets/scripts/language.json"));
}

void GameTest::Set(const std::string& setting, int32_t value) {
    ResourceManager_GetSettings()->SetNumericValue(setting, value);
}
