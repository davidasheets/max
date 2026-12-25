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

#include "gzip.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "crc32.hpp"

namespace {

constexpr int32_t Gzip_MinLength{3};
constexpr int32_t Gzip_MaxLength{258};
constexpr int32_t Gzip_Window{32768};
/* how many earlier places are tried for the longest match, and the length that is good enough to stop */
constexpr int32_t Gzip_MaxTries{48};
constexpr int32_t Gzip_GoodLength{96};
constexpr uint32_t Gzip_HashSize{1u << 16};

/* the first length and distance of every code, the rest of it is written in extra bits */
constexpr std::array<uint16_t, 29> Gzip_LengthBase{3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                                   31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr std::array<uint8_t, 29> Gzip_LengthBits{0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                                  2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
constexpr std::array<uint16_t, 30> Gzip_DistanceBase{1,   2,   3,   4,   5,   7,    9,    13,   17,   25,
                                                     33,  49,  65,  97,  129, 193,  257,  385,  513,  769,
                                                     1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
constexpr std::array<uint8_t, 30> Gzip_DistanceBits{0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                                    6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

class GzipWriter {
    std::string& m_output;
    uint32_t m_bits{0};
    int32_t m_count{0};

public:
    explicit GzipWriter(std::string& output) : m_output(output) {}

    /* the lowest bit first */
    void Write(uint32_t value, int32_t count) {
        m_bits |= value << m_count;
        m_count += count;

        while (m_count >= 8) {
            m_output += static_cast<char>(m_bits & 0xFF);
            m_bits >>= 8;
            m_count -= 8;
        }
    }

    /* a code, the highest bit first */
    void WriteCode(uint32_t code, int32_t count) {
        uint32_t reversed = 0;

        for (int32_t i = 0; i < count; ++i) {
            reversed |= ((code >> i) & 1) << (count - 1 - i);
        }

        Write(reversed, count);
    }

    /* a byte (0 to 255), the end (256) or a length (from 257) in the fixed codes */
    void WriteSymbol(uint32_t symbol) {
        if (symbol < 144) {
            WriteCode(0x30 + symbol, 8);

        } else if (symbol < 256) {
            WriteCode(0x190 + symbol - 144, 9);

        } else if (symbol < 280) {
            WriteCode(symbol - 256, 7);

        } else {
            WriteCode(0xC0 + symbol - 280, 8);
        }
    }

    void WriteMatch(int32_t length, int32_t distance) {
        const auto length_code = std::upper_bound(Gzip_LengthBase.begin(), Gzip_LengthBase.end(), length) - 1;
        const auto distance_code = std::upper_bound(Gzip_DistanceBase.begin(), Gzip_DistanceBase.end(), distance) - 1;
        const size_t length_index = length_code - Gzip_LengthBase.begin();
        const size_t distance_index = distance_code - Gzip_DistanceBase.begin();

        WriteSymbol(static_cast<uint32_t>(257 + length_index));
        Write(length - *length_code, Gzip_LengthBits[length_index]);
        WriteCode(static_cast<uint32_t>(distance_index), 5);
        Write(distance - *distance_code, Gzip_DistanceBits[distance_index]);
    }

    void Finish() {
        if (m_count > 0) {
            Write(0, 8 - m_count);
        }
    }
};

/* finds earlier places with the same bytes */
class GzipMatcher {
    const uint8_t* m_data;
    int64_t m_size;
    /* the last place with a hash, and for every place in the window the one before with the same hash */
    std::vector<int64_t> m_last;
    std::vector<int64_t> m_before;

    [[nodiscard]] uint32_t GetHash(int64_t place) const {
        const uint32_t value = m_data[place] | m_data[place + 1] << 8 | m_data[place + 2] << 16;

        return (value * 2654435761u) >> 16;
    }

public:
    GzipMatcher(const uint8_t* data, int64_t size)
        : m_data(data), m_size(size), m_last(Gzip_HashSize, -1), m_before(Gzip_Window, -1) {}

    void Add(int64_t place) {
        if (place + Gzip_MinLength <= m_size) {
            int64_t& last = m_last[GetHash(place)];

            m_before[place % Gzip_Window] = last;
            last = place;
        }
    }

    [[nodiscard]] int32_t Find(int64_t place, int32_t& distance) const {
        const auto limit = static_cast<int32_t>(std::min<int64_t>(Gzip_MaxLength, m_size - place));
        int32_t best = 0;

        if (limit < Gzip_MinLength) {
            return 0;
        }

        int64_t other = m_last[GetHash(place)];

        for (int32_t tries = 0; tries < Gzip_MaxTries && other >= 0 && place - other < Gzip_Window; ++tries) {
            int32_t length = 0;

            while (length < limit && m_data[other + length] == m_data[place + length]) {
                ++length;
            }

            if (length > best) {
                best = length;
                distance = static_cast<int32_t>(place - other);

                if (length >= std::min(limit, Gzip_GoodLength)) {
                    break;
                }
            }

            other = m_before[other % Gzip_Window];
        }

        return best >= Gzip_MinLength ? best : 0;
    }
};

void Gzip_AddNumber(std::string& output, uint32_t value) {
    for (int32_t i = 0; i < 4; ++i) {
        output += static_cast<char>((value >> (8 * i)) & 0xFF);
    }
}

}  // namespace

std::string Gzip_Pack(const std::string& data) {
    /* the kind of file, deflate, no name and no time: the same data gives the same file */
    std::string result{"\x1F\x8B\x08\x00\x00\x00\x00\x00\x00\xFF", 10};
    const auto* const bytes = reinterpret_cast<const uint8_t*>(data.data());
    const auto size = static_cast<int64_t>(data.size());
    GzipWriter writer(result);
    GzipMatcher matcher(bytes, size);

    /* one block, the last one, with the fixed codes */
    writer.Write(1, 1);
    writer.Write(1, 2);

    for (int64_t place = 0; place < size;) {
        int32_t distance = 0;
        int32_t length = matcher.Find(place, distance);

        matcher.Add(place);

        /* a longer match that begins one byte later is worth the byte */
        if (length > 0 && length < Gzip_GoodLength && place + 1 < size) {
            int32_t next_distance = 0;

            if (matcher.Find(place + 1, next_distance) > length) {
                length = 0;
            }
        }

        if (length == 0) {
            writer.WriteSymbol(bytes[place]);
            ++place;

            continue;
        }

        writer.WriteMatch(length, distance);

        for (int32_t i = 1; i < length; ++i) {
            matcher.Add(place + i);
        }

        place += length;
    }

    writer.WriteSymbol(256);
    writer.Finish();

    Gzip_AddNumber(result, Crc32_Compute(data.data(), data.size()));
    Gzip_AddNumber(result, static_cast<uint32_t>(data.size()));

    return result;
}
