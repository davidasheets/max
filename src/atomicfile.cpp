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

#include "atomicfile.hpp"

#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

std::filesystem::path AtomicFile_TempPath(const std::filesystem::path& target) {
    std::filesystem::path temp = target;

    temp += ".tmp";

    return temp;
}

bool AtomicFile_Sync(FILE* const file) noexcept {
    if (file == nullptr || fflush(file) != 0) {
        return false;
    }

#ifdef _WIN32
    return _commit(_fileno(file)) == 0;
#else
    return fsync(fileno(file)) == 0;
#endif
}

bool AtomicFile_Replace(const std::filesystem::path& from, const std::filesystem::path& to,
                        std::string& error) noexcept {
    try {
#ifdef _WIN32
        if (MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) == 0) {
            error = "cannot replace " + to.string() + " (error " + std::to_string(GetLastError()) + ")";

            return false;
        }
#else
        std::error_code ec;

        std::filesystem::rename(from, to, ec);

        if (ec) {
            error = "cannot replace " + to.string() + ": " + ec.message();

            return false;
        }
#endif
        return true;

    } catch (...) {
        error = "cannot replace " + to.string();

        return false;
    }
}

bool AtomicFile_WriteText(const std::filesystem::path& target, const std::string& text, std::string& error) noexcept {
    try {
        const std::filesystem::path temp = AtomicFile_TempPath(target);
        std::error_code ec;

        if (target.has_parent_path()) {
            std::filesystem::create_directories(target.parent_path(), ec);
        }

        FILE* const file = fopen(temp.string().c_str(), "wb");

        if (file == nullptr) {
            error = "cannot write " + temp.string();

            return false;
        }

        bool ok = text.empty() || fwrite(text.data(), text.size(), 1, file) == 1;

        ok = AtomicFile_Sync(file) && ok;
        ok = (fclose(file) == 0) && ok;

        if (!ok) {
            error = "cannot write " + temp.string();

        } else {
            ok = AtomicFile_Replace(temp, target, error);
        }

        if (!ok) {
            std::filesystem::remove(temp, ec);
        }

        return ok;

    } catch (...) {
        error = "cannot write " + target.string();

        return false;
    }
}
