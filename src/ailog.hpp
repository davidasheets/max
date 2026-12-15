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

/* AI log of debug builds, opened by the log_file_debug setting or the task log of the task debugger. Records the
 * decisions of the computer players' tasks and the network events into ai_log.txt in the preferences folder. Release
 * builds compile every hook to nothing.
 */

#if !defined(NDEBUG)

#include <SDL3/SDL_mutex.h>

#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdint>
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

    std::chrono::steady_clock::time_point m_time_stamp;
    const char* m_file;
    const char* m_function;
    const bool m_is_filtered;

    static void AiLog_InitMutex();
    void WriteLog(std::string_view message);
    void NoLockLog(std::string_view message);
    [[nodiscard]] bool ShouldFilter() const noexcept;
    /* writes the entry if the log is on and it passes the filters, and keeps it for the captured unit */
    void Emit(const std::string& message);
    [[nodiscard]] bool IsWanted() const noexcept {
        return (AiLog_Enabled.load(std::memory_order_relaxed) && !m_is_filtered) || AiLog_CaptureUnit >= 0;
    }

    friend void AiLog_Open();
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
    template <typename... Args>
    AiLog(const char* file, const char* function, std::format_string<Args...> fmt, Args&&... args)
        : m_time_stamp(std::chrono::steady_clock::now()),
          m_file(file),
          m_function(function),
          m_is_filtered(ShouldFilter()) {
        AiLog_InitMutex();

        ResourceManager_MutexLock lock(AiLog_Mutex);

        if (IsWanted()) {
            Emit(std::format(fmt, std::forward<Args>(args)...));
        }

        ++AiLog_SectionCount;
    }

    ~AiLog();

    template <typename... Args>
    void Log(std::format_string<Args...> fmt, Args&&... args) {
        AiLog_InitMutex();

        ResourceManager_MutexLock lock(AiLog_Mutex);

        if (IsWanted()) {
            Emit(std::format(fmt, std::forward<Args>(args)...));
        }
    }
};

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

/* item 290: run-time control of [AILOG] */
void AiLog_SetEntryLimit(int32_t limit);
[[nodiscard]] int32_t AiLog_GetEntryLimit();
void AiLog_SetTextFilter(const std::string& text);
[[nodiscard]] std::string AiLog_GetTextFilter();

#define AILOG(log, ...) AiLog log(__FILE__, __func__, __VA_ARGS__)
#define AILOG_LOG(log, ...) (log).Log(__VA_ARGS__)
#define AILOG_CAPTURE(unit_id) AiLogCapture ailog_capture_scope(unit_id)

void AiLog_Open();
void AiLog_Close();
[[nodiscard]] bool AiLog_IsEnabled() noexcept;

#else

#define AILOG(log, ...)
#define AILOG_LOG(log, ...)
#define AILOG_CAPTURE(unit_id)

#endif /* !defined(NDEBUG) */

#endif /* AILOG_HPP */
