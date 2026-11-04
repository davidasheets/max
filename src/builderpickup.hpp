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

#ifndef BUILDERPICKUP_HPP
#define BUILDERPICKUP_HPP

#include <cstdint>

class UnitInfo;

/* Transports pick up a constructor or engineer that waits in the building it finished (rule "transport_builders",
 * see TransportBuilders_IsOn()). A builder that finished a building stays in it until it is told where to leave to;
 * with no free square around the building it is trapped. An air transport may then land on the builder's square and
 * load it, a sea transport next to the building may take it in as if the builder left onto the transport's square.
 */

/* \p unit is a constructor or engineer of the player's kind that waits in its finished building, with no path of
 * roads or other ground cover still to build
 */
[[nodiscard]] bool BuilderPickup_IsWaiting(const UnitInfo* unit);

/* \p unit is a waiting builder, or one that an air transport has begun to load (it shrinks) */
[[nodiscard]] bool BuilderPickup_IsBeingPickedUp(const UnitInfo* unit);

/* the waiting builder of \p team on the square, or the one in the building that covers the square, nullptr if none
 * or the rule is off
 */
[[nodiscard]] UnitInfo* BuilderPickup_GetWaitingBuilder(int32_t grid_x, int32_t grid_y, uint16_t team);

/* the square is next to the building that \p builder waits in */
[[nodiscard]] bool BuilderPickup_IsNextToBuilding(const UnitInfo* builder, int32_t grid_x, int32_t grid_y);

/* Lets the builder leave its building straight into the air transport that picks it up: the construction tape goes,
 * the building gets the builder as the unit that left it and starts up once the builder is stored, the steps of a
 * builder that leaves onto a square (UnitsManager_ActivateEngineer) without the move.
 */
void BuilderPickup_LeaveBuilding(UnitInfo* builder);

#endif /* BUILDERPICKUP_HPP */
