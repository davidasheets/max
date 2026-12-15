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

#include "bugreportfolder.hpp"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <fstream>
#include <sstream>
#include <system_error>

static int32_t BugReportFolder_GetNumber(const std::string& name);

std::string BugReportFolder_FormatNumber(int32_t number) { return std::format("{:03}", number); }

int32_t BugReportFolder_Create(const std::filesystem::path& base, std::filesystem::path& folder, std::string& error) {
    constexpr int32_t max_number{99999};
    std::error_code ec;

    std::filesystem::create_directories(base, ec);

    if (ec) {
        error = std::format("{}: {}", base.string(), ec.message());

        return 0;
    }

    /* the number after the highest one, so that numbers are not used again once old reports are deleted */
    int32_t first = 1;

    for (const auto& entry : std::filesystem::directory_iterator(base, ec)) {
        first = std::max(first, BugReportFolder_GetNumber(entry.path().filename().string()) + 1);
    }

    ec.clear();

    for (int32_t number = first; number <= max_number; ++number) {
        const auto candidate = base / BugReportFolder_FormatNumber(number);

        ec.clear();

        if (std::filesystem::create_directory(candidate, ec)) {
            folder = candidate;

            return number;
        }

        if (ec) {
            error = std::format("{}: {}", candidate.string(), ec.message());

            return 0;
        }

        /* the folder exists, try the next number */
    }

    error = std::format("{}: no free number", base.string());

    return 0;
}

/* the number of a folder name made only of digits, else 0 */
static int32_t BugReportFolder_GetNumber(const std::string& name) {
    if (name.empty() || name.size() > 9 ||
        !std::all_of(name.begin(), name.end(), [](char c) { return c >= '0' && c <= '9'; })) {
        return 0;
    }

    return std::stoi(name);
}

static std::string BugReportFolder_Trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");

    if (first == std::string::npos) {
        return {};
    }

    const auto last = text.find_last_not_of(" \t\r\n");

    return text.substr(first, last - first + 1);
}

static bool BugReportFolder_StartsWith(const std::string& text, const std::string& start) {
    return text.compare(0, start.size(), start) == 0;
}

void BugReportFolder_ParseInfo(const std::string& text, BugReportSummary& summary) {
    std::istringstream stream(text);
    std::string line;
    std::string section;
    bool in_description = false;
    std::string description;

    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        if (in_description) {
            description += line;
            description += '\n';

            continue;
        }

        if (line == BugReportFolder_DescriptionLine || line == BugReportFolder_OldDescriptionLine) {
            in_description = true;

            continue;
        }

        if (BugReportFolder_StartsWith(line, "Bug report ")) {
            summary.is_crash = line.find("(from crash)") != std::string::npos;

        } else if (BugReportFolder_StartsWith(line, "Date and time: ")) {
            summary.date = BugReportFolder_Trim(line.substr(15));

        } else if (BugReportFolder_StartsWith(line, "Turn: ")) {
            summary.turn = std::atoi(line.c_str() + 6);

        } else if (BugReportFolder_StartsWith(line, "Map: ")) {
            std::string map = line.substr(5);
            const auto world = map.rfind(" (world ");

            if (world != std::string::npos) {
                map.erase(world);
            }

            summary.map = BugReportFolder_Trim(map);

        } else if (line == "Units of interest:" || line == "Points of interest:") {
            section = line;

        } else if (BugReportFolder_StartsWith(line, "  ") && !section.empty()) {
            if (section == "Units of interest:") {
                ++summary.units_of_interest;

            } else {
                ++summary.points_of_interest;
            }

        } else {
            section.clear();
        }
    }

    summary.description = BugReportFolder_Trim(description);
}

std::vector<BugReportSummary> BugReportFolder_List(const std::filesystem::path& base) {
    std::vector<BugReportSummary> result;
    std::error_code ec;

    for (const auto& entry : std::filesystem::directory_iterator(base, ec)) {
        if (!entry.is_directory(ec)) {
            ec.clear();

            continue;
        }

        BugReportSummary summary;

        summary.folder = entry.path();
        summary.name = entry.path().filename().string();
        summary.number = BugReportFolder_GetNumber(summary.name);

        if (summary.number == 0) {
            continue;
        }

        summary.has_info = std::filesystem::exists(summary.folder / "info.txt", ec);
        summary.has_screen = std::filesystem::exists(summary.folder / "screen.bmp", ec);
        summary.has_marks = std::filesystem::exists(summary.folder / "marks.bmp", ec);
        summary.has_game = std::filesystem::exists(summary.folder / "game.dta", ec);

        if (summary.has_info) {
            BugReportFolder_ParseInfo(BugReportFolder_ReadText(summary.folder / "info.txt", 64 * 1024), summary);
        }

        result.push_back(std::move(summary));
    }

    std::sort(result.begin(), result.end(),
              [](const BugReportSummary& a, const BugReportSummary& b) { return a.number > b.number; });

    return result;
}

bool BugReportFolder_Delete(const std::filesystem::path& base, const std::filesystem::path& folder,
                            std::string& error) {
    std::error_code ec;

    if (folder.parent_path().lexically_normal() != base.lexically_normal() ||
        BugReportFolder_GetNumber(folder.filename().string()) == 0) {
        error = std::format("{}: not a bug report folder", folder.string());

        return false;
    }

    std::filesystem::remove_all(folder, ec);

    if (ec) {
        error = std::format("{}: {}", folder.string(), ec.message());

        return false;
    }

    return true;
}

std::string BugReportFolder_ReadText(const std::filesystem::path& path, size_t max_bytes) {
    std::ifstream file(path, std::ios::binary);

    if (!file.good()) {
        return {};
    }

    file.seekg(0, std::ios::end);

    const auto size = static_cast<size_t>(std::max<std::streamoff>(0, file.tellg()));
    const size_t start = size > max_bytes ? size - max_bytes : 0;

    file.seekg(static_cast<std::streamoff>(start), std::ios::beg);

    std::string text(size - start, '\0');

    file.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<size_t>(std::max<std::streamsize>(0, file.gcount())));

    /* a part from the middle starts with the next whole line */
    if (start > 0) {
        const auto line_end = text.find('\n');

        text.erase(0, line_end == std::string::npos ? text.size() : line_end + 1);
    }

    std::erase(text, '\r');

    return text;
}

std::vector<std::string> BugReportFolder_WrapText(const std::string& text, int32_t width,
                                                  const std::function<int32_t(const std::string&)>& measure) {
    std::vector<std::string> lines;
    std::istringstream stream(text);
    std::string paragraph;

    while (std::getline(stream, paragraph)) {
        std::string expanded;

        for (char c : paragraph) {
            if (c == '\t') {
                expanded += "  ";

            } else if (c != '\r') {
                expanded += c;
            }
        }

        if (measure(expanded) <= width) {
            lines.push_back(expanded);

            continue;
        }

        /* the lines a paragraph is broken into keep its indent */
        const size_t indent = std::min(expanded.find_first_not_of(' '), expanded.size());
        const std::string prefix(std::min<size_t>(indent, 8), ' ');
        std::string line = prefix;

        /* adds \p word to \p line, cut where it is wider than a line */
        const auto add_cut = [&](const std::string& word) {
            for (char c : word) {
                if (line.size() > prefix.size() && measure(line + c) > width) {
                    lines.push_back(line);
                    line = prefix;
                }

                line += c;
            }
        };

        std::istringstream words(expanded);
        std::string word;

        while (words >> word) {
            const bool is_empty = line.size() == prefix.size();
            const std::string candidate = is_empty ? line + word : line + " " + word;

            if (measure(candidate) <= width) {
                line = candidate;

            } else if (!is_empty) {
                lines.push_back(line);
                line = prefix;

                add_cut(word);

            } else {
                add_cut(word);
            }
        }

        lines.push_back(line);
    }

    return lines;
}
