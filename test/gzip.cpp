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

#include "../src/gzip.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "../src/crc32.hpp"

/* a small reader of the files, for one block with the fixed codes */
class GzipReader {
    const std::string& m_data;
    size_t m_bit{10 * 8};

public:
    explicit GzipReader(const std::string& data) : m_data(data) {}

    uint32_t Read(int32_t count) {
        uint32_t result = 0;

        for (int32_t i = 0; i < count; ++i, ++m_bit) {
            result |= ((static_cast<uint8_t>(m_data.at(m_bit / 8)) >> (m_bit % 8)) & 1) << i;
        }

        return result;
    }

    uint32_t ReadCode(int32_t count, uint32_t code = 0) {
        for (int32_t i = 0; i < count; ++i) {
            code = code << 1 | Read(1);
        }

        return code;
    }

    uint32_t ReadSymbol() {
        uint32_t code = ReadCode(7);

        if (code < 0x18) {
            return 256 + code;
        }

        code = ReadCode(1, code);

        if (code < 0xC0) {
            return code - 0x30;
        }

        return code < 0xC8 ? 280 + code - 0xC0 : 144 + ReadCode(1, code) - 0x190;
    }

    uint32_t ReadNumber(size_t place) const {
        uint32_t result = 0;

        for (size_t i = 0; i < 4; ++i) {
            result |= static_cast<uint32_t>(static_cast<uint8_t>(m_data.at(place + i))) << (8 * i);
        }

        return result;
    }

    std::string Unpack() {
        std::string result;

        EXPECT_EQ(Read(1), 1u);
        EXPECT_EQ(Read(2), 1u);

        for (uint32_t symbol = ReadSymbol(); symbol != 256; symbol = ReadSymbol()) {
            if (symbol < 256) {
                result += static_cast<char>(symbol);

                continue;
            }

            /* RFC 1951, 3.2.5 */
            const uint32_t code = symbol - 257;
            const uint32_t length_bits = code < 8 || code == 28 ? 0 : code / 4 - 1;
            uint32_t length = code < 8 ? code + 3 : code == 28 ? 258 : ((4 + code % 4) << length_bits) + 3;

            length += Read(static_cast<int32_t>(length_bits));

            const uint32_t distance_code = ReadCode(5);
            const uint32_t distance_bits = distance_code < 4 ? 0 : distance_code / 2 - 1;
            uint32_t distance = distance_code < 4 ? distance_code + 1 : ((2 + distance_code % 2) << distance_bits) + 1;

            distance += Read(static_cast<int32_t>(distance_bits));

            if (distance > result.size()) {
                ADD_FAILURE() << "a match before the beginning";

                break;
            }

            for (uint32_t i = 0; i < length; ++i) {
                result += result[result.size() - distance];
            }
        }

        const size_t end = (m_bit + 7) / 8;

        EXPECT_EQ(end + 8, m_data.size());
        EXPECT_EQ(ReadNumber(end), Crc32_Compute(result.data(), result.size()));
        EXPECT_EQ(ReadNumber(end + 4), result.size());

        return result;
    }
};

static void GzipTest_Check(const std::string& data) {
    const std::string packed = Gzip_Pack(data);

    ASSERT_GE(packed.size(), 18u);
    EXPECT_EQ(packed.substr(0, 3), "\x1F\x8B\x08");
    /* no EXPECT_EQ, it would print megabytes */
    EXPECT_TRUE(GzipReader(packed).Unpack() == data) << data.size() << " bytes";

    std::string unpacked;

    EXPECT_TRUE(Gzip_Unpack(packed, 0, unpacked));
    EXPECT_TRUE(unpacked == data) << data.size() << " bytes";
}

TEST(Gzip, SmallData) {
    GzipTest_Check("");
    GzipTest_Check("a");
    GzipTest_Check("ab");
    GzipTest_Check("aaa");
    GzipTest_Check("abcabcabcabc");
    GzipTest_Check("the turn, the turns and the turrets");
}

TEST(Gzip, EveryByteAndEveryLength) {
    std::string data;

    for (int32_t i = 0; i < 256; ++i) {
        data += static_cast<char>(i);
    }

    GzipTest_Check(data + data);

    for (size_t length = 3; length < 600; length += 7) {
        GzipTest_Check(data + std::string(length, 'x') + data.substr(0, length % 256));
    }
}

TEST(Gzip, FarMatchesAndNoise) {
    std::string data;
    uint32_t random = 1;

    for (int32_t i = 0; i < 100000; ++i) {
        random = random * 1664525u + 1013904223u;
        data += static_cast<char>(random >> 24);
    }

    /* the same bytes again just within and just outside of the reach of 32 KB */
    data += data.substr(data.size() - 32768, 300);
    data += data.substr(data.size() - 32767, 300);
    data += data.substr(data.size() - 32769, 300);

    GzipTest_Check(data);
}

TEST(Gzip, PacksWhatRepeats) {
    std::string data;

    for (int32_t i = 0; i < 40000; ++i) {
        data += std::string(20, '\0') + static_cast<char>(i % 7) + static_cast<char>(i / 256);
    }

    GzipTest_Check(data);
    EXPECT_LT(Gzip_Pack(data).size(), data.size() / 40);
    EXPECT_EQ(Gzip_Pack(data), Gzip_Pack(data));
}

TEST(Gzip, UnpacksOneOfSeveralFiles) {
    const std::string first = Gzip_Pack("the start of the game");
    const std::string second = Gzip_Pack("turn 10, turn 10");
    const std::string data = first + second + Gzip_Pack("turn 20");
    std::string result;

    EXPECT_TRUE(Gzip_Unpack(data, 0, result));
    EXPECT_EQ(result, "the start of the game");
    EXPECT_TRUE(Gzip_Unpack(data, first.size(), result));
    EXPECT_EQ(result, "turn 10, turn 10");
    EXPECT_TRUE(Gzip_Unpack(data, first.size() + second.size(), result));
    EXPECT_EQ(result, "turn 20");

    /* not the beginning of a file */
    EXPECT_FALSE(Gzip_Unpack(data, 1, result));
    EXPECT_EQ(result, "");
    EXPECT_FALSE(Gzip_Unpack(data, data.size(), result));
    EXPECT_FALSE(Gzip_Unpack(data, data.size() + 100, result));
    EXPECT_FALSE(Gzip_Unpack("", 0, result));
}

TEST(Gzip, RefusesWhatIsCutOrDamaged) {
    const std::string packed = Gzip_Pack("the turn, the turns and the turrets, the turn, the turns and the turrets");
    std::string result;

    for (size_t size = 0; size < packed.size(); ++size) {
        EXPECT_FALSE(Gzip_Unpack(packed.substr(0, size), 0, result)) << size;
        EXPECT_EQ(result, "");
    }

    /* the time and the system in the header say nothing about the content, the bits behind the last code neither */
    for (size_t place = 10; place < packed.size(); ++place) {
        std::string damaged = packed;

        damaged[place] = static_cast<char>(damaged[place] ^ 0x01);

        EXPECT_FALSE(Gzip_Unpack(damaged, 0, result)) << place;
    }
}
