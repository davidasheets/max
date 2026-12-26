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

#include "taskraid.hpp"

#include <algorithm>
#include <array>
#include <vector>

#include "access.hpp"
#include "accessmap.hpp"
#include "aiattack.hpp"
#include "aiexchange.hpp"
#include "aifortress.hpp"
#include "ailog.hpp"
#include "aiplayer.hpp"
#include "autoplay.hpp"
#include "game_manager.hpp"
#include "resource_manager.hpp"
#include "task_manager.hpp"
#include "taskattack.hpp"
#include "taskcreate.hpp"
#include "taskkillunit.hpp"
#include "taskmove.hpp"
#include "tasktransport.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

/* a unit gets at most this many orders of its raid a turn: a move that ends at once would be ordered again and again */
static constexpr int32_t TaskRaid_OrdersPerTurn{3};
static constexpr int32_t TaskRaid_RaidTurns{20};
/* a raid gathers this far outside its firing range and goes in when all are there, or after this many turns */
static constexpr int32_t TaskRaid_GatherDistance{14};
static constexpr int32_t TaskRaid_GatherTurns{4};
/* the move of a unit to its firing site stops this far from it (the path search takes the square) */
static constexpr int32_t TaskRaid_GatherStop{10};
/* a group in which nobody moved or fired for this many turns gives up */
static constexpr int32_t TaskRaid_StuckTurns{2};
/* the units of a group are at most this far from the first one at the start, and share the fire within it */
static constexpr int32_t TaskRaid_GroupDistance{16};
static constexpr int32_t TaskRaid_StrikeTurns{5};
static constexpr uint32_t TaskRaid_RaidUnits{6};
static constexpr uint32_t TaskRaid_StrikeUnits{14};
/* a strike goes in at this part of the usual exchange: a tower that is left alone brings the next one closer */
static constexpr float TaskRaid_StrikeExchange{0.5f};
/* a raid does not go farther than this */
static constexpr int32_t TaskRaid_RaidDistance{36};
static constexpr uint32_t TaskRaid_BatteryMinUnits{2};
static constexpr uint32_t TaskRaid_BatteryUnits{4};
static constexpr int32_t TaskRaid_BatteryDistance{48};
/* the longest way of a unit of a battery, 64 squares of plain land (see AiWayMap) */
static constexpr int32_t TaskRaid_BatteryWay{64 * 8};
static constexpr int32_t TaskRaid_UnseenShare{4};
/* the spotter waits this much farther from the target than the launchers can fire */
static constexpr int32_t TaskRaid_SpotterDistance{18};
/* a battery leaves a target it did not hit within this many turns */
static constexpr int32_t TaskRaid_BatteryTurns{16};

struct AiFortressTeam {
    /* the turn the team first knew of a tower or builder, by unit id; those of the first turn count as old */
    std::map<uint32_t, int32_t> known_since;
    /* targets no raid can reach are not looked at again before this turn, by unit id */
    std::map<uint32_t, int32_t> rest_until;
    AiCoverMap ground_cover;
    AiCoverMap air_cover;
    bool is_started{false};
    bool is_fortress{false};
    bool has_anti_air{false};
    int32_t tower_range{0};
    /* E: the value the team destroyed up to the start of the idle turns, and that turn */
    int64_t idle_kills{0};
    int32_t idle_turn{0};
    bool is_risk{false};
    int32_t army_value{0};
    int32_t risk_value{0};
};

static std::array<AiFortressTeam, PLAYER_TEAM_MAX> AiFortress_Teams;

static bool AiFortress_IsTower(ResourceID unit_type) {
    return unit_type == GUNTURRT || unit_type == ANTIMSSL || unit_type == ARTYTRRT || unit_type == ANTIAIR;
}

static bool AiFortress_IsArmed(const UnitInfo& unit) {
    return unit.GetBaseValues()->GetAttribute(ATTRIB_ATTACK) > 0 &&
           unit.GetBaseValues()->GetAttribute(ATTRIB_ROUNDS) > 0;
}

static bool AiFortress_IsSpotter(ResourceID unit_type) {
    return unit_type == SCOUT || unit_type == SCANNER || unit_type == AWAC;
}

static uint16_t TaskRaid_GetBasePriority(TaskRaidKind kind) {
    switch (kind) {
        case TASK_RAID_CREEP: {
            return TASK_PRIORITY_STRIKE;
        }

        case TASK_RAID_BATTERY: {
            return TASK_PRIORITY_BATTERY;
        }

        default: {
            return TASK_PRIORITY_RAID;
        }
    }
}

static int32_t TaskRaid_GetTurns(TaskRaidKind kind) {
    switch (kind) {
        case TASK_RAID_CREEP: {
            return TaskRaid_StrikeTurns;
        }

        case TASK_RAID_BATTERY: {
            return TaskRaid_BatteryTurns;
        }

        default: {
            return TaskRaid_RaidTurns;
        }
    }
}

/* the ways of the unit over squares that no known tower covers */
static AiWayMap AiFortress_GetSafeWays(UnitInfo* unit) {
    const AiFortressTeam& state = AiFortress_Teams[unit->team];
    const AiCoverMap& cover = (unit->flags & MOBILE_AIR_UNIT) ? state.air_cover : state.ground_cover;
    AccessMap access_map(ResourceManager_GetActiveWorld());
    const int32_t width = ResourceManager_MapSize.x;
    const int32_t height = ResourceManager_MapSize.y;
    std::vector<uint8_t> costs(static_cast<size_t>(width) * height);
    AiWayMap result;

    access_map.Init(unit, 0x02, CAUTION_LEVEL_NONE);

    for (int32_t x = 0; x < width; ++x) {
        for (int32_t y = 0; y < height; ++y) {
            costs[x * height + y] = cover.GetCover(x, y) == 0 ? access_map(x, y) & 0x1F : 0;
        }
    }

    result.Search(costs, width, height, unit->grid_x, unit->grid_y, TaskRaid_BatteryWay);

    return result;
}

/* The damage a unit of a battery has to fear on the square until its next turn. It fires from farther away than the
 * enemy sees: where no enemy sees the square now, only a quarter of the fire that could reach it counts.
 */
static int32_t AiFortress_GetFearedDamage(UnitInfo* unit, int32_t x, int32_t y) {
    AiPlayer& player = AiPlayer_Teams[unit->team];
    int16_t** const damage_map = player.GetDamagePotentialMap(unit, CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE);
    const int32_t damage = damage_map ? damage_map[x][y] : 0;

    return damage > 0 && !player.IsInEnemySight(unit, Point(x, y)) ? damage / TaskRaid_UnseenShare : damage;
}

/* the best square within \p range of the position for the unit, false when there is none */
static bool AiFortress_FindSafeSite(UnitInfo* unit, const AiWayMap& ways, Point position, int32_t range, Point& site) {
    int32_t best = -1;
    int32_t squares = 0;
    int32_t least_damage = INT32_MAX;

    for (int32_t x = position.x - range; x <= position.x + range; ++x) {
        for (int32_t y = position.y - range; y <= position.y + range; ++y) {
            const int32_t length = ways.GetLength(x, y);

            if (length < 0 || Access_GetSquaredDistance(Point(x, y), position) > range * range) {
                continue;
            }

            const int32_t damage = AiFortress_GetFearedDamage(unit, x, y);
            const int32_t score = AiBattery_GetSiteScore(length, damage, unit->hits);

            ++squares;
            least_damage = std::min(least_damage, damage);

            if (score >= 0 && (best < 0 || score < best)) {
                best = score;
                site = Point(x, y);
            }
        }
    }

    if (best < 0) {
        AILOG(log, "Battery: {} {} at [{},{}], hits {}: {} squares to fire at [{},{}], least damage {}, cover {}.",
              ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(), unit->GetId(), unit->grid_x + 1,
              unit->grid_y + 1, unit->hits, squares, position.x + 1, position.y + 1, least_damage,
              AiFortress_Teams[unit->team].ground_cover.GetCover(unit->grid_x, unit->grid_y));
    }

    return best >= 0;
}

static UnitInfo* AiFortress_FindBatterySpotter(uint16_t team, Point position);
static SpottedUnit* AiFortress_FindBatteryTarget(uint16_t team, const std::vector<UnitInfo*>& launchers,
                                                 std::vector<UnitInfo*>& group);

TaskRaid::TaskRaid(uint16_t team, SpottedUnit* target_, TaskRaidKind kind_, bool avoid_towers_)
    : Task(team, nullptr, TaskRaid_GetBasePriority(kind_)),
      target(target_),
      last_action_turn(GameManager_TurnCounter),
      end_turn(GameManager_TurnCounter + TaskRaid_GetTurns(kind_)),
      kind(kind_),
      is_gathered(kind_ != TASK_RAID_BUILDING),
      avoid_towers(avoid_towers_) {}

TaskRaid::~TaskRaid() {}

bool TaskRaid::IsUnitTransferable(UnitInfo& unit) { return false; }

int32_t TaskRaid::GetCautionLevel(UnitInfo& unit) {
    return unit.ammo > 0 ? CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE : CAUTION_LEVEL_AVOID_ALL_DAMAGE;
}

std::string TaskRaid::WriteStatusLog() const {
    return kind == TASK_RAID_CREEP ? "Strike a creeping tower" : kind == TASK_RAID_BATTERY ? "Battery" : "Raid";
}

Rect* TaskRaid::GetBounds(Rect* bounds) {
    const Point position = target->GetLastPosition();

    rect_init(bounds, position.x, position.y, position.x + 1, position.y + 1);

    return bounds;
}

uint8_t TaskRaid::GetType() const { return TaskType_TaskRaid; }

bool TaskRaid::IsTargetLeft() const {
    if (target->GetHits() <= 0 || !AiPlayer_Teams[m_team].IsEnemyTeam(target->GetUnitTeam())) {
        return false;
    }

    SmartList<SpottedUnit>& records = AiPlayer_Teams[m_team].GetSpottedUnits();

    for (auto it = records.Begin(), it_end = records.End(); it != it_end; ++it) {
        if (it->Get() == target.Get()) {
            return true;
        }
    }

    return false;
}

/* the armed units of the group with ammunition within \p distance of the site: they share the fire of the enemy */
int32_t TaskRaid::GetArmedCount(Point site, int32_t distance) const {
    int32_t result = 0;

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).hits > 0 && (*it).ammo > 0 && AiFortress_IsArmed(*it) &&
            Access_GetSquaredDistance(it->Get(), site) <= distance * distance) {
            ++result;
        }
    }

    return result;
}

void TaskRaid::AddUnit(UnitInfo& unit) {
    units.PushBack(unit);
    unit.AddTask(this);
}

void TaskRaid::RemoveUnit(UnitInfo& unit) {
    if (kind == TASK_RAID_BATTERY && unit.hits <= 0 && unit.GetUnitType() == MISSLLCH) {
        Autoplay_RecordFortress(m_team, AUTOPLAY_FORTRESS_BATTERY_LOST);
    }

    units.Remove(unit);
}

bool TaskRaid::HasSpotter() const {
    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).hits > 0 && AiFortress_IsSpotter((*it).GetUnitType())) {
            return true;
        }
    }

    return false;
}

bool TaskRaid::TakeNextTarget() {
    std::vector<UnitInfo*> launchers;
    std::vector<UnitInfo*> group;

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).hits > 0 && (*it).ammo > 0 && (*it).GetUnitType() == MISSLLCH) {
            launchers.push_back(it->Get());
        }
    }

    SpottedUnit* const next = AiFortress_FindBatteryTarget(m_team, launchers, group);

    if (!next) {
        return false;
    }

    AILOG(log, "Battery of team {}: next target {} at [{},{}].", m_team,
          ResourceManager_GetUnit(next->GetUnitType()).GetSingularName().data(), next->GetLastPositionX() + 1,
          next->GetLastPositionY() + 1);

    target = next;
    has_hit = false;
    last_action_turn = GameManager_TurnCounter;
    end_turn = GameManager_TurnCounter + TaskRaid_BatteryTurns;
    start_sites.clear();

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).IsReadyForOrders(this)) {
            Task_RemindMoveFinished(it->Get());
        }
    }

    return true;
}

void TaskRaid::Finish() {
    if (is_finished) {
        return;
    }

    const bool is_won = has_hit && target->GetHits() <= 0;

    if (is_won && kind != TASK_RAID_BATTERY) {
        Autoplay_RecordFortress(m_team,
                                kind == TASK_RAID_CREEP ? AUTOPLAY_FORTRESS_STRIKE_WON : AUTOPLAY_FORTRESS_RAID_WON);
    }

    /* the target is gone, whoever destroyed it */
    if (kind == TASK_RAID_BATTERY && !IsTargetLeft() && TakeNextTarget()) {
        return;
    }

    is_finished = true;

    AILOG(log, "{} of team {} ends: target {} hits, {} units left.", WriteStatusLog(), m_team, target->GetHits(),
          units.GetCount());

    if (is_won) {
        /* counted above */
    } else if (!has_hit) {
        /* the group did not get there: leave this target alone for a while */
        AiFortress_Teams[m_team].rest_until[target->GetUnitId()] = GameManager_TurnCounter + TaskRaid_RaidTurns;
    }

    SmartPointer<Task> self(this);

    RemoveSelf();
}

void TaskRaid::RemoveSelf() {
    std::vector<SmartPointer<UnitInfo>> members;

    is_finished = true;

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        members.emplace_back(it->Get());
    }

    units.Clear();

    for (auto& unit : members) {
        TaskManager.ClearUnitTasksAndRemindAvailable(unit.Get());
    }

    m_parent = nullptr;

    TaskManager.RemoveTask(*this);
}

void TaskRaid::OrderUnits() {
    if (is_finished) {
        return;
    }

    if (kind == TASK_RAID_BATTERY && IsTargetLeft() && !target->IsVisible() && !HasSpotter()) {
        if (UnitInfo* const spotter = AiFortress_FindBatterySpotter(m_team, target->GetLastPosition())) {
            spotter->RemoveTasks();
            AddUnit(*spotter);
            last_action_turn = GameManager_TurnCounter;
        }
    }

    if (AiLog_IsEnabled()) {
        const Point position = target->GetLastPosition();

        AILOG(log, "{} {} of team {}: {} at [{},{}], hits {}, {}, {}.", WriteStatusLog(), GetId(), m_team,
              ResourceManager_GetUnit(target->GetUnitType()).GetSingularName().data(), position.x + 1, position.y + 1,
              target->GetHits(), target->IsVisible() ? "seen" : "not seen", is_gathered ? "gathered" : "gathering");

        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            AILOG_LOG(log, "{} {} at [{},{}], {} squares away, range {}, speed {}, shots {}, ammo {}: {}.",
                      ResourceManager_GetUnit((*it).GetUnitType()).GetSingularName().data(), (*it).GetId(),
                      (*it).grid_x + 1, (*it).grid_y + 1,
                      Access_GetApproximateDistance(position, Point((*it).grid_x, (*it).grid_y)) / 2,
                      (*it).GetBaseValues()->GetAttribute(ATTRIB_RANGE), (*it).speed, (*it).shots, (*it).ammo,
                      (*it).GetTask() ? (*it).GetTask()->WriteStatusLog() : "no task");
        }
    }

    /* a long move goes on for several turns */
    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetTask() != this) {
            last_action_turn = GameManager_TurnCounter;
        }
    }

    if (GameManager_TurnCounter >= end_turn || GameManager_TurnCounter > last_action_turn + TaskRaid_StuckTurns ||
        !IsTargetLeft() ||
        GetArmedCount(target->GetLastPosition(), ResourceManager_MapSize.x + ResourceManager_MapSize.y) == 0) {
        AILOG(log, "{} {} stops: turn limit {}, last action {}, target {}.", WriteStatusLog(), GetId(), end_turn,
              last_action_turn, IsTargetLeft() ? "left" : "gone");

        Finish();

        return;
    }

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).IsReadyForOrders(this) && ((*it).speed > 0 || (*it).shots > 0)) {
            Task_RemindMoveFinished(it->Get());
        }
    }
}

bool TaskRaid::IsAtGatherSite(UnitInfo& unit) const {
    const int32_t range = unit.GetBaseValues()->GetAttribute(
        AiFortress_IsArmed(unit) && unit.GetUnitType() != SCOUT ? ATTRIB_RANGE : ATTRIB_SCAN);
    const int32_t distance = range + TaskRaid_GatherDistance;

    return Access_GetSquaredDistance(&unit, target->GetLastPosition()) <= distance * distance;
}

/* the units went in one by one before and were shot down one by one */
void TaskRaid::CheckGathered() {
    if (gather_turn < 0) {
        gather_turn = GameManager_TurnCounter;
    }

    last_action_turn = GameManager_TurnCounter;

    bool is_complete = true;

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        is_complete &= IsAtGatherSite(*it);
    }

    if (is_complete || GameManager_TurnCounter >= gather_turn + TaskRaid_GatherTurns) {
        is_gathered = true;

        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            if ((*it).IsReadyForOrders(this)) {
                Task_RemindMoveFinished(it->Get());
            }
        }
    }
}

void TaskRaid::BeginTurn() { OrderUnits(); }

void TaskRaid::EndTurn() { OrderUnits(); }

bool TaskRaid::HoldsSite(UnitInfo& unit) const {
    const Point position = target->GetLastPosition();
    const int32_t range = unit.GetBaseValues()->GetAttribute(ATTRIB_RANGE);

    if (kind != TASK_RAID_BATTERY || unit.ammo == 0 || AiFortress_IsSpotter(unit.GetUnitType()) ||
        Access_GetSquaredDistance(&unit, position) > range * range ||
        AiFortress_Teams[m_team].ground_cover.GetCover(unit.grid_x, unit.grid_y) > 0) {
        return false;
    }

    return AiFortress_GetFearedDamage(&unit, unit.grid_x, unit.grid_y) < unit.hits;
}

bool TaskRaid::MoveToSite(UnitInfo& unit, int32_t range) {
    if (unit.speed == 0 || ++orders[unit.GetId()] > TaskRaid_OrdersPerTurn) {
        return false;
    }

    const AiWayMap ways = AiFortress_GetSafeWays(&unit);
    Point site;

    if (!AiFortress_FindSafeSite(&unit, ways, target->GetLastPosition(), range, site)) {
        AILOG(log, "Battery: no safe square for {} {}.",
              ResourceManager_GetUnit(unit.GetUnitType()).GetSingularName().data(), unit.GetId());

        return Task_RetreatIfNecessary(this, &unit, CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE);
    }

    int32_t x = site.x;
    int32_t y = site.y;

    /* as far as the unit gets this turn, or less when it could be destroyed there; it looks at the map again in the
     * next turn
     */
    ways.GetStop(x, y, unit.speed * 8);

    while (ways.GetLength(x, y) > 0 && AiFortress_GetFearedDamage(&unit, x, y) >= unit.hits) {
        ways.GetStop(x, y, ways.GetLength(x, y) - 1);
    }

    if (x == unit.grid_x && y == unit.grid_y) {
        return Task_RetreatIfNecessary(this, &unit, CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE);
    }

    /* a careful move keeps a shot back where the enemy sees the unit, and a launcher has only one: it would not move */
    SmartPointer<TaskMove> move_task(new (std::nothrow) TaskMove(&unit, this, 0, CAUTION_LEVEL_NONE, Point(x, y),
                                                                 &TaskTransport_MoveFinishedCallback));

    unit.attack_site = site;
    last_action_turn = GameManager_TurnCounter;

    TaskManager.AppendTask(*move_task);

    return true;
}

bool TaskRaid::ExecuteLauncher(UnitInfo& unit) {
    const Point position = target->GetLastPosition();
    const int32_t range = unit.GetBaseValues()->GetAttribute(ATTRIB_RANGE);

    if (unit.shots > 0 && target->IsVisible() && UnitsManager_IsWithinAttackRange(&unit, target->GetVisibleUnit())) {
        if (AiAttack_ProcessAttack(&unit, *target)) {
            has_hit = true;
            last_action_turn = GameManager_TurnCounter;
            end_turn = std::max(end_turn, GameManager_TurnCounter + TaskRaid_BatteryTurns / 2);

            return true;
        }

        return false;
    }

    if (HoldsSite(unit)) {
        /* the spotter comes when a launcher is in place */
        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            if (unit.shots > 0 && AiFortress_IsSpotter((*it).GetUnitType()) && (*it).IsReadyForOrders(this)) {
                Task_RemindMoveFinished(it->Get());
            }
        }

        return false;
    }

    if (Access_GetSquaredDistance(&unit, position) <= range * range) {
        return Task_RetreatIfNecessary(this, &unit, CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE);
    }

    return MoveToSite(unit, range);
}

/* The spotter of a battery keeps away until a launcher can fire at once, looks at the target and leaves again. A tower
 * reaches farther than a spotter sees: it is the one unit of the battery that goes into the fire.
 */
bool TaskRaid::ExecuteSpotter(UnitInfo& unit) {
    const Point position = target->GetLastPosition();
    bool can_fire = false;
    int32_t range = 0;

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() != MISSLLCH) {
            continue;
        }

        range = std::max<int32_t>(range, (*it).GetBaseValues()->GetAttribute(ATTRIB_RANGE));

        if ((*it).shots > 0 && HoldsSite(*it)) {
            can_fire = true;

            if (target->IsVisible() && (*it).IsReadyForOrders(this)) {
                Task_RemindMoveFinished(it->Get());
            }
        }
    }

    if (!can_fire) {
        if (target->IsVisible() || Access_GetSquaredDistance(&unit, position) >
                                       (range + TaskRaid_SpotterDistance) * (range + TaskRaid_SpotterDistance)) {
            return MoveToSite(unit, range + 2);
        }

        return Task_RetreatIfNecessary(this, &unit, CAUTION_LEVEL_AVOID_ALL_DAMAGE);
    }

    if (target->IsVisible() || unit.speed == 0 || ++orders[unit.GetId()] > TaskRaid_OrdersPerTurn) {
        return false;
    }

    Point site;
    int32_t projected_damage;
    const int32_t scan = std::max(1, unit.GetBaseValues()->GetAttribute(ATTRIB_SCAN) - 1);

    if (!AiAttack_ChooseSiteForAttacker(&unit, position, &site, &projected_damage, CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE,
                                        scan, true) ||
        (site.x == unit.grid_x && site.y == unit.grid_y)) {
        return false;
    }

    SmartPointer<TaskMove> move_task(new (std::nothrow) TaskMove(&unit, this, 0, CAUTION_LEVEL_NONE, site,
                                                                 &TaskTransport_MoveFinishedCallback));

    unit.attack_site = site;
    last_action_turn = GameManager_TurnCounter;

    TaskManager.AppendTask(*move_task);

    return true;
}

bool TaskRaid::Execute(UnitInfo& unit) {
    if (is_finished || !unit.IsReadyForOrders(this)) {
        return false;
    }

    if (!IsTargetLeft()) {
        Finish();

        return false;
    }

    if (orders_turn != GameManager_TurnCounter) {
        orders_turn = GameManager_TurnCounter;
        orders.clear();
    }

    const bool is_armed = AiFortress_IsArmed(unit);
    UnitValues* const values = unit.GetBaseValues();

    /* a unit without ammunition or badly hurt goes back to the team, which sends it to a truck or repair shop */
    if ((is_armed && unit.ammo == 0) || unit.hits * 3 < values->GetAttribute(ATTRIB_HITS)) {
        SmartPointer<UnitInfo> member(unit);

        units.Remove(unit);
        TaskManager.ClearUnitTasksAndRemindAvailable(&unit);

        return false;
    }

    if (kind == TASK_RAID_BATTERY) {
        return AiFortress_IsSpotter(unit.GetUnitType()) ? ExecuteSpotter(unit) : ExecuteLauncher(unit);
    }

    const Point position = target->GetLastPosition();
    const bool can_attack = is_armed && AiAttack_IsValidAttackTarget(&unit, *target);
    const int32_t scan = values->GetAttribute(ATTRIB_SCAN);
    const bool is_shooter = is_armed && unit.GetUnitType() != SCOUT;
    int32_t range = can_attack ? values->GetAttribute(ATTRIB_RANGE) : std::max(1, scan - 1);

    if (kind == TASK_RAID_BUILDING && !is_gathered) {
        if (IsAtGatherSite(unit)) {
            CheckGathered();

            if (!is_gathered) {
                return false;
            }
        }
    }

    if (is_gathered && !target->IsVisible()) {
        bool has_spotter = false;
        bool is_shooter_near = false;

        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            if (!AiFortress_IsArmed(*it) || (*it).GetUnitType() == SCOUT) {
                has_spotter = true;

            } else {
                const int32_t reach = (*it).GetBaseValues()->GetAttribute(ATTRIB_RANGE) + 1;

                is_shooter_near |=
                    (*it).shots > 0 && Access_GetSquaredDistance(it->Get(), position) <= reach * reach;
            }
        }

        if (!is_shooter) {
            /* the spotter shows itself when somebody can fire at once at what it sees */
            if (!is_shooter_near) {
                return false;
            }

        } else if (!has_spotter) {
            range = std::clamp(scan, 1, range);
        }
    }

    if (can_attack && target->IsVisible() && unit.shots > 0 &&
        UnitsManager_IsWithinAttackRange(&unit, target->GetVisibleUnit())) {
        if (AiAttack_ProcessAttack(&unit, *target)) {
            has_hit = true;
            last_action_turn = GameManager_TurnCounter;
            Autoplay_RecordFortress(m_team, kind == TASK_RAID_CREEP ? AUTOPLAY_FORTRESS_STRIKE_SHOT
                                                                    : AUTOPLAY_FORTRESS_RAID_SHOT);

            return true;
        }

        return false;
    }

    /* the spotter sees the target: those in range fire now, before the enemy answers */
    if (!is_shooter && target->IsVisible()) {
        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            if ((*it).shots > 0 && it->Get() != &unit && (*it).IsReadyForOrders(this) &&
                UnitsManager_IsWithinAttackRange(it->Get(), target->GetVisibleUnit())) {
                Task_RemindMoveFinished(it->Get());
            }
        }
    }

    /* a unit that fired leaves the place when it is in danger there, that of a strike stays, see
     * AiFortress_HoldsPosition()
     */
    if (can_attack && unit.shots == 0) {
        return Task_RetreatIfNecessary(this, &unit, CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE);
    }

    if (unit.speed == 0 || ++orders[unit.GetId()] > TaskRaid_OrdersPerTurn ||
        Access_GetSquaredDistance(&unit, position) <= range * range) {
        return false;
    }

    Point site;
    int32_t projected_damage;

    if (!AiAttack_ChooseSiteForAttacker(&unit, position, &site, &projected_damage, CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE,
                                        range, true, avoid_towers) ||
        (site.x == unit.grid_x && site.y == unit.grid_y)) {
        return false;
    }

    /* the damage of a square counts the fire of every enemy on one unit; the units of a group share it */
    int32_t caution_level = CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE;

    if (projected_damage >= unit.hits) {
        const int32_t share = std::max(1, GetArmedCount(Point(unit.grid_x, unit.grid_y), TaskRaid_GroupDistance));

        if (kind == TASK_RAID_BUILDING && projected_damage / share >= unit.hits) {
            AILOG(log, "Raid: [{},{}] is too dangerous.", site.x + 1, site.y + 1);

            return false;
        }

        caution_level = CAUTION_LEVEL_NONE;
    }

    /* no way there was safe the last time: the unit only keeps out of the fire it would meet on the way */
    const Point start(unit.grid_x, unit.grid_y);
    const auto last_start = start_sites.find(unit.GetId());

    if (caution_level != CAUTION_LEVEL_NONE && last_start != start_sites.end() &&
        Access_GetSquaredDistance(last_start->second, start) <= 2) {
        caution_level = CAUTION_LEVEL_AVOID_REACTION_FIRE;
    }

    start_sites[unit.GetId()] = start;

    SmartPointer<TaskMove> move_task(
        new (std::nothrow) TaskMove(&unit, this, is_gathered ? 0 : TaskRaid_GatherStop * TaskRaid_GatherStop,
                                    caution_level, site, &TaskTransport_MoveFinishedCallback));

    unit.attack_site = site;
    last_action_turn = GameManager_TurnCounter;

    TaskManager.AppendTask(*move_task);

    return true;
}

void AiFortress_Reset(uint16_t team) {
    if (team < PLAYER_TEAM_MAX) {
        AiFortress_Teams[team] = AiFortressTeam();
    }
}

bool AiFortress_IsRiskActive(uint16_t team) {
    return Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_RISK_BUDGET, 0) > 0 && AiFortress_Teams[team].is_risk;
}

bool AiFortress_TakeRisk(uint16_t team, int32_t value) {
    AiFortressTeam& state = AiFortress_Teams[team];

    if (state.risk_value > 0 && (state.risk_value + value) * 100 > state.army_value * 40) {
        return false;
    }

    state.risk_value += value;

    return true;
}

bool AiFortress_IsSiegeArmy(uint16_t team) {
    return Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_SIEGE_ARMY, 0) != 0 && AiFortress_Teams[team].is_fortress;
}

int32_t AiFortress_GetUnitWeight(uint16_t team, ResourceID unit_type) {
    if (!AiFortress_IsSiegeArmy(team)) {
        return 100;
    }

    return AiFortress_GetUnitWeightPercent(unit_type, AiFortress_Teams[team].has_anti_air);
}

bool AiFortress_IsUnitCapped(uint16_t team, ResourceID unit_type) {
    if ((unit_type != SCOUT && unit_type != SP_FLAK) || Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_SIEGE_ARMY, 0) == 0 ||
        !AiFortress_Teams[team].is_fortress) {
        return false;
    }

    int32_t same = 0;
    int32_t others = 0;

    for (SmartList<UnitInfo>* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if ((*it).team == team && (*it).hits > 0 && AiFortress_IsArmed(*it)) {
                if ((*it).GetUnitType() == unit_type) {
                    ++same;

                } else if ((*it).GetUnitType() != SCOUT && (*it).GetUnitType() != SP_FLAK) {
                    ++others;
                }
            }
        }
    }

    return AiFortress_IsTypeCapped(same, others);
}

int32_t AiFortress_GetResearchWeight(uint16_t team, int32_t research_topic) {
    if (Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_SIEGE_ARMY, 0) == 0 || !AiFortress_Teams[team].is_fortress) {
        return 100;
    }

    int32_t siege_range = 0;

    for (const ResourceID unit_type : {ARTILLRY, MISSLLCH}) {
        siege_range = std::max<int32_t>(
            siege_range,
            UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[team], unit_type)->GetAttribute(ATTRIB_RANGE));
    }

    return AiFortress_GetResearchPercent(research_topic, siege_range, AiFortress_Teams[team].tower_range);
}

/* the exchange of the armed units of the team around the unit against the enemies known there */
static bool AiFortress_IsBaseFightEven(UnitInfo* unit) {
    static constexpr int32_t base_distance{6};
    static constexpr int32_t fight_distance{8};
    bool is_near_base = false;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
         it != it_end && !is_near_base; ++it) {
        const Point site((*it).grid_x, (*it).grid_y);

        is_near_base = (*it).team == unit->team &&
                       Access_GetSquaredDistance(unit, site) <= base_distance * base_distance;
    }

    if (!is_near_base) {
        return false;
    }

    std::vector<AiForceEntry> own;

    for (SmartList<UnitInfo>* list :
         {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if ((*it).team == unit->team && (*it).hits > 0 && (*it).ammo > 0 && AiFortress_IsArmed(*it) &&
                Access_GetSquaredDistance(unit, Point((*it).grid_x, (*it).grid_y)) <= fight_distance * fight_distance) {
                AiEnemyModel_MergeForceEntry(own, AiPlayer_FillUnitCombatStats(it->Get()), 1.0f);
            }
        }
    }

    const std::vector<AiForceEntry> enemies =
        AiPlayer_Teams[unit->team].GetEnemyModel().GetDefenseNear(unit->grid_x, unit->grid_y, fight_distance);

    return !enemies.empty() &&
           AiExchange_Value(own, enemies) >= (AiFortress_IsRiskActive(unit->team) ? 0.7f : 0.9f);
}

int32_t AiFortress_CountLaunchers(uint16_t team) {
    const auto& orders = TaskManager.GetTasksOfType(TaskType_TaskCreateUnit);
    int32_t result = 0;

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).team == team && (*it).hits > 0 && (*it).GetUnitType() == MISSLLCH) {
            ++result;
        }
    }

    for (auto it = orders.Begin(), it_end = orders.End(); it != it_end; ++it) {
        if ((*it).GetTeam() == team) {
            const TaskCreate* const task = dynamic_cast<const TaskCreate*>(it->Get());

            if (task && task->GetUnitType() == MISSLLCH) {
                ++result;
            }
        }
    }

    return result;
}

void AiFortress_RecordHit(UnitInfo* attacker, const UnitInfo* target) {
    if (!Autoplay_IsOn() || attacker->GetUnitType() != MISSLLCH) {
        return;
    }

    for (Task* task = attacker->GetTask(); task; task = task->GetParent()) {
        if (task->GetType() == TaskType_TaskRaid && dynamic_cast<TaskRaid*>(task)->GetKind() == TASK_RAID_BATTERY) {
            Autoplay_RecordFortress(attacker->team, AUTOPLAY_FORTRESS_BATTERY_SHOT);

            if (target->hits == 0 && AiFortress_IsTower(target->GetUnitType())) {
                Autoplay_RecordFortress(attacker->team, AUTOPLAY_FORTRESS_BATTERY_WON);
            }
        }
    }
}

bool AiFortress_HoldsPosition(UnitInfo* unit) {
    if (unit->team >= PLAYER_TEAM_ALIEN || unit->ammo == 0) {
        return false;
    }

    const uint16_t team = unit->team;
    const bool is_strike = Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_STRIKE_CREEP, 0) != 0;
    Task* task = unit->GetTask();
    bool result = false;

    if (Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_RAID_EXPOSED, 0) != 0 || is_strike ||
        Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_BATTERY, 0) != 0 ||
        Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_GROUP_DECISION, 0) != 0 || AiFortress_IsRiskActive(team)) {
        while (task && task->GetType() == TaskType_TaskMove) {
            task = task->GetParent();
        }

        if (task && task->GetType() == TaskType_TaskRaid) {
            TaskRaid* const raid = dynamic_cast<TaskRaid*>(task);

            result = raid->GetKind() == TASK_RAID_BATTERY ? raid->HoldsSite(*unit)
                                                          : raid->GetKind() == TASK_RAID_CREEP || unit->shots > 0;

        } else {
            if (task && task->GetType() == TaskType_TaskKillUnit) {
                task = task->GetParent();
            }

            if (task && task->GetType() == TaskType_TaskAttack) {
                result = dynamic_cast<TaskAttack*>(task)->IsUnitCommitted(unit);
            }
        }

        if (!result && is_strike && AiFortress_IsArmed(*unit)) {
            result = AiFortress_IsBaseFightEven(unit);
        }
    }

    if (result) {
        Autoplay_RecordFortress(team, AUTOPLAY_FORTRESS_HELD);
    }

    return result;
}

/* the cover maps, the kind of the enemy (D) and the idle turns (E) */
static void AiFortress_UpdateState(uint16_t team) {
    AiPlayer& player = AiPlayer_Teams[team];
    AiFortressTeam& state = AiFortress_Teams[team];
    std::array<int32_t, PLAYER_TEAM_MAX> ground_towers{};
    std::array<int32_t, PLAYER_TEAM_MAX> air_towers{};
    std::array<int32_t, PLAYER_TEAM_MAX> tower_range{};
    std::array<int32_t, PLAYER_TEAM_MAX> buildings{};
    std::array<int32_t, PLAYER_TEAM_MAX> covered{};

    state.ground_cover.Reset(ResourceManager_MapSize.x, ResourceManager_MapSize.y);
    state.air_cover.Reset(ResourceManager_MapSize.x, ResourceManager_MapSize.y);

    for (const AiKnownTurret& tower : player.GetEnemyModel().GetKnownTurrets()) {
        if (tower.enemy_team >= PLAYER_TEAM_MAX) {
            continue;
        }

        if (tower.hits_ground) {
            state.ground_cover.AddTower(tower.x, tower.y, tower.range);
            tower_range[tower.enemy_team] = std::max<int32_t>(tower_range[tower.enemy_team], tower.range);
            ++ground_towers[tower.enemy_team];
        }

        if (tower.hits_air) {
            state.air_cover.AddTower(tower.x, tower.y, tower.range);
            ++air_towers[tower.enemy_team];
        }
    }

    for (auto it = player.GetSpottedUnits().Begin(), it_end = player.GetSpottedUnits().End(); it != it_end; ++it) {
        const ResourceID unit_type = (*it).GetUnitType();
        const uint16_t enemy = (*it).GetUnitTeam();

        if (enemy < PLAYER_TEAM_MAX && player.IsEnemyTeam(enemy) && ((*it).GetUnitFlags() & STATIONARY) &&
            AiFortress_GetRaidWorth(unit_type) > 0) {
            ++buildings[enemy];

            if (state.ground_cover.GetCover((*it).GetLastPositionX(), (*it).GetLastPositionY()) > 0) {
                ++covered[enemy];
            }
        }

        if (AiFortress_IsTower(unit_type) || unit_type == CONSTRCT || unit_type == ENGINEER) {
            state.known_since.try_emplace((*it).GetUnitId(), state.is_started ? GameManager_TurnCounter : -1000);
        }
    }

    state.is_fortress = false;
    state.has_anti_air = false;
    state.tower_range = 0;

    for (int32_t enemy = 0; enemy < PLAYER_TEAM_MAX; ++enemy) {
        if (AiFortress_IsFortress(ground_towers[enemy], buildings[enemy], covered[enemy])) {
            state.is_fortress = true;
            state.has_anti_air |= air_towers[enemy] * 3 >= ground_towers[enemy];
            state.tower_range = std::max(state.tower_range, tower_range[enemy]);
        }
    }

    const int64_t kills = Autoplay_GetKillsValue(team);

    state.army_value = player.GetMilitaryValue();
    state.risk_value = 0;

    if (!state.is_started || (kills - state.idle_kills) * 20 >= std::max(1, state.army_value)) {
        state.idle_kills = kills;
        state.idle_turn = GameManager_TurnCounter;
    }

    state.is_risk = AiFortress_IsRiskDue(Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_RISK_BUDGET, 0),
                                         GameManager_TurnCounter - state.idle_turn, state.army_value);
    state.is_started = true;

    if (state.is_risk) {
        Autoplay_RecordFortress(team, AUTOPLAY_FORTRESS_RISK_TURN);
    }

    if (state.is_fortress) {
        Autoplay_RecordFortress(team, AUTOPLAY_FORTRESS_ENEMY_TURN);
    }
}

/* the units a raid or strike of the priority can take: whole enough, loaded, and not the guard of the base */
static std::vector<UnitInfo*> AiFortress_GetFreeUnits(uint16_t team, uint16_t priority) {
    std::vector<UnitInfo*> result;

    for (SmartList<UnitInfo>* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            const ResourceID unit_type = (*it).GetUnitType();

            if ((*it).team != team || (*it).speed == 0 || unit_type == COMMANDO || unit_type == SUBMARNE ||
                unit_type == FIGHTER || (*it).hits * 2 < (*it).GetBaseValues()->GetAttribute(ATTRIB_HITS)) {
                continue;
            }

            const bool is_spotter = AiFortress_IsSpotter(unit_type);
            const bool is_loaded =
                AiFortress_IsArmed(*it) && (*it).ammo >= (*it).GetBaseValues()->GetAttribute(ATTRIB_ROUNDS);

            if ((is_spotter || is_loaded) && Task_IsRecruitable(it->Get(), team, priority) &&
                (!(*it).GetTask() || priority == TASK_PRIORITY_STRIKE ||
                 (*it).GetTask()->GetType() != TaskType_TaskDefenseReserve)) {
                result.push_back(it->Get());
            }
        }
    }

    return result;
}

static void AiFortress_SortByDistance(std::vector<UnitInfo*>& units, Point position) {
    std::sort(units.begin(), units.end(), [position](UnitInfo* a, UnitInfo* b) {
        const int32_t distance_a = Access_GetSquaredDistance(a, position);
        const int32_t distance_b = Access_GetSquaredDistance(b, position);

        return distance_a != distance_b ? distance_a < distance_b : a->GetId() < b->GetId();
    });
}

static void AiFortress_StartRaid(uint16_t team, SpottedUnit* target, TaskRaidKind kind, bool avoid_towers,
                                 const std::vector<UnitInfo*>& units) {
    SmartPointer<TaskRaid> raid(new (std::nothrow) TaskRaid(team, target, kind, avoid_towers));

    TaskManager.AppendTask(*raid);

    for (UnitInfo* unit : units) {
        unit->RemoveTasks();
        raid->AddUnit(*unit);
    }

    AILOG(log, "Team {}: {} on {} at [{},{}] with {} units.", team, raid->WriteStatusLog(),
          ResourceManager_GetUnit(target->GetUnitType()).GetSingularName().data(), target->GetLastPositionX() + 1,
          target->GetLastPositionY() + 1, units.size());

    Autoplay_RecordFortress(team, kind == TASK_RAID_CREEP     ? AUTOPLAY_FORTRESS_STRIKES
                                  : kind == TASK_RAID_BATTERY ? AUTOPLAY_FORTRESS_BATTERIES
                                                              : AUTOPLAY_FORTRESS_RAIDS);
}

static int32_t AiFortress_CountRaids(uint16_t team, TaskRaidKind kind, std::vector<uint32_t>& target_ids) {
    int32_t result = 0;

    for (auto it = TaskManager.GetTaskList().Begin(), it_end = TaskManager.GetTaskList().End(); it != it_end; ++it) {
        if ((*it).GetTeam() == team && (*it).GetType() == TaskType_TaskRaid) {
            const TaskRaid* const raid = dynamic_cast<TaskRaid*>(it->Get());

            if (raid->GetKind() == kind) {
                ++result;
            }

            target_ids.push_back(raid->GetTargetId());
        }
    }

    return result;
}

struct AiFortressTarget {
    SpottedUnit* target;
    int32_t score;
    int32_t cover;
};

static void AiFortress_SortTargets(std::vector<AiFortressTarget>& targets) {
    std::sort(targets.begin(), targets.end(), [](const AiFortressTarget& a, const AiFortressTarget& b) {
        return a.score != b.score ? a.score > b.score : a.target->GetUnitId() < b.target->GetUnitId();
    });
}

/* A: 3 to 6 units of one kind (ground and sea, or bombers) and a spotter when the target is out of sight */
static bool AiFortress_TryRaid(uint16_t team, SpottedUnit* target, int32_t cover, std::vector<UnitInfo*> units,
                               bool is_air) {
    const Point position = target->GetLastPosition();
    const bool avoid_towers = cover == 0;
    const bool is_visible = target->IsVisible();
    std::vector<UnitInfo*> group;
    std::vector<AiForceEntry> force;
    UnitInfo* spotter = nullptr;
    int32_t damage = 0;
    int32_t tries = 0;
    int32_t projected_damage;
    Point site;

    AiFortress_SortByDistance(units, position);

    if (!is_visible) {
        for (UnitInfo* unit : units) {
            const ResourceID unit_type = unit->GetUnitType();

            if (AiFortress_IsSpotter(unit_type) && ++tries <= 4 &&
                AiAttack_ChooseSiteForAttacker(unit, position, &site, &projected_damage,
                                               CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE,
                                               unit->GetBaseValues()->GetAttribute(ATTRIB_SCAN) - 1, true,
                                               avoid_towers)) {
                spotter = unit;
                break;
            }
        }

        if (!spotter) {
            return false;
        }
    }

    const auto is_shooter = [&](UnitInfo* unit) {
        return unit != spotter && ((unit->flags & MOBILE_AIR_UNIT) != 0) == is_air && AiFortress_IsArmed(*unit) &&
               unit->GetUnitType() != SCOUT && AiAttack_IsValidAttackTarget(unit, *target);
    };
    const auto is_together = [](UnitInfo* a, UnitInfo* b) {
        return Access_GetSquaredDistance(a, b) <= TaskRaid_GroupDistance * TaskRaid_GroupDistance;
    };

    units.erase(std::remove_if(units.begin(), units.end(), [&](UnitInfo* unit) { return !is_shooter(unit); }),
                units.end());

    /* the group goes together: it starts from the unit nearest to the target that has two others around it */
    const auto first = std::find_if(units.begin(), units.end(), [&](UnitInfo* unit) {
        return std::count_if(units.begin(), units.end(),
                             [&](UnitInfo* other) { return is_together(unit, other); }) >= 3;
    });

    if (first == units.end() || Access_GetApproximateDistance(position, Point((*first)->grid_x, (*first)->grid_y)) / 2 >
                                    TaskRaid_RaidDistance) {
        return false;
    }

    UnitInfo* const leader = *first;

    tries = 0;

    for (UnitInfo* unit : units) {
        if (!is_together(leader, unit)) {
            continue;
        }

        if (++tries > 12 || group.size() >= TaskRaid_RaidUnits ||
            (group.size() >= 3 && damage >= 2 * target->GetHits())) {
            break;
        }

        if (AiAttack_ChooseSiteForAttacker(unit, position, &site, &projected_damage,
                                           CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE,
                                           unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE), true, avoid_towers) &&
            projected_damage < 2 * unit->hits) {
            group.push_back(unit);
            AiEnemyModel_MergeForceEntry(force, AiPlayer_FillUnitCombatStats(unit), 1.0f);
            damage += unit->GetBaseValues()->GetAttribute(ATTRIB_ROUNDS) *
                      UnitsManager_GetAttackDamage(unit, target->GetUnitType(), target->GetValues(), 0);
        }
    }

    if (group.size() < 3) {
        return false;
    }

    if (!avoid_towers) {
        const AiEnemyModel& model = AiPlayer_Teams[team].GetEnemyModel();
        const std::vector<AiForceEntry> defense = model.GetDefenseNear(position.x, position.y, 6);

        if (AiExchange_Value(force, defense) <
            AiFortress_GetRequiredExchange(model.GetLocalIntelConfidence(position.x, position.y, 6),
                                           AiFortress_IsRiskActive(team), false)) {
            return false;
        }
    }

    if (spotter) {
        group.push_back(spotter);
    }

    AiFortress_StartRaid(team, target, TASK_RAID_BUILDING, avoid_towers, group);

    return true;
}

static void AiFortress_PlanRaids(uint16_t team) {
    AiPlayer& player = AiPlayer_Teams[team];
    AiFortressTeam& state = AiFortress_Teams[team];
    std::vector<uint32_t> busy_targets;
    const int32_t limit = std::clamp(state.army_value / 600, 1, 3);
    int32_t raids = AiFortress_CountRaids(team, TASK_RAID_BUILDING, busy_targets);

    if (raids >= limit) {
        return;
    }

    std::vector<UnitInfo*> units = AiFortress_GetFreeUnits(team, TASK_PRIORITY_RAID);
    std::vector<AiFortressTarget> targets;
    int32_t ranges[2] = {0, 0};

    for (UnitInfo* unit : units) {
        const bool is_air = (unit->flags & MOBILE_AIR_UNIT) != 0;

        if (AiFortress_IsArmed(*unit) && unit->GetUnitType() != SCOUT && unit->GetUnitType() != SP_FLAK) {
            ranges[is_air] = std::max<int32_t>(ranges[is_air], unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE));
        }
    }

    for (const bool is_air : {false, true}) {
        if (ranges[is_air] == 0) {
            continue;
        }

        targets.clear();

        for (auto it = player.GetSpottedUnits().Begin(), it_end = player.GetSpottedUnits().End(); it != it_end; ++it) {
            const int32_t worth = AiFortress_GetRaidWorth((*it).GetUnitType());

            if (worth == 0 || (*it).GetHits() <= 0 || (*it).IsArea() || !player.IsEnemyTeam((*it).GetUnitTeam()) ||
                (!((*it).GetUnitFlags() & STATIONARY) && !(*it).IsVisible()) ||
                std::find(busy_targets.begin(), busy_targets.end(), (*it).GetUnitId()) != busy_targets.end()) {
                continue;
            }

            const auto rest = state.rest_until.find((*it).GetUnitId());

            if (rest != state.rest_until.end() && rest->second > GameManager_TurnCounter) {
                continue;
            }

            const Point position = (*it).GetLastPosition();
            const int32_t cover =
                (is_air ? state.air_cover : state.ground_cover).GetLeastCover(position.x, position.y, ranges[is_air]);

            if (cover > 1) {
                continue;
            }

            int32_t distance = INT32_MAX;

            for (UnitInfo* unit : units) {
                if (((unit->flags & MOBILE_AIR_UNIT) != 0) == is_air && AiFortress_IsArmed(*unit) &&
                    unit->GetUnitType() != SCOUT) {
                    const Point start(unit->grid_x, unit->grid_y);

                    distance = std::min(distance, Access_GetApproximateDistance(position, start) / 2);
                }
            }

            if (distance <= TaskRaid_RaidDistance) {
                targets.push_back({it->Get(), AiFortress_GetRaidScore(worth, distance, cover), cover});
            }
        }

        AiFortress_SortTargets(targets);

        /* a few of the best a turn: the way of every unit to every target is looked up on the map */
        for (size_t i = 0; i < targets.size() && i < 4 && raids < limit; ++i) {
            if (AiFortress_TryRaid(team, targets[i].target, targets[i].cover, units, is_air)) {
                ++raids;
                busy_targets.push_back(targets[i].target->GetUnitId());
                units = AiFortress_GetFreeUnits(team, TASK_PRIORITY_RAID);

            } else {
                state.rest_until[targets[i].target->GetUnitId()] = GameManager_TurnCounter + 5;
            }
        }
    }
}

/* the unit is on its way to a repair, new ammunition or an upgrade */
static bool AiFortress_IsServiced(UnitInfo* unit) {
    for (Task* task = unit->GetTask(); task; task = task->GetParent()) {
        if (task->GetType() == TaskType_TaskRepair || task->GetType() == TaskType_TaskReload ||
            task->GetType() == TaskType_TaskUpgrade) {
            return true;
        }
    }

    return false;
}

/* the nearest free spotter, one of an attack only when no other is left */
static UnitInfo* AiFortress_FindBatterySpotter(uint16_t team, Point position) {
    for (const uint16_t priority : {TASK_PRIORITY_RAID, TASK_PRIORITY_BATTERY}) {
        std::vector<UnitInfo*> units = AiFortress_GetFreeUnits(team, priority);

        AiFortress_SortByDistance(units, position);

        for (UnitInfo* unit : units) {
            if (AiFortress_IsSpotter(unit->GetUnitType()) && !AiFortress_IsServiced(unit) &&
                Access_GetSquaredDistance(unit, position) <= 2 * TaskRaid_BatteryDistance * TaskRaid_BatteryDistance) {
                return unit;
            }
        }
    }

    return nullptr;
}

/* The best tower that some of the launchers can hit from a square no known tower covers, and these launchers (\p group,
 * the nearest ones). They need not be near each other, each goes its own safe way and fires from its own square.
 */
static SpottedUnit* AiFortress_FindBatteryTarget(uint16_t team, const std::vector<UnitInfo*>& launchers,
                                                 std::vector<UnitInfo*>& group) {
    AiPlayer& player = AiPlayer_Teams[team];
    AiFortressTeam& state = AiFortress_Teams[team];
    std::vector<uint32_t> busy_targets;
    std::vector<AiFortressTarget> targets;
    std::map<uint32_t, AiWayMap> ways;
    int32_t range = 0;

    group.clear();

    if (launchers.empty()) {
        return nullptr;
    }

    AiFortress_CountRaids(team, TASK_RAID_BATTERY, busy_targets);

    for (UnitInfo* unit : launchers) {
        range = std::max<int32_t>(range, unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE));
    }

    for (auto it = player.GetSpottedUnits().Begin(), it_end = player.GetSpottedUnits().End(); it != it_end; ++it) {
        const int32_t worth = AiBattery_GetTargetWorth((*it).GetUnitType());

        if (worth == 0 || (*it).GetHits() <= 0 || (*it).IsArea() || !player.IsEnemyTeam((*it).GetUnitTeam()) ||
            std::find(busy_targets.begin(), busy_targets.end(), (*it).GetUnitId()) != busy_targets.end()) {
            continue;
        }

        const auto rest = state.rest_until.find((*it).GetUnitId());

        if (rest != state.rest_until.end() && rest->second > GameManager_TurnCounter) {
            continue;
        }

        const Point position = (*it).GetLastPosition();
        int32_t distance = INT32_MAX;

        for (UnitInfo* unit : launchers) {
            distance =
                std::min(distance, Access_GetApproximateDistance(position, Point(unit->grid_x, unit->grid_y)) / 2);
        }

        if (distance <= TaskRaid_BatteryDistance &&
            state.ground_cover.GetLeastCover(position.x, position.y, range) == 0) {
            targets.push_back({it->Get(), AiBattery_GetTargetScore(worth, distance), 0});
        }
    }

    AiFortress_SortTargets(targets);

    AILOG(log, "Battery of team {}: {} launchers, {} towers within reach.", team, launchers.size(), targets.size());

    /* a few of the best a turn, so that the search stays short */
    for (size_t i = 0; i < targets.size() && i < 6; ++i) {
        const Point position = targets[i].target->GetLastPosition();
        std::vector<UnitInfo*> units = launchers;

        group.clear();
        AiFortress_SortByDistance(units, position);

        for (UnitInfo* unit : units) {
            if (group.size() >= TaskRaid_BatteryUnits) {
                break;
            }

            if (!AiAttack_IsValidAttackTarget(unit, *targets[i].target)) {
                continue;
            }

            if (!ways.contains(unit->GetId())) {
                ways[unit->GetId()] = AiFortress_GetSafeWays(unit);
            }

            Point site;

            if (AiFortress_FindSafeSite(unit, ways[unit->GetId()], position,
                                        unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE), site)) {
                group.push_back(unit);
            }
        }

        AILOG_LOG(log, "Tower at [{},{}]: {} launchers have a safe square.", position.x + 1, position.y + 1,
                  group.size());

        /* a battery that lost launchers goes on with the last one */
        if (group.size() >= std::min<size_t>(TaskRaid_BatteryMinUnits, launchers.size())) {
            return targets[i].target;
        }

        state.rest_until[targets[i].target->GetUnitId()] = GameManager_TurnCounter + 3;
    }

    group.clear();

    return nullptr;
}

/* the launchers that can join a new battery: loaded, and not in a fight */
static std::vector<UnitInfo*> AiFortress_GetFreeLaunchers(uint16_t team) {
    std::vector<UnitInfo*> units = AiFortress_GetFreeUnits(team, TASK_PRIORITY_BATTERY);
    SmartList<SpottedUnit>& records = AiPlayer_Teams[team].GetSpottedUnits();

    units.erase(std::remove_if(units.begin(), units.end(),
                               [&](UnitInfo* unit) {
                                   if (unit->GetUnitType() != MISSLLCH || AiFortress_IsServiced(unit)) {
                                       return true;
                                   }

                                   for (auto it = records.Begin(), it_end = records.End(); it != it_end; ++it) {
                                       if ((*it).IsVisible() &&
                                           AiPlayer_Teams[team].IsEnemyTeam((*it).GetUnitTeam()) &&
                                           AiAttack_IsValidAttackTarget(unit, *it->Get()) &&
                                           UnitsManager_IsWithinAttackRange(unit, (*it).GetVisibleUnit())) {
                                           return true;
                                       }
                                   }

                                   return false;
                               }),
                units.end());

    return units;
}

static void AiFortress_PlanBatteries(uint16_t team, int32_t limit) {
    std::vector<uint32_t> busy_targets;
    int32_t batteries = AiFortress_CountRaids(team, TASK_RAID_BATTERY, busy_targets);

    while (batteries < limit) {
        const std::vector<UnitInfo*> launchers = AiFortress_GetFreeLaunchers(team);

        if (launchers.size() < TaskRaid_BatteryMinUnits) {
            if (AiLog_IsEnabled()) {
                AILOG(log, "Battery of team {}: only {} free launchers.", team, launchers.size());

                for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
                     it != it_end; ++it) {
                    if ((*it).team == team && (*it).GetUnitType() == MISSLLCH && (*it).hits > 0) {
                        AILOG_LOG(log, "Launcher {}: ammo {}, hits {}, order {}, {}.", (*it).GetId(), (*it).ammo,
                                  (*it).hits, static_cast<int32_t>((*it).GetOrder()),
                                  (*it).GetTask() ? (*it).GetTask()->WriteStatusLog() : "no task");
                    }
                }
            }

            break;
        }

        std::vector<UnitInfo*> group;
        SpottedUnit* const target = AiFortress_FindBatteryTarget(team, launchers, group);

        if (!target) {
            break;
        }

        if (!target->IsVisible()) {
            UnitInfo* const spotter = AiFortress_FindBatterySpotter(team, target->GetLastPosition());

            if (!spotter) {
                AILOG(log, "Battery of team {}: no spotter for the target.", team);

                break;
            }

            group.push_back(spotter);
        }

        AiFortress_StartRaid(team, target, TASK_RAID_BATTERY, true, group);
        ++batteries;
    }
}

/* B: towers, and builders at work, near the team's buildings that at most two other towers of the enemy cover */
static void AiFortress_PlanStrikes(uint16_t team) {
    AiPlayer& player = AiPlayer_Teams[team];
    AiFortressTeam& state = AiFortress_Teams[team];
    std::vector<uint32_t> busy_targets;
    std::vector<AiFortressTarget> targets;
    std::vector<Point> own_buildings;
    int32_t strikes = AiFortress_CountRaids(team, TASK_RAID_CREEP, busy_targets);

    if (strikes >= 2) {
        return;
    }

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == team) {
            own_buildings.emplace_back((*it).grid_x, (*it).grid_y);
        }
    }

    for (auto it = player.GetSpottedUnits().Begin(), it_end = player.GetSpottedUnits().End(); it != it_end; ++it) {
        const ResourceID unit_type = (*it).GetUnitType();
        const bool is_tower = AiFortress_IsTower(unit_type) && unit_type != ANTIAIR;
        const bool is_builder = (unit_type == CONSTRCT || unit_type == ENGINEER) && (*it).IsVisible();

        if ((!is_tower && !is_builder) || (*it).GetHits() <= 0 || (*it).IsArea() ||
            !player.IsEnemyTeam((*it).GetUnitTeam()) ||
            std::find(busy_targets.begin(), busy_targets.end(), (*it).GetUnitId()) != busy_targets.end()) {
            continue;
        }

        const auto rest = state.rest_until.find((*it).GetUnitId());

        if (rest != state.rest_until.end() && rest->second > GameManager_TurnCounter) {
            continue;
        }

        const Point position = (*it).GetLastPosition();
        const int32_t cover = state.ground_cover.GetCover(position.x, position.y) - (is_tower ? 1 : 0);
        const int32_t reach = std::max(12, (*it).GetAttackRange() + 4);
        int32_t distance = INT32_MAX;

        if (cover > 2) {
            continue;
        }

        for (const Point& building : own_buildings) {
            distance = std::min(distance, Access_GetSquaredDistance(position, building));
        }

        if (distance <= reach * reach) {
            const bool is_new = GameManager_TurnCounter - state.known_since[(*it).GetUnitId()] <= 15;

            const int32_t score = (is_new ? 200 : 0) + (is_builder ? 50 : 0) - 60 * cover - distance / 8;

            targets.push_back({it->Get(), score, cover});
        }
    }

    AiFortress_SortTargets(targets);

    for (size_t i = 0; i < targets.size() && i < 4 && strikes < 2; ++i) {
        SpottedUnit* const target = targets[i].target;
        const Point position = target->GetLastPosition();
        const AiEnemyModel& model = player.GetEnemyModel();
        const std::vector<AiForceEntry> defense = model.GetDefenseNear(position.x, position.y, 8);
        const float confidence = model.GetLocalIntelConfidence(position.x, position.y, 8);
        const float required =
            TaskRaid_StrikeExchange * AiFortress_GetRequiredExchange(confidence, AiFortress_IsRiskActive(team), false);
        std::vector<UnitInfo*> units = AiFortress_GetFreeUnits(team, TASK_PRIORITY_STRIKE);
        std::vector<UnitInfo*> group;
        std::vector<AiForceEntry> force;
        float exchange = 0.0f;

        AiFortress_SortByDistance(units, position);

        for (UnitInfo* unit : units) {
            const int32_t reach = unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE) +
                                  2 * unit->GetBaseValues()->GetAttribute(ATTRIB_SPEED);

            if (!AiFortress_IsArmed(*unit) || unit->GetUnitType() == SCOUT ||
                !AiAttack_IsValidAttackTarget(unit, *target) ||
                Access_GetSquaredDistance(unit, position) > reach * reach) {
                continue;
            }

            group.push_back(unit);
            AiEnemyModel_MergeForceEntry(force, AiPlayer_FillUnitCombatStats(unit), 1.0f);
            exchange = AiExchange_Value(force, defense);

            if (group.size() >= TaskRaid_StrikeUnits || (group.size() >= 3 && exchange >= 2.0f * required)) {
                break;
            }
        }

        /* the exchange counts the defenders near the target, the feared damage also the towers that shoot from afar */
        Point site;
        int32_t projected_damage;

        if (group.size() >= 2 && exchange >= required &&
            AiAttack_ChooseSiteForAttacker(group[0], position, &site, &projected_damage,
                                           CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE,
                                           group[0]->GetBaseValues()->GetAttribute(ATTRIB_RANGE), true) &&
            projected_damage / static_cast<int32_t>(group.size()) < group[0]->hits) {
            AiFortress_StartRaid(team, target, TASK_RAID_CREEP, false, group);
            ++strikes;

        } else {
            state.rest_until[target->GetUnitId()] = GameManager_TurnCounter + 2;
        }
    }
}

void AiFortress_BeginTurn(uint16_t team) {
    const bool is_raid = Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_RAID_EXPOSED, 0) != 0;
    const bool is_strike = Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_STRIKE_CREEP, 0) != 0;
    const int32_t batteries = Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_BATTERY, 0);

    if (!is_raid && !is_strike && batteries == 0 && Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_SIEGE_ARMY, 0) == 0 &&
        Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_RISK_BUDGET, 0) == 0) {
        return;
    }

    AiFortress_UpdateState(team);

    if (is_strike) {
        AiFortress_PlanStrikes(team);
    }

    if (batteries > 0) {
        AiFortress_PlanBatteries(team, batteries);
    }

    if (is_raid) {
        AiFortress_PlanRaids(team);
    }
}
