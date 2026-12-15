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
#include <functional>
#include <string>
#include <vector>

/* The numbered folders of the bug reports (see bugreport.hpp). */

/* the number as the folder name has it: 001, 002 ... 999, 1000 */
[[nodiscard]] std::string BugReportFolder_FormatNumber(int32_t number);

/* Creates <base>/NNN for the first number that is free, and the folder \p base if needed.
 *
 * \return The number, or 0 with \p error set when the folder cannot be created.
 */
[[nodiscard]] int32_t BugReportFolder_Create(const std::filesystem::path& base, std::filesystem::path& folder,
                                             std::string& error);

/* What the bug report viewer (item 278) shows of a report in its list. */
struct BugReportSummary {
    std::filesystem::path folder;
    /* the folder name, "059" */
    std::string name;
    int32_t number{0};
    /* "2026-12-14 21:05:33", empty when info.txt has none */
    std::string date;
    int32_t turn{-1};
    std::string map;
    bool is_crash{false};
    /* the text after "Description:" (or the older "Describe what went wrong here:"), trimmed */
    std::string description;
    int32_t units_of_interest{0};
    int32_t points_of_interest{0};
    bool has_info{false};
    bool has_screen{false};
    bool has_marks{false};
    bool has_game{false};
};

/* the line that starts the description in info.txt, everything after it is the description */
inline constexpr const char* BugReportFolder_DescriptionLine{"Description:"};
inline constexpr const char* BugReportFolder_OldDescriptionLine{"Describe what went wrong here:"};

/* Reads the lines of info.txt that the list shows into \p summary. */
void BugReportFolder_ParseInfo(const std::string& text, BugReportSummary& summary);

/* The numbered report folders under \p base with what they hold, the highest number first. */
[[nodiscard]] std::vector<BugReportSummary> BugReportFolder_List(const std::filesystem::path& base);

/* Deletes the report folder \p folder with all its files. Only a numbered folder right under \p base is deleted.
 *
 * \return true when it is gone, else false with \p error set.
 */
[[nodiscard]] bool BugReportFolder_Delete(const std::filesystem::path& base, const std::filesystem::path& folder,
                                          std::string& error);

/* Reads a text file, at most its last \p max_bytes bytes (from the start of a line); "\r" are dropped. */
[[nodiscard]] std::string BugReportFolder_ReadText(const std::filesystem::path& path, size_t max_bytes);

/* Breaks \p text into lines no wider than \p width as \p measure counts it: at the line ends of the text, between
 * words, and inside a word that is wider than a line. Tabs count as two spaces.
 */
[[nodiscard]] std::vector<std::string> BugReportFolder_WrapText(const std::string& text, int32_t width,
                                                                const std::function<int32_t(const std::string&)>& measure);

#endif /* BUGREPORTFOLDER_HPP */
