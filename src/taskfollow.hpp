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

#ifndef TASKFOLLOW_HPP
#define TASKFOLLOW_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "point.hpp"
#include "task.hpp"

/* Follow another unit (item 42). A mobile unit of a human player can be told to follow one of the player's own mobile
 * units: it keeps the offset (in squares) it had to the followed unit when it was picked, at most 6 squares in either
 * direction, and moves back to the square followed unit + offset whenever it can. When that square is not free or
 * out of reach it stands on the nearest free square around it, up to two squares away, and tries again later.
 *
 * The state is in the unit itself (follow_target_id, follow_dx, follow_dy), the task only drives the moves. Following
 * ends when the followed unit is destroyed, captured or stored, when the follower is stored, starts to build or
 * clear, or gets any order of the player. Not in network games.
 *
 * Human units are moved with the move order of the unit like TaskAutoRepair does, TaskMove is for computer players.
 * A follower is not an auto unit (see AutoUnits_IsAuto): it escorts into enemy fire on purpose.
 */

/* follow_target_id of a unit that follows nobody */
constexpr uint16_t Follow_NoTarget{0xFFFF};

/* the largest offset (in squares, in either direction) a follower keeps */
constexpr int32_t Follow_MaxOffset{6};

class UnitInfo;

class TaskFollow : public Task {
    SmartPointer<UnitInfo> unit;

    /* the last move the unit was ordered to, a move that ends where it began has failed; the square of the followed
     * unit it was planned for
     */
    Point last_move_from;
    Point last_move_to;
    Point last_move_leader;
    int32_t last_move_turn;
    /* squares that could not be reached, valid for the turn they were found in */
    std::vector<Point> unreachable;
    int32_t unreachable_turn;
    Point unreachable_leader;
    /* nothing to do: look again when this much time has passed or the turn is another */
    int32_t idle_turn;
    uint64_t idle_tick;
    /* the square of the followed unit when it went idle: another square ends the delay */
    Point idle_leader;

    bool IsUnreachable(Point square);
    void SetIdle();

    /* orders the move, false if the unit already tried this move from this square this turn with the followed unit
     * on \p leader */
    bool OrderMove(Point destination, Point leader);

public:
    explicit TaskFollow(UnitInfo* unit);
    ~TaskFollow() override;

    std::string WriteStatusLog() const;
    uint8_t GetType() const;
    void Init();
    bool Execute(UnitInfo& unit);
    void RemoveSelf();
    void RemoveUnit(UnitInfo& unit);
};

/* the Follow button is on: preference "follow_button", not in network games */
[[nodiscard]] bool Follow_IsOn();

/* the line to the followed unit is drawn: preference "follow_line", not in network games */
[[nodiscard]] bool Follow_IsLineOn();

/* the popup of the unit gets a Follow button: a mobile unit of a human player that is not busy or stored */
[[nodiscard]] bool Follow_IsButtonAvailable(const UnitInfo* unit);

/* the unit the unit follows, nullptr if it follows nobody or the followed unit is gone */
[[nodiscard]] UnitInfo* Follow_GetTarget(const UnitInfo* unit);

/* an own mobile unit that is alive, not stored and not the follower (the chain of followers is checked apart, see
 * Follow_WouldLoop)
 */
[[nodiscard]] bool Follow_IsValidTarget(const UnitInfo* follower, const UnitInfo* target);

/* \p target follows \p follower, directly or over a chain of followers */
[[nodiscard]] bool Follow_WouldLoop(const UnitInfo* follower, const UnitInfo* target);

/* the Follow button of the popup: ends following, or starts picking the unit to follow (or ends the picking) */
void Follow_PopupClick(UnitInfo* unit);

/* \p follower starts to follow \p target as a click on the target while picking does (the offset is the one they have
 * now), without the picking; autoplay uses it for its human team. False, and nothing changes, when the follower has no
 * Follow button now, the target is not valid or the target follows the follower.
 */
bool Follow_StartFollowing(UnitInfo* follower, UnitInfo* target);

/* the cursor over the map square while the player picks the unit to follow */
[[nodiscard]] uint8_t Follow_GetPickCursor(UnitInfo* follower, int32_t grid_x, int32_t grid_y);

/* a left click on the map square while picking: starts following a valid unit there, any other click cancels */
void Follow_PickClick(UnitInfo* follower, int32_t grid_x, int32_t grid_y);

/* the picking ends without a choice: Escape, a right click, another unit was selected */
void Follow_CancelPick(UnitInfo* unit, bool show_message);

/* Following is over: the unit gives up its target and its task. \p reason (a text for "<unit> stops following: ...")
 * is shown to the player when the unit is the player's; nullptr for the player's own orders and no message for
 * those. Units that follow nobody are left alone.
 */
void Follow_Stop(UnitInfo* unit, const char* reason = nullptr);

/* makes sure the unit has its task while it follows, and none otherwise */
void Follow_UpdateTask(UnitInfo* unit);

/* new game or load: no unit follows */
void Follow_Clear();

/* the followers as a JSON array of {unit, target, dx, dy} for save files */
[[nodiscard]] std::string Follow_SaveState();
bool Follow_LoadState(const std::string& text);

#endif /* TASKFOLLOW_HPP */
