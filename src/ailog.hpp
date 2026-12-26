/* Copyright (c) 2023 M.A.X. Port Team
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

#ifndef AILOG_HPP
#define AILOG_HPP

/* The AI log: the decisions of the computer players' tasks, written into ai_log.txt in the preferences folder. It is in
 * all builds and off until [AILOG ON] is typed on the map; debug builds also open it by the log_file_debug setting or
 * the task log of the task debugger, and test games by their ai_log option. While it is off an entry is one check of a
 * flag, its text and its arguments are not evaluated.
 */

#include <SDL3/SDL_mutex.h>

#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <regex>
#include <string>
#include <string_view>
#include <vector>

#include "resource_manager.hpp"

class AiLog {
    // a writer thread owns the file, the entries reach it in batches
    static std::atomic<bool> AiLog_Enabled;
    static SDL_Mutex* AiLog_Mutex;
    static int32_t AiLog_SectionCount;
    static int32_t AiLog_EntryCount;
    static int32_t AiLog_EntryLimit;
    static std::optional<std::regex> AiLog_Filter;
    /* item 290: only entries whose text contains this (case-insensitive) are written, empty for all */
    static std::string AiLog_TextFilter;
    /* item 284: the unit whose entries are kept in memory for [WHY id] on this thread, -1 for none */
    static thread_local int32_t AiLog_CaptureUnit;

    std::chrono::steady_clock::time_point m_time_stamp{};
    const char* m_file{nullptr};
    const char* m_function{nullptr};
    const bool m_is_filtered{false};
    /* false for a section that began while nobody wanted its entries */
    const bool m_is_section{false};

    static void AiLog_InitMutex();
    void WriteLog(std::string_view message);
    void NoLockLog(std::string_view message);
    [[nodiscard]] bool ShouldFilter() const noexcept;
    /* writes the entry if the log is on and it passes the filters, and keeps it for the captured unit */
    void Emit(const std::string& message);
    [[gnu::cold]] void EndSection();
    [[nodiscard]] static bool IsCaptured() noexcept {
#if defined(NDEBUG)
        return false;
#else
        return AiLog_CaptureUnit >= 0;
#endif /* defined(NDEBUG) */
    }
    [[nodiscard]] bool IsEntryWanted() const noexcept {
        return (AiLog_Enabled.load(std::memory_order_relaxed) && !m_is_filtered) || IsCaptured();
    }

    friend void AiLog_Open(const std::filesystem::path& path);
    friend void AiLog_Close();
    friend bool AiLog_IsEnabled() noexcept;
    friend void AiLog_SetEntryLimit(int32_t limit);
    friend int32_t AiLog_GetEntryLimit();
    friend void AiLog_SetTextFilter(const std::string& text);
    friend std::string AiLog_GetTextFilter();
    friend std::vector<std::string> AiLog_GetCaptured(uint16_t unit_id);
    friend void AiLog_ClearCaptured();
    friend class AiLogCapture;

public:
    /* the cheap check in front of every entry */
    [[nodiscard]] static bool IsWanted() noexcept {
        return __builtin_expect(AiLog_Enabled.load(std::memory_order_relaxed) || IsCaptured(), 0);
    }

    AiLog() noexcept = default;

    /* never inlined, so that the entries do not grow the functions they stand in */
    template <typename... Args>
    [[gnu::noinline, gnu::cold]] AiLog(const char* file, const char* function, std::format_string<Args...> fmt,
                                       Args&&... args)
        : m_time_stamp(std::chrono::steady_clock::now()),
          m_file(file),
          m_function(function),
          m_is_filtered(ShouldFilter()),
          m_is_section(true) {
        AiLog_InitMutex();

        ResourceManager_MutexLock lock(AiLog_Mutex);

        if (IsEntryWanted()) {
            Emit(std::format(fmt, std::forward<Args>(args)...));
        }

        ++AiLog_SectionCount;
    }

    ~AiLog() {
        if (m_is_section) [[unlikely]] {
            EndSection();
        }
    }

    AiLog(const AiLog&) = delete;
    AiLog& operator=(const AiLog&) = delete;

    template <typename... Args>
    [[gnu::noinline, gnu::cold]] void Log(std::format_string<Args...> fmt, Args&&... args) {
        AiLog_InitMutex();

        ResourceManager_MutexLock lock(AiLog_Mutex);

        if (IsEntryWanted()) {
            Emit(std::format(fmt, std::forward<Args>(args)...));
        }
    }
};

#if !defined(NDEBUG)
/* Item 284: while one lives, the log entries made on this thread are also kept in memory for the unit (the last 40
 * per unit), whether the log file is on or not; [WHY id] shows them. The auto unit tasks open one in Execute.
 */
class AiLogCapture {
    int32_t m_previous;

public:
    explicit AiLogCapture(uint16_t unit_id);
    ~AiLogCapture();
    AiLogCapture(const AiLogCapture&) = delete;
    AiLogCapture& operator=(const AiLogCapture&) = delete;
};

/* the entries kept for the unit, oldest first, each with the turn (and the tick of the order log when it is on) */
[[nodiscard]] std::vector<std::string> AiLog_GetCaptured(uint16_t unit_id);
void AiLog_ClearCaptured();

#define AILOG_CAPTURE(unit_id) AiLogCapture ailog_capture_scope(unit_id)

#else

#define AILOG_CAPTURE(unit_id)

#endif /* !defined(NDEBUG) */

/* Runs [AILOG], [AILOG ON|OFF], [AILOG LIMIT n], [AILOG UNIT id], [AILOG FIND text] and [AILOG ALL], typed on the map
 * like the cheat codes, in all builds. Not in network games, the log tells what the computer players plan.
 *
 * \param text the typed text with the brackets
 * \return true if the text was this command
 */
bool AiLog_ProcessCommand(const std::string& text);

/* run-time control of [AILOG] */
void AiLog_SetEntryLimit(int32_t limit);
[[nodiscard]] int32_t AiLog_GetEntryLimit();
void AiLog_SetTextFilter(const std::string& text);
[[nodiscard]] std::string AiLog_GetTextFilter();

/* the name of a unit type for an entry, "nothing" for a task that has no type any more */
[[nodiscard]] const char* AiLog_GetUnitName(ResourceID unit_type);

/* one declaration, so that it also fits where a block has no braces; the arguments are only evaluated when
 * wanted, so they must not change anything: a game plays the same with the log on
 */
#define AILOG(log, ...) AiLog log = AiLog::IsWanted() ? AiLog(__FILE__, __func__, __VA_ARGS__) : AiLog()
#define AILOG_LOG(log, ...) ((void)(AiLog::IsWanted() && ((log).Log(__VA_ARGS__), true)))

/* starts the log in the file, ai_log.txt of the preferences folder when the path is empty */
void AiLog_Open(const std::filesystem::path& path = {});
void AiLog_Close();
[[nodiscard]] bool AiLog_IsEnabled() noexcept;

#endif /* AILOG_HPP */
