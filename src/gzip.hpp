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

#ifndef GZIP_HPP
#define GZIP_HPP

#include <cstddef>
#include <string>

/* Packs \p data into a file of the kind .gz (RFC 1951, 1952), which gunzip, 7-Zip and Python open. Made for the saves
 * of the game records: a save shrinks to a sixth or less. It uses the fixed codes of the format, a tenth larger than
 * what gzip makes.
 */
[[nodiscard]] std::string Gzip_Pack(const std::string& data);

/* Unpacks the file that Gzip_Pack() made and that begins at \p place of \p data; more may follow it. Files of other
 * programs use codes that it does not read.
 *
 * \return false when there is no such file or it is damaged, \p result is empty then
 */
[[nodiscard]] bool Gzip_Unpack(const std::string& data, size_t place, std::string& result);

#endif /* GZIP_HPP */
