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


#include "autotransfer.hpp"
#include "buildingsets.hpp"
#include "buildmenu.hpp"
#include "constructorseries.hpp"
#include "drawmap.hpp"
#include "game_manager.hpp"
#include "gametest.hpp"
#include "groundpath.hpp"
#include "hash.hpp"
#include "lineunits.hpp"
#include "order_gate.hpp"
#include "pathchain.hpp"
#include "quickbuild.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "seriescont.hpp"
#include "units_manager.hpp"

/* What a builder is asked before it builds, and the work it goes on with by itself (series, chains, sets, lines). A
 * builder that ran out of movement on its way stands still, and a disabled one keeps its work until it recovers.
 */

namespace {

class BuilderOrdersTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        GameManager_IsMainMenuEnabled = true;
        QuickBuild_MenuActive = false;
        AutoTransfer_SetOn(true);
        Set("constructor_series", 1);
        ConstructorSeries_Clear();
        PathChain_Clear();
        BuildingSets_ClearActive();
        LineUnits_Clear();
        old_map_size = ResourceManager_MapSize;
        ResourceManager_MapSize = Point(112, 112);
        engineer = AddBuilder(ENGINEER, 1);
        constructor = AddBuilder(CONSTRCT, 2);
    }

    void TearDown() override {
        ConstructorSeries_Clear();
        PathChain_Clear();
        BuildingSets_ClearActive();
        LineUnits_Clear();
        ResourceManager_MapSize = old_map_size;
        GameTest::TearDown();
    }

    static SmartPointer<UnitInfo> AddBuilder(ResourceID unit_type, uint32_t id) {
        auto unit = AddUnit(unit_type, PLAYER_TEAM_RED, id);

        unit->flags |= MOBILE_LAND_UNIT | SELECTABLE;
        unit->x = unit->grid_x * 64 + 32;
        unit->y = unit->grid_y * 64 + 32;
        Hash_UnitHash.PushBack(unit.Get());

        return unit;
    }

    static void Give(UnitInfo& unit, UnitOrderType order, UnitOrderStateType state) {
        unit.SetOrder(order);
        unit.SetOrderState(state);
    }

    /* a line of the engineer to the east, with a tank on its next square */
    void StartBlockedLine() {
        tank = AddUnit(TANK, PLAYER_TEAM_GREEN, 9, 11, 10);
        tank->flags |= MOBILE_LAND_UNIT;
        Hash_MapHash.Add(tank.Get());

        ResourceID type = ROAD;

        engineer->GetBuildList().PushBack(&type);
        engineer->move_to_grid_x = 14;
        engineer->move_to_grid_y = 10;
        Give(*engineer, ORDER_BUILD, ORDER_STATE_IN_PROGRESS);
        ASSERT_TRUE(LineUnits_OnEngineerBlocked(engineer.Get(), Point(11, 10)));
        Give(*engineer, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);
        ASSERT_TRUE(LineUnits_IsPending(engineer.Get()));
    }

    SmartPointer<UnitInfo> engineer;
    SmartPointer<UnitInfo> constructor;
    SmartPointer<UnitInfo> tank;
    Point old_map_size;
};

/* "was still moving and has stopped" comes for a builder that drives, not for one that waits for the next turn */
TEST_F(BuilderOrdersTest, OnlyABuilderThatDrivesIsMoving) {
    EXPECT_FALSE(BuildMenu_IsBuilderMoving(engineer.Get()));

    Give(*engineer, ORDER_MOVE, ORDER_STATE_EXECUTING_ORDER);
    EXPECT_FALSE(BuildMenu_IsBuilderMoving(engineer.Get()));

    for (const UnitOrderStateType state : {ORDER_STATE_INIT, ORDER_STATE_IN_PROGRESS, ORDER_STATE_MOVE_INIT}) {
        Give(*engineer, ORDER_MOVE, state);
        EXPECT_TRUE(BuildMenu_IsBuilderMoving(engineer.Get())) << static_cast<int32_t>(state);
    }
}

TEST_F(BuilderOrdersTest, ABuilderBetweenTwoSquaresIsMovingOneThatBobsIsNot) {
    engineer->x += 2;
    engineer->y -= 2;
    EXPECT_FALSE(BuildMenu_IsBuilderMoving(engineer.Get()));

    engineer->x += 1;
    EXPECT_TRUE(BuildMenu_IsBuilderMoving(engineer.Get()));

    engineer->x -= 3;
    engineer->in_transit = true;
    EXPECT_TRUE(BuildMenu_IsBuilderMoving(engineer.Get()));

    /* a plant does not drive wherever its picture is */
    engineer->flags = STATIONARY;
    EXPECT_FALSE(BuildMenu_IsBuilderMoving(engineer.Get()));
}

TEST_F(BuilderOrdersTest, KeysBuildWithABuilderAtRest) {
    EXPECT_TRUE(GameManager_CanStartBuildByKey(engineer.Get()));
    EXPECT_TRUE(GameManager_CanStartBuildByKey(constructor.Get()));

    Give(*engineer, ORDER_MOVE, ORDER_STATE_EXECUTING_ORDER);
    EXPECT_TRUE(GameManager_CanStartBuildByKey(engineer.Get()));

    Give(*engineer, ORDER_MOVE, ORDER_STATE_IN_PROGRESS);
    EXPECT_FALSE(GameManager_CanStartBuildByKey(engineer.Get()));

    Give(*engineer, ORDER_BUILD, ORDER_STATE_IN_PROGRESS);
    EXPECT_FALSE(GameManager_CanStartBuildByKey(engineer.Get()));
}

TEST_F(BuilderOrdersTest, KeysBuildOnlyForThePlayerWhoseTurnItIs) {
    EXPECT_FALSE(GameManager_CanStartBuildByKey(nullptr));
    EXPECT_FALSE(GameManager_CanStartBuildByKey(MakeUnit(TANK, PLAYER_TEAM_RED, 3).Get()));
    EXPECT_FALSE(GameManager_CanStartBuildByKey(MakeUnit(ENGINEER, PLAYER_TEAM_GREEN, 4).Get()));

    GameManager_ActiveTurnTeam = PLAYER_TEAM_GREEN;
    EXPECT_FALSE(GameManager_CanStartBuildByKey(engineer.Get()));
    GameManager_PlayMode = PLAY_MODE_SIMULTANEOUS_MOVES;
    EXPECT_TRUE(GameManager_CanStartBuildByKey(engineer.Get()));

    GameManager_GameState = GAME_STATE_7_SITE_SELECT;
    EXPECT_FALSE(GameManager_CanStartBuildByKey(engineer.Get()));
}

/* since klei's order system a unit on sentry and a disabled one await orders like an idle one */
TEST_F(BuilderOrdersTest, ParkedBuildersAreNotIdle) {
    const auto surveyor = AddBuilder(SURVEYOR, 3);

    for (const auto& unit : {engineer, constructor, surveyor}) {
        EXPECT_TRUE(DrawMap_IsIdleBuilder(unit.Get()));

        unit->SetSentry(true);
        EXPECT_FALSE(DrawMap_IsIdleBuilder(unit.Get()));
        unit->SetSentry(false);

        unit->SetDisabled(true);
        EXPECT_FALSE(DrawMap_IsIdleBuilder(unit.Get()));
        unit->SetDisabled(false);

        Give(*unit, ORDER_BUILD, ORDER_STATE_IN_PROGRESS);
        EXPECT_FALSE(DrawMap_IsIdleBuilder(unit.Get()));
        Give(*unit, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);
        EXPECT_TRUE(DrawMap_IsIdleBuilder(unit.Get()));
    }

    surveyor->auto_survey = true;
    EXPECT_FALSE(DrawMap_IsIdleBuilder(surveyor.Get()));
    EXPECT_FALSE(DrawMap_IsIdleBuilder(MakeUnit(ENGINEER, PLAYER_TEAM_GREEN, 4).Get()));
    EXPECT_FALSE(DrawMap_IsIdleBuilder(MakeUnit(TANK, PLAYER_TEAM_RED, 5).Get()));
}

TEST_F(BuilderOrdersTest, ADisabledConstructorKeepsItsSeries) {
    ConstructorSeries_Begin(constructor.Get(), HABITAT, 1, {{10, 10}, {12, 10}, {14, 10}});
    ASSERT_TRUE(ConstructorSeries_IsActive(constructor.Get()));
    EXPECT_EQ(ConstructorSeries_GetRemainingSites(constructor.Get()).size(), 2u);

    Give(*constructor, ORDER_BUILD, ORDER_STATE_IN_PROGRESS);
    ConstructorSeries_Tick();
    EXPECT_TRUE(ConstructorSeries_IsActive(constructor.Get()));

    Give(*constructor, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);
    constructor->SetDisabled(true);
    ConstructorSeries_Tick();
    EXPECT_TRUE(ConstructorSeries_IsActive(constructor.Get()));

    /* it recovers and waits for orders: the player ended the build */
    constructor->SetDisabled(false);
    ConstructorSeries_Tick();
    EXPECT_FALSE(ConstructorSeries_IsActive(constructor.Get()));
}

TEST_F(BuilderOrdersTest, SeriesNeedTheirSwitchAndAutoTransfer) {
    EXPECT_TRUE(ConstructorSeries_IsAvailable(constructor.Get()));
    EXPECT_FALSE(ConstructorSeries_IsAvailable(engineer.Get()));
    EXPECT_FALSE(ConstructorSeries_IsAvailable(MakeUnit(CONSTRCT, PLAYER_TEAM_GREEN, 4).Get()));

    Set("constructor_series", 0);
    EXPECT_FALSE(ConstructorSeries_IsAvailable(constructor.Get()));
    Set("constructor_series", 1);
    AutoTransfer_SetOn(false);
    EXPECT_FALSE(ConstructorSeries_IsAvailable(constructor.Get()));
}

/* the engineer builds the first of four squares: it is ordered to its own square, the path has the end of the line */
TEST_F(BuilderOrdersTest, ALineEndsWhereItsPathEndsFromTheFirstSquareOn) {
    ResourceID type = CNCT_4W;

    engineer->GetBuildList().PushBack(&type);
    Give(*engineer, ORDER_BUILD, ORDER_STATE_BUILD_IN_PROGRESS);
    engineer->move_to_grid_x = 10;
    engineer->move_to_grid_y = 10;
    EXPECT_FALSE(PathChain_GetLastEnd(engineer.Get()));

    engineer->path = new GroundPath(13, 10);
    EXPECT_EQ(PathChain_GetLastEnd(engineer.Get()), Point(13, 10));

    /* on its way along the line */
    engineer->move_to_grid_x = 13;
    EXPECT_EQ(PathChain_GetLastEnd(engineer.Get()), Point(13, 10));
}

/* issue 2 on GitHub: a line that is not along x or y never came to its end and filled the memory */
TEST_F(BuilderOrdersTest, OnlyStraightLinesHaveSquares) {
    EXPECT_EQ(SeriesCont_GetLineSquares(Point(13, 10), Point(13, 8)), (std::vector{Point(13, 9), Point(13, 8)}));
    EXPECT_EQ(SeriesCont_GetLineSquares(Point(13, 10), Point(15, 10)), (std::vector{Point(14, 10), Point(15, 10)}));
    EXPECT_TRUE(SeriesCont_GetLineSquares(Point(13, 10), Point(13, 10)).empty());
    EXPECT_TRUE(SeriesCont_GetLineSquares(Point(13, 10), Point(10, 8)).empty());
    EXPECT_TRUE(SeriesCont_GetLineSquares(Point(13, 10), Point(12, 9)).empty());
}

/* the lines that were being picked when a game ended are not picked on in the next one */
TEST_F(BuilderOrdersTest, ANewGameEndsThePicking) {
    engineer->team = PLAYER_TEAM_GREEN;
    SeriesCont_PopupClick(engineer.Get());
    ASSERT_TRUE(SeriesCont_IsPicking(engineer.Get()));

    SeriesCont_Clear();
    EXPECT_FALSE(SeriesCont_IsPicking(engineer.Get()));
    EXPECT_TRUE(SeriesCont_GetFrames().empty());
}

/* the picking stayed open in the next turn: the end of the turn adds the lines picked so far and ends it */
TEST_F(BuilderOrdersTest, TheEndOfTheTurnEndsThePicking) {
    engineer->team = PLAYER_TEAM_GREEN;
    PathChain_Begin(engineer.Get(), ROAD, 1, Point(12, 10), {Point(14, 10)});

    SeriesCont_PopupClick(engineer.Get());
    SeriesCont_PickClick(engineer.Get(), 14, 15, true);
    SeriesCont_PickClick(engineer.Get(), 20, 15, true);
    (void)SeriesCont_GetPickCursor(engineer.Get(), 20, 30);
    ASSERT_TRUE(SeriesCont_IsPicking(engineer.Get()));
    ASSERT_EQ(PathChain_GetLastEnd(engineer.Get()), Point(14, 10));

    SeriesCont_EndTurn(engineer.Get());
    EXPECT_FALSE(SeriesCont_IsPicking(engineer.Get()));
    EXPECT_EQ(PathChain_GetLastEnd(engineer.Get()), Point(20, 15));

    /* nothing picked yet, or no unit selected any more: the work stays as it is */
    for (UnitInfo* const selected : {engineer.Get(), constructor.Get(), static_cast<UnitInfo*>(nullptr)}) {
        SeriesCont_PopupClick(engineer.Get());
        SeriesCont_EndTurn(selected);
        EXPECT_FALSE(SeriesCont_IsPicking(engineer.Get()));
        EXPECT_EQ(PathChain_GetLastEnd(engineer.Get()), Point(20, 15));
    }
}

/* the numbers at the ends of the lines go by it */
TEST_F(BuilderOrdersTest, ThePickedSquaresKnowTheirLine) {
    engineer->team = PLAYER_TEAM_GREEN;
    PathChain_Begin(engineer.Get(), ROAD, 1, Point(12, 10), {Point(14, 10)});

    GameManager_SelectedUnit = engineer;
    SeriesCont_PopupClick(engineer.Get());
    SeriesCont_PickClick(engineer.Get(), 14, 15, true);
    SeriesCont_PickClick(engineer.Get(), 20, 15, true);

    int32_t last_line = 0;
    int32_t picked = 0;

    for (const SeriesContFrame& frame : SeriesCont_GetFrames()) {
        if (frame.is_picked) {
            EXPECT_EQ(frame.line, frame.y < 15 || frame.x == 14 ? 0 : 1) << frame.x << " " << frame.y;
            EXPECT_GE(frame.line, last_line);
            last_line = frame.line;
            ++picked;
        }
    }

    EXPECT_EQ(last_line, 1);
    EXPECT_EQ(picked, 11);
    SeriesCont_Clear();
    GameManager_SelectedUnit = nullptr;
}

TEST_F(BuilderOrdersTest, ADisabledEngineerKeepsItsChain) {
    PathChain_Begin(engineer.Get(), ROAD, 1, Point(14, 10), {Point(14, 14), Point(20, 14)});
    ASSERT_TRUE(PathChain_IsActive(engineer.Get()));
    EXPECT_EQ(PathChain_GetRemainingLines(engineer.Get()).size(), 2u);
    EXPECT_EQ(PathChain_GetLastEnd(engineer.Get()), Point(20, 14));

    Give(*engineer, ORDER_BUILD, ORDER_STATE_IN_PROGRESS);
    PathChain_Tick();
    EXPECT_TRUE(PathChain_IsActive(engineer.Get()));

    Give(*engineer, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);
    engineer->SetDisabled(true);
    PathChain_Tick();
    EXPECT_TRUE(PathChain_IsActive(engineer.Get()));

    /* it stands before the end of its line: the chain ends */
    engineer->SetDisabled(false);
    PathChain_Tick();
    EXPECT_FALSE(PathChain_IsActive(engineer.Get()));
}

TEST_F(BuilderOrdersTest, ChainsStartOneSquareAfterTheLastEnd) {
    EXPECT_EQ(PathChain_GetLineStart(Point(5, 5), Point(9, 5)), Point(6, 5));
    EXPECT_EQ(PathChain_GetLineStart(Point(5, 5), Point(5, 1)), Point(5, 4));

    EXPECT_TRUE(PathChain_IsAvailable(engineer.Get()));
    EXPECT_FALSE(PathChain_IsAvailable(constructor.Get()));
    Remote_IsNetworkGame = true;
    EXPECT_FALSE(PathChain_IsAvailable(engineer.Get()));
    Remote_IsNetworkGame = false;
    Set("chained_paths", 0);
    EXPECT_FALSE(PathChain_IsAvailable(engineer.Get()));
}

TEST_F(BuilderOrdersTest, ADisabledBuilderKeepsItsSet) {
    const std::string set = R"([{"unit": 1, "rate": 1, "index": 1, "waiting": true, "leaving": false,
                                 "queue": [{"t": 0, "x": 10, "y": 10}, {"t": 0, "x": 12, "y": 10}]}])";

    ASSERT_TRUE(BuildingSets_LoadState(set));
    ASSERT_TRUE(BuildingSets_IsActive(engineer.Get()));

    Give(*engineer, ORDER_BUILD, ORDER_STATE_IN_PROGRESS);
    BuildingSets_Tick();
    EXPECT_TRUE(BuildingSets_IsActive(engineer.Get()));

    Give(*engineer, ORDER_REPAIR, ORDER_STATE_INIT);
    engineer->SetDisabled(true);
    BuildingSets_Tick();
    EXPECT_TRUE(BuildingSets_IsActive(engineer.Get()));

    /* another order of the player ends the set */
    engineer->SetDisabled(false);
    BuildingSets_Tick();
    EXPECT_FALSE(BuildingSets_IsActive(engineer.Get()));
}

TEST_F(BuilderOrdersTest, ASetEndsWithItsBuilder) {
    ASSERT_TRUE(BuildingSets_LoadState(R"([{"unit": 1, "queue": [{"t": 0, "x": 10, "y": 10}]}])"));
    engineer->hits = 0;
    BuildingSets_Tick();
    EXPECT_FALSE(BuildingSets_IsActive(engineer.Get()));
}

TEST_F(BuilderOrdersTest, ADisabledEngineerKeepsItsLine) {
    Set("line_units_in_way", 1);
    Set("line_move_own_units", 0);
    StartBlockedLine();

    /* it waits as long as the unit stands there */
    LineUnits_Tick();
    EXPECT_TRUE(LineUnits_IsPending(engineer.Get()));

    Give(*engineer, ORDER_REPAIR, ORDER_STATE_INIT);
    engineer->SetDisabled(true);
    LineUnits_Tick();
    EXPECT_TRUE(LineUnits_IsPending(engineer.Get()));

    engineer->SetDisabled(false);
    LineUnits_Tick();
    EXPECT_FALSE(LineUnits_IsPending(engineer.Get()));
}

TEST_F(BuilderOrdersTest, LinesOnlyWaitForUnits) {
    ResourceID type = ROAD;

    engineer->GetBuildList().PushBack(&type);
    engineer->move_to_grid_x = 14;
    engineer->move_to_grid_y = 10;
    Give(*engineer, ORDER_BUILD, ORDER_STATE_IN_PROGRESS);

    EXPECT_FALSE(LineUnits_IsOccupied(11, 10));
    EXPECT_FALSE(LineUnits_OnEngineerBlocked(engineer.Get(), Point(11, 10)));
    EXPECT_FALSE(LineUnits_IsPending(engineer.Get()));
}

/* The menu of a factory at work stops its build, and Done starts it again. The menu has no ticks: a stop that still
 * waits for one ends before, else Done was refused and the factory stood still afterwards.
 */
TEST_F(RealUnitsTest, AFactoryTakesTheBuildOfItsMenuAgain) {
    const auto factory = AddReal(LIGHTPLT, PLAYER_TEAM_RED, 1, 20, 20);
    ResourceID type = SCOUT;

    factory->AttachToPrimaryComplex();
    factory->GetBuildList().PushBack(&type);
    factory->build_time = 5;
    factory->SetOrder(ORDER_BUILD);
    factory->SetOrderState(ORDER_STATE_BUILD_CANCEL);

    EXPECT_FALSE(OrderGate_AdmitRequest(factory.Get(), ORDER_REQUEST_COMMAND, ORDER_BUILD, ORDER_STATE_INIT));

    UnitsManager_FinishBuildStop(factory.Get());

    EXPECT_TRUE(factory->IsBuildStopped());
    EXPECT_EQ(factory->GetBuildList().GetCount(), 1);
    EXPECT_EQ(factory->build_time, 5);
    EXPECT_TRUE(OrderGate_AdmitRequest(factory.Get(), ORDER_REQUEST_COMMAND, ORDER_BUILD, ORDER_STATE_INIT));

    /* a stop that is done already stays as it is */
    UnitsManager_FinishBuildStop(factory.Get());
    EXPECT_TRUE(factory->IsBuildStopped());

    /* and work that nobody stops goes on */
    factory->SetOrder(ORDER_BUILD);
    factory->SetOrderState(ORDER_STATE_EXECUTING_ORDER);
    UnitsManager_FinishBuildStop(factory.Get());
    EXPECT_EQ(factory->GetOrder(), ORDER_BUILD);
    EXPECT_EQ(factory->GetOrderState(), ORDER_STATE_EXECUTING_ORDER);
}

}  // namespace
