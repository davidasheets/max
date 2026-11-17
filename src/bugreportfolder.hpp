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

#ifndef BUGREPORTFOLDER_HPP
#define BUGREPORTFOLDER_HPP

#include <cstdint>
#include <filesystem>
#include <string>

/* The numbered folders of the bug reports (see bugreport.hpp). */

/* the number as the folder name has it: 001, 002 ... 999, 1000 */
[[nodiscard]] std::string BugReportFolder_FormatNumber(int32_t number);

/* Creates <base>/NNN for the first number that is free, and the folder \p base if needed.
 *
 * \return The number, or 0 with \p error set when the folder cannot be created.
 */
[[nodiscard]] int32_t BugReportFolder_Create(const std::filesystem::path& base, std::filesystem::path& folder,
                                             std::string& error);

#endif /* BUGREPORTFOLDER_HPP */
