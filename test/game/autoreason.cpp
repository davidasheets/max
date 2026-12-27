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


#include "autoreason.hpp"

#include <string>

#include "autounits.hpp"
#include "enums.hpp"
#include "game_manager.hpp"
#include "gametest.hpp"
#include "repairupgrade.hpp"
#include "task_manager.hpp"
#include "taskautobulldozer.hpp"
#include "taskautorepair.hpp"
#include "taskautoscout.hpp"
#include "taskautosupply.hpp"
#include "taskautosurvey.hpp"
#include "unitvalues.hpp"

/* Item 341: what an automatic unit does or waits for, in plain words. */

namespace {

AutoReasonState WithJobs(std::vector<AutoJobState> jobs) {
    AutoReasonState state;

    state.jobs = std::move(jobs);

    return state;
}

TEST(AutoReasonRules, DrivingAndWorking) {
    AutoReasonState state;

    state.moving = true;
    EXPECT_EQ(AutoReason_Evaluate(state), AUTO_REASON_ON_THE_WAY);

    state.moving = false;
    state.working = true;
    EXPECT_EQ(AutoReason_Evaluate(state), AUTO_REASON_NONE);
}

TEST(AutoReasonRules, AFreeJob) {
    AutoReasonState state = WithJobs({AUTO_JOB_CLAIMED, AUTO_JOB_FREE});

    EXPECT_EQ(AutoReason_Evaluate(state), AUTO_REASON_NONE);

    state.has_moves = false;
    EXPECT_EQ(AutoReason_Evaluate(state), AUTO_REASON_NO_MOVES);

    state.may_pick = false;
    EXPECT_EQ(AutoReason_Evaluate(state), AUTO_REASON_END_OF_TURN);
}

TEST(AutoReasonRules, NoJobIsOpen) {
    EXPECT_EQ(AutoReason_Evaluate(WithJobs({})), AUTO_REASON_NOTHING_TO_DO);
    EXPECT_EQ(AutoReason_Evaluate(WithJobs({AUTO_JOB_CARGO, AUTO_JOB_CLAIMED})), AUTO_REASON_NO_MATERIAL);
    EXPECT_EQ(AutoReason_Evaluate(WithJobs({AUTO_JOB_OUTSIDE_AREA})), AUTO_REASON_OUTSIDE_AREA);
    EXPECT_EQ(AutoReason_Evaluate(WithJobs({AUTO_JOB_CLAIMED})), AUTO_REASON_CLAIMED);
    EXPECT_EQ(AutoReason_Evaluate(WithJobs({AUTO_JOB_OUTSIDE_AREA, AUTO_JOB_DANGEROUS, AUTO_JOB_UNREACHABLE})),
              AUTO_REASON_OUT_OF_REACH);
    EXPECT_EQ(AutoReason_Evaluate(WithJobs({AUTO_JOB_CLAIMED, AUTO_JOB_CLAIMED, AUTO_JOB_UNREACHABLE})),
              AUTO_REASON_CLAIMED);
}

TEST(AutoReasonRules, ABulldozerWithMaterial) {
    AutoReasonState state = WithJobs({});

    state.unloads = true;
    EXPECT_EQ(AutoReason_Evaluate(state), AUTO_REASON_NONE);

    state.no_store = true;
    EXPECT_EQ(AutoReason_Evaluate(state), AUTO_REASON_NO_ROOM);

    state.jobs = {AUTO_JOB_CARGO};
    EXPECT_EQ(AutoReason_Evaluate(state), AUTO_REASON_NO_ROOM);
}

TEST(AutoReasonRules, Scouts) {
    AutoReasonState state;

    state.has_jobs = false;
    EXPECT_EQ(AutoReason_Evaluate(state), AUTO_REASON_NONE);

    state.has_moves = false;
    EXPECT_EQ(AutoReason_Evaluate(state), AUTO_REASON_NO_MOVES);

    state.found_nothing = true;
    EXPECT_EQ(AutoReason_Evaluate(state), AUTO_REASON_NOTHING_TO_DO);
}

class AutoReasonTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        AutoRepair_SetOn(true);
        repair = AddReal(REPAIR, PLAYER_TEAM_RED, 1, 10, 10);
        repair->storage = 20;
        repair->auto_repair = true;
        AutoRepair_UpdateTask(repair.Get());
        tank = AddReal(TANK, PLAYER_TEAM_RED, 2, 14, 10);
    }

    void TearDown() override {
        AutoRepair_Stop(repair.Get());
        AutoRepair_Clear();
        AutoRepair_SetOn(false);
        RealUnitsTest::TearDown();
    }

    std::string GetMessage() const { return AutoReason_GetMessage(repair.Get()); }

    SmartPointer<UnitInfo> repair;
    SmartPointer<UnitInfo> tank;
};

TEST_F(AutoReasonTest, NothingToRepair) {
    EXPECT_EQ(GetMessage(), "nothing to repair or upgrade.");
    EXPECT_TRUE(AutoReason_GetMessage(tank.Get()).empty());
    EXPECT_TRUE(AutoReason_GetMessage(nullptr).empty());
}

TEST_F(AutoReasonTest, ADamagedTank) {
    tank->hits -= 5;
    EXPECT_TRUE(GetMessage().empty());

    repair->speed = 0;
    EXPECT_EQ(GetMessage(), "no movement points left, goes on next turn.");

    repair->storage = 0;
    EXPECT_EQ(GetMessage(), "waits for material.");
}

TEST_F(AutoReasonTest, OutsideItsWorkArea) {
    tank->hits -= 5;
    AutoUnits_SetArea(repair.Get(), 0, 0, 11, 20);
    EXPECT_EQ(GetMessage(), "the jobs left are outside its work area.");

    AutoUnits_SetArea(repair.Get(), 0, 0, 20, 20);
    EXPECT_TRUE(GetMessage().empty());
}

TEST_F(AutoReasonTest, OnItsWay) {
    repair->SetOrder(ORDER_MOVE);
    EXPECT_EQ(GetMessage(), "on its way.");

    repair->SetDisabled(true);
    EXPECT_TRUE(GetMessage().empty());
}

/* the other four kinds of automatic units, each with its own task */
class AutoTaskReasonTest : public RealUnitsTest {
protected:
    void TearDown() override {
        if (unit) {
            unit->RemoveTasks();
            unit = nullptr;
        }

        AutoSupply_Clear();
        AutoBulldozer_Clear();
        AutoScout_Clear();
        RealUnitsTest::TearDown();
    }

    template <typename T>
    void Start(ResourceID unit_type, bool UnitInfo::* mode) {
        unit = AddReal(unit_type, PLAYER_TEAM_RED, 1, 10, 10);
        unit->storage = 0;
        (*unit).*mode = true;

        SmartPointer<Task> task(new (std::nothrow) T(unit.Get()));

        TaskManager.AppendTask(*task);
    }

    std::string GetMessage() const { return AutoReason_GetMessage(unit.Get()); }

    SmartPointer<UnitInfo> unit;
};

TEST_F(AutoTaskReasonTest, SupplyTruck) {
    Start<TaskAutoSupply>(SPLYTRCK, &UnitInfo::auto_supply);
    EXPECT_EQ(GetMessage(), "all builders have enough material.");

    const auto builder = AddReal(ENGINEER, PLAYER_TEAM_RED, 2, 14, 10);
    ResourceID turret = GUNTURRT;

    builder->SetOrder(ORDER_BUILD);
    builder->SetOrderState(ORDER_STATE_BUILD_IN_PROGRESS);
    builder->build_time = 5;
    builder->build_list.PushBack(&turret);
    builder->storage = 0;
    EXPECT_EQ(GetMessage(), "waits for material.");

    unit->storage = 20;
    EXPECT_TRUE(GetMessage().empty());

    unit->speed = 0;
    EXPECT_EQ(GetMessage(), "no movement points left, goes on next turn.");
}

TEST_F(AutoTaskReasonTest, Bulldozer) {
    Start<TaskAutoBulldozer>(BULLDOZR, &UnitInfo::auto_bulldozer);
    EXPECT_EQ(GetMessage(), "no debris left to clear.");

    const auto rubble = AddReal(SMLRUBLE, PLAYER_TEAM_RED, 2, 14, 10);

    rubble->storage = 4;
    EXPECT_TRUE(GetMessage().empty());

    AutoUnits_SetArea(unit.Get(), 0, 0, 11, 20);
    EXPECT_EQ(GetMessage(), "the jobs left are outside its work area.");

    /* debris without material, or out of sight, is no job */
    rubble->storage = 0;
    EXPECT_EQ(GetMessage(), "no debris left to clear.");

    rubble->storage = 4;
    rubble->SetVisibleToTeam(PLAYER_TEAM_RED, false);
    EXPECT_EQ(GetMessage(), "no debris left to clear.");
}

TEST_F(AutoTaskReasonTest, Scout) {
    Start<TaskAutoScout>(SCOUT, &UnitInfo::auto_scout);
    EXPECT_TRUE(GetMessage().empty());

    unit->speed = 0;
    EXPECT_EQ(GetMessage(), "no movement points left, goes on next turn.");

    unit->SetOrder(ORDER_MOVE);
    EXPECT_EQ(GetMessage(), "on its way.");
}

TEST_F(AutoTaskReasonTest, Surveyor) {
    Start<TaskAutoSurvey>(SURVEYOR, &UnitInfo::auto_survey);
    EXPECT_TRUE(GetMessage().empty());

    unit->speed = 0;
    EXPECT_EQ(GetMessage(), "no movement points left, goes on next turn.");

    unit->SetOrder(ORDER_MOVE);
    EXPECT_EQ(GetMessage(), "on its way.");
}

}  // namespace
