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

#include "ailog.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdarg>
#include <deque>
#include <map>
#include <mutex>
#include <sstream>

#include "game_manager.hpp"
#include "logwriter.hpp"
#include "message_manager.hpp"
#include "order_log.hpp"
#include "remote.hpp"
#include "settings.hpp"
#include "units_manager.hpp"

std::atomic<bool> AiLog::AiLog_Enabled{false};
SDL_Mutex* AiLog::AiLog_Mutex = nullptr;
int32_t AiLog::AiLog_SectionCount = 0;
int32_t AiLog::AiLog_EntryCount = 0;
int32_t AiLog::AiLog_EntryLimit = 0;
std::optional<std::regex> AiLog::AiLog_Filter;
std::string AiLog::AiLog_TextFilter;
thread_local int32_t AiLog::AiLog_CaptureUnit = -1;

/* item 284: the entries kept per unit for [WHY id], guarded by AiLog_Mutex */
static std::map<uint16_t, std::deque<std::string>> AiLog_Captured;
static constexpr size_t AiLog_CaptureLimit = 40;

static std::string AiLog_Lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return std::tolower(c); });

    return text;
}

static uint32_t AiLog_Tick;
static int32_t AiLog_Turn;
static LogWriter AiLog_Writer;

static uint32_t AiLog_GetTick() noexcept {
#if defined(NDEBUG)
    return 0;
#else
    return OrderLog_GetTick();
#endif /* defined(NDEBUG) */
}

void AiLog::AiLog_InitMutex() {
    /* Worker threads log too, and an unsynchronized lazy create lets two of them build one
     * mutex each and then lock different objects, leaving the first concurrent use unguarded.
     */
    static std::once_flag mutex_once;

    std::call_once(mutex_once, []() {
        AiLog_Mutex = ResourceManager_CreateMutex(&AiLog_Mutex);

        if (!AiLog_Mutex) {
            ResourceManager_ExitGame(EXIT_CODE_INSUFFICIENT_MEMORY);
        }
    });
}

bool AiLog::ShouldFilter() const noexcept {
    if (!AiLog_Filter.has_value()) {
        return false;
    }

    try {
        std::string subject = std::format("{}|{}", m_file, m_function);

        bool filter_matches = std::regex_search(subject, AiLog_Filter.value());

        return !filter_matches;

    } catch (...) {
        return false;
    }
}

void AiLog::WriteLog(std::string_view message) {
    /* the order log tick in progress matches the entries with the records of order_log.txt, release builds have none */
    const uint32_t tick = AiLog_GetTick();
    std::string text;

    if (GameManager_TurnCounter != AiLog_Turn) {
        AiLog_Turn = GameManager_TurnCounter;
        text = std::format("\n# turn {}", AiLog_Turn);
    }

    if (tick != AiLog_Tick) {
        text += std::format("\n# tick {}", tick);
        AiLog_Tick = tick;
    }

    text += std::format("\n{:3d}: ", AiLog_SectionCount + 1);

    if (AiLog_SectionCount > 0) {
        text += std::format("{:{}}", "", AiLog_SectionCount);
    }

    text += message;

    AiLog_Writer.Write(text);

    ++AiLog_EntryCount;
}

void AiLog::NoLockLog(std::string_view message) { WriteLog(message); }

void AiLog::Emit(const std::string& message) {
    if (AiLog_Enabled.load(std::memory_order_relaxed) && !m_is_filtered &&
        (AiLog_TextFilter.empty() || AiLog_Lower(message).find(AiLog_TextFilter) != std::string::npos)) {
        WriteLog(message);
    }

    if (IsCaptured()) {
        auto& entries = AiLog_Captured[static_cast<uint16_t>(AiLog_CaptureUnit)];

        const uint32_t tick = AiLog_GetTick();

        entries.push_back(tick ? std::format("turn {} tick {}: {}", GameManager_TurnCounter, tick, message)
                               : std::format("turn {}: {}", GameManager_TurnCounter, message));

        while (entries.size() > AiLog_CaptureLimit) {
            entries.pop_front();
        }
    }
}

#if !defined(NDEBUG)
AiLogCapture::AiLogCapture(uint16_t unit_id) : m_previous(AiLog::AiLog_CaptureUnit) {
    AiLog::AiLog_CaptureUnit = unit_id;
}

AiLogCapture::~AiLogCapture() { AiLog::AiLog_CaptureUnit = m_previous; }

std::vector<std::string> AiLog_GetCaptured(uint16_t unit_id) {
    AiLog::AiLog_InitMutex();

    ResourceManager_MutexLock lock(AiLog::AiLog_Mutex);

    const auto it = AiLog_Captured.find(unit_id);

    return it == AiLog_Captured.end() ? std::vector<std::string>{}
                                      : std::vector<std::string>(it->second.begin(), it->second.end());
}

void AiLog_ClearCaptured() {
    AiLog::AiLog_InitMutex();

    ResourceManager_MutexLock lock(AiLog::AiLog_Mutex);

    AiLog_Captured.clear();
}
#endif /* !defined(NDEBUG) */

void AiLog_SetEntryLimit(int32_t limit) {
    AiLog::AiLog_InitMutex();

    ResourceManager_MutexLock lock(AiLog::AiLog_Mutex);

    AiLog::AiLog_EntryLimit = std::max(limit, 0);
}

int32_t AiLog_GetEntryLimit() { return AiLog::AiLog_EntryLimit; }

void AiLog_SetTextFilter(const std::string& text) {
    AiLog::AiLog_InitMutex();

    ResourceManager_MutexLock lock(AiLog::AiLog_Mutex);

    AiLog::AiLog_TextFilter = AiLog_Lower(text);
}

std::string AiLog_GetTextFilter() { return AiLog::AiLog_TextFilter; }

void AiLog::EndSection() {
    AiLog_InitMutex();

    ResourceManager_MutexLock lock(AiLog_Mutex);

    --AiLog_SectionCount;

    if (AiLog_Enabled.load(std::memory_order_relaxed) && !m_is_filtered) {
        auto elapsed_time =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - m_time_stamp)
                .count();

        constexpr int64_t THRESHOLD_MS = 1000;

        /* the depth of the next entry already shows where a section ended, only a slow one gets a line */
        if (elapsed_time >= THRESHOLD_MS) {
            NoLockLog(std::format("log section complete, {} msecs elapsed", elapsed_time));
        }

        /* a limit of 0 keeps the whole log in one file */
        if (AiLog_EntryLimit > 0 && AiLog_EntryCount > AiLog_EntryLimit) {
            AiLog_Writer.Roll();
            AiLog_EntryCount = 0;
            AiLog_Tick = 0;
            AiLog_Turn = 0;
        }
    }
}

void AiLog_Open(const std::filesystem::path& path) {
    AiLog::AiLog_InitMutex();

    ResourceManager_MutexLock lock(AiLog::AiLog_Mutex);

    if (!AiLog::AiLog_Enabled.load()) {
        const std::filesystem::path log_path =
            (path.empty() ? ResourceManager_FilePathGamePref / "ai_log.txt" : path).lexically_normal();

        AiLog_Writer.Open(log_path, log_path.parent_path() / (log_path.stem().string() + ".prev.txt"), false);

        AiLog::AiLog_EntryCount = 0;
        AiLog_Tick = 0;
        AiLog_Turn = 0;
        AiLog::AiLog_EntryLimit = ResourceManager_GetSettings()->GetNumericValue("ai_log_entry_limit");

        /* the filter is matched against the source file and function of each log section */
        const std::string filter = ResourceManager_GetSettings()->GetStringValue("ai_log_filter");

        if (!filter.empty()) {
            try {
                AiLog::AiLog_Filter = std::regex(filter, std::regex::icase);

            } catch (const std::regex_error&) {
                SDL_Log("Warning: ai_log_filter is not a valid regular expression, the AI log is not filtered.");

                AiLog::AiLog_Filter = std::nullopt;
            }

        } else {
            AiLog::AiLog_Filter = std::nullopt;
        }

        AiLog::AiLog_Enabled = true;
    }
}

void AiLog_Close() {
    AiLog::AiLog_InitMutex();

    ResourceManager_MutexLock lock(AiLog::AiLog_Mutex);

    if (AiLog::AiLog_Enabled.load()) {
        AiLog_Writer.Close();
        AiLog::AiLog_Enabled = false;
    }

    AiLog::AiLog_Filter = std::nullopt;
}

[[nodiscard]] bool AiLog_IsEnabled() noexcept { return AiLog::AiLog_Enabled.load(std::memory_order_relaxed); }

const char* AiLog_GetUnitName(ResourceID unit_type) {
    return unit_type < UNIT_END ? ResourceManager_GetUnit(unit_type).GetSingularName().data() : "nothing";
}

static UnitInfo* AiLog_FindUnit(int32_t id) {
    for (auto* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if ((*it).GetId() == static_cast<uint32_t>(id)) {
                return it->Get();
            }
        }
    }

    return nullptr;
}

static void AiLog_ShowMessage(const char* text) {
    SDL_Log("%s", text);

    MessageManager_DrawMessage(text, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
}

bool AiLog_ProcessCommand(const std::string& text) {
    if (text.size() < 2 || text.front() != '[' || text.back() != ']') {
        return false;
    }

    std::istringstream stream(text.substr(1, text.size() - 2));
    std::string command;
    std::string mode;
    std::string argument;

    stream >> command >> mode >> std::ws;
    std::getline(stream, argument);

    if (AiLog_Lower(command) != "ailog") {
        return false;
    }

    char message[400];

    if (Remote_IsNetworkGame) {
        AiLog_ShowMessage(_(df89));

        return true;
    }

    mode = AiLog_Lower(mode);

    const char* const digits_end = argument.data() + argument.size();
    int32_t value = 0;
    const auto parsed = std::from_chars(argument.data(), digits_end, value);
    const bool has_value = parsed.ec == std::errc() && parsed.ptr == digits_end && value >= 0;

    if (mode == "on") {
        AiLog_Open();

    } else if (mode == "off") {
        AiLog_Close();

    } else if (mode == "limit" && has_value) {
        AiLog_SetEntryLimit(value);

    } else if (mode == "unit" && has_value) {
        UnitInfo* const unit = AiLog_FindUnit(value);

        if (!unit) {
            SDL_snprintf(message, sizeof(message), _(df8d), static_cast<int>(value));
            AiLog_ShowMessage(message);

            return true;
        }

        /* the log names units by their display name, many entries also by "id N" */
        char name[300] = {};

        unit->GetDisplayName(name, sizeof(name));

        AiLog_SetTextFilter(name);

    } else if (mode == "find" && !argument.empty()) {
        AiLog_SetTextFilter(argument);

    } else if (mode == "all") {
        AiLog_SetTextFilter("");

    } else if (!mode.empty()) {
        AiLog_ShowMessage(
            "[AILOG] / [AILOG ON|OFF] / [AILOG LIMIT n] / [AILOG UNIT id] / [AILOG FIND text] / [AILOG ALL]");

        return true;
    }

    if (AiLog_IsEnabled()) {
        const std::string path = (ResourceManager_FilePathGamePref / "ai_log.txt").lexically_normal().string();
        const std::string filter = AiLog_GetTextFilter();

        SDL_snprintf(message, sizeof(message), _(df8e), path.c_str(), static_cast<int>(AiLog_GetEntryLimit()),
                     filter.empty() ? "-" : filter.c_str());

    } else {
        SDL_snprintf(message, sizeof(message), "%s", _(df8f));
    }

    AiLog_ShowMessage(message);

    return true;
}
