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

#include "transportmatch.hpp"

#include <climits>

bool TransportMatch_CanCarry(ResourceID transporter_type, ResourceID passenger_type) {
    if (transporter_type == CLNTRANS) {
        return passenger_type == INFANTRY || passenger_type == COMMANDO;
    }

    return transporter_type == AIRTRANS || transporter_type == SEATRANS;
}

bool TransportMatch_CanPickupNow(ResourceID transporter_type, int32_t passenger_speed, bool requested_transport) {
    if (transporter_type == AIRTRANS) {
        return requested_transport || passenger_speed == 0;
    }

    if (transporter_type == SEATRANS || transporter_type == CLNTRANS) {
        return requested_transport && passenger_speed > 0;
    }

    return false;
}

bool TransportMatch_HasCapacity(int32_t max_storage, int32_t loaded_count, int32_t pending_clients) {
    if (max_storage <= 0 || loaded_count < 0 || pending_clients < 0) {
        return false;
    }

    return loaded_count + pending_clients < max_storage;
}

int32_t TransportMatch_Score(bool is_loaded, int32_t squared_distance, int32_t loaded_count, int32_t max_storage) {
    if (squared_distance < 0) {
        squared_distance = 0;
    }

    if (is_loaded) {
        return (loaded_count > 0) ? (squared_distance * 3) / 4 : squared_distance;
    }

    if (loaded_count >= max_storage) {
        return INT32_MAX;
    }

    return squared_distance;
}

bool TransportMatch_ShouldInterruptForNewClient(bool has_active_task, bool active_is_loaded) {
    return !has_active_task || !active_is_loaded;
}
