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

#ifndef DEBUGINSPECT_HPP
#define DEBUGINSPECT_HPP

/* Debug and test commands of Set AJ (items 284-293), debug builds only: [WHY], [CLAIMS], [DANGER], [TRACE], [OSC],
 * [TARGETS], [PATH], [AILOG], [DUMP], [KILL], [SPEED], [REVEAL], [SAVE], [LANES] and [ENDTURN n]. The reference table of
 * all test commands is in docs/plans/DEV-NOTES.md.
 */

#if !defined(NDEBUG)

#include <cstdint>
#include <string>
#include <vector>

#include "point.hpp"

class UnitInfo;

/* runs one of the commands above; false if \p tokens (upper case, without brackets) is none of them */
bool DebugInspect_Process(const std::vector<std::string>& tokens);

/* [ENDTURN n]: the player's turn is ended again at the start of the next n-1 turns */
void DebugInspect_SetPendingEndTurns(int32_t count);

/* called with the player's input every frame: ends a pending turn once the player can act */
void DebugInspect_Tick();

/* the unit moved from \p from onto a new square ([TRACE] and [OSC]) */
void DebugInspect_OnUnitSquare(const UnitInfo* unit, Point from);

/* forgets the traces, the pending turns and the overlays (a new game or a load) */
void DebugInspect_Clear();

/* a line or the outline of a square on the map for [CLAIMS ON], [LANES ON] and [TRACE]; map squares */
struct DebugOverlay_Shape {
    Point from;
    Point to;
    uint8_t color;
    /* the outline of the squares from \p from to \p to (inclusive) instead of a line between their centres */
    bool outline;
};

[[nodiscard]] std::vector<DebugOverlay_Shape> DebugOverlay_GetShapes();

#endif /* !defined(NDEBUG) */

#endif /* DEBUGINSPECT_HPP */
