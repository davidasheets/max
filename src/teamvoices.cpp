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

#include "teamvoices.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <cstdio>
#include <filesystem>
#include <format>
#include <string>
#include <vector>

#include "enums.hpp"
#include "resource_manager.hpp"
#include "sound_manager.hpp"

struct TeamVoiceInfo {
    /* the file name part after team<n>-<color>- */
    const char* name;
    int32_t variants;
    /* the voice group of team 1 and the resource ID distance between the groups of two teams */
    ResourceID first_id;
    ResourceID last_id;
    int32_t team_step;
};

static constexpr std::array<TeamVoiceInfo, TEAM_VOICE_COUNT> TeamVoices_Info{{
    {"left-game", 2, V_M025, V_F026, 4},
    {"eco-sphere", 1, V_M098, V_F098, 2},
    {"lead", 1, V_M118, V_F118, 2},
    {"ended-turn", 1, V_M279, V_F279, 2},
}};

static constexpr std::array<const char*, PLAYER_TEAM_ALIEN - PLAYER_TEAM_LEGACY_COUNT> TeamVoices_Colors{
    "yellow", "orange", "purple", "indigo"};

/* the first folder that has the file: game data, user folder, game folder */
static std::filesystem::path TeamVoices_FindFile(const std::string& name) {
    for (const auto type : {ResourceType_GameData, ResourceType_GamePref, ResourceType_GameBase}) {
        std::filesystem::path path;
        FILE* const fp = ResourceManager_OpenFileResource(name, type, "rb", &path);

        if (fp) {
            fclose(fp);

            return path;
        }
    }

    return {};
}

void TeamVoices_Play(uint16_t team, TeamVoice voice) {
    if (voice < 0 || voice >= TEAM_VOICE_COUNT || team >= PLAYER_TEAM_ALIEN) {
        return;
    }

    const auto& info = TeamVoices_Info[voice];

    if (team < PLAYER_TEAM_LEGACY_COUNT) {
        /* the voices of the original game */
        const int32_t offset = team * info.team_step;

        ResourceManager_GetSoundManager().PlayVoice(static_cast<ResourceID>(info.first_id + offset),
                                                    static_cast<ResourceID>(info.last_id + offset));

        return;
    }

    std::vector<std::filesystem::path> files;

    for (int32_t variant = 1; variant <= info.variants; ++variant) {
        std::string name =
            std::format("team{}-{}-{}", team + 1, TeamVoices_Colors[team - PLAYER_TEAM_LEGACY_COUNT], info.name);

        if (info.variants > 1) {
            name += std::format("-{}", variant);
        }

        auto path = TeamVoices_FindFile(name + ".wav");

        if (!path.empty()) {
            files.push_back(path);
        }
    }

    if (files.empty()) {
        return;
    }

    /* the wording is chosen without the game's random numbers: whether the files exist differs between computers and
     * must not change the course of a network game
     */
    const auto& file = files[files.size() > 1 ? SDL_rand(static_cast<Sint32>(files.size())) : 0];

    SDL_Log("Team voice: team %i plays %s.", team + 1, file.filename().string().c_str());

    ResourceManager_GetSoundManager().PlayVoiceFile(file, info.first_id);
}
