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

#ifndef TRANSPORTMATCH_HPP
#define TRANSPORTMATCH_HPP

#include <cstdint>

#include "resource_manager.hpp"

/* Pure matching rules for AI transports serving land units (item 95). */

/* True if a transporter of transporter_type is allowed to carry passenger_type. */
[[nodiscard]] bool TransportMatch_CanCarry(ResourceID transporter_type, ResourceID passenger_type);

/* True if an opportunistic pickup (a unit not already in this transport's client list) can be picked up right now.
 * Ground-boarding transports (SEATRANS, CLNTRANS) require passenger_speed > 0 and an explicit transport request.
 */
[[nodiscard]] bool TransportMatch_CanPickupNow(ResourceID transporter_type, int32_t passenger_speed,
                                               bool requested_transport);

/* True if a transport with max_storage has room to accept another client given loaded_count already on board
 * and pending_clients already queued for pickup.
 */
[[nodiscard]] bool TransportMatch_HasCapacity(int32_t max_storage, int32_t loaded_count, int32_t pending_clients);

/* Lower score wins when choosing between picking up a waiting client and dropping off a loaded passenger.
 * Loaded passengers get a 3/4 distance preference so partially loaded transports deliver promptly instead of
 * detouring endlessly. Returns INT32_MAX when an unloaded pickup cannot fit.
 */
[[nodiscard]] int32_t TransportMatch_Score(bool is_loaded, int32_t squared_distance, int32_t loaded_count,
                                           int32_t max_storage);

/* True if adding a new client should interrupt the transporter's current movement task.
 * Never interrupts an in-progress delivery of a loaded passenger.
 */
[[nodiscard]] bool TransportMatch_ShouldInterruptForNewClient(bool has_active_task, bool active_is_loaded);

#endif /* TRANSPORTMATCH_HPP */
