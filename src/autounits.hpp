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

#ifndef AUTOUNITS_HPP
#define AUTOUNITS_HPP

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "autoreason.hpp"
#include "point.hpp"
#include "resourcetable.hpp"
#include "unitinfo.hpp"

class UnitInfo;
class TransporterMap;

/* What the auto units of human players (auto survey, auto bulldozers, later auto follow, repair and supply) have in
 * common: they keep out of the fire of known enemies when the preference "auto_units_avoid_danger" is on.
 */

/* the unit is on auto survey or auto bulldozer; new kinds of auto units are added here */
[[nodiscard]] inline bool AutoUnits_IsAuto(const UnitInfo* unit) {
    /* asked for every resting unit in every tick: one test of all marks instead of up to six jumps */
    return (unit->auto_survey | unit->auto_bulldozer | unit->auto_repair | unit->auto_upgrade | unit->auto_supply |
            unit->auto_scout) != 0;
}

/* the preference "auto_units_avoid_danger" is on */
[[nodiscard]] bool AutoUnits_IsAvoidDangerOn();

/* the preference "auto_units_abandon_action" is on */
[[nodiscard]] bool AutoUnits_IsAbandonOn();

/* the unit belongs to a human team, avoidance is on and the unit is an auto unit: its moves avoid enemy fire */
[[nodiscard]] bool AutoUnits_AvoidsDanger(const UnitInfo* unit);

/* the caution level of the path of a move of the unit: all damage is avoided by auto units of human teams that do not
 * stand in enemy fire, no other path avoids anything
 */
[[nodiscard]] uint8_t AutoUnits_GetPathCautionLevel(UnitInfo* unit);

/* the caution level the auto units of \p team use to look for targets they can reach: all damage is avoided, except
 * for human teams with the preference off, where nothing is
 */
[[nodiscard]] uint8_t AutoUnits_GetCautionLevel(uint16_t team);

/* the unit avoids danger and a known enemy can fire at it if it stood on \p square (item 58), or the square lies in an
 * area of the attack history of its team that applies to it (item 165): auto units do not drive to such a square, and
 * not to a job at one
 */
[[nodiscard]] bool AutoUnits_IsSquareDangerous(UnitInfo* unit, Point square);

/* An auto unit that avoids danger and has a move that has not started yet or is left from an earlier turn (move order
 * with a path that waits for movement points, a move being started or waiting for its path) re-checks the end of the
 * move: when a known enemy can fire at it, or it lies in an area of the attack history, the move is cancelled, the unit
 * waits for orders and its claim on the job is released, so its task picks again. True if a move was cancelled.
 */
bool AutoUnits_CheckMoveDanger(UnitInfo* unit);

/* An auto unit of a human player whose move ran out of movement points in an earlier turn goes on with it as soon as
 * it has movement points again in its team's turn, as the Move Units button would move it (a human unit's path that
 * ran out waits for the player otherwise). True if the move was continued.
 */
bool AutoUnits_ResumeMove(UnitInfo* unit);

/* The unit is an auto unit of a human player (not in network games) whose kind has the preference "End of turn"
 * (auto_move_time_scouts, _surveyors, _repair, _supply, _bulldozers, item 78): it picks no job and orders no move
 * during the turn, and does not continue a move of an earlier turn at the start of the turn. Its moves are ordered by
 * AutoUnits_RunEndTurnPass when the player ends the turn.
 */
[[nodiscard]] bool AutoUnits_MovesAtEndOfTurn(const UnitInfo* unit);

/* The task of an auto unit may pick a job (and so order a move) now: the unit moves at the start of the turn, or the
 * end of turn pass is running. Leaving enemy fire does not ask, it acts at once.
 */
[[nodiscard]] bool AutoUnits_MayPickJob(const UnitInfo* unit);

/* The player of \p team ends the turn: every auto unit of the team with "End of turn" that waits for orders and has
 * movement points left lets its task pick its job and order its move now, synchronously, so that the end of the turn
 * waits for the moves (Access_AreTaskEventsPending). A move left from an earlier turn is continued by the end of the
 * turn like the moves of other units. Called by GameManager_RefreshOrders before the team is marked as finished.
 */
void AutoUnits_RunEndTurnPass(uint16_t team);

/* A unit that avoids danger and stands where a known enemy can fire at it moves to the nearest square it can reach
 * that is out of fire. True if a move was ordered; false if the unit is safe, cannot move, no safe square is in
 * reach, or the same move was tried from this square in this turn already.
 */
bool AutoUnits_LeaveDanger(UnitInfo* unit);

/* An auto unit that is in the middle of a job of several steps or turns (an auto bulldozer clearing debris) and stands
 * where a known enemy can fire at it gives the job up when the preferences "auto_units_avoid_danger" and
 * "auto_units_abandon_action" are both on: the job is stopped as the Stop button of the player stops it, its claim is
 * released and it is marked unreachable for this turn, then AutoUnits_LeaveDanger moves the unit out of fire once it
 * waits for orders again. Cheap, the threat of a unit is cached. True if a job was abandoned.
 */
bool AutoUnits_AbandonJobInDanger(UnitInfo* unit);

/* An auto unit with empty cargo takes raw material from the nearest complex of its team that has some and is in
 * reach, as the player's fill button does: the unit drives there or transfers right away. The complex search of
 * \p blocked_turn is skipped for the turn it was set in, so an unreachable supply is looked for again next turn.
 * \p access_type is the unit class the reachable squares are searched for, \p label names the unit in the ai log.
 * \p order_move orders the drive and returns false for a move that led nowhere before (item 314: without that check a
 * unit whose way was blocked got the same drive again and again and the turn never ended).
 * True if a transfer or a drive to a complex was ordered.
 */
bool AutoUnits_RefillFromComplex(UnitInfo* unit, int32_t& blocked_turn, ResourceID access_type, const char* label,
                                 const std::function<bool(Point)>& order_move);

/* The approximate distance (Access_GetApproximateDistance) from \p unit to the nearest building of a complex of its team
 * that has material to give, as AutoUnits_RefillFromComplex looks for them; -1 if there is none (item 284 follow-up:
 * auto repair units top up before driving past jobs their cargo cannot pay).
 */
[[nodiscard]] int32_t AutoUnits_GetRefillDistance(UnitInfo* unit);

/* ---- item 54: work areas of auto units ---- */

/* the auto work of the unit is restricted to a rectangle */
[[nodiscard]] bool AutoUnits_HasArea(const UnitInfo* unit);

/* square is inside the area of the unit; true when it has no area, the auto work then happens anywhere */
[[nodiscard]] bool AutoUnits_InArea(const UnitInfo* unit, int32_t grid_x, int32_t grid_y);

/* The Area button of an Auto sub-menu (item 173): with the unit already picking corners it drops out of it and removes
 * the area, otherwise the unit starts picking. Shows the hint message of the first corner. \p enable_auto is the setter
 * of the Auto mode of the button that was pressed: the second corner switches that Auto mode on if it is off. */
void AutoUnits_AreaModeToggle(UnitInfo* unit, void (*enable_auto)(UnitInfo* unit, bool on));

/* a map click of the unit that is picking corners: the first click stores the corner, the second one sets the area
 * and leaves the picking mode */
void AutoUnits_AreaClick(UnitInfo* unit, int32_t grid_x, int32_t grid_y);

/* sets the work area of the unit to the rectangle of the two corner squares, as the second click of the picking does
 * (autoplay uses it for its human team without clicks) */
/* called by the Auto buttons right after a unit's auto flag changed: when the unit goes on Auto again after it had been
 * on Auto with its work area, the old area is forgotten and the unit works anywhere; an area picked while the unit was
 * off Auto is kept */
void AutoUnits_AutoSwitched(UnitInfo* unit, bool was_auto);

void AutoUnits_SetArea(UnitInfo* unit, int32_t grid_x0, int32_t grid_y0, int32_t grid_x1, int32_t grid_y1);

/* the square a picking started on, valid after AutoUnits_AreaClick stored it; used for the preview drawing */
[[nodiscard]] Point AutoUnits_GetAreaCorner();

/* a picking started and the first corner is stored */
[[nodiscard]] bool AutoUnits_AreaCornerPicked();

/* the work areas of the auto units go into the save file extension "auto_areas" */
std::string AutoUnits_AreaSaveState();

bool AutoUnits_AreaLoadState(const std::string& text);

/* no unit of the game has a work area (missing extension, a new game, an AI team takes over) */
void AutoUnits_AreaClear();

/* True if \p square lies on the next planned build square(s) of \p unit2 (a constructor's series sites or an
 * engineer's line/square build path): auto repair and auto supply avoid standing on it when another adjacent square
 * is reachable (item 177).
 */
[[nodiscard]] bool AutoUnits_IsBuilderPlannedSquare(const UnitInfo* unit2, Point square);

/* A claim of an auto unit, for the debug commands [CLAIMS], [WHY] and [DUMP] (items 284, 285, 291). */
struct AutoClaimInfo {
    uint16_t unit_id{0};
    uint16_t team{0};
    /* "bulldozer", "supply", "repair", "scout" or "survey" */
    const char* kind{""};
    /* the debris, builder or unit the claim is on, 0 for scouts and surveyors */
    uint16_t target_id{0};
    /* the square of the target, the scout's area centre or the surveyor's destination (end of its lane) */
    Point square;
    /* a surveyor lane from lane_start to square */
    bool is_lane{false};
    Point lane_start;
    /* the radius of a scout's area */
    int32_t radius{0};
};

/* the claims of each kind as they are now, without dropping stale ones; AutoUnits_ListClaims gathers all of them */
void AutoBulldozer_ListClaims(std::vector<AutoClaimInfo>& claims);
void AutoSupply_ListClaims(std::vector<AutoClaimInfo>& claims);
void AutoRepair_ListClaims(std::vector<AutoClaimInfo>& claims);
void AutoScout_ListClaims(std::vector<AutoClaimInfo>& claims);
void SurveyCoordination_ListClaims(std::vector<AutoClaimInfo>& claims);
[[nodiscard]] std::vector<AutoClaimInfo> AutoUnits_ListClaims();
/* the claim of the unit as one line of text, empty if it has none */
[[nodiscard]] std::string AutoUnits_DescribeClaim(uint16_t unit_id);
/* Item 284, [WHY id]: the state of an auto unit's task as lines of text (target, idle wait, end of turn mover, moves
 * of this turn, unreachable jobs), and one line per job it may consider with the reason it is taken or passed over.
 */
struct AutoUnits_TaskState {
    const UnitInfo* target{nullptr};
    Point stand_square;
    int32_t idle_turn{-1};
    uint64_t idle_tick{0};
    Point last_move_from;
    Point last_move_to;
    int32_t last_move_turn{-1};
    const std::vector<uint16_t>* unreachable{nullptr};
};
void AutoUnits_DescribeTaskState(UnitInfo* unit, const AutoUnits_TaskState& state, std::vector<std::string>& lines);
/* what the unit makes of a job that suits it (item 341), checked in the order the tasks check it */
[[nodiscard]] AutoJobState AutoUnits_GetJobState(UnitInfo* unit, Point square, bool unreachable,
                                                 const UnitInfo* claimer);
/* "taken" or the reason a job at \p square for \p unit is passed over, checked in the order the tasks check them;
 * \p fits is false when the job does not suit the unit (no material needed, no room, ...) with \p why_not saying why
 */
[[nodiscard]] std::string AutoUnits_DescribeJob(UnitInfo* unit, const UnitInfo* job, Point square, bool fits,
                                                const char* why_not, bool unreachable, const UnitInfo* claimer);

/* a nearer unit took over the job of the unit and it has not looked again yet (item 256) */
[[nodiscard]] bool AutoUnits_HasLostClaim(uint16_t unit_id);

/* The distance of two squares in steps, diagonal steps count one and a half (item 256). */
[[nodiscard]] int32_t AutoUnits_GetStepDistance(Point a, Point b);

/* Claim switching of the auto bulldozers, repair units and supply trucks (item 256): \p unit may take the job at
 * \p target that \p owner has claimed, because \p owner is not at work on it yet and \p unit is clearly nearer to
 * it. The pure test is AutoUnits_IsClearlyNearer.
 */
[[nodiscard]] bool AutoUnits_MayTakeOver(const UnitInfo* unit, const UnitInfo* owner, Point target);

/* \p own_distance is so much shorter than \p owner_distance that the job changes hands (item 256) */
[[nodiscard]] constexpr bool AutoUnits_IsClearlyNearer(int32_t own_distance, int32_t owner_distance) {
    return own_distance + (owner_distance / 4 > 2 ? owner_distance / 4 : 2) < owner_distance;
}

/* \p owner lost its claim to a nearer unit (item 256): a move of it to the job stops, its task picks again */
void AutoUnits_ClaimTakenOver(UnitInfo* owner);

/* the claim of \p unit was taken over since it last looked; the mark is cleared */
bool AutoUnits_TakeLostClaim(const UnitInfo* unit);

/* forgets the marks of claims taken over (a load, a new game) */
void AutoUnits_ClearLostClaims();

#endif /* AUTOUNITS_HPP */
