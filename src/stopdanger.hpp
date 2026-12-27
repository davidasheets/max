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


#ifndef STOPDANGER_HPP
#define STOPDANGER_HPP

#include <cstdint>
#include <optional>
#include <string>

#include "point.hpp"

class AccessMap;
class UnitInfo;

/* Item 323: how much damage the known enemies can do to a unit where its move ends this turn, as a short text next to
 * the cursor (setting "stop_danger"). Units fire at a unit that moves where it stops, not on its way.
 *
 * Known are the enemies in sight with the shots they have left, and the turrets that the player remembers
 * (fogmemory.hpp) with all shots of a turn. What the player cannot know never changes the answer: hidden enemies, the
 * ammunition of an enemy, its orders and whether it sees the unit. So the number is the worst case.
 */

struct StopDangerInfo {
    /* the square on which the move ends this turn */
    Point stop;
    /* the move goes on in the next turn */
    bool is_on_way{false};
    /* the damage of all shots, 0 when no known enemy can fire at the unit there */
    int32_t damage{0};
};

/* the square on which a move of \p unit to \p square ends this turn, nothing when the unit does not get anywhere */
[[nodiscard]] std::optional<Point> StopDanger_FindStop(UnitInfo* unit, Point square);

/* the same for a land or sea unit on the way that a search over the costs of \p map finds, paid for step by step */
[[nodiscard]] std::optional<Point> StopDanger_FindStopOnMap(const UnitInfo* unit, AccessMap map, Point square);

/* the damage that the known enemies can do to \p unit on the square \p stop; an infiltrator, or a submarine or APC
 * under water, that no other team has detected is not fired at
 */
[[nodiscard]] int32_t StopDanger_GetDamage(UnitInfo* unit, Point stop);

/* both for the mouse on \p square; the way is only searched again when the unit, the square, the turn or the sight of
 * the team changes
 */
[[nodiscard]] StopDangerInfo StopDanger_Get(UnitInfo* unit, Point square);

/* the text in the language of the game, empty without damage */
[[nodiscard]] std::string StopDanger_GetText(const UnitInfo* unit, const StopDangerInfo& info);

#endif /* STOPDANGER_HPP */
