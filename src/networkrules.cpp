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

#include "networkrules.hpp"

#include <algorithm>

#include "elimination.hpp"
#include "net_packet.hpp"

const std::vector<NetworkRuleField>& NetworkRules_GetFields() {
    static const std::vector<NetworkRuleField> fields = {{"eliminate_units", 0, ELIMINATION_MAX_UNITS},
                                                         {"eliminate_turns", 1, ELIMINATION_MAX_TURNS},
                                                         {"eliminate_humans", 0, 1},
                                                         {"repair_upgrades", 0, 1},
                                                         {"supply_busy_builders", 0, 1},
                                                         {"bulldozer_pile_fix", 0, 1},
                                                         {"target_clearing_bulldozers", 0, 1},
                                                         {"line_builders_wait", 0, 1},
                                                         {"transport_builders", 0, 1},
                                                         {"factory_keeps_progress", 0, 1},
                                                         {"mining_spare_capacity", 0, 1},
                                                         {"turrets_abort_attack", 0, 1},
                                                         {"turrets_target_buildings", 0, 1},
                                                         {"units_target_buildings", 0, 1},
                                                         {"building_attack_button", 0, 1},
                                                         {"auto_transfer", 0, 1},
                                                         {"auto_transfer_button", 0, 1},
                                                         {"constructor_roads", 0, 1},
                                                         {"constructor_platforms", 0, 1},
                                                         {"constructor_bridges", 0, 1},
                                                         {"small_mining_station", 0, 1},
                                                         {"auto_bulldozers", 0, 1},
                                                         {"auto_repair", 0, 1},
                                                         {"auto_supply", 0, 1},
                                                         {"auto_scouting", 0, 1},
                                                         {"original_game", 0, 1},
                                                         {"computer_cheating", 0, 4}};

    return fields;
}

void NetworkRules_Write(NetPacket& packet, const std::function<int32_t(const NetworkRuleField&)>& get_value) {
    const auto& fields = NetworkRules_GetFields();

    packet << static_cast<uint8_t>(fields.size());

    for (const auto& field : fields) {
        packet << static_cast<uint8_t>(std::clamp(get_value(field), field.min, field.max));
    }
}

bool NetworkRules_Read(NetPacket& packet, std::vector<int32_t>& values) {
    const auto& fields = NetworkRules_GetFields();
    uint8_t count{0};

    values.clear();

    packet >> count;

    if (packet.IsMalformed() || count != fields.size() || !packet.CanRead(count)) {
        packet.SetMalformed();

        return false;
    }

    for (const auto& field : fields) {
        uint8_t value{0};

        packet >> value;

        if (packet.IsMalformed() || value < field.min || value > field.max) {
            packet.SetMalformed();
            values.clear();

            return false;
        }

        values.push_back(value);
    }

    return true;
}
