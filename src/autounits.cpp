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
#include "autounits.hpp"

#include <nlohmann/json.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <format>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "access.hpp"
#include "ai.hpp"
#include "ailog.hpp"
#include "autohistory.hpp"
#include "automovetime.hpp"
#include "complex.hpp"
#include "constructorseries.hpp"
#include "enemyrange.hpp"
#include "game_manager.hpp"
#include "message_manager.hpp"
#include "order_log.hpp"
#include "paths_manager.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "surveycoordination.hpp"
#include "task.hpp"
#include "taskautobulldozer.hpp"
#include "taskautorepair.hpp"
#include "taskautoscout.hpp"
#include "taskautosupply.hpp"
#include "ticktimer.hpp"
#include "transportermap.hpp"
#include "unit.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

namespace {

/* how far from the unit a square out of fire is looked for */
constexpr int32_t AutoUnits_MaxEscapeDistance{16};

struct AutoUnits_Escape {
    int32_t turn;
    Point from;
};

/* the last escape attempt of each unit, so that a failed move is not ordered again and again */
std::map<uint16_t, AutoUnits_Escape> AutoUnits_Escapes;

/* the units whose claim another unit took over and that have not seen it yet (item 256) */
std::set<uint16_t> AutoUnits_LostClaims;

/* the end of turn pass is running: the tasks of units that move at the end of the turn may act */
bool AutoUnits_EndTurnPassActive{false};

AutoMoveKind AutoUnits_GetMoveKind(const UnitInfo* unit) {
    return AutoMoveTime_GetKind(unit->auto_survey, unit->auto_bulldozer, unit->auto_repair || unit->auto_upgrade,
                                unit->auto_supply, unit->auto_scout);
}

/* lets the task of the unit pick its job now; the surveyor searches in steps over several calls */
void AutoUnits_ActNow(UnitInfo* unit) {
    if (unit->hits <= 0 || unit->speed <= 0 || unit->GetUnitList() || unit->GetOrder() != ORDER_AWAIT ||
        unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER) {
        return;
    }

    uint8_t task_type;

    switch (AutoUnits_GetMoveKind(unit)) {
        case AUTO_MOVE_KIND_SCOUT:
            task_type = TaskType_TaskAutoScout;
            AutoScout_UpdateTask(unit);
            break;

        case AUTO_MOVE_KIND_SURVEYOR:
            task_type = TaskType_TaskAutoSurvey;

            if (!unit->GetTask()) {
                Ai_EnableAutoSurvey(unit);
            }

            break;

        case AUTO_MOVE_KIND_REPAIR:
            task_type = TaskType_TaskAutoRepair;
            AutoRepair_UpdateTask(unit);
            break;

        case AUTO_MOVE_KIND_SUPPLY:
            task_type = TaskType_TaskAutoSupply;
            AutoSupply_UpdateTask(unit);
            break;

        case AUTO_MOVE_KIND_BULLDOZER:
            task_type = TaskType_TaskAutoBulldozer;

            if (!unit->GetTask()) {
                Ai_EnableAutoBulldozer(unit);
            }

            break;

        default:
            return;
    }

    SmartPointer<Task> task(unit->GetTask());

    if (!task || task->GetType() != task_type) {
        return;
    }

    /* the search of the surveyor pauses after a few steps and goes on with the next call, until it ordered a move or
     * gave up; the other tasks decide in one call
     */
    const int32_t max_calls = (task_type == TaskType_TaskAutoSurvey) ? 2000 : 1;

    for (int32_t call = 0; call < max_calls; ++call) {
        if (unit->GetTask() != task.Get() || unit->GetOrder() != ORDER_AWAIT || !unit->IsReadyForOrders(task.Get())) {
            break;
        }

        task->Execute(*unit);
    }
}

}  // namespace

bool AutoUnits_IsAvoidDangerOn() { return Rules_GetValue("auto_units_avoid_danger", 1) != 0; }

bool AutoUnits_IsAbandonOn() { return Rules_GetValue("auto_units_abandon_action", 1) != 0; }

bool AutoUnits_AvoidsDanger(const UnitInfo* unit) {
    return UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER && AutoUnits_IsAvoidDangerOn() &&
           AutoUnits_IsAuto(unit);
}

uint8_t AutoUnits_GetPathCautionLevel(UnitInfo* unit) {
    /* a unit that stands in fire has to cross it to get out */
    return (AutoUnits_AvoidsDanger(unit) && !EnemyRange_IsThreatened(unit)) ? CAUTION_LEVEL_AVOID_ALL_DAMAGE
                                                                            : CAUTION_LEVEL_NONE;
}

uint8_t AutoUnits_GetCautionLevel(uint16_t team) {
    return (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER && !AutoUnits_IsAvoidDangerOn())
               ? CAUTION_LEVEL_NONE
               : CAUTION_LEVEL_AVOID_ALL_DAMAGE;
}

bool AutoUnits_IsSquareDangerous(UnitInfo* unit, Point square) {
    return AutoUnits_AvoidsDanger(unit) &&
           (EnemyRange_IsSquareThreatened(unit, square) || AutoHistory_IsSquareAvoided(unit, square));
}

bool AutoUnits_MovesAtEndOfTurn(const UnitInfo* unit) {
    if (Remote_IsNetworkGame || UnitsManager_TeamInfo[unit->team].team_type != TEAM_TYPE_PLAYER) {
        return false;
    }

    const char* const key = AutoMoveTime_GetSettingKey(AutoUnits_GetMoveKind(unit));

    return key && AutoMoveTime_IsEndOfTurn(ResourceManager_GetSettings()->GetNumericValue(key, 0));
}

bool AutoUnits_MayPickJob(const UnitInfo* unit) {
    return AutoUnits_EndTurnPassActive || !AutoUnits_MovesAtEndOfTurn(unit);
}

void AutoUnits_RunEndTurnPass(uint16_t team) {
    if (Remote_IsNetworkGame || UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_PLAYER) {
        return;
    }

    std::vector<SmartPointer<UnitInfo>> units;

    for (auto* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if ((*it).team == team && (*it).hits > 0 && AutoUnits_IsAuto(it->Get()) &&
                AutoUnits_MovesAtEndOfTurn(it->Get())) {
                units.emplace_back(it->Get());
            }
        }
    }

    AutoUnits_EndTurnPassActive = true;

    for (auto& unit : units) {
        AutoUnits_ActNow(unit.Get());
    }

    AutoUnits_EndTurnPassActive = false;
}

bool AutoUnits_ResumeMove(UnitInfo* unit) {
    AILOG_CAPTURE(unit->GetId());

    if (!AutoUnits_IsAuto(unit) || AutoUnits_MovesAtEndOfTurn(unit) || unit->hits == 0 || unit->speed <= 0 ||
        unit->path == nullptr || unit->GetUnitList() ||
        UnitsManager_TeamInfo[unit->team].team_type != TEAM_TYPE_PLAYER ||
        UnitsManager_TeamInfo[unit->team].finished_turn || !GameManager_IsActiveTurn(unit->team)) {
        return false;
    }

    if (unit->GetOrder() != ORDER_MOVE || unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER) {
        return false;
    }

    if (unit->path->GetEndX() == unit->grid_x && unit->path->GetEndY() == unit->grid_y) {
        return false;
    }

    /* a bulldozer, repair unit or supply truck picks its job again rather than going on with a move of an earlier turn:
     * a nearer job may have come up meanwhile (item 256); the job it drove to is still its own and is picked again when
     * it is still the nearest
     */
    if (unit->auto_bulldozer || unit->auto_supply || unit->auto_repair || unit->auto_upgrade) {
        AILOG(log, "Auto unit at [{},{}]: the move of an earlier turn is planned again.", unit->grid_x + 1,
              unit->grid_y + 1);

        ResourceManager_GetPathsManager().RemoveRequest(unit);
        unit->path = nullptr;

        UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);

        return false;
    }

    return UnitsManager_ResumePath(unit);
}

/* the own unit an auto repair unit or supply truck has claimed and where it stood then, nullptr for other units */
static UnitInfo* AutoUnits_GetMoveTarget(const UnitInfo* unit, Point* claimed_position) {
    if (unit->auto_repair || unit->auto_upgrade) {
        return AutoRepair_GetClaimedTarget(unit, claimed_position);
    }

    if (unit->auto_supply) {
        return AutoSupply_GetClaimedTarget(unit, claimed_position);
    }

    return nullptr;
}

bool AutoUnits_CheckMoveDanger(UnitInfo* unit) {
    AILOG_CAPTURE(unit->GetId());

    if (unit->GetOrder() != ORDER_MOVE || unit->hits <= 0) {
        return false;
    }

    /* a nearer unit took over the job the unit drives to (item 256): it stops and picks again */
    if (AutoUnits_LostClaims.contains(unit->GetId())) {
        const auto state = unit->GetOrderState();

        if (state == ORDER_STATE_EXECUTING_ORDER || state == ORDER_STATE_INIT || state == ORDER_STATE_MOVE_INIT ||
            state == ORDER_STATE_NEW_ORDER || state == ORDER_STATE_MOVE_GETTING_PATH) {
            AutoUnits_LostClaims.erase(unit->GetId());

            AILOG(log, "Auto unit at [{},{}]: the move is cancelled, a nearer unit took over its job.",
                  unit->grid_x + 1, unit->grid_y + 1);

            ResourceManager_GetPathsManager().RemoveRequest(unit);
            unit->path = nullptr;

            UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);

            return true;
        }
    }

    Point claimed_position;
    UnitInfo* const move_target = AutoUnits_GetMoveTarget(unit, &claimed_position);
    const bool avoids_danger = AutoUnits_AvoidsDanger(unit);

    if (!avoids_danger && !move_target) {
        return false;
    }

    const auto state = unit->GetOrderState();
    Point end;

    if (state == ORDER_STATE_EXECUTING_ORDER) {
        /* a move left from an earlier turn: its path waits for movement points */
        if (unit->path == nullptr) {
            return false;
        }

        end = Point(unit->path->GetEndX(), unit->path->GetEndY());

    } else if (state == ORDER_STATE_INIT || state == ORDER_STATE_MOVE_INIT || state == ORDER_STATE_NEW_ORDER ||
               state == ORDER_STATE_MOVE_GETTING_PATH) {
        /* a move that is about to start or waits for its path */
        end = Point(unit->move_to_grid_x, unit->move_to_grid_y);

    } else {
        return false;
    }

    if (end == Point(unit->grid_x, unit->grid_y)) {
        return false;
    }

    /* enemy fire, or an area of the attack history (item 165) */
    const bool in_fire = avoids_danger && EnemyRange_IsSquareThreatened(unit, end);
    const bool avoided = avoids_danger && !in_fire && AutoHistory_IsSquareAvoided(unit, end);

    /* the unit to repair, upgrade or supply moved away from the end of the move since it was chosen: the task plans a
     * new move to where it is now before the unit sets out or goes on (item 208); a move that does not end next to
     * the claimed unit (a refill at a complex) is left alone
     */
    const bool target_moved = !in_fire && !avoided && move_target && move_target->hits > 0 &&
                              Point(move_target->grid_x, move_target->grid_y) != claimed_position &&
                              std::abs(end.x - claimed_position.x) <= 2 && std::abs(end.y - claimed_position.y) <= 2 &&
                              !Task_IsAdjacent(move_target, end.x, end.y);

    if (!in_fire && !avoided && !target_moved) {
        return false;
    }

    AILOG(log, "Auto unit at [{},{}]: the move to [{},{}] is cancelled, {}.", unit->grid_x + 1, unit->grid_y + 1,
          end.x + 1, end.y + 1,
          in_fire   ? "enemy fire reaches it"
          : avoided ? "an area of the attack history reaches it"
                    : "the unit it drives to has moved");

    ResourceManager_GetPathsManager().RemoveRequest(unit);
    unit->path = nullptr;

    UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);

    /* the task picks again, the claim on the job of the move is dropped */
    if (unit->auto_survey) {
        SurveyCoordination_Release(unit);
    }

    if (unit->auto_bulldozer) {
        AutoBulldozer_Release(unit);
    }

    if (unit->auto_repair || unit->auto_upgrade) {
        AutoRepair_Release(unit);
    }

    if (unit->auto_supply) {
        AutoSupply_Release(unit);
    }

    if (unit->auto_scout) {
        AutoScout_Release(unit);
    }

    return true;
}

int32_t AutoUnits_GetStepDistance(Point a, Point b) {
    const int32_t dx = std::abs(a.x - b.x);
    const int32_t dy = std::abs(a.y - b.y);

    return std::max(dx, dy) + std::min(dx, dy) / 2;
}

/* the margin is a quarter of the owner's way, at least 2 squares: no job changes hands for a step or two */
static_assert(AutoUnits_IsClearlyNearer(4, 49));
static_assert(!AutoUnits_IsClearlyNearer(3, 5));
static_assert(AutoUnits_IsClearlyNearer(2, 5));
static_assert(!AutoUnits_IsClearlyNearer(30, 40));
static_assert(AutoUnits_IsClearlyNearer(29, 40));

bool AutoUnits_MayTakeOver(const UnitInfo* unit, const UnitInfo* owner, Point target) {
    if (!owner || owner == unit) {
        return true;
    }

    /* the owner is at work on the job (clearing, transferring, repairing) or stands at it already */
    if (owner->GetOrder() != ORDER_AWAIT && owner->GetOrder() != ORDER_MOVE) {
        return false;
    }

    const int32_t owner_distance = AutoUnits_GetStepDistance(Point(owner->grid_x, owner->grid_y), target);

    if (owner_distance <= 1) {
        return false;
    }

    return AutoUnits_IsClearlyNearer(AutoUnits_GetStepDistance(Point(unit->grid_x, unit->grid_y), target),
                                     owner_distance);
}

void AutoUnits_ClaimTakenOver(UnitInfo* owner) {
    if (!owner) {
        return;
    }

    AutoUnits_LostClaims.insert(owner->GetId());

    AILOG(log, "Auto unit at [{},{}]: a nearer unit takes over its job.", owner->grid_x + 1, owner->grid_y + 1);

    /* on its way: it stops at the next square, then its task picks again */
    if (owner->GetOrder() == ORDER_MOVE &&
        (owner->GetOrderState() == ORDER_STATE_IN_PROGRESS || owner->GetOrderState() == ORDER_STATE_IN_TRANSITION)) {
        owner->StopMovement();
    }
}

bool AutoUnits_TakeLostClaim(const UnitInfo* unit) { return AutoUnits_LostClaims.erase(unit->GetId()) != 0; }

void AutoUnits_ClearLostClaims() { AutoUnits_LostClaims.clear(); }

bool AutoUnits_HasLostClaim(uint16_t unit_id) { return AutoUnits_LostClaims.contains(unit_id); }

void AutoUnits_DescribeTaskState(UnitInfo* unit, const AutoUnits_TaskState& state, std::vector<std::string>& lines) {
    if (state.target) {
        lines.push_back(std::format("job: {} {} at [{},{}], standing square [{},{}]",
                                    ResourceManager_ResourceIdList[state.target->GetUnitType()], state.target->GetId(),
                                    state.target->grid_x + 1, state.target->grid_y + 1, state.stand_square.x + 1,
                                    state.stand_square.y + 1));

    } else {
        lines.push_back("job: none");
    }

    if (!GameManager_IsActiveTurn(unit->team)) {
        lines.push_back("waits: not its team's turn");
    }

    if (!AutoUnits_MayPickJob(unit)) {
        lines.push_back("waits: moves at the end of the turn (auto move time End of turn)");
    }

    if (state.idle_turn == GameManager_TurnCounter) {
        const uint64_t now = TickTimer_GetGameTime();

        lines.push_back(state.idle_tick > now
                            ? std::format("idle: found nothing, looks again in {} ms", state.idle_tick - now)
                            : std::string("idle: found nothing this turn, looks again when ready"));
    }

    if (unit->speed == 0) {
        lines.push_back("waits: no movement points left");
    }

    if (unit->GetOrder() != ORDER_AWAIT || unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER) {
        lines.push_back(std::format("busy: order {} state {}", OrderLog_GetOrderName(unit->GetOrder()),
                                    OrderLog_GetStateName(unit->GetOrderState())));
    }

    if (state.last_move_turn == GameManager_TurnCounter) {
        lines.push_back(std::format("last move this turn: [{},{}] to [{},{}]", state.last_move_from.x + 1,
                                    state.last_move_from.y + 1, state.last_move_to.x + 1, state.last_move_to.y + 1));
    }

    if (state.unreachable && !state.unreachable->empty()) {
        std::string ids;

        for (const uint16_t id : *state.unreachable) {
            ids += (ids.empty() ? "" : " ") + std::to_string(id);
        }

        lines.push_back("passed over this turn (out of reach or in fire): " + ids);
    }

    const std::string claim = AutoUnits_DescribeClaim(unit->GetId());

    if (!claim.empty()) {
        lines.push_back("claim: " + claim);
    }

    if (AutoUnits_AvoidsDanger(unit)) {
        lines.push_back(std::format("avoids danger, caution level {}", AutoUnits_GetCautionLevel(unit->team)));
    }
}

AutoJobState AutoUnits_GetJobState(UnitInfo* unit, Point square, bool unreachable, const UnitInfo* claimer) {
    if (unreachable) {
        return AUTO_JOB_UNREACHABLE;
    }

    if (!AutoUnits_InArea(unit, square.x, square.y)) {
        return AUTO_JOB_OUTSIDE_AREA;
    }

    if (claimer && !AutoUnits_MayTakeOver(unit, claimer, square)) {
        return AUTO_JOB_CLAIMED;
    }

    return AutoUnits_IsSquareDangerous(unit, square) ? AUTO_JOB_DANGEROUS : AUTO_JOB_FREE;
}

std::string AutoUnits_DescribeJob(UnitInfo* unit, const UnitInfo* job, Point square, bool fits, const char* why_not,
                                  bool unreachable, const UnitInfo* claimer) {
    if (!fits) {
        return why_not;
    }

    switch (AutoUnits_GetJobState(unit, square, unreachable, claimer)) {
        case AUTO_JOB_UNREACHABLE:
            return "passed over this turn (out of reach or in fire)";

        case AUTO_JOB_OUTSIDE_AREA:
            return "outside its work area";

        case AUTO_JOB_CLAIMED:
            return std::format("claimed by {} {} at [{},{}] (not clearly nearer, or it is at work)",
                               ResourceManager_ResourceIdList[claimer->GetUnitType()], claimer->GetId(),
                               claimer->grid_x + 1, claimer->grid_y + 1);

        case AUTO_JOB_DANGEROUS:
            return EnemyRange_IsSquareThreatened(unit, square) ? "enemy fire reaches it"
                                                               : "in an attack-history area ([DANGER] tells more)";

        default:
            break;
    }

    return claimer ? std::format("can be taken over from {} (clearly nearer)", claimer->GetId())
                   : std::string("can be taken");
}

std::vector<AutoClaimInfo> AutoUnits_ListClaims() {
    std::vector<AutoClaimInfo> claims;

    AutoBulldozer_ListClaims(claims);
    AutoSupply_ListClaims(claims);
    AutoRepair_ListClaims(claims);
    AutoScout_ListClaims(claims);
    SurveyCoordination_ListClaims(claims);

    return claims;
}

std::string AutoUnits_DescribeClaim(uint16_t unit_id) {
    std::string text;

    for (const AutoClaimInfo& claim : AutoUnits_ListClaims()) {
        if (claim.unit_id != unit_id) {
            continue;
        }

        if (!text.empty()) {
            text += "; ";
        }

        if (claim.is_lane) {
            text += std::format("{} lane [{},{}]-[{},{}]", claim.kind, claim.lane_start.x + 1, claim.lane_start.y + 1,
                                claim.square.x + 1, claim.square.y + 1);

        } else if (claim.radius > 0) {
            text += std::format("{} area [{},{}] radius {}", claim.kind, claim.square.x + 1, claim.square.y + 1,
                                claim.radius);

        } else if (claim.target_id) {
            text += std::format("{} unit {} at [{},{}]", claim.kind, claim.target_id, claim.square.x + 1,
                                claim.square.y + 1);

        } else {
            text += std::format("{} [{},{}]", claim.kind, claim.square.x + 1, claim.square.y + 1);
        }
    }

    if (AutoUnits_HasLostClaim(unit_id)) {
        text += text.empty() ? "lost to a nearer unit" : "; lost to a nearer unit";
    }

    return text;
}

bool AutoUnits_AbandonJobInDanger(UnitInfo* unit) {
    /* The only job that stays in progress over several steps and turns is the clearing of debris: repairing, upgrading,
     * reloading and transferring finish within the order that does them, and the unit waits for orders again at once.
     * The clearing is ORDER_CLEAR from its start (ORDER_STATE_INIT, about to begin) to its end.
     */
    if (unit->GetUnitType() != BULLDOZR || !unit->auto_bulldozer || unit->GetOrder() != ORDER_CLEAR ||
        unit->GetOrderState() == ORDER_STATE_INIT || unit->hits <= 0 || !AutoUnits_IsAbandonOn() ||
        !AutoUnits_AvoidsDanger(unit) || !EnemyRange_IsThreatened(unit)) {
        return false;
    }

    AILOG(log, "Auto bulldozer at [{},{}] abandons clearing debris, enemy fire.", unit->grid_x + 1, unit->grid_y + 1);

    /* the claim is released and the debris marked unreachable for this turn before the order ends the clearing */
    AutoBulldozer_Abandon(unit);

    /* the Stop button of the clearing (UnitsManager_Popup_OnClick_StopRemove, GameManager_SelectBuildSite): the
     * cancelled build removes the cones and the tape, the unit waits for orders
     */
    UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_BUILD, ORDER_STATE_BUILD_CANCEL,
                             {.move_to = Point(unit->grid_x, unit->grid_y)});

    return true;
}

bool AutoUnits_LeaveDanger(UnitInfo* unit) {
    if (!AutoUnits_AvoidsDanger(unit) || unit->speed <= 0 || unit->hits <= 0 || !EnemyRange_IsThreatened(unit)) {
        return false;
    }

    const Point position(unit->grid_x, unit->grid_y);
    const auto known = AutoUnits_Escapes.find(unit->GetId());

    if (known != AutoUnits_Escapes.end() && known->second.turn == GameManager_TurnCounter &&
        known->second.from == position) {
        return false;
    }

    if (AutoUnits_Escapes.size() > 64) {
        AutoUnits_Escapes.clear();
    }

    AutoUnits_Escapes[unit->GetId()] = {GameManager_TurnCounter, position};

    /* the unit stands in fire, a map that keeps the squares in fire out of reach would have no way out: the way is
     * found without caution, the nearest square it reaches that is out of fire is the goal
     */
    TransporterMap map(unit, 2, CAUTION_LEVEL_NONE);
    bool found = false;
    Point best;
    int32_t best_distance{0};

    for (int32_t x = std::max(0, position.x - AutoUnits_MaxEscapeDistance);
         x <= std::min<int32_t>(ResourceManager_MapSize.x - 1, position.x + AutoUnits_MaxEscapeDistance); ++x) {
        for (int32_t y = std::max(0, position.y - AutoUnits_MaxEscapeDistance);
             y <= std::min<int32_t>(ResourceManager_MapSize.y - 1, position.y + AutoUnits_MaxEscapeDistance); ++y) {
            const Point square(x, y);
            const int32_t distance = Access_GetSquaredDistance(unit, square);

            if (distance == 0 || (found && distance >= best_distance) ||
                !Access_IsAccessible(unit->GetUnitType(), unit->team, x, y, AccessModifier_SameClassBlocks)) {
                continue;
            }

            if (map.Search(square) && !EnemyRange_IsSquareThreatened(unit, square)) {
                found = true;
                best = square;
                best_distance = distance;
            }
        }
    }

    if (!found) {
        AILOG(log, "Auto unit at [{},{}] is in enemy fire and has no safe square in reach.", position.x + 1,
              position.y + 1);

        return false;
    }

    AILOG(log, "Auto unit at [{},{}] leaves enemy fire for [{},{}].", position.x + 1, position.y + 1, best.x + 1,
          best.y + 1);

    UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_MOVE, ORDER_STATE_INIT, {.move_to = best});

    return true;
}

/* a building of a complex of the unit's team that can give it material: what the buildings hold counts, the material
 * of the Complex has the use and yield of the turn in it already
 */
static bool AutoUnits_IsRefillBuilding(UnitInfo* building, const UnitInfo* unit) {
    const Complex* const complex = building->GetComplex();

    return complex && building->team == unit->team && building->hits > 0 && building->GetOrder() != ORDER_CLEAR &&
           !building->IsDisabled() &&
           ResourceManager_GetUnit(building->GetUnitType()).GetCargoType() == Unit::CargoType::CARGO_TYPE_RAW &&
           building->GetRaw() > 0;
}

int32_t AutoUnits_GetRefillDistance(UnitInfo* unit) {
    int32_t best = -1;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if (AutoUnits_IsRefillBuilding(it->Get(), unit)) {
            const int32_t distance = Access_GetApproximateDistance(it->Get(), unit);

            if (best < 0 || distance < best) {
                best = distance;
            }
        }
    }

    return best;
}

bool AutoUnits_RefillFromComplex(UnitInfo* unit, int32_t& blocked_turn, ResourceID access_type, const char* label,
                                 const std::function<bool(Point)>& order_move) {
    if (blocked_turn == GameManager_TurnCounter) {
        return false;
    }

    struct Candidate {
        Complex* complex;
        int32_t distance;
        int32_t material;
    };

    std::vector<Candidate> candidates;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        UnitInfo* const building = it->Get();
        Complex* const complex = building->GetComplex();

        if (!AutoUnits_IsRefillBuilding(building, unit)) {
            continue;
        }

        bool known = false;

        for (const auto& candidate : candidates) {
            if (candidate.complex == complex) {
                known = true;
                break;
            }
        }

        if (!known) {
            candidates.push_back({complex, Access_GetApproximateDistance(building, unit), building->GetRaw()});
        }
    }

    std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
        return a.distance != b.distance ? a.distance < b.distance : a.complex < b.complex;
    });

    std::unique_ptr<TransporterMap> map;

    for (const auto& candidate : candidates) {
        const int32_t free_space = unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE) - unit->storage;
        const int32_t amount = std::min(free_space, candidate.material);

        if (amount <= 0) {
            continue;
        }

        /* standing next to a building of the complex already: take the material, no free square needed */
        UnitInfo* storage = nullptr;

        for (auto building = UnitsManager_StationaryUnits.Begin(), building_end = UnitsManager_StationaryUnits.End();
             building != building_end; ++building) {
            if ((*building).GetComplex() == candidate.complex && (*building).hits > 0 &&
                Task_IsAdjacent(building->Get(), unit)) {
                /* a building without material of its own passes on that of the complex */
                storage = GameManager_GetTransferPartner(unit, building->Get());
                break;
            }
        }

        if (storage) {
            AILOG(log, "{}: take {} material from the complex.", label, amount);

            unit->transfer_cargo = -amount;

            UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_TRANSFER, ORDER_STATE_INIT,
                                     {.parent = storage});

            return true;
        }

        bool found = false;
        Point best;
        UnitInfo* best_building = nullptr;
        int32_t best_distance{0};

        for (auto building = UnitsManager_StationaryUnits.Begin(), building_end = UnitsManager_StationaryUnits.End();
             building != building_end; ++building) {
            if ((*building).GetComplex() != candidate.complex || (*building).hits <= 0) {
                continue;
            }

            const int32_t size = ((*building).flags & BUILDING) ? 2 : 1;

            /* the squares around the building, the ones next to its corners too */
            for (int32_t x = (*building).grid_x - 1; x <= (*building).grid_x + size; ++x) {
                for (int32_t y = (*building).grid_y - 1; y <= (*building).grid_y + size; ++y) {
                    if (x < 0 || y < 0 || x >= ResourceManager_MapSize.x || y >= ResourceManager_MapSize.y ||
                        (x >= (*building).grid_x && x < (*building).grid_x + size && y >= (*building).grid_y &&
                         y < (*building).grid_y + size)) {
                        continue;
                    }

                    const Point square(x, y);
                    const int32_t distance = Access_GetSquaredDistance(unit, square);

                    if ((found && distance >= best_distance) ||
                        !Access_IsAccessible(access_type, unit->team, x, y, AccessModifier_SameClassBlocks)) {
                        continue;
                    }

                    if (!map) {
                        map = std::make_unique<TransporterMap>(unit, 2, AutoUnits_GetCautionLevel(unit->team));
                    }

                    if (map->Search(square)) {
                        found = true;
                        best = square;
                        best_building = building->Get();
                        best_distance = distance;
                    }
                }
            }
        }

        if (found) {
            if (Task_IsAdjacent(best_building, unit)) {
                storage = GameManager_GetTransferPartner(unit, best_building);
            }

            if (storage) {
                AILOG(log, "{}: take {} material from the complex.", label, amount);

                unit->transfer_cargo = -amount;

                UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_TRANSFER, ORDER_STATE_INIT,
                                         {.parent = storage});

                return true;
            }

            if (unit->speed > 0 && AutoUnits_IsSquareDangerous(unit, best)) {
                AILOG(log, "{}: the complex at [{},{}] is skipped, enemy fire reaches it.", label,
                      best_building->grid_x + 1, best_building->grid_y + 1);

            } else if (unit->speed > 0 && order_move(best)) {
                AILOG(log, "{}: drive to the complex for material.", label);

                return true;

            } else if (unit->speed > 0) {
                AILOG(log, "{}: the way to the complex at [{},{}] is blocked.", label, best_building->grid_x + 1,
                      best_building->grid_y + 1);
            }
        }
    }

    if (unit->speed > 0) {
        /* no complex with material that it can reach: wait, and look again next turn */
        blocked_turn = GameManager_TurnCounter;
    }

    return false;
}

/* ---- item 54: work areas of auto units ---- */

bool AutoUnits_HasArea(const UnitInfo* unit) { return unit->area_set; }

bool AutoUnits_InArea(const UnitInfo* unit, int32_t grid_x, int32_t grid_y) {
    return !unit->area_set ||
           (grid_x >= unit->area_x0 && grid_x <= unit->area_x1 && grid_y >= unit->area_y0 &&
            grid_y <= unit->area_y1);
}

/* the corner a corner picking started on; a single auto unit of the player picks at a time */
static Point AutoUnits_AreaCorner;
static bool AutoUnits_AreaCornerSet{false};
/* the setter of the Auto mode whose button started the picking (item 164: the finished area switches it on) */
static void (*AutoUnits_AreaEnableAuto)(UnitInfo* unit, bool on){nullptr};

Point AutoUnits_GetAreaCorner() { return AutoUnits_AreaCorner; }

bool AutoUnits_AreaCornerPicked() { return AutoUnits_AreaCornerSet; }

void AutoUnits_AreaModeToggle(UnitInfo* unit, void (*enable_auto)(UnitInfo* unit, bool on)) {
    AutoUnits_AreaCornerSet = false;
    AutoUnits_AreaEnableAuto = enable_auto;

    if (unit->area_mode) {
        /* picked corners are dropped, the work area of the unit is removed */
        unit->area_mode = false;
        unit->area_set = false;

        MessageManager_DrawMessage(_(ddb3), MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);

    } else {
        unit->area_mode = true;

        MessageManager_DrawMessage(_(ddb2), MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);
    }

    GameManager_UpdateInfoDisplay(unit);
    GameManager_UpdateDrawBounds();
}

void AutoUnits_AreaClick(UnitInfo* unit, int32_t grid_x, int32_t grid_y) {
    if (!AutoUnits_AreaCornerSet) {
        AutoUnits_AreaCorner = Point(grid_x, grid_y);
        AutoUnits_AreaCornerSet = true;

        return;
    }

    /* the second corner finishes the picking; the rectangle of the two corners is the work area */
    AutoUnits_SetArea(unit, AutoUnits_AreaCorner.x, AutoUnits_AreaCorner.y, grid_x, grid_y);
    AutoUnits_AreaCornerSet = false;

    /* a unit off Auto goes on Auto with its new area at once; the area counts as picked while off Auto, so it stays */
    if (!AutoUnits_IsAuto(unit) && AutoUnits_AreaEnableAuto) {
        AutoUnits_AreaEnableAuto(unit, true);
    }

    AutoUnits_AreaEnableAuto = nullptr;

    GameManager_UpdateInfoDisplay(unit);
    GameManager_UpdateDrawBounds();
}

void AutoUnits_SetArea(UnitInfo* unit, int32_t grid_x0, int32_t grid_y0, int32_t grid_x1, int32_t grid_y1) {
    unit->area_x0 = static_cast<int16_t>(std::min(grid_x0, grid_x1));
    unit->area_y0 = static_cast<int16_t>(std::min(grid_y0, grid_y1));
    unit->area_x1 = static_cast<int16_t>(std::max(grid_x0, grid_x1));
    unit->area_y1 = static_cast<int16_t>(std::max(grid_y0, grid_y1));
    unit->area_set = true;
    unit->area_mode = false;
    unit->area_used = AutoUnits_IsAuto(unit);
}

void AutoUnits_AutoSwitched(UnitInfo* unit, bool was_auto) {
    if (was_auto || !AutoUnits_IsAuto(unit)) {
        return;
    }

    /* the area belonged to the unit's earlier Auto work: a new Auto start is global unless a new area was picked */
    if (unit->area_set && unit->area_used) {
        unit->area_set = false;
        GameManager_UpdateDrawBounds();
    }

    unit->area_used = unit->area_set;
}

std::string AutoUnits_AreaSaveState() {
    json data = json::object();
    json areas = json::array();

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        UnitInfo* const unit = it->Get();

        if (unit->hits > 0 && unit->area_set) {
            areas.push_back({{"id", unit->GetId()},
                             {"x0", unit->area_x0},
                             {"y0", unit->area_y0},
                             {"x1", unit->area_x1},
                             {"y1", unit->area_y1},
                             {"used", unit->area_used}});
        }
    }

    data["areas"] = areas;

    return data.dump();
}

void AutoUnits_AreaClear() {
    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        UnitInfo* const unit = it->Get();

        unit->area_set = false;
        unit->area_mode = false;
    }
}

bool AutoUnits_AreaLoadState(const std::string& text) {
    AutoUnits_AreaClear();

    try {
        const json data = json::parse(text);

        if (!data.is_object()) {
            return false;
        }

        const json areas = data.value("areas", json::array());

        if (!areas.is_array()) {
            return false;
        }

        for (const auto& entry : areas) {
            if (!entry.is_object()) {
                continue;
            }

            const int32_t id = entry.value("id", -1);

            if (id < 0) {
                continue;
            }

            for (auto it = UnitsManager_MobileLandSeaUnits.Begin(),
                      it_end = UnitsManager_MobileLandSeaUnits.End();
                 it != it_end; ++it) {
                UnitInfo* const unit = it->Get();

                if (unit->GetId() == static_cast<uint16_t>(id) && unit->hits > 0) {
                    unit->area_x0 = entry.value("x0", 0);
                    unit->area_y0 = entry.value("y0", 0);
                    unit->area_x1 = entry.value("x1", 0);
                    unit->area_y1 = entry.value("y1", 0);
                    unit->area_set = true;
                    /* saves before the flag: the area counts as used, so a later Auto start is global */
                    unit->area_used = entry.value("used", true);

                    break;
                }
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("Work areas of auto units in the save file are damaged (%s).", e.what());

        return false;
    }

    return true;
}

bool AutoUnits_IsBuilderPlannedSquare(const UnitInfo* unit2, Point square) {
    if (!unit2) {
        return false;
    }

    if (ConstructorSeries_IsActive(unit2)) {
        const auto sites = ConstructorSeries_GetRemainingSites(unit2);

        if (BuilderSeries_Covers(sites, square.x, square.y)) {
            return true;
        }
    }

    if (unit2->path != nullptr &&
        (unit2->GetOrder() == ORDER_BUILD || unit2->GetOrder() == ORDER_AWAIT_TAPE_POSITIONING)) {
        if (unit2->path->IsInPath(square.x - unit2->grid_x, square.y - unit2->grid_y)) {
            return true;
        }
    }

    return false;
}
