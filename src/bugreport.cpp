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

#include "bugreport.hpp"

#include <SDL3/SDL.h>

#include <cstdio>
#include <ctime>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>

#include "access.hpp"
#include "aidifficulty.hpp"
#include "autoplay.hpp"
#include "bugreportfolder.hpp"
#include "crash_reporter.hpp"
#include "custommaps.hpp"
#include "dialogmenu.hpp"
#include "enums.hpp"
#include "game_manager.hpp"
#include "menu.hpp"
#include "message_manager.hpp"
#include "mission.hpp"
#include "missionmanager.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "saveload.hpp"
#include "saveloadmenu.hpp"
#include "savequeue.hpp"
#include "settings.hpp"
#include "svga.h"
#include "unitinfo.hpp"
#include "units_manager.hpp"
#include "version.hpp"

/* "M.A.X. Port v0.7.2 Revision ...", the same in a bug report and in one made from a crash */
static std::string BugReport_GetVersionText() {
    return "M.A.X. Port " GAME_VERSION_STRING
#if defined(GAME_VERSION_REVISION)
           " Revision " GAME_VERSION_REVISION
#endif /* defined(GAME_VERSION_REVISION) */
        ;
}

static const char* BugReport_GetPlayModeName() {
    switch (GameManager_PlayMode) {
        case PLAY_MODE_TURN_BASED:
            return "turn based";

        case PLAY_MODE_SIMULTANEOUS_MOVES:
            return "simultaneous moves";

        default:
            return "unknown";
    }
}

static const char* BugReport_GetDifficultyName(int32_t opponent) {
    switch (opponent) {
        case OPPONENT_TYPE_CLUELESS:
            return "Clueless";

        case OPPONENT_TYPE_APPRENTICE:
            return "Apprentice";

        case OPPONENT_TYPE_AVERAGE:
            return "Average";

        case OPPONENT_TYPE_EXPERT:
            return "Expert";

        case OPPONENT_TYPE_MASTER:
            return "Master";

        case OPPONENT_TYPE_GOD:
            return "God";

        default:
            return "unknown";
    }
}

static std::string BugReport_GetTeamsText() {
    const auto team_names = menu_get_team_names();
    std::string text;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        const auto& info = UnitsManager_TeamInfo[team];
        std::string type;

        switch (info.team_type) {
            case TEAM_TYPE_NONE:
                continue;

            case TEAM_TYPE_PLAYER:
                type = "human";
                break;

            case TEAM_TYPE_COMPUTER: {
                const int32_t level = AiDifficulty_GetLevel(team);
                const int32_t cheating = AiDifficulty_GetCheating(team);

                type = std::format("computer, difficulty {} ({}), cheating {}{}", BugReport_GetDifficultyName(level),
                                   level, cheating, cheating == AI_DIFFICULTY_CHEATING_BY_LEVEL ? " (by level)" : "");
            } break;

            case TEAM_TYPE_REMOTE:
                type = "human (remote)";
                break;

            case TEAM_TYPE_ELIMINATED:
                type = "eliminated";
                break;

            default:
                type = std::format("type {}", static_cast<int32_t>(info.team_type));
                break;
        }

        text += std::format("  {} (team {}): {}{}{}\n", team_names[team], team, type,
                            team == GameManager_PlayerTeam ? ", this player" : "",
                            info.finished_turn ? ", turn finished" : "");
    }

    return text;
}

static std::string BugReport_GetUnitText() {
    const UnitInfo* const unit = GameManager_SelectedUnit.Get();

    if (!unit) {
        return "none";
    }

    return std::format("{} id {} team {} at grid square {},{} (the game shows {},{})",
                       ResourceManager_ResourceIdList[unit->GetUnitType()], unit->GetId(), unit->team, unit->grid_x,
                       unit->grid_y, unit->grid_x + 1, unit->grid_y + 1);
}

static std::string BugReport_GetMouseText() {
    const Point mouse = GameManager_MousePosition;

    if (mouse.x < 0 || mouse.y < 0 || mouse.x >= ResourceManager_MapSize.x || mouse.y >= ResourceManager_MapSize.y) {
        return "not on the map";
    }

    return std::format("grid square {},{} (the game shows {},{})", mouse.x, mouse.y, mouse.x + 1, mouse.y + 1);
}

/* the file name of save slot 10 for this kind of game (custom games .dta, hot seat games .hot, ...) */
static std::string BugReport_GetLoadName() {
    const auto mission = ResourceManager_GetMissionManager()->GetMission();

    return SaveLoad_GetSaveFileName(mission ? mission->GetCategory() : MISSION_CATEGORY_CUSTOM, 10);
}

static std::string BugReport_GetInfoText(const std::string& number, const std::string& save_text) {
    const int32_t world = ResourceManager_GetSettings()->GetNumericValue("world");
    const std::time_t now = std::time(nullptr);
    char date[64]{};

    std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", std::localtime(&now));

    const std::string version = BugReport_GetVersionText();

    /* what a turn that does not end waits for (bug report 013) */
    const std::string end_turn_wait = GameManager_DescribeEndTurnWait();
    const std::string save_wait = SaveQueue_DescribeWait();
    const std::string task_events = Access_DescribeTaskEvents(8);

    return std::format(
        "Bug report {}\n"
        "Game version: {}\n"
        "Date and time: {}\n"
        "Turn: {}\n"
        "Map: {} (world {})\n"
        "Map size: {} x {}\n"
        "Play mode: {}{}\n"
        "Active team: {}\n"
        "Game state: {}{}\n"
        "A save would wait for: {}\n"
        "Units the end of the turn waits for: {}\n"
        "Teams:\n{}"
        "Selected unit: {}\n"
        "Mouse position: {}\n"
        "Game file: {}\n"
        "To load it: copy game.dta to the save folder as {} and load that slot from the Files menu\n"
        "\n"
        "Describe what went wrong here:\n",
        number, version, date, GameManager_TurnCounter, CustomMaps_GetWorldTitle(world), world,
        ResourceManager_MapSize.x, ResourceManager_MapSize.y, BugReport_GetPlayModeName(),
        Remote_IsNetworkGame ? ", network game" : "", GameManager_ActiveTurnTeam,
        static_cast<int32_t>(GameManager_GameState), end_turn_wait.empty() ? "" : ", end of turn: " + end_turn_wait,
        save_wait.empty() ? "nothing" : save_wait, task_events.empty() ? "none" : task_events, BugReport_GetTeamsText(),
        BugReport_GetUnitText(), BugReport_GetMouseText(), save_text, BugReport_GetLoadName());
}

/* copies a file of the game folder if it exists; a file that cannot be copied is noted in \p notes */
static void BugReport_CopyLog(const std::filesystem::path& folder, const char* name, std::string& notes) {
    const auto source = (ResourceManager_FilePathGamePref / name).lexically_normal();
    std::error_code ec;

    if (!std::filesystem::exists(source, ec)) {
        return;
    }

    std::filesystem::copy_file(source, folder / name, std::filesystem::copy_options::overwrite_existing, ec);

    if (ec) {
        notes += std::format("{} was not copied: {}\n", name, ec.message());
    }
}

/* a modeless message box with the text of the language entry \p format, which has %s for \p first and \p second */
static void BugReport_ShowMessage(const char* format, const char* first, const char* second,
                                  const MessageBoxStyle style) {
    char text[1024];

    snprintf(text, sizeof(text), format, first, second ? second : "");

    MessageManager_DrawMessage(text, style, MESSAGE_BOX_MODELESS);
}

/* on the map, also while the computer players play (the save waits for the player's turn then) */
bool BugReport_IsAvailable() {
    return GameManager_GameState == GAME_STATE_8_IN_GAME || GameManager_GameState == GAME_STATE_9_END_TURN;
}

void BugReport_Create() {
    std::filesystem::path folder;
    std::string error;
    const auto base = (ResourceManager_FilePathGamePref / "bugreports").lexically_normal();
    const int32_t number = BugReportFolder_Create(base, folder, error);

    if (number == 0) {
        SDL_Log("Bug report: %s", error.c_str());

        BugReport_ShowMessage(_(de19), error.c_str(), nullptr, MESSAGE_BOX_WARNING);

        return;
    }

    const std::string number_text = BugReportFolder_FormatNumber(number);
    std::string notes;

    /* the screen first, before any message box */
    if (!Svga_CaptureScreen((folder / "screen.bmp").string().c_str())) {
        notes += "screen.bmp was not written.\n";
    }

    std::string save_text;

    if (Remote_IsNetworkGame) {
        save_text = "not saved, a network game";

    } else if (!GameManager_IsMainMenuEnabled) {
        save_text = "not saved, the computer players were playing (press the key again in your turn for a save)";

    } else {
        /* the save is written at once, also when the units are busy, which a bug may well be about */
        const bool is_safe = SaveQueue_IsSafeToSave();
        const std::string file_name = std::format("bugreports/{}/game.dta", number_text);

        SaveLoadMenu_Save(file_name.c_str(), std::format("Bug report {}", number_text).c_str(), false);

        std::error_code ec;

        if (std::filesystem::exists(folder / "game.dta", ec)) {
            save_text = is_safe ? "game.dta" : "game.dta (saved while computer players or units were busy)";

        } else {
            save_text = "game.dta was not written";
            notes += "game.dta was not written.\n";
        }
    }

    /* stdout.txt writes every line through (unit buffered) and ai_log.txt flushes every entry, both can be copied as
     * they are
     */
    for (const char* name : {"stdout.txt", "ai_log.txt", "ai_log.prev.txt", "settings.json"}) {
        BugReport_CopyLog(folder, name, notes);
    }

    {
        std::ofstream info(folder / "info.txt", std::ios::binary | std::ios::trunc);

        info << BugReport_GetInfoText(number_text, save_text) << notes;

        if (!info.good()) {
            error = (folder / "info.txt").string() + ": write error";
        }
    }

    SDL_Log("Bug report %s written to %s", number_text.c_str(), folder.string().c_str());

    if (error.empty()) {
        BugReport_ShowMessage(_(de18), number_text.c_str(), folder.string().c_str(), MESSAGE_BOX_INFO);

    } else {
        BugReport_ShowMessage(_(de19), error.c_str(), nullptr, MESSAGE_BOX_WARNING);
    }
}

void BugReport_CheckCrashOnStartup() {
    static bool checked = false;

    if (checked || Autoplay_IsOn()) {
        return;
    }

    checked = true;

    const auto settings = ResourceManager_GetSettings();

    if (!settings || !settings->GetNumericValue("crash_report_prompt", 1)) {
        return;
    }

    const auto crashes_dir = (ResourceManager_FilePathGamePref / "crashes").lexically_normal();
    std::error_code ec;

    if (!std::filesystem::exists(crashes_dir, ec) || !std::filesystem::is_directory(crashes_dir, ec)) {
        return;
    }

    std::filesystem::path newest_path;
    std::string newest_name;
    const auto current_report = CrashReporter_GetReportPath().lexically_normal();

    for (const auto& entry : std::filesystem::directory_iterator(crashes_dir, ec)) {
        if (ec) {
            break;
        }

        if (!entry.is_regular_file(ec) || ec) {
            ec.clear();
            continue;
        }

        const auto path = entry.path().lexically_normal();

        if (path == current_report || path.extension() != ".txt") {
            continue;
        }

        const std::string name = path.filename().string();

        if (newest_name.empty() || name > newest_name) {
            newest_name = name;
            newest_path = path;
        }
    }

    if (newest_name.empty()) {
        return;
    }

    const std::string last_seen = settings->GetStringValue("last_seen_crash", "");

    if (!last_seen.empty() && newest_name <= last_seen) {
        return;
    }

    /* mark as seen immediately so we ask at most once per crash, whether the user accepts or declines */
    settings->SetStringValue("last_seen_crash", newest_name);
    static_cast<void>(settings->Save());

    char prompt_text[512];
    SDL_snprintf(prompt_text, sizeof(prompt_text), _(df0b), newest_name.c_str());

    if (!OKCancelMenu_Menu(prompt_text)) {
        return;
    }

    std::filesystem::path folder;
    std::string error;
    const auto base = (ResourceManager_FilePathGamePref / "bugreports").lexically_normal();
    const int32_t number = BugReportFolder_Create(base, folder, error);

    if (number == 0) {
        SDL_Log("Crash bug report: %s", error.c_str());

        char err_text[512];
        SDL_snprintf(err_text, sizeof(err_text), _(de19), error.c_str());
        DialogMenu dialog(err_text, false);
        dialog.Run();

        return;
    }

    const std::string number_text = BugReportFolder_FormatNumber(number);
    std::string notes;

    std::filesystem::copy_file(newest_path, folder / newest_name, std::filesystem::copy_options::overwrite_existing, ec);

    if (ec) {
        notes += std::format("{} was not copied: {}\n", newest_name, ec.message());
        ec.clear();
    }

    for (const char* name : {"stdout.txt", "ai_log.txt", "ai_log.prev.txt", "settings.json"}) {
        BugReport_CopyLog(folder, name, notes);
    }

    /* read the opening summary lines of the crash report to show in the dialog */
    std::string crash_preview;
    {
        std::ifstream crash_in(newest_path);
        std::string line;
        int32_t lines_read = 0;

        while (lines_read < 12 && std::getline(crash_in, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }

            crash_preview += line;
            crash_preview += '\n';
            ++lines_read;
        }
    }

    {
        std::ofstream info(folder / "info.txt", std::ios::binary | std::ios::trunc);
        const std::time_t now = std::time(nullptr);
        std::tm local_time{};

#ifdef _WIN32
        localtime_s(&local_time, &now);
#else
        localtime_r(&now, &local_time);
#endif
        char timestamp[32]{};
        std::strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &local_time);

        info << std::format(
            "Bug report {} (from crash)\n"
            "Game version: {}\n"
            "Date and time: {}\n"
            "Crash file: {}\n"
            "{}"
            "\nDescribe what went wrong here:\n",
            number_text, BugReport_GetVersionText(), timestamp, newest_name, notes);

        if (!info.good()) {
            error = (folder / "info.txt").string() + ": write error";
        }
    }

    SDL_Log("Crash bug report %s written to %s", number_text.c_str(), folder.string().c_str());

    if (error.empty()) {
        std::string summary;
        char header[1024];

        SDL_snprintf(header, sizeof(header), _(df0c), number_text.c_str(), folder.string().c_str(),
                     newest_name.c_str());
        summary = header;

        if (!crash_preview.empty()) {
            summary += "\n\n";
            summary += crash_preview;
        }

        DialogMenu dialog(summary.c_str(), false);
        dialog.Run();

    } else {
        char err_text[512];
        SDL_snprintf(err_text, sizeof(err_text), _(de19), error.c_str());
        DialogMenu dialog(err_text, false);
        dialog.Run();
    }
}
