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

#include <format>
#include <system_error>

std::string BugReportFolder_FormatNumber(int32_t number) { return std::format("{:03}", number); }

int32_t BugReportFolder_Create(const std::filesystem::path& base, std::filesystem::path& folder, std::string& error) {
    constexpr int32_t max_number{99999};
    std::error_code ec;

    std::filesystem::create_directories(base, ec);

    if (ec) {
        error = std::format("{}: {}", base.string(), ec.message());

        return 0;
    }

    for (int32_t number = 1; number <= max_number; ++number) {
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
