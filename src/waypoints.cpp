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

#include "waypoints.hpp"

#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>

#include "game_manager.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

namespace {

std::map<uint16_t, std::vector<Point>> Waypoints_Queues;

UnitInfo* Waypoints_FindUnit(uint16_t id) {
    for (SmartList<UnitInfo>* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if ((*it).GetId() == id) {
                return it->Get();
            }
        }
    }

    return nullptr;
}

bool Waypoints_IsOnMap(Point square) {
    return square.x >= 0 && square.y >= 0 && square.x < ResourceManager_MapSize.x &&
           square.y < ResourceManager_MapSize.y;
}

}  // namespace

bool Waypoints_IsOn() {
    return !Remote_IsNetworkGame && ResourceManager_GetSettings()->GetNumericValue("shift_waypoints", 1) != 0;
}

void Waypoints_Add(const UnitInfo* unit, Point destination) {
    if (!unit || !Waypoints_IsOnMap(destination)) {
        return;
    }

    auto& queue = Waypoints_Queues[static_cast<uint16_t>(unit->GetId())];

    if (!queue.empty() && queue.back() == destination) {
        return;
    }

    queue.push_back(destination);
}

bool Waypoints_Toggle(const UnitInfo* unit, Point destination) {
    if (!unit || !Waypoints_IsOnMap(destination)) {
        return false;
    }

    const auto it = Waypoints_Queues.find(static_cast<uint16_t>(unit->GetId()));

    if (it != Waypoints_Queues.end()) {
        auto& queue = it->second;
        const auto point = std::find(queue.begin(), queue.end(), destination);

        if (point != queue.end()) {
            queue.erase(point);

            if (queue.empty()) {
                Waypoints_Queues.erase(it);
            }

            return false;
        }
    }

    Waypoints_Add(unit, destination);

    return true;
}

void Waypoints_Clear(const UnitInfo* unit) {
    if (!unit) {
        return;
    }

    Waypoints_Queues.erase(static_cast<uint16_t>(unit->GetId()));
}

void Waypoints_ClearAll() { Waypoints_Queues.clear(); }

bool Waypoints_Has(const UnitInfo* unit) {
    if (!unit) {
        return false;
    }

    const auto it = Waypoints_Queues.find(static_cast<uint16_t>(unit->GetId()));

    return it != Waypoints_Queues.end() && !it->second.empty();
}

std::vector<Point> Waypoints_Get(const UnitInfo* unit) {
    if (!unit) {
        return {};
    }

    const auto it = Waypoints_Queues.find(static_cast<uint16_t>(unit->GetId()));

    return it != Waypoints_Queues.end() ? it->second : std::vector<Point>{};
}

void Waypoints_Tick() {
    if (Waypoints_Queues.empty()) {
        return;
    }

    for (auto it = Waypoints_Queues.begin(); it != Waypoints_Queues.end();) {
        UnitInfo* const unit = Waypoints_FindUnit(it->first);

        if (!unit || unit->hits <= 0 || UnitsManager_TeamInfo[unit->team].team_type != TEAM_TYPE_PLAYER ||
            it->second.empty()) {
            it = Waypoints_Queues.erase(it);
            continue;
        }

        const UnitOrderType order = unit->GetOrder();

        if (order == ORDER_MOVE) {
            ++it;
            continue;
        }

        if (order != ORDER_AWAIT || unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER) {
            /* unit received another order (attack, build, sentry, etc.) */
            it = Waypoints_Queues.erase(it);
            continue;
        }

        /* a disabled unit takes no order: it keeps its waypoints until it recovers */
        if (unit->IsDisabled()) {
            ++it;
            continue;
        }

        /* Pop any waypoints we are already standing on */
        while (!it->second.empty() && unit->grid_x == it->second.front().x && unit->grid_y == it->second.front().y) {
            it->second.erase(it->second.begin());
        }

        if (it->second.empty()) {
            it = Waypoints_Queues.erase(it);
            continue;
        }

        if (!GameManager_IsActiveTurn(unit->team)) {
            ++it;
            continue;
        }

        const Point next = it->second.front();
        it->second.erase(it->second.begin());

        UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_MOVE,
                                 unit->speed > 0 ? ORDER_STATE_INIT : ORDER_STATE_MOVE_INIT, {.move_to = next});

        if (it->second.empty()) {
            it = Waypoints_Queues.erase(it);
        } else {
            ++it;
        }
    }
}

std::string Waypoints_SaveState() {
    json arr = json::array();

    for (const auto& [id, pts] : Waypoints_Queues) {
        if (pts.empty()) {
            continue;
        }

        json q = json::array();

        for (const auto& p : pts) {
            q.push_back({{"x", p.x}, {"y", p.y}});
        }

        arr.push_back({{"unit", id}, {"points", q}});
    }

    return arr.dump();
}

bool Waypoints_LoadState(const std::string& text) {
    Waypoints_ClearAll();

    try {
        const json arr = json::parse(text);

        if (!arr.is_array()) {
            return false;
        }

        for (const auto& entry : arr) {
            if (!entry.is_object() || !entry.contains("points") || !entry["points"].is_array()) {
                continue;
            }

            const uint16_t id = static_cast<uint16_t>(entry.value("unit", 0));
            std::vector<Point> pts;

            for (const auto& p : entry["points"]) {
                const Point square(p.value("x", 0), p.value("y", 0));

                /* an aircraft would fly there, beyond the edge of the map */
                if (Waypoints_IsOnMap(square)) {
                    pts.push_back(square);
                }
            }

            if (id != 0 && !pts.empty()) {
                Waypoints_Queues[id] = std::move(pts);
            }
        }
    } catch (...) {
        return false;
    }

    return true;
}
