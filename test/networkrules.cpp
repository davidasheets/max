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

#include <gtest/gtest.h>

#include <map>
#include <string>

#include "aidifficulty.hpp"
#include "enums.hpp"
#include "net_packet.hpp"

namespace {

/* the values a host would have in its settings, every field of the list has one */
std::map<std::string, int32_t> MakeSettings() {
    std::map<std::string, int32_t> settings;
    int32_t next{0};

    for (const auto& field : NetworkRules_GetFields()) {
        settings[field.key] = field.min + (next++ % (field.max - field.min + 1));
    }

    return settings;
}

void WriteSettings(NetPacket& packet, const std::map<std::string, int32_t>& settings) {
    NetworkRules_Write(packet, [&settings](const NetworkRuleField& field) { return settings.at(field.key); });
}

}  // namespace

TEST(NetworkRules, ListHasEveryRuleOnce) {
    const auto& fields = NetworkRules_GetFields();
    std::map<std::string, int32_t> seen;

    for (const auto& field : fields) {
        ++seen[field.key];

        EXPECT_LE(field.min, field.max) << field.key;
    }

    for (const auto& entry : seen) {
        EXPECT_EQ(entry.second, 1) << entry.first;
    }

    EXPECT_EQ(seen.count("original_game"), 1u);
    EXPECT_EQ(seen.count("eliminate_units"), 1u);
    EXPECT_EQ(seen.count("eliminate_turns"), 1u);
    EXPECT_EQ(seen.count("eliminate_humans"), 1u);
    EXPECT_EQ(seen.count("mining_spare_capacity"), 1u);
    EXPECT_EQ(seen.count("small_mining_station"), 1u);
    EXPECT_EQ(seen.count("auto_scouting"), 1u);
    EXPECT_EQ(seen.count("computer_cheating"), 1u);
}

TEST(NetworkRules, CheatingLevelRangeIsTheCheatingLevels) {
    for (const auto& field : NetworkRules_GetFields()) {
        if (std::string(field.key) == "computer_cheating") {
            EXPECT_EQ(field.min, COMPUTER_CHEATING_LEVEL_NONE);
            EXPECT_EQ(field.max, COMPUTER_CHEATING_LEVEL_INSUFFERABLE + 1);

            return;
        }
    }

    FAIL() << "the cheating level of the game is not one of the rules";
}

TEST(NetworkRules, RoundTrip) {
    const auto settings = MakeSettings();
    NetPacket packet;
    std::vector<int32_t> values;

    packet << static_cast<uint16_t>(0x1234);
    WriteSettings(packet, settings);
    packet << static_cast<uint32_t>(0xCAFEBABE);

    uint16_t before{0};

    packet >> before;

    ASSERT_TRUE(NetworkRules_Read(packet, values));

    uint32_t after{0};

    packet >> after;

    EXPECT_EQ(before, 0x1234);
    EXPECT_EQ(after, 0xCAFEBABEu);
    EXPECT_FALSE(packet.IsMalformed());

    const auto& fields = NetworkRules_GetFields();

    ASSERT_EQ(values.size(), fields.size());

    for (size_t i = 0; i < fields.size(); ++i) {
        EXPECT_EQ(values[i], settings.at(fields[i].key)) << fields[i].key;
    }
}

TEST(NetworkRules, WriteClampsDamagedValues) {
    NetPacket packet;
    std::vector<int32_t> values;

    NetworkRules_Write(packet, [](const NetworkRuleField& field) { return field.max + 100; });

    ASSERT_TRUE(NetworkRules_Read(packet, values));

    const auto& fields = NetworkRules_GetFields();

    for (size_t i = 0; i < fields.size(); ++i) {
        EXPECT_EQ(values[i], fields[i].max) << fields[i].key;
    }

    NetPacket low;

    NetworkRules_Write(low, [](const NetworkRuleField& field) { return field.min - 100; });

    ASSERT_TRUE(NetworkRules_Read(low, values));

    for (size_t i = 0; i < fields.size(); ++i) {
        EXPECT_EQ(values[i], fields[i].min) << fields[i].key;
    }
}

TEST(NetworkRules, OutOfRangeValueIsMalformed) {
    const auto& fields = NetworkRules_GetFields();

    for (size_t bad = 0; bad < fields.size(); ++bad) {
        NetPacket packet;
        std::vector<int32_t> values;

        packet << static_cast<uint8_t>(fields.size());

        for (size_t i = 0; i < fields.size(); ++i) {
            packet << static_cast<uint8_t>(i == bad ? fields[i].max + 1 : fields[i].min);
        }

        EXPECT_FALSE(NetworkRules_Read(packet, values)) << fields[bad].key;
        EXPECT_TRUE(packet.IsMalformed()) << fields[bad].key;
        EXPECT_TRUE(values.empty()) << fields[bad].key;
    }
}

TEST(NetworkRules, WrongCountIsMalformed) {
    const auto& fields = NetworkRules_GetFields();
    NetPacket packet;
    std::vector<int32_t> values;

    packet << static_cast<uint8_t>(fields.size() + 1);

    for (size_t i = 0; i < fields.size() + 1; ++i) {
        packet << static_cast<uint8_t>(0);
    }

    EXPECT_FALSE(NetworkRules_Read(packet, values));
    EXPECT_TRUE(packet.IsMalformed());
}

TEST(NetworkRules, ShortPacketIsMalformed) {
    const auto& fields = NetworkRules_GetFields();
    NetPacket packet;
    std::vector<int32_t> values;

    packet << static_cast<uint8_t>(fields.size());
    packet << static_cast<uint8_t>(0);

    EXPECT_FALSE(NetworkRules_Read(packet, values));
    EXPECT_TRUE(packet.IsMalformed());

    NetPacket empty;

    EXPECT_FALSE(NetworkRules_Read(empty, values));
    EXPECT_TRUE(empty.IsMalformed());
}
