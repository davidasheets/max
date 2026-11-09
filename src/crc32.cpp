/* Copyright (c) 2025 M.A.X. Port Team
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

#include "crc32.hpp"

#include <array>

static constexpr std::array<uint32_t, 256> Crc32_BuildTable() noexcept {
    std::array<uint32_t, 256> table{};

    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t value = i;

        for (int32_t bit = 0; bit < 8; ++bit) {
            value = (value & 1uL) ? (0xEDB88320uL ^ (value >> 1)) : (value >> 1);
        }

        table[i] = value;
    }

    return table;
}

static constexpr std::array<uint32_t, 256> Crc32_Table = Crc32_BuildTable();

uint32_t Crc32_Update(uint32_t crc, const void* const data, const size_t size) noexcept {
    const uint8_t* bytes = static_cast<const uint8_t*>(data);

    for (size_t i = 0; i < size; ++i) {
        crc = Crc32_Table[(crc ^ bytes[i]) & 0xFFu] ^ (crc >> 8);
    }

    return crc;
}

uint32_t Crc32_Compute(const void* const data, const size_t size) noexcept {
    return Crc32_Final(Crc32_Update(Crc32_Init(), data, size));
}
