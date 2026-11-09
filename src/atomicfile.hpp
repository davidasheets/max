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

#ifndef ATOMICFILE_HPP
#define ATOMICFILE_HPP

#include <cstdio>
#include <filesystem>
#include <string>

/* Helpers for writing files so that a failed write never damages the existing file: write to a temporary file next to
 * the target, flush it to disk, then replace the target in one step.
 */

/// \return The temporary file path for \p target (the target path with ".tmp" appended).
[[nodiscard]] std::filesystem::path AtomicFile_TempPath(const std::filesystem::path& target);

/// Flushes the stdio buffer and asks the operating system to write the file to disk. \return false on any failure.
[[nodiscard]] bool AtomicFile_Sync(FILE* file) noexcept;

/// Moves \p from over \p to, replacing an existing file. \p error receives the reason on failure.
[[nodiscard]] bool AtomicFile_Replace(const std::filesystem::path& from, const std::filesystem::path& to,
                                      std::string& error) noexcept;

/// Writes \p text to \p target via a temporary file. The target is left untouched on failure.
[[nodiscard]] bool AtomicFile_WriteText(const std::filesystem::path& target, const std::string& text,
                                        std::string& error) noexcept;

#endif /* ATOMICFILE_HPP */
