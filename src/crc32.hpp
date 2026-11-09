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

#ifndef CRC32_HPP
#define CRC32_HPP

#include <cstddef>
#include <cstdint>

/* CRC-32/IEEE (reflected polynomial 0xEDB88320, as used by zip and PNG).
 *
 * Usage: crc = Crc32_Init(); crc = Crc32_Update(crc, data, size); ... result = Crc32_Final(crc);
 */

[[nodiscard]] constexpr uint32_t Crc32_Init() noexcept { return 0xFFFFFFFFuL; }
[[nodiscard]] uint32_t Crc32_Update(uint32_t crc, const void* data, size_t size) noexcept;
[[nodiscard]] constexpr uint32_t Crc32_Final(uint32_t crc) noexcept { return crc ^ 0xFFFFFFFFuL; }
[[nodiscard]] uint32_t Crc32_Compute(const void* data, size_t size) noexcept;

#endif /* CRC32_HPP */
