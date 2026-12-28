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

#include "aisettingsmenu.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <format>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ai.hpp"
#include "aicommander.hpp"
#include "aidifficulty.hpp"
#include "aieconomy.hpp"
#include "ailoadout.hpp"
#include "aiplayer.hpp"
#include "airesearch.hpp"
#include "aiteams.hpp"
#include "button.hpp"
#include "cargomenu.hpp"
#include "chooseplayermenu.hpp"
#include "color.h"
#include "colorpalette.hpp"
#include "cursor.hpp"
#include "enums.hpp"
#include "game_manager.hpp"
#include "gameruleshandler.hpp"
#include "grbuf.h"
#include "image.hpp"
#include "input.h"
#include "loadout.hpp"
#include "menu.hpp"
#include "missionmanager.hpp"
#include "mouse.h"
#include "mouseevent.hpp"
#include "mousewheel.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "settingslayout.hpp"
#include "settingspages.hpp"
#include "teammissionsupplies.hpp"
#include "text.hpp"
#include "textedit.hpp"
#include "units_manager.hpp"
#include "window.hpp"
#include "window_manager.hpp"

namespace {

struct AiEconomyRows {
    using Config = AiEconomyConfig;
    using TeamConfigs = AiEconomyTeamConfigs;

    static constexpr int32_t RowCount{AI_ECONOMY_COUNT};
    static constexpr int32_t PresetCount{AI_ECONOMY_PRESET_COUNT};

    /* groups of related rows in two columns */
    static constexpr int32_t ColumnCount{2};
    static constexpr int32_t HelpLines{6};
    static std::vector<AiEconomyGroup> GetGroups() { return AiEconomy_GetGroups(); }

    static const char* GetTitle() { return _(d730); }
    static const char* GetLabel(int32_t row) { return AiEconomy_GetValueName(row); }

    static std::string GetText(const Config& config, int32_t row) {
        return AiEconomy_GetValueText(row, config.values[row]);
    }

    static const char* GetDescription(const Config& config, int32_t row) { return AiEconomy_GetValueDescription(row); }
    static int32_t GetValue(const Config& config, int32_t row) { return config.values[row]; }
    static std::pair<int32_t, int32_t> GetRange(int32_t row) {
        return {AiEconomy_GetValueInfo(row).minimum, AiEconomy_GetValueInfo(row).maximum};
    }

    static void SetValue(Config& config, int32_t row, int32_t value) {
        const auto& info = AiEconomy_GetValueInfo(row);

        config.values[row] = std::clamp(value, info.minimum, info.maximum);

        /* the eco-sphere share is 0 (by strategy) or 2 and more */
        if (row == AI_ECONOMY_ECOSPHERE_RATIO && config.values[row] == 1) {
            config.values[row] = 2;
        }

        /* giving up a repair is Off or after 2 and more turns */
        if (row == AI_ECONOMY_REPAIR_GIVEUP && config.values[row] == 1) {
            config.values[row] = 2;
        }

        /* the attack margin, attack gathering and factory spare take only their listed values */
        config.values[row] = AiEconomy_SnapChoiceValue(row, config.values[row]);
    }

    static bool IsChoice(int32_t row) { return row == AI_ECONOMY_BUILD_SPEED || IsSwitch(row); }
    static bool IsSwitch(int32_t row) { return AiEconomy_IsSwitch(row); }

    static void Step(Config& config, int32_t row, int32_t direction) {
        const auto& info = AiEconomy_GetValueInfo(row);

        if (IsChoice(row)) {
            const int32_t count = info.maximum - info.minimum + 1;

            config.values[row] = info.minimum + (config.values[row] - info.minimum + direction + count) % count;

        } else if (row == AI_ECONOMY_ATTACK_MARGIN || row == AI_ECONOMY_ATTACK_GATHER ||
                   row == AI_ECONOMY_FACTORY_SPARE) {
            config.values[row] = AiEconomy_StepChoiceValue(row, config.values[row], direction);

        } else if ((row == AI_ECONOMY_ECOSPHERE_RATIO || row == AI_ECONOMY_REPAIR_GIVEUP) &&
                   config.values[row] + direction == 1) {
            /* 1 is skipped: Off (by strategy) is followed by 2 */
            config.values[row] = direction > 0 ? 2 : 0;

        } else {
            SetValue(config, row, config.values[row] + direction * info.step);
        }
    }

    static void RestoreDefaults(Config& config, bool in_game) {
        config = in_game ? AiEconomy_GetSettingsConfig(AI_TEAMS_ALL) : AiEconomy_GetDefaultConfig();

        /* new games start with the build speed of the strategy, the built-in value is for games without the value */
        if (!in_game) {
            config.values[AI_ECONOMY_BUILD_SPEED] = AI_BUILD_SPEED_BY_STRATEGY;
        }
    }

    static int32_t FindPreset(const Config& config) { return AiEconomy_FindPreset(config); }
    static const char* GetPresetName(int32_t preset) { return AiEconomy_GetPresetName(preset); }
    static const char* GetPresetDescription(int32_t preset) { return AiEconomy_GetPresetDescription(preset); }
    /* a preset keeps the build speed of the team */
    static void ApplyPreset(Config& config, int32_t preset) { config = AiEconomy_ApplyPreset(config, preset); }
};

/* The rows of the AI research weights, one for each research topic. */
struct AiResearchRows {
    using Config = AiResearchConfig;
    using TeamConfigs = AiResearchTeamConfigs;

    static constexpr int32_t RowCount{AI_RESEARCH_COUNT};
    static constexpr int32_t PresetCount{AI_RESEARCH_PRESET_COUNT};

    /* one group with the values in order */
    static constexpr int32_t ColumnCount{1};
    static constexpr int32_t HelpLines{4};

    static const char* GetTitle() { return _(d878); }
    static const char* GetLabel(int32_t row) { return AiResearch_GetValueName(row); }

    static std::string GetText(const Config& config, int32_t row) {
        return AiResearch_GetValueText(row, config.values[row]);
    }

    static const char* GetDescription(const Config& config, int32_t row) { return AiResearch_GetValueDescription(row); }
    static int32_t GetValue(const Config& config, int32_t row) { return config.values[row]; }
    static std::pair<int32_t, int32_t> GetRange(int32_t row) {
        return {AiResearch_GetValueInfo(row).minimum, AiResearch_GetValueInfo(row).maximum};
    }

    static void SetValue(Config& config, int32_t row, int32_t value) {
        const auto& info = AiResearch_GetValueInfo(row);

        config.values[row] = std::clamp(value, info.minimum, info.maximum);
    }

    static bool IsChoice(int32_t row) { return false; }
    static bool IsSwitch(int32_t row) { return false; }

    static void Step(Config& config, int32_t row, int32_t direction) {
        SetValue(config, row, config.values[row] + direction * AiResearch_GetValueInfo(row).step);
    }

    static void RestoreDefaults(Config& config, bool in_game) {
        config = in_game ? AiResearch_GetSettingsConfig(AI_TEAMS_ALL) : AiResearch_GetDefaultConfig();
    }

    static int32_t FindPreset(const Config& config) { return AiResearch_FindPreset(config); }
    static const char* GetPresetName(int32_t preset) { return AiResearch_GetPresetName(preset); }
    static const char* GetPresetDescription(int32_t preset) { return AiResearch_GetPresetDescription(preset); }
    static void ApplyPreset(Config& config, int32_t preset) { config = AiResearch_GetPresetConfig(preset); }
};

/* The values of all computer players and of single teams. With more than one team to choose from, a tab picks whose
 * values the rows show. A team without values of its own shows those of all computer players dimmed, changing one of
 * them gives the team a copy of its own. Values that have presets get a Preset row first: the arrows step through the
 * presets, Custom is shown while the values match none.
 */
template <typename Rows>
class AiTeamSettingsModel : public SettingsDialogModel {
    using Config = typename Rows::Config;

    static constexpr int32_t PresetRow{0};
    static constexpr int32_t FirstValueRow{1};

    std::vector<int32_t> teams;
    size_t team_index{0};
    /* the value of each row below the preset row */
    std::vector<int32_t> row_values;
    std::vector<SettingsGroup> groups;

    [[nodiscard]] int32_t GetTeam() const { return teams[team_index]; }
    [[nodiscard]] int32_t GetValueRow(int32_t row) const { return row_values[row - FirstValueRow]; }
    [[nodiscard]] int32_t FindPreset() const { return Rows::FindPreset(GetConfig()); }

    /* a team gets values of its own, all computer players change their shared values */
    void ApplyPreset(int32_t preset) {
        Rows::ApplyPreset(GetWritableConfig(), std::clamp(preset, 0, Rows::PresetCount - 1));
    }
    [[nodiscard]] bool HasOwnValues() const { return AiTeams_IsTeam(GetTeam()) && configs.teams[GetTeam()]; }

    [[nodiscard]] const Config& GetConfig() const { return HasOwnValues() ? *configs.teams[GetTeam()] : configs.all; }

    Config& GetWritableConfig() {
        const int32_t team = GetTeam();

        if (!AiTeams_IsTeam(team)) {
            return configs.all;
        }

        if (!configs.teams[team]) {
            configs.teams[team] = configs.all;
        }

        return *configs.teams[team];
    }

public:
    typename Rows::TeamConfigs configs;

    /* \p choices are the teams that can get values of their own */
    AiTeamSettingsModel(const typename Rows::TeamConfigs& configs, const std::vector<int32_t>& choices)
        : configs(configs) {
        teams.push_back(AI_TEAMS_ALL);
        teams.insert(teams.end(), choices.begin(), choices.end());

        if constexpr (Rows::ColumnCount > 1) {
            groups.push_back({std::string(), 0, 1});

            for (const auto& group : Rows::GetGroups()) {
                groups.push_back({group.name, group.column, static_cast<int32_t>(group.values.size())});
                row_values.insert(row_values.end(), group.values.begin(), group.values.end());
            }

        } else {
            groups.push_back({std::string(), 0, FirstValueRow + Rows::RowCount});

            for (int32_t value = 0; value < Rows::RowCount; ++value) {
                row_values.push_back(value);
            }
        }
    }

    [[nodiscard]] const char* GetTitle() const override { return Rows::GetTitle(); }

    [[nodiscard]] int32_t GetTabCount() const override {
        return teams.size() > 1 ? static_cast<int32_t>(teams.size()) : 0;
    }
    [[nodiscard]] int32_t GetTab() const override { return static_cast<int32_t>(team_index); }
    void SetTab(int32_t tab) override {
        team_index = static_cast<size_t>(std::clamp(tab, 0, static_cast<int32_t>(teams.size()) - 1));
    }
    [[nodiscard]] std::string GetTabName(int32_t tab) const override {
        return AiTeams_IsTeam(teams[tab]) ? std::format("{}: {}", teams[tab] + 1, menu_get_team_color_name(teams[tab]))
                                          : std::string(_(e2fb));
    }
    /* the team number, as on the screens before the game */
    [[nodiscard]] std::string GetShortTabName(int32_t tab) const override {
        return AiTeams_IsTeam(teams[tab]) ? std::format("{}", teams[tab] + 1) : std::string(_(e2fb));
    }
    /* team colors such as blue are hard to read as text */
    [[nodiscard]] int32_t GetTabColor(int32_t tab) const override {
        return AiTeams_IsTeam(teams[tab]) ? ResourceManager_GetTeamDisplayColor(teams[tab]) : -1;
    }
    [[nodiscard]] const char* GetTabDescription() const override {
        return !AiTeams_IsTeam(GetTeam()) ? _(d752) : HasOwnValues() ? _(d753) : _(d754);
    }

    [[nodiscard]] std::vector<SettingsGroup> GetGroups(int32_t tab) const override { return groups; }
    [[nodiscard]] int32_t GetColumnCount() const override { return Rows::ColumnCount; }
    [[nodiscard]] int32_t GetHelpLines() const override { return Rows::HelpLines; }
    [[nodiscard]] int32_t GetRowCount() const override {
        return FirstValueRow + static_cast<int32_t>(row_values.size());
    }

    [[nodiscard]] const char* GetLabel(int32_t row) const override {
        return row == PresetRow ? _(d78d) : Rows::GetLabel(GetValueRow(row));
    }

    [[nodiscard]] std::string GetText(int32_t row) const override {
        if (row == PresetRow) {
            const int32_t preset = FindPreset();

            return preset >= 0 ? Rows::GetPresetName(preset) : _(d85a);
        }

        return Rows::GetText(GetConfig(), GetValueRow(row));
    }

    [[nodiscard]] std::vector<std::string> GetTexts(int32_t row) const override {
        std::vector<std::string> result{GetText(row)};

        if (row == PresetRow) {
            result.emplace_back(_(d85a));

            for (int32_t preset = 0; preset < Rows::PresetCount; ++preset) {
                result.emplace_back(Rows::GetPresetName(preset));
            }

        } else {
            const int32_t value_row = GetValueRow(row);
            const auto [minimum, maximum] = Rows::GetRange(value_row);
            Config config = GetConfig();

            /* all values of a choice, the lowest and the highest one of a number */
            for (int32_t value = minimum; value <= maximum; ++value) {
                if (Rows::IsChoice(value_row) || value == minimum || value == maximum) {
                    Rows::SetValue(config, value_row, value);
                    result.push_back(Rows::GetText(config, value_row));
                }
            }
        }

        return result;
    }

    [[nodiscard]] const char* GetDescription(int32_t row) const override {
        if (row == PresetRow) {
            const int32_t preset = FindPreset();

            return preset >= 0 ? Rows::GetPresetDescription(preset) : _(d85b);
        }

        return Rows::GetDescription(GetConfig(), GetValueRow(row));
    }

    [[nodiscard]] int32_t GetValue(int32_t row) const override {
        return row == PresetRow ? FindPreset() : Rows::GetValue(GetConfig(), GetValueRow(row));
    }

    void SetValue(int32_t row, int32_t value) override {
        if (row == PresetRow) {
            ApplyPreset(value);

        } else {
            Rows::SetValue(GetWritableConfig(), GetValueRow(row), value);
        }
    }

    [[nodiscard]] bool IsSwitch(int32_t row) const override {
        return row != PresetRow && Rows::IsSwitch(GetValueRow(row));
    }

    [[nodiscard]] bool IsChoice(int32_t row) const override {
        return row == PresetRow || Rows::IsChoice(GetValueRow(row));
    }

    [[nodiscard]] bool IsActive(int32_t row) const override {
        return row == PresetRow || !AiTeams_IsTeam(GetTeam()) || HasOwnValues();
    }

    void Step(int32_t row, int32_t direction) override {
        if (row == PresetRow) {
            const int32_t current = FindPreset();

            /* from Custom the arrows go to the first or the last preset */
            ApplyPreset(current < 0 ? (direction > 0 ? 0 : Rows::PresetCount - 1)
                                    : (current + direction + Rows::PresetCount) % Rows::PresetCount);

        } else {
            Rows::Step(GetWritableConfig(), GetValueRow(row), direction);
        }
    }

    /* a team goes back to the values of all computer players */
    void RestoreDefaults(bool in_game) override {
        if (AiTeams_IsTeam(GetTeam())) {
            configs.teams[GetTeam()].reset();

        } else {
            Rows::RestoreDefaults(configs.all, in_game);
        }
    }
};

/* The strategy of every computer player of the running game, a row per team. The clan of a team cannot change in a
 * game, it is shown with the team. A strategy cannot go back to Auto once the computer player has played its first
 * turn, so the rows cycle through the strategies only.
 */
class AiStrategyModel : public SettingsDialogModel {
    struct Entry {
        int32_t team;
        int32_t strategy;
        int32_t original;
        std::string label;
        std::string description;
    };

    std::vector<Entry> entries;

public:
    AiStrategyModel() {
        const auto clans = ResourceManager_GetClans();

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
            if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_COMPUTER) {
                continue;
            }

            const int32_t clan = UnitsManager_TeamInfo[team].team_clan;
            std::string clan_name;

            if (clans && clan > TEAM_CLAN_RANDOM) {
                clan_name = clans->GetName(ResourceManager_GetClanID(static_cast<TeamClanType>(clan)));
            }

            if (clan_name.empty()) {
                clan_name = "-";
            }

            const int32_t strategy = AiPlayer_Teams[team].GetStrategy();

            entries.push_back({team, strategy, strategy,
                               std::format("{}: {}", menu_get_team_color_name(team), clan_name),
                               std::format("{} {}, {}. {}", _(d751), team + 1, clan_name, _(d783))});
        }
    }

    /* gives the changed strategies to the computer players */
    void Apply() const {
        for (const auto& entry : entries) {
            if (entry.strategy != entry.original) {
                AiPlayer_Teams[entry.team].SetStrategy(entry.strategy);

                /* Fortress comes with its own economy and research, as values of the game for this team only. Other
                 * strategies leave the values alone, and the AI dialogs can change them again. */
                if (entry.strategy == AI_STRATEGY_FORTRESS) {
                    AiEconomyTeamConfigs economy = AiEconomy_GetTeamConfigs();
                    AiResearchTeamConfigs research = AiResearch_GetTeamConfigs();

                    economy.teams[entry.team] =
                        AiEconomy_ApplyPreset(economy.teams[entry.team] ? *economy.teams[entry.team] : economy.all,
                                              AI_ECONOMY_PRESET_FORTRESS);
                    research.teams[entry.team] = AiResearch_GetPresetConfig(AI_RESEARCH_PRESET_ARMOURED);

                    AiEconomy_SetTeamConfigs(economy);
                    AiResearch_SetTeamConfigs(research);
                    AiCommander_ApplyStrategyProfile(entry.team, entry.strategy, false);

                } else {
                    AiCommander_ApplyStrategyProfile(entry.team, AiPlayer_Teams[entry.team].GetStrategy(), true);
                }
            }
        }
    }

    [[nodiscard]] const char* GetTitle() const override { return _(d780); }
    [[nodiscard]] int32_t GetRowCount() const override { return static_cast<int32_t>(entries.size()); }
    [[nodiscard]] const char* GetLabel(int32_t row) const override { return entries[row].label.c_str(); }

    [[nodiscard]] std::string GetText(int32_t row) const override {
        return ChoosePlayerMenu_GetStrategyName(entries[row].strategy);
    }

    [[nodiscard]] const char* GetDescription(int32_t row) const override { return entries[row].description.c_str(); }
    [[nodiscard]] int32_t GetValue(int32_t row) const override { return entries[row].strategy; }

    void SetValue(int32_t row, int32_t value) override {
        entries[row].strategy = std::clamp(value, static_cast<int32_t>(AI_STRATEGY_RANDOM), AI_STRATEGY_MAX - 1);
    }

    [[nodiscard]] bool IsChoice(int32_t row) const override { return true; }

    [[nodiscard]] int32_t GetSwatchColor(int32_t row) const override {
        return ResourceManager_GetTeamDisplayColor(entries[row].team);
    }

    [[nodiscard]] const char* GetRestoreCaption() const override { return _(d781); }

    [[nodiscard]] std::vector<std::string> GetTexts(int32_t row) const override {
        std::vector<std::string> result;

        for (int32_t strategy = AI_STRATEGY_RANDOM; strategy < AI_STRATEGY_MAX; ++strategy) {
            result.emplace_back(ChoosePlayerMenu_GetStrategyName(strategy));
        }

        return result;
    }

    void Step(int32_t row, int32_t direction) override {
        const int32_t count = AI_STRATEGY_MAX - 1;
        int32_t& strategy = entries[row].strategy;

        if (strategy == AI_STRATEGY_RANDOM) {
            strategy = direction > 0 ? 1 : count;

        } else {
            strategy = 1 + (strategy - 1 + direction + count) % count;
        }
    }

    /* back to the strategies the dialog was opened with */
    void RestoreDefaults(bool in_game) override {
        for (auto& entry : entries) {
            entry.strategy = entry.original;
        }
    }
};

/* The level of the computer players of the running game: a row for all of them (the level of the game) and one for each
 * team, which can have a level of its own or follow the game. The new values are in force from the next computer turn
 * and saved with the game. Campaign and network games keep the values they started with.
 *
 * Outside a game (More Preferences from the main menu, AI on the Options Menu) there are no computer players: the
 * dialog has only the row of all computers, which is the setting "opponent" the next game starts with. The cheating
 * level went with the klei1984 merge (item 268).
 */
class AiDifficultyModel : public SettingsDialogModel {
    struct Entry {
        /* AI_TEAMS_ALL for the level of the game */
        int32_t team;
        int32_t level;
        int32_t original;
        std::string label;
    };

    std::vector<Entry> entries;
    const bool in_game;
    const bool locked;

    [[nodiscard]] bool IsAll(int32_t row) const { return !AiTeams_IsTeam(entries[row].team); }

    /* the game's level has no "Game" choice, a team's has it first */
    [[nodiscard]] int32_t GetChoiceCount(int32_t row) const { return AI_DIFFICULTY_LEVEL_COUNT + (IsAll(row) ? 0 : 1); }

    [[nodiscard]] std::string GetLevelText(int32_t row, int32_t level) const {
        /* the level of the game that the team follows */
        return level == AI_DIFFICULTY_GAME
                   ? std::format("{} ({})", _(dee8), AiDifficulty_GetLevelName(entries[0].level))
                   : std::string(AiDifficulty_GetLevelName(level));
    }

public:
    explicit AiDifficultyModel(bool in_game) : in_game(in_game), locked(in_game && !Ai_IsCustomGameSetup()) {
        entries.push_back({AI_TEAMS_ALL, AiDifficulty_GetGameLevel(), AiDifficulty_GetGameLevel(), _(d750)});

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
            if (in_game && UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
                const int32_t level = AiDifficulty_GetTeamLevel(team);

                entries.push_back(
                    {team, level, level, std::format("{} {}: {}", _(d751), team + 1, menu_get_team_color_name(team))});
            }
        }
    }

    [[nodiscard]] int32_t GetComputerCount() const { return static_cast<int32_t>(entries.size()) - 1; }

    /* gives the changed values to the game, or to the settings of the next game outside a game */
    void Apply() const {
        if (locked) {
            return;
        }

        for (const auto& entry : entries) {
            if (entry.level == entry.original) {
                continue;
            }

            if (AiTeams_IsTeam(entry.team)) {
                AiDifficulty_SetTeamLevel(entry.team, entry.level);

            } else {
                AiDifficulty_SetGameLevel(entry.level);
            }
        }
    }

    [[nodiscard]] const char* GetTitle() const override { return _(deef); }
    [[nodiscard]] int32_t GetRowCount() const override { return static_cast<int32_t>(entries.size()); }
    [[nodiscard]] const char* GetLabel(int32_t row) const override { return entries[row].label.c_str(); }
    [[nodiscard]] std::string GetText(int32_t row) const override { return GetLevelText(row, entries[row].level); }

    [[nodiscard]] std::vector<std::string> GetTexts(int32_t row) const override {
        std::vector<std::string> result;

        for (int32_t level = 0; level < AI_DIFFICULTY_LEVEL_COUNT; ++level) {
            result.emplace_back(AiDifficulty_GetLevelName(level));

            if (!IsAll(row)) {
                result.push_back(std::format("{} ({})", _(dee8), AiDifficulty_GetLevelName(level)));
            }
        }

        return result;
    }

    [[nodiscard]] const char* GetDescription(int32_t row) const override {
        return locked ? _(def5) : IsAll(row) ? _(def1) : _(def2);
    }

    /* the level of a team as a choice (0 is Game) */
    [[nodiscard]] int32_t GetValue(int32_t row) const override {
        return IsAll(row) ? entries[row].level : AiDifficulty_ToChoice(entries[row].level);
    }

    void SetValue(int32_t row, int32_t value) override {
        value = std::clamp(value, 0, GetChoiceCount(row) - 1);
        entries[row].level = IsAll(row) ? value : AiDifficulty_FromChoice(value);
    }

    [[nodiscard]] bool IsChoice(int32_t row) const override { return true; }
    [[nodiscard]] bool IsLocked(int32_t row) const override { return locked; }
    [[nodiscard]] bool IsActive(int32_t row) const override { return !locked; }
    [[nodiscard]] bool IsRestoreAvailable() const override { return !locked; }

    /* team colors such as blue are hard to read as text on black */
    [[nodiscard]] int32_t GetSwatchColor(int32_t row) const override {
        return IsAll(row) ? -1 : ResourceManager_GetTeamDisplayColor(entries[row].team);
    }

    [[nodiscard]] const char* GetRestoreCaption() const override { return _(d781); }

    void Step(int32_t row, int32_t direction) override {
        SetValue(row, (GetValue(row) + direction + GetChoiceCount(row)) % GetChoiceCount(row));
    }

    /* back to the values the dialog was opened with */
    void RestoreDefaults(bool in_game) override {
        for (auto& entry : entries) {
            entry.level = entry.original;
        }
    }
};

/* The saved loadout of every computer team of the new game (the Custom Game Menu), a row per team: "AI choice" (the
 * computer player buys for its strategy) or one of the saved loadouts.
 *
 * For a team whose clan is chosen, the dialog estimates what the loadout will spend: the credits of the game plus the
 * clan's bonus. Clans with loadout rules (Axis Inc. gets more constructors and engineers) get other free units, and
 * cargo the loadout put into free units the team does not get cannot be bought. The estimate uses the cost the
 * loadout file records. Loadouts that will be cut or leave credits unspent are flagged and listed when the dialog is
 * accepted.
 */
class AiLoadoutModel : public SettingsDialogModel {
    struct Entry {
        int32_t team;
        int32_t choice; /* 0: AI choice, n: files[n - 1] */
        std::string label;
    };

    struct Estimate {
        bool clan_known{false};
        bool readable{true};
        int32_t budget{0};
        int32_t spend{0};
        int32_t lost_cargo_credits{0}; /* credits of free-unit cargo the clan cannot use */
        bool free_units_differ{false}; /* the clan's free units are not those of the loadout */
        bool free_units_may_differ{false}; /* the clan's free units depend on the budget and may not be */
        bool free_cargo{false}; /* the loadout puts extra cargo into free units */

        [[nodiscard]] bool Over() const { return readable && spend > budget; }
        [[nodiscard]] int32_t Leftover() const { return readable ? std::max(0, budget - spend) : 0; }
    };

    std::vector<LoadoutFile> files;
    std::vector<Loadout> loadouts;
    std::vector<bool> readable;
    std::vector<Entry> entries;
    mutable std::string description;

    [[nodiscard]] Estimate GetEstimate(int32_t row) const {
        Estimate estimate;
        const auto& entry = entries[row];
        const auto settings = ResourceManager_GetSettings();

        estimate.budget = settings->GetNumericValue("start_gold");

        if (entry.choice == 0) {
            return estimate;
        }

        estimate.readable = readable[entry.choice - 1];

        if (!estimate.readable) {
            return estimate;
        }

        const Loadout& loadout = loadouts[entry.choice - 1];
        std::vector<LoadoutUnit> free_units;

        for (const auto& unit : loadout.units) {
            if (unit.free) {
                free_units.push_back(unit);
            }
        }

        estimate.spend = loadout.cost;

        const int32_t clan = settings->GetNumericValue(menu_team_computer_clan_setting[entry.team]);

        if (clan == TEAM_CLAN_RANDOM) {
            /* without a clan the free units are not known; flag cargo that depends on them */
            for (const auto& unit : free_units) {
                estimate.free_cargo |= unit.cargo > 0;
            }

            return estimate;
        }

        const std::string clan_id = ResourceManager_GetClanID(static_cast<TeamClanType>(clan));
        const auto clans = ResourceManager_GetClans();

        estimate.clan_known = true;

        if (clans) {
            estimate.budget += clans->GetCredits(clan_id);
        }

        /* The extra cargo of the free units is only bought when the team gets the same free units, in the same order,
         * as the loadout was saved with. Clans without loadout rules get the free units of the game rules, which can be
         * asked for before the game starts. Clans with loadout rules (Axis Inc.: more constructors and engineers,
         * depending on the budget) need the unit values of the team, which only exist once the game starts, so their
         * free units are taken to be the loadout's when the loadout has more free units than the rules give and was
         * saved with the same budget, and to be other ones when it has just the free units of the rules.
         */
        int32_t free_cargo_credits{0};
        std::vector<ResourceID> rule_types;
        std::vector<int32_t> rule_cargos;
        const bool has_rules = clans && clans->HasLoadoutRules(clan_id);
        bool rules_known = false;

        if (clans) {
            std::string plain_clan;

            if (!has_rules) {
                plain_clan = clan_id;

            } else {
                for (const auto& key : clans->GetClanKeys()) {
                    if (!clans->HasLoadoutRules(key)) {
                        plain_clan = key;
                        break;
                    }
                }
            }

            auto mission_manager = ResourceManager_GetMissionManager();

            if (!plain_clan.empty() && mission_manager && mission_manager->GetGameRulesHandler()) {
                TeamMissionSupplies supplies;

                supplies.team_gold = static_cast<uint16_t>(std::max(0, estimate.budget));

                if (mission_manager->GetGameRulesHandler()->GetMissionLoadout(entry.team, plain_clan, supplies)) {
                    for (uint32_t i = 0; i < supplies.units.GetCount(); ++i) {
                        rule_types.push_back(*supplies.units[i]);
                        rule_cargos.push_back(i < supplies.cargos.GetCount() ? *supplies.cargos[i] : 0);
                    }

                    rules_known = true;
                }
            }
        }

        for (size_t i = 0; i < free_units.size(); ++i) {
            const int32_t included =
                (i < rule_types.size() && rule_types[i] == free_units[i].type) ? rule_cargos[i] : 0;

            free_cargo_credits += std::max(0, free_units[i].cargo - included) / 5;
        }

        std::vector<ResourceID> free_types;

        for (const auto& unit : free_units) {
            free_types.push_back(unit.type);
        }

        if (!rules_known) {
            /* the old guess: only clans with loadout rules may get other free units */
            estimate.free_units_may_differ = has_rules;

        } else if (!has_rules) {
            estimate.free_units_differ = free_types != rule_types;

        } else if (free_types == rule_types || free_types.size() < rule_types.size()) {
            estimate.free_units_differ = true;

        } else {
            estimate.free_units_may_differ = loadout.start_gold != estimate.budget;
        }

        if (estimate.free_units_differ || estimate.free_units_may_differ) {
            estimate.lost_cargo_credits = free_cargo_credits;
        }

        /* cargo that is certainly not bought is not spent either */
        if (estimate.free_units_differ) {
            estimate.spend = std::max(0, estimate.spend - estimate.lost_cargo_credits);
        }

        return estimate;
    }

    /* the warning part of a row's description, empty if none */
    [[nodiscard]] std::string GetWarning(int32_t row) const {
        const Estimate estimate = GetEstimate(row);
        std::string text;
        char line[400];

        if (entries[row].choice == 0 || !estimate.readable) {
            return text;
        }

        if (estimate.Over()) {
            snprintf(line, sizeof(line), _(dd61), estimate.spend, estimate.budget);
            text = line;

        } else if (estimate.Leftover() > 0) {
            snprintf(line, sizeof(line), _(dd65), estimate.Leftover(), estimate.budget);
            text = line;
        }

        if (estimate.free_units_differ && estimate.lost_cargo_credits > 0) {
            snprintf(line, sizeof(line), _(dd6c), estimate.lost_cargo_credits);
            text += (text.empty() ? "" : " ") + std::string(line);

        } else if (estimate.free_units_may_differ && estimate.lost_cargo_credits > 0) {
            snprintf(line, sizeof(line), _(dd66), estimate.lost_cargo_credits);
            text += (text.empty() ? "" : " ") + std::string(line);

        } else if (!estimate.clan_known && estimate.free_cargo) {
            text += (text.empty() ? "" : " ") + std::string(_(dd67));
        }

        return text;
    }

    /* reads the saved loadouts again; the choices keep their files, \p selected_path is chosen for \p selected_row */
    void ReloadFiles(int32_t selected_row = -1, const std::filesystem::path& selected_path = {}) {
        std::vector<std::filesystem::path> chosen;

        for (const auto& entry : entries) {
            chosen.push_back(entry.choice ? files[entry.choice - 1].path : std::filesystem::path());
        }

        if (selected_row >= 0 && !selected_path.empty()) {
            chosen[selected_row] = selected_path;
        }

        files = Loadout_List();
        loadouts.clear();
        readable.clear();

        for (const auto& file : files) {
            Loadout loadout;
            std::string error;

            readable.push_back(Loadout_Load(file.path, loadout, error));
            loadouts.push_back(std::move(loadout));
        }

        for (size_t row = 0; row < entries.size(); ++row) {
            entries[row].choice = 0;

            for (size_t i = 0; i < files.size() && !chosen[row].empty(); ++i) {
                if (files[i].path.filename() == chosen[row].filename()) {
                    entries[row].choice = static_cast<int32_t>(i) + 1;
                }
            }
        }
    }

public:
    AiLoadoutModel() {
        ReloadFiles();

        const auto settings = ResourceManager_GetSettings();

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
            if (settings->GetNumericValue(menu_team_player_setting[team]) != TEAM_TYPE_COMPUTER) {
                continue;
            }

            const std::string selected = AiLoadout_GetSelected(team);
            int32_t choice = 0;

            for (size_t i = 0; i < files.size(); ++i) {
                if (files[i].path.filename().string() == selected) {
                    choice = static_cast<int32_t>(i) + 1;
                }
            }

            entries.push_back(
                {team, choice, std::format("{} {}: {}", _(d751), team + 1, menu_get_team_color_name(team))});
        }
    }

    /* stores the choices; returns the warning text if loadouts will be cut or leave credits unspent */
    std::string Apply() const {
        const auto settings = ResourceManager_GetSettings();
        std::string warnings;

        for (int32_t row = 0; row < GetRowCount(); ++row) {
            const auto& entry = entries[row];

            settings->SetStringValue(AiLoadout_GetSettingKey(entry.team),
                                     entry.choice ? files[entry.choice - 1].path.filename().string() : "");

            const std::string warning = GetWarning(row);

            if (!warning.empty()) {
                warnings +=
                    std::format("\n\n{} {}, {}: {}", _(d751), entry.team + 1, files[entry.choice - 1].name, warning);
            }
        }

        (void)settings->Save();

        return warnings.empty() ? warnings : std::string(_(dd5f)) + warnings;
    }

    [[nodiscard]] const char* GetTitle() const override { return _(dd5c); }
    [[nodiscard]] int32_t GetRowCount() const override { return static_cast<int32_t>(entries.size()); }
    [[nodiscard]] const char* GetLabel(int32_t row) const override { return entries[row].label.c_str(); }

    [[nodiscard]] std::string GetText(int32_t row) const override {
        const int32_t choice = entries[row].choice;

        return choice ? (GetWarning(row).empty() ? "" : "! ") + files[choice - 1].name : std::string(_(dd5d));
    }

    [[nodiscard]] const char* GetDescription(int32_t row) const override {
        const int32_t choice = entries[row].choice;

        if (choice == 0) {
            description = _(dd5e);

        } else if (!readable[choice - 1]) {
            description = _(dd62);

        } else {
            const Estimate estimate = GetEstimate(row);
            const std::string warning = GetWarning(row);
            char text[400];

            snprintf(text, sizeof(text), _(dd60), loadouts[choice - 1].cost, estimate.budget);
            description = warning.empty() ? std::string(text) : warning;
        }

        return description.c_str();
    }

    [[nodiscard]] int32_t GetValue(int32_t row) const override { return entries[row].choice; }

    void SetValue(int32_t row, int32_t value) override {
        entries[row].choice = std::clamp(value, 0, static_cast<int32_t>(files.size()));
    }

    [[nodiscard]] bool IsChoice(int32_t row) const override { return true; }

    [[nodiscard]] int32_t GetSwatchColor(int32_t row) const override {
        return ResourceManager_GetTeamDisplayColor(entries[row].team);
    }

    [[nodiscard]] std::vector<std::string> GetTexts(int32_t row) const override {
        std::vector<std::string> result{_(dd5d)};

        for (const auto& file : files) {
            result.push_back("! " + file.name);
        }

        return result;
    }

    [[nodiscard]] const char* GetRowActionCaption() const override { return _(dd38); }

    /* the Purchase Menu of the team's clan with the chosen loadout, or an empty one for the AI's choice; a loadout
     * saved there and kept with Done becomes the choice of the row
     */
    void RunRowAction(int32_t row) override {
        const auto& entry = entries[row];
        const int32_t clan =
            ResourceManager_GetSettings()->GetNumericValue(menu_team_computer_clan_setting[entry.team]);

        if (clan == TEAM_CLAN_RANDOM) {
            DialogMenu_Menu(_(dd6d));

            return;
        }

        const Loadout* loadout = (entry.choice && readable[entry.choice - 1]) ? &loadouts[entry.choice - 1] : nullptr;
        std::filesystem::path saved_path;

        const bool done = CargoMenu_EditLoadout(entry.team, clan, loadout, saved_path);

        /* a loadout saved and then cancelled is on the list, but not chosen */
        ReloadFiles(row, done ? saved_path : std::filesystem::path());
    }

    void Step(int32_t row, int32_t direction) override {
        const int32_t count = static_cast<int32_t>(files.size()) + 1;

        entries[row].choice = (entries[row].choice + direction + count) % count;
    }

    /* every computer player buys for its strategy */
    void RestoreDefaults(bool in_game) override {
        for (auto& entry : entries) {
            entry.choice = 0;
        }
    }
};

/* more rows than any tab has */
constexpr int32_t AiSettingsMenu_MaxRows{60};

enum : int32_t {
    AI_SETTINGS_MENU_KEY_DEFAULTS = 1000,
    AI_SETTINGS_MENU_KEY_DEFAULT_COLORS = 1001,
    AI_SETTINGS_MENU_KEY_TAB = 1010,
    AI_SETTINGS_MENU_KEY_PREVIOUS = 1100,
    AI_SETTINGS_MENU_KEY_NEXT = AI_SETTINGS_MENU_KEY_PREVIOUS + AiSettingsMenu_MaxRows,
    AI_SETTINGS_MENU_KEY_FIELD = AI_SETTINGS_MENU_KEY_NEXT + AiSettingsMenu_MaxRows,
    AI_SETTINGS_MENU_KEY_ACTION = AI_SETTINGS_MENU_KEY_FIELD + AiSettingsMenu_MaxRows,
    AI_SETTINGS_MENU_KEY_COLOR = AI_SETTINGS_MENU_KEY_ACTION + AiSettingsMenu_MaxRows,
    /* the colors of the grid */
    AI_SETTINGS_MENU_KEY_CELL = AI_SETTINGS_MENU_KEY_COLOR + AiSettingsMenu_MaxRows,
};

/* the height of the small square in the color of a team */
constexpr int32_t AiSettingsMenu_SwatchHeight{8};

/* The color button of a row, at the end of the row, and the grid of colors that a click on it opens: 8 columns and 4
 * rows of cells with 2 pixels between them, in a black box.
 */
constexpr int32_t AiSettingsMenu_GridColumns{8};
constexpr int32_t AiSettingsMenu_CellWidth{14};
constexpr int32_t AiSettingsMenu_CellHeight{12};
constexpr int32_t AiSettingsMenu_CellGap{2};
/* white in the fixed range of the palette, the light edge of the color buttons and the frame of the color in use */
constexpr int32_t AiSettingsMenu_LightColor{0xFF};
/* the colors of the texts: the values, the headings and names, and what is off or locked */
constexpr int32_t AiSettingsMenu_ValueColor{0xA2};
constexpr int32_t AiSettingsMenu_HeadingColor{COLOR_CHROME_YELLOW};
constexpr int32_t AiSettingsMenu_DimColor{COLOR_ROMAN_SILVER};
static_assert(AI_SETTINGS_MENU_KEY_CELL + 32 <= GNW_INPUT_PRESS);

/* The dialog that edits a SettingsDialogModel, in the frame of the preferences made wider. Everything is drawn again
 * when the tab changes, the window stays.
 */
class AiSettingsMenu : public Window {
    SettingsDialogModel& model;
    SettingsLayout layout;
    WindowInfo window;
    bool in_game;
    std::vector<SettingsRowParts> parts;
    /* the frame without anything on it */
    std::unique_ptr<uint8_t[]> background;
    int32_t info_row{-1};
    Button* button_ok{nullptr};
    Button* button_cancel{nullptr};
    Button* button_defaults{nullptr};
    /* only on tabs with color buttons */
    Button* button_default_colors{nullptr};
    std::vector<Button*> tab_buttons;
    std::vector<Button*> row_buttons;
    std::string info_text;
    /* the row the mouse is over, -1 for none, and whether it is over the color button of the row */
    int32_t hover_row{-1};
    bool hover_color{false};
    TextEdit* text_edit{nullptr};
    int32_t edit_row{-1};
    /* the key row that waits for a key press */
    int32_t key_row{-1};
    /* the keys that were held when a scancode capture started, only keys pressed from then on count */
    std::array<bool, SDL_SCANCODE_COUNT> held_keys{};
    char edit_buffer[12]{};
    /* the row whose color the open grid of colors sets, -1 for none, the box of the grid, what it covers and its
     * buttons
     */
    int32_t popup_row{-1};
    Rect popup_bounds{0, 0, 0, 0};
    WinID popup_window{0};
    /* where the window of the grid is on the screen */
    Rect popup_screen{0, 0, 0, 0};
    /* the grid closed on a click outside it, wait until the mouse button is let go */
    bool popup_swallow{false};
    uint64_t popup_swallow_time{0};
    /* the cells in the window of the grid */
    std::vector<Button*> popup_buttons;
    bool event_done{false};
    bool event_cancel{false};

    [[nodiscard]] int32_t GetRowCount() const { return static_cast<int32_t>(parts.size()); }
    void LoadFrame();
    void RestoreBackground(const Rect& bounds);
    /* the width of the button of each row, 0 without one */
    [[nodiscard]] int32_t GetActionWidth() const;
    void OpenTab();
    void DeleteButtons();
    void ChangeTab(int32_t tab);
    Button* CreateButton(ResourceID up, ResourceID down, const Rect& bounds, const std::string& caption,
                         int32_t r_value, ResourceID sfx, bool can_disable = false, bool is_tab = false,
                         int32_t swatch_color = -1);
    void CreateTabs();
    void CreateRowButton(const Rect& bounds, int32_t r_value, ResourceID sfx);
    void CreateRowButtons();
    void CreateMainButtons();
    void DrawSwatch(int32_t ulx, int32_t uly, int32_t color, int32_t swatch_width = SETTINGSDIALOG_SWATCH_WIDTH);
    void DrawHeadings();
    void DrawColorButton(int32_t row);
    void DrawColorGrid();
    void OpenColorGrid(int32_t row);
    void CloseColorGrid();
    void DrawRow(int32_t row);
    void DrawRows();
    void DrawInfo();
    void Redraw();
    [[nodiscard]] int32_t GetRowAt(int32_t x, int32_t y) const;
    void ProcessHover();
    void Step(int32_t row, int32_t direction);
    void StartEdit(int32_t row);
    void FinishEdit(bool accept);
    void StartKeyCapture(int32_t row);
    void FinishKeyCapture();
    bool ProcessKeyCapture(int32_t key);
    bool ProcessScancodeCapture(int32_t key);

public:
    AiSettingsMenu(SettingsDialogModel& model, bool in_game);
    ~AiSettingsMenu() override;

    bool Run();
};

AiSettingsMenu::AiSettingsMenu(SettingsDialogModel& model, bool in_game)
    : Window(0, 0, SETTINGSLAYOUT_WIDTH, static_cast<int16_t>(SettingsDialog_MakeLayout(model).height)),
      model(model),
      layout(SettingsDialog_MakeLayout(model)),
      in_game(in_game) {
    Rect area = WindowManager_GetWindow(GameManager_GetDialogWindowCenterMode())->window;

    /* on a small screen the map has no room for the dialog */
    if (area.lrx - area.ulx < layout.width || area.lry - area.uly < layout.height) {
        area = WindowManager_GetWindow(WINDOW_MAIN_WINDOW)->window;
    }

    ulx = static_cast<int16_t>((area.lrx - area.ulx - layout.width) / 2 + area.ulx);
    uly = static_cast<int16_t>((area.lry - area.uly - layout.height) / 2 + area.uly);

    Cursor_SetCursor(CURSOR_HAND);
    SetFlags(WINDOW_MODAL);
    Add();
    FillWindowInfo(&window);

    LoadFrame();
    OpenTab();
}

AiSettingsMenu::~AiSettingsMenu() {
    if (text_edit) {
        text_edit->LeaveTextEditField();
        delete text_edit;
    }

    DeleteButtons();

    for (auto button : popup_buttons) {
        delete button;
    }

    if (popup_window) {
        win_delete(popup_window);
    }

    MouseEvent::Clear();
}

/* the frame of the preferences, stretched to the size of the dialog */
void AiSettingsMenu::LoadFrame() {
    uint8_t* const resource = ResourceManager_ReadResource(PREFSPIC);
    const auto image = reinterpret_cast<struct ImageBigHeader*>(resource);

    background = std::make_unique<uint8_t[]>(layout.width * layout.height);

    if (image) {
        const auto picture = std::make_unique<uint8_t[]>(image->width * image->height);

        WindowManager_DecodeBigImage(image, picture.get(), 0, 0, image->width);

        for (int32_t y = 0; y < layout.height; ++y) {
            const int32_t row = SettingsLayout_Stretch(y, image->height, layout.height);
            const uint8_t* const line = &picture[row * image->width];

            for (int32_t x = 0; x < layout.width; ++x) {
                background[y * layout.width + x] = line[SettingsLayout_Stretch(x, image->width, layout.width)];
            }
        }

        delete[] resource;
    }
}

void AiSettingsMenu::RestoreBackground(const Rect& bounds) {
    buf_to_buf(&background[bounds.uly * layout.width + bounds.ulx], bounds.lrx - bounds.ulx, bounds.lry - bounds.uly,
               layout.width,
               &window.buffer[bounds.uly * window.width + bounds.ulx], window.width);
}

int32_t AiSettingsMenu::GetActionWidth() const {
    const auto image = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(UNTBTN_U));

    return model.GetRowActionCaption() && image ? image->width : 0;
}

/* draws the open tab with new buttons */
void AiSettingsMenu::OpenTab() {
    layout = SettingsDialog_MakeLayout(model);
    info_row = -1;
    hover_row = -1;
    hover_color = false;
    info_text.clear();

    RestoreBackground({0, 0, layout.width, layout.height});
    Text_SetFont(GNW_TEXT_FONT_5);

    parts = SettingsDialog_PlaceRows(model, layout, GetActionWidth());

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, model.GetTitle(), layout.title.ulx, layout.title.uly,
                 layout.title.lrx - layout.title.ulx, layout.title.lry - layout.title.uly, COLOR_GREEN, true);

    CreateTabs();
    DrawHeadings();
    CreateRowButtons();
    CreateMainButtons();
    DrawRows();
    DrawInfo();

    Redraw();
}

void AiSettingsMenu::DeleteButtons() {
    for (auto button : tab_buttons) {
        delete button;
    }

    for (auto button : row_buttons) {
        delete button;
    }

    delete button_ok;
    delete button_cancel;
    delete button_defaults;
    delete button_default_colors;

    tab_buttons.clear();
    row_buttons.clear();
    button_ok = nullptr;
    button_cancel = nullptr;
    button_defaults = nullptr;
    button_default_colors = nullptr;
}

void AiSettingsMenu::ChangeTab(int32_t tab) {
    if (tab != model.GetTab() && tab >= 0 && tab < model.GetTabCount()) {
        DeleteButtons();
        model.SetTab(tab);
        OpenTab();
    }
}

/* a button with the pictures \p up and \p down stretched to \p bounds. The name of a tab is
 * light, it is easier to read than the captions of the game, and may have a small square in the color of a team.
 */
Button* AiSettingsMenu::CreateButton(ResourceID up, ResourceID down, const Rect& bounds, const std::string& caption,
                                     int32_t r_value, ResourceID sfx, bool can_disable, bool is_tab,
                                     int32_t swatch_color) {
    const int32_t button_width = bounds.lrx - bounds.ulx;
    const int32_t button_height = bounds.lry - bounds.uly;
    const auto stretch = [button_width, button_height](ResourceID id) {
        const Image image(id, 0, 0);
        std::vector<uint8_t> data(button_width * button_height);

        for (int32_t y = 0; y < button_height; ++y) {
            const int32_t line = SettingsLayout_Stretch(y, image.GetHeight(), button_height) * image.GetWidth();

            for (int32_t x = 0; x < button_width; ++x) {
                data[y * button_width + x] =
                    image.GetData()[line + SettingsLayout_Stretch(x, image.GetWidth(), button_width)];
            }
        }

        return data;
    };
    std::vector<uint8_t> up_data = stretch(up);
    std::vector<uint8_t> down_data = stretch(down);
    Button* const button = new (std::nothrow) Button(bounds.ulx, bounds.uly, button_width, button_height);

    button->CopyUp(up_data.data());
    button->CopyDown(down_data.data());

    /* the dimmed look has to be there before the caption is drawn */
    if (can_disable) {
        button->CopyUpDisabled(up_data.data());
        button->CopyDownDisabled(down_data.data());
    }

    button->Copy(window.id);

    if (swatch_color >= 0) {
        for (uint8_t* const data : {button->GetUpData(), button->GetDownData()}) {
            buf_fill(
                &data[(button_height - AiSettingsMenu_SwatchHeight) / 2 * button_width + SETTINGSDIALOG_TEXT_MARGIN],
                caption.empty() ? button_width - 2 * SETTINGSDIALOG_TEXT_MARGIN : SETTINGSDIALOG_SWATCH_WIDTH,
                AiSettingsMenu_SwatchHeight, button_width, swatch_color);
        }
    }

    if (!caption.empty()) {
        if (is_tab) {
            const int32_t text_ulx = swatch_color >= 0 ? SETTINGSDIALOG_TEXT_MARGIN + SETTINGSDIALOG_SWATCH_WIDTH : 0;

            for (uint8_t* const data : {button->GetUpData(), button->GetDownData()}) {
                Text_TextBox(data, button_width, caption.c_str(), text_ulx, 0, button_width - text_ulx, button_height,
                             GNW_TEXT_OUTLINE | AiSettingsMenu_ValueColor, true);
            }

        } else {
            button->SetCaption(caption.c_str(), 2, 2);
        }
    }

    button->SetRValue(r_value);
    button->SetPValue(GNW_INPUT_PRESS + r_value);
    button->SetSfx(sfx);
    button->RegisterButton(window.id);

    return button;
}

void AiSettingsMenu::CreateTabs() {
    Text_SetFont(GNW_TEXT_FONT_5);

    /* with many teams their colors and numbers have to do, the help shows the name of the open tab */
    const bool has_names = SettingsDialog_HasTabNames(model, layout);

    for (int32_t tab = 0; tab < model.GetTabCount(); ++tab) {
        const Rect& bounds = layout.tabs[tab];
        const int32_t color = model.GetTabColor(tab);
        const std::string name = has_names ? model.GetTabName(tab) : model.GetShortTabName(tab);

        if (tab != model.GetTab()) {
            tab_buttons.push_back(CreateButton(SBLNK_UP, SBLNK_DN, bounds, name, AI_SETTINGS_MENU_KEY_TAB + tab, KCARG0,
                                               false, true, color));

            continue;
        }

        /* the open tab is no button: black like the fields, with a frame in the color of the headings */
        const int32_t tab_width = bounds.lrx - bounds.ulx;
        const int32_t tab_height = bounds.lry - bounds.uly;
        const int32_t text_ulx = color >= 0 ? SETTINGSDIALOG_TEXT_MARGIN + SETTINGSDIALOG_SWATCH_WIDTH : 0;
        uint8_t* const buffer = &window.buffer[bounds.uly * window.width + bounds.ulx];

        buf_fill(buffer, tab_width, tab_height, window.width, AiSettingsMenu_HeadingColor);
        buf_fill(&buffer[window.width + 1], tab_width - 2, tab_height - 2, window.width, COLOR_BLACK);

        if (color >= 0) {
            DrawSwatch(bounds.ulx + SETTINGSDIALOG_TEXT_MARGIN,
                       bounds.uly + (tab_height - AiSettingsMenu_SwatchHeight) / 2, color,
                       name.empty() ? tab_width - 2 * SETTINGSDIALOG_TEXT_MARGIN : SETTINGSDIALOG_SWATCH_WIDTH);
        }

        Text_TextBox(window.buffer, window.width, name.c_str(), bounds.ulx + text_ulx, bounds.uly,
                     tab_width - text_ulx, tab_height, AiSettingsMenu_LightColor, true);
    }
}

/* a button without a picture over something that is drawn */
void AiSettingsMenu::CreateRowButton(const Rect& bounds, int32_t r_value, ResourceID sfx) {
    if (bounds.lrx > bounds.ulx) {
        Button* const button = new (std::nothrow)
            Button(bounds.ulx, bounds.uly, bounds.lrx - bounds.ulx, bounds.lry - bounds.uly);

        button->SetRValue(r_value);
        button->SetPValue(GNW_INPUT_PRESS + r_value);
        button->SetSfx(sfx);
        button->RegisterButton(window.id);

        row_buttons.push_back(button);
    }
}

void AiSettingsMenu::CreateRowButtons() {
    for (int32_t row = 0; row < GetRowCount(); ++row) {
        const SettingsRowParts& part = parts[row];

        if (part.has_arrows) {
            const Rect previous{part.field.ulx - SETTINGSDIALOG_BOX_WIDTH, part.bounds.uly, part.field.ulx,
                                part.bounds.lry};
            const Rect next{part.field.lrx, part.bounds.uly, part.field.lrx + SETTINGSDIALOG_BOX_WIDTH,
                            part.bounds.lry};

            row_buttons.push_back(CreateButton(UPGLFT_U, UPGLFT_D, previous, std::string(),
                                               AI_SETTINGS_MENU_KEY_PREVIOUS + row, KCARG0));
            row_buttons.push_back(
                CreateButton(UPGRGT_U, UPGRGT_D, next, std::string(), AI_SETTINGS_MENU_KEY_NEXT + row, KCARG0));
        }

        if (part.action.lrx > part.action.ulx) {
            row_buttons.push_back(CreateButton(UNTBTN_U, UNTBTN_D, part.action, model.GetRowActionCaption(),
                                               AI_SETTINGS_MENU_KEY_ACTION + row, NDONE0));
        }

        /* a click on the label of a switch counts too */
        if (model.IsSwitch(row)) {
            CreateRowButton({part.box.ulx, part.bounds.uly, part.label.lrx, part.bounds.lry},
                            AI_SETTINGS_MENU_KEY_FIELD + row, KCARG0);

        } else {
            CreateRowButton(part.field, AI_SETTINGS_MENU_KEY_FIELD + row, KCARG0);
        }

        CreateRowButton(part.color, AI_SETTINGS_MENU_KEY_COLOR + row, MBUTT0);
    }
}

void AiSettingsMenu::CreateMainButtons() {
    const bool has_colors = model.HasColors();
    const std::vector<int32_t> places = SettingsLayout_GetButtons(has_colors ? 4 : 3);
    const auto get_bounds = [this, &places](size_t button) {
        return Rect{places[button], layout.buttons_uly, places[button] + SETTINGSLAYOUT_BUTTON_WIDTH,
                    layout.buttons_uly + SETTINGSLAYOUT_BUTTON_HEIGHT};
    };

    Text_SetFont(GNW_TEXT_FONT_5);

    button_defaults = CreateButton(HELPOK_U, HELPOK_D, get_bounds(0), model.GetRestoreCaption(),
                                   AI_SETTINGS_MENU_KEY_DEFAULTS, KCARG0, !model.IsRestoreAvailable());

    if (!model.IsRestoreAvailable()) {
        button_defaults->Disable(false);
    }

    if (has_colors) {
        button_default_colors = CreateButton(HELPOK_U, HELPOK_D, get_bounds(1), _(de2e),
                                             AI_SETTINGS_MENU_KEY_DEFAULT_COLORS, KCARG0);
    }

    button_cancel =
        CreateButton(HELPOK_U, HELPOK_D, get_bounds(places.size() - 2), _(2879), GNW_KB_KEY_ESCAPE, NCANC0);
    button_ok = CreateButton(HELPOK_U, HELPOK_D, get_bounds(places.size() - 1), _(da62), GNW_KB_KEY_RETURN, NDONE0);
}

void AiSettingsMenu::DrawSwatch(int32_t ulx, int32_t uly, int32_t color, int32_t swatch_width) {
    buf_fill(&window.buffer[uly * window.width + ulx], swatch_width, AiSettingsMenu_SwatchHeight,
             window.width, color);
}

/* the names of the groups, light on dark */
void AiSettingsMenu::DrawHeadings() {
    const std::vector<SettingsGroup> groups = model.GetGroups(model.GetTab());

    Text_SetFont(GNW_TEXT_FONT_5);

    for (size_t group = 0; group < groups.size(); ++group) {
        const Rect& bounds = layout.headings[group];

        if (bounds.lrx > bounds.ulx) {
            buf_fill(&window.buffer[bounds.uly * window.width + bounds.ulx], bounds.lrx - bounds.ulx,
                     bounds.lry - bounds.uly, window.width, COLOR_BLACK);
            Text_TextBox(window.buffer, window.width, groups[group].name.c_str(),
                         bounds.ulx + SETTINGSDIALOG_TEXT_MARGIN / 2, bounds.uly,
                         bounds.lrx - bounds.ulx - SETTINGSDIALOG_TEXT_MARGIN, bounds.lry - bounds.uly,
                         AiSettingsMenu_HeadingColor);
        }
    }
}

/* the color of the row in a box with a black frame, a light edge above and left and a dark one below and right */
void AiSettingsMenu::DrawColorButton(int32_t row) {
    const Rect& bounds = parts[row].color;
    const int32_t width = bounds.lrx - bounds.ulx;
    const int32_t height = bounds.lry - bounds.uly;
    const auto fill = [&](int32_t x, int32_t y, int32_t w, int32_t h, int32_t color) {
        buf_fill(&window.buffer[(bounds.uly + y) * window.width + bounds.ulx + x], w, h, window.width, color);
    };

    fill(0, 0, width, height, COLOR_BLACK);

    if (model.IsColorLocked(row)) {
        /* overridden: grey frame, the color shown through a grid of black dots */
        fill(1, 1, width - 2, height - 2, COLOR_ROMAN_SILVER);
        fill(2, 2, width - 4, height - 4, COLOR_BLACK);

        for (int32_t y = 2; y < height - 2; ++y) {
            for (int32_t x = 2 + (y & 1); x < width - 2; x += 2) {
                fill(x, y, 1, 1, model.GetRowColor(row));
            }
        }

        return;
    }

    fill(1, 1, width - 2, height - 2, AiSettingsMenu_LightColor);
    fill(2, 2, width - 3, height - 3, COLOR_BLACK);
    fill(2, 2, width - 4, height - 4, model.GetRowColor(row));
}

/* the box of the grid of colors with the cells, the color of the row has a light frame */
void AiSettingsMenu::DrawColorGrid() {
    const int32_t width = popup_bounds.lrx - popup_bounds.ulx;
    const int32_t height = popup_bounds.lry - popup_bounds.uly;
    const int32_t current = model.GetRowColor(popup_row);
    uint8_t* const buffer = win_get_buf(popup_window);

    buf_fill(buffer, width, height, width, COLOR_BLACK);

    /* a light frame around the box */
    buf_fill(buffer, width, 1, width, AiSettingsMenu_LightColor);
    buf_fill(&buffer[(height - 1) * width], width, 1, width, AiSettingsMenu_LightColor);
    buf_fill(buffer, 1, height, width, AiSettingsMenu_LightColor);
    buf_fill(&buffer[width - 1], 1, height, width, AiSettingsMenu_LightColor);

    for (size_t cell = 0; cell < ColorPalette_Colors.size(); ++cell) {
        const int32_t ulx = 1 + AiSettingsMenu_CellGap +
                            static_cast<int32_t>(cell % AiSettingsMenu_GridColumns) *
                                (AiSettingsMenu_CellWidth + AiSettingsMenu_CellGap);
        const int32_t uly = 1 + AiSettingsMenu_CellGap +
                            static_cast<int32_t>(cell / AiSettingsMenu_GridColumns) *
                                (AiSettingsMenu_CellHeight + AiSettingsMenu_CellGap);

        if (ColorPalette_Colors[cell] == current) {
            buf_fill(&buffer[(uly - 1) * width + ulx - 1], AiSettingsMenu_CellWidth + 2, AiSettingsMenu_CellHeight + 2,
                     width, AiSettingsMenu_LightColor);
        }

        buf_fill(&buffer[uly * width + ulx], AiSettingsMenu_CellWidth, AiSettingsMenu_CellHeight, width,
                 ColorPalette_Colors[cell]);
    }
}

/* Opens the grid of colors in a window of its own to the right of the color button, its top at the row (below or
 * above the row where the screen has no room to the right), with a button for every cell.
 * Run() closes it on a click anywhere else.
 */
void AiSettingsMenu::OpenColorGrid(int32_t row) {
    const int32_t width =
        AiSettingsMenu_GridColumns * (AiSettingsMenu_CellWidth + AiSettingsMenu_CellGap) + AiSettingsMenu_CellGap + 2;
    const int32_t rows = (static_cast<int32_t>(ColorPalette_Colors.size()) + AiSettingsMenu_GridColumns - 1) /
                         AiSettingsMenu_GridColumns;
    const int32_t height = rows * (AiSettingsMenu_CellHeight + AiSettingsMenu_CellGap) + AiSettingsMenu_CellGap + 2;
    const Rect& button = parts[row].color;
    const int32_t screen_width = WindowManager_WindowWidth;
    const int32_t screen_height = WindowManager_WindowHeight;
    int32_t screen_ulx = ulx + button.lrx + 3;
    int32_t screen_uly = uly + button.uly - 1;

    /* no room right of the dialog: below the row, its right edge at the one of the button, or above where there is no
     * room below
     */
    if (screen_ulx + width > screen_width) {
        screen_ulx = ulx + button.lrx - width;
        screen_uly = uly + button.lry + 2;

        if (screen_uly + height > screen_height) {
            screen_uly = uly + button.uly - 2 - height;
        }
    }

    screen_ulx = std::clamp(screen_ulx, 0, std::max(0, screen_width - width));
    screen_uly = std::clamp(screen_uly, 0, std::max(0, screen_height - height));

    popup_window = win_add(screen_ulx, screen_uly, width, height, COLOR_BLACK, WINDOW_MOVE_ON_TOP);

    if (!popup_window) {
        return;
    }

    popup_row = row;
    popup_bounds = {0, 0, width, height};
    popup_screen = {screen_ulx, screen_uly, screen_ulx + width, screen_uly + height};
    info_row = row;
    info_text.clear();

    DrawColorGrid();

    for (size_t cell = 0; cell < ColorPalette_Colors.size(); ++cell) {
        const int32_t cell_ulx = 1 + AiSettingsMenu_CellGap +
                                 static_cast<int32_t>(cell % AiSettingsMenu_GridColumns) *
                                     (AiSettingsMenu_CellWidth + AiSettingsMenu_CellGap);
        const int32_t cell_uly = 1 + AiSettingsMenu_CellGap +
                                 static_cast<int32_t>(cell / AiSettingsMenu_GridColumns) *
                                     (AiSettingsMenu_CellHeight + AiSettingsMenu_CellGap);
        Button* const cell_button =
            new (std::nothrow) Button(cell_ulx, cell_uly, AiSettingsMenu_CellWidth, AiSettingsMenu_CellHeight);
        const int32_t r_value = AI_SETTINGS_MENU_KEY_CELL + static_cast<int32_t>(cell);

        cell_button->SetRValue(r_value);
        cell_button->SetPValue(GNW_INPUT_PRESS + r_value);
        cell_button->SetSfx(KCARG0);
        cell_button->RegisterButton(popup_window);

        popup_buttons.push_back(cell_button);
    }

    DrawInfo();

    Redraw();
    win_draw(popup_window);
}

/* Closes the grid of colors: its buttons and window go, and the rows are drawn with the colors. */
void AiSettingsMenu::CloseColorGrid() {
    for (auto button : popup_buttons) {
        delete button;
    }

    popup_buttons.clear();

    if (popup_window) {
        win_delete(popup_window);
        popup_window = 0;
    }

    popup_row = -1;
    hover_row = -1;
    hover_color = false;

    DrawRows();
    DrawInfo();

    Redraw();
}

void AiSettingsMenu::DrawRow(int32_t row) {
    const SettingsRowParts& part = parts[row];
    const bool is_active = model.IsActive(row);
    int32_t label_ulx = part.label.ulx;

    /* not under the buttons with pictures, they would be painted over */
    RestoreBackground({part.bounds.ulx, part.bounds.uly, part.label.lrx, part.bounds.lry});

    if (part.box.lrx > part.box.ulx) {
        const Image box(model.GetValue(row) ? CHECKED : UNCHKED, 0, 0);
        const uint8_t* const data = box.GetData();
        const int32_t box_height = std::min<int32_t>(box.GetHeight(), part.box.lry - part.box.uly);

        for (int32_t y = 0; y < box_height; ++y) {
            const int32_t line = SettingsLayout_Stretch(y, box.GetHeight(), box_height) * box.GetWidth();

            for (int32_t x = 0; x < box.GetWidth(); ++x) {
                /* the first pixel is the transparent color; a dimmed box is seen through every other pixel */
                if (data[line + x] != data[0] && (is_active || ((x + y) & 1))) {
                    window.buffer[(part.box.uly + y) * window.width + part.box.ulx + x] = data[line + x];
                }
            }
        }
    }

    Text_SetFont(GNW_TEXT_FONT_5);

    if (model.GetSwatchColor(row) >= 0) {
        DrawSwatch(label_ulx, part.label.uly + (part.label.lry - part.label.uly - AiSettingsMenu_SwatchHeight) / 2,
                   model.GetSwatchColor(row));
        label_ulx += SETTINGSDIALOG_SWATCH_WIDTH + SETTINGSDIALOG_GAP;
    }

    Text_TextBox(window.buffer, window.width, model.GetLabel(row), label_ulx, part.label.uly,
                 part.label.lrx - label_ulx, part.label.lry - part.label.uly,
                 GNW_TEXT_OUTLINE | (is_active ? AiSettingsMenu_LightColor : AiSettingsMenu_DimColor));

    if (part.field.lrx > part.field.ulx) {
        const int32_t field_width = part.field.lrx - part.field.ulx;
        const int32_t field_height = part.field.lry - part.field.uly;
        const std::string text = row == key_row ? std::string("?") : model.GetText(row);

        buf_fill(&window.buffer[part.field.uly * window.width + part.field.ulx], field_width, field_height,
                 window.width, COLOR_BLACK);
        Text_TextBox(window.buffer, window.width, text.c_str(), part.field.ulx, part.field.uly, field_width,
                     field_height,
                     row == key_row ? COLOR_YELLOW
                     : is_active    ? AiSettingsMenu_ValueColor
                                    : AiSettingsMenu_DimColor,
                     true);
    }

    if (part.color.lrx > part.color.ulx) {
        DrawColorButton(row);
    }
}

void AiSettingsMenu::DrawRows() {
    for (int32_t row = 0; row < GetRowCount(); ++row) {
        DrawRow(row);
    }
}

/* the help: the name of the row the mouse is over, or else of the row in use, and what it does */
void AiSettingsMenu::DrawInfo() {
    const Rect& bounds = layout.help;
    const int32_t row = hover_row >= 0 ? hover_row : info_row;
    const int32_t text_ulx = bounds.ulx + SETTINGSDIALOG_TEXT_MARGIN;
    const int32_t text_width = bounds.lrx - bounds.ulx - 2 * SETTINGSDIALOG_TEXT_MARGIN;
    std::string name;
    std::string text = info_text;

    if (row >= 0) {
        name = model.GetLabel(row);

    } else if (!model.GetTabDescription() && GetRowCount() > 0) {
        name = model.GetLabel(0);

    } else if (model.GetTabCount() > 0) {
        name = model.GetTabName(model.GetTab());
    }

    if (text.empty()) {
        text = hover_color                  ? model.GetColorDescription(hover_row)
               : row >= 0                   ? model.GetDescription(row)
               : model.GetTabDescription() ? model.GetTabDescription()
               : GetRowCount() > 0          ? model.GetDescription(0)
                                            : "";
    }

    buf_fill(&window.buffer[bounds.uly * window.width + bounds.ulx], bounds.lrx - bounds.ulx, bounds.lry - bounds.uly,
             window.width, COLOR_BLACK);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, name.c_str(), text_ulx, bounds.uly + SETTINGSDIALOG_TEXT_MARGIN / 2,
                 text_width, SETTINGSDIALOG_LINE_HEIGHT, AiSettingsMenu_HeadingColor);
    Text_TextBox(window.buffer, window.width, text.c_str(), text_ulx,
                 bounds.uly + SETTINGSDIALOG_TEXT_MARGIN / 2 + SETTINGSDIALOG_LINE_HEIGHT + 1, text_width,
                 bounds.lry - bounds.uly - SETTINGSDIALOG_TEXT_MARGIN - SETTINGSDIALOG_LINE_HEIGHT,
                 AiSettingsMenu_LightColor, false, false);
}

void AiSettingsMenu::Redraw() { win_draw_rect(window.id, &window.window); }

/* the row that contains the point, -1 for none */
int32_t AiSettingsMenu::GetRowAt(int32_t x, int32_t y) const {
    for (int32_t row = 0; row < GetRowCount(); ++row) {
        const Rect& bounds = parts[row].bounds;

        if (x >= bounds.ulx && x < bounds.lrx && y >= bounds.uly && y < bounds.lry) {
            return row;
        }
    }

    return -1;
}

/* Shows the description of the row under the mouse, and again that of the row in use when the mouse leaves the rows.
 * Nothing changes while a key or a value is being entered, and nothing is drawn unless the row changes. The messages
 * of clicks stay until the mouse goes to another row.
 */
void AiSettingsMenu::ProcessHover() {
    if (key_row >= 0 || text_edit || popup_row >= 0) {
        return;
    }

    int32_t x;
    int32_t y;

    mouse_get_position(&x, &y);

    x -= ulx;
    y -= uly;

    const int32_t row = GetRowAt(x, y);
    bool over_color = false;

    if (row >= 0 && model.GetRowColor(row) >= 0) {
        const Rect& bounds = parts[row].color;

        over_color = x >= bounds.ulx && x < bounds.lrx && y >= bounds.uly && y < bounds.lry;
    }

    if (row == hover_row && over_color == hover_color) {
        return;
    }

    hover_row = row;
    hover_color = over_color;
    info_text.clear();

    DrawInfo();

    Redraw();
}

void AiSettingsMenu::Step(int32_t row, int32_t direction) {
    info_row = row;
    info_text.clear();

    model.Step(row, direction);

    /* a choice can change how the other rows are shown */
    DrawRows();
    DrawInfo();

    Redraw();
}

void AiSettingsMenu::StartEdit(int32_t row) {
    const Rect& field = parts[row].field;

    info_row = row;
    info_text.clear();
    edit_row = row;

    SDL_snprintf(edit_buffer, sizeof(edit_buffer), "%i", model.GetValue(row));

    buf_fill(&window.buffer[field.uly * window.width + field.ulx], field.lrx - field.ulx, field.lry - field.uly,
             window.width, COLOR_BLACK);

    /* string mode, the number mode does not take a minus sign */
    text_edit =
        new (std::nothrow) TextEdit(&window, edit_buffer, 7, field.ulx + 3, field.uly + 1, field.lrx - field.ulx - 6,
                                    field.lry - field.uly - 1, AiSettingsMenu_ValueColor, GNW_TEXT_FONT_5);
    text_edit->SetMode(TEXTEDIT_MODE_STR);
    text_edit->LoadBgImage();
    text_edit->SetEditedText(edit_buffer);
    text_edit->DrawFullText();
    text_edit->EnterTextEditField();

    DrawInfo();

    Redraw();
}

void AiSettingsMenu::FinishEdit(bool accept) {
    if (!text_edit) {
        return;
    }

    if (accept) {
        const char* text = text_edit->GetEditedText();
        char* end = nullptr;
        const long value = std::strtol(text, &end, 10);

        if (end != text) {
            model.SetValue(edit_row, static_cast<int32_t>(value));
        }
    }

    text_edit->LeaveTextEditField();

    delete text_edit;
    text_edit = nullptr;

    DrawRow(edit_row);
    DrawInfo();

    edit_row = -1;

    Redraw();
}

/* the next key press is the key of the row */
void AiSettingsMenu::StartKeyCapture(int32_t row) {
    const int32_t old_row = key_row;

    info_row = row;
    key_row = row;
    info_text = model.UsesScancodes(row) ? _(d764) : _(d848);

    if (model.UsesScancodes(row)) {
        for (int32_t scancode = 0; scancode < SDL_SCANCODE_COUNT; ++scancode) {
            held_keys[scancode] = input_is_scancode_pressed(scancode);
        }
    }

    if (old_row >= 0) {
        DrawRow(old_row);
    }

    DrawRow(row);
    DrawInfo();

    Redraw();
}

void AiSettingsMenu::FinishKeyCapture() {
    key_row = -1;
    info_text.clear();

    DrawRows();
    DrawInfo();

    Redraw();
}

/* Returns true if the key was taken. Letters and digits set the key, Del and Backspace clear it, Esc keeps the old one,
 * a click or any other control ends the capture and is handled as usual. A key that is not allowed is refused and the
 * capture goes on.
 */
bool AiSettingsMenu::ProcessKeyCapture(int32_t key) {
    if (model.UsesScancodes(key_row)) {
        return ProcessScancodeCapture(key);
    }

    if (key < 0) {
        return false;
    }

    if (key >= 1000) {
        FinishKeyCapture();

        return false;
    }

    if (key == GNW_KB_KEY_ESCAPE) {
        FinishKeyCapture();

    } else if (key == GNW_KB_KEY_DELETE || key == GNW_KB_KEY_BACKSPACE) {
        model.SetValue(key_row, 0);
        FinishKeyCapture();

    } else if ((key >= 'A' && key <= 'Z') || (key >= 'a' && key <= 'z') || (key >= '0' && key <= '9')) {
        const int32_t upper_key = (key >= 'a' && key <= 'z') ? key - 'a' + 'A' : key;
        const std::string reason = model.CheckKey(key_row, upper_key);

        if (reason.empty()) {
            model.SetValue(key_row, upper_key);
            FinishKeyCapture();

        } else {
            info_text = reason;

            DrawInfo();

            Redraw();
        }
    }

    /* the other keys do nothing while a key is waited for */
    return true;
}

/* The same for models with scancodes: any key counts, also Shift, Ctrl, Alt and the lock keys that send no key event.
 * Backspace and Del clear the key, Esc keeps the old one, a key the model refuses is explained and the capture goes on.
 */
bool AiSettingsMenu::ProcessScancodeCapture(int32_t key) {
    if (key >= 1000) {
        FinishKeyCapture();

        return false;
    }

    if (key == GNW_KB_KEY_ESCAPE) {
        FinishKeyCapture();

        return true;
    }

    if (key == GNW_KB_KEY_BACKSPACE || key == GNW_KB_KEY_DELETE) {
        model.SetValue(key_row, SDL_SCANCODE_UNKNOWN);
        FinishKeyCapture();

        return true;
    }

    for (int32_t scancode = SDL_SCANCODE_UNKNOWN + 1; scancode < SDL_SCANCODE_COUNT; ++scancode) {
        const bool is_held = input_is_scancode_pressed(scancode);

        if (is_held && !held_keys[scancode]) {
            held_keys[scancode] = true;

            if (scancode == SDL_SCANCODE_ESCAPE) {
                FinishKeyCapture();

            } else if (scancode == SDL_SCANCODE_BACKSPACE || scancode == SDL_SCANCODE_DELETE) {
                model.SetValue(key_row, SDL_SCANCODE_UNKNOWN);
                FinishKeyCapture();

            } else {
                const std::string reason = model.CheckKey(key_row, scancode);

                if (reason.empty()) {
                    model.SetValue(key_row, scancode);
                    FinishKeyCapture();

                } else {
                    info_text = reason;

                    DrawInfo();

                    Redraw();
                }
            }

            return true;
        }

        held_keys[scancode] = is_held;
    }

    return true;
}

bool AiSettingsMenu::Run() {
    bool event_release = false;

    MouseWheel_Reset();

    while (!event_done && !event_cancel) {
        int32_t key = get_input();

        /* the wheel and Page Up and Page Down go to the next tab and back, and stop at the first and the last one */
        {
            const int32_t notches = MouseWheel_TakeNotches();
            int32_t direction{0};
            int32_t x;
            int32_t y;

            GetCursorPosition(x, y);

            if (notches != 0 && x >= 0 && x < layout.width && y >= 0 && y < layout.height) {
                direction = notches < 0 ? 1 : -1;

            } else if (key == GNW_KB_KEY_PAGEDOWN) {
                direction = 1;

            } else if (key == GNW_KB_KEY_PAGEUP) {
                direction = -1;
            }

            if (direction != 0 && model.GetTabCount() > 0 && !popup_swallow && popup_row < 0 && key_row < 0 &&
                !text_edit) {
                ChangeTab(model.GetTab() + direction);

                continue;
            }
        }

        if (key > 0 && key < GNW_INPUT_PRESS) {
            event_release = false;
        }

        ProcessHover();

        /* after the grid of colors closed on a click outside it, nothing happens until the mouse button is let go, so
         * that the click does not also act on what is under it
         */
        if (popup_swallow) {
            if (mouse_get_buttons() & 3) {
                popup_swallow_time = SDL_GetTicks();
            }

            /* the release of the button under the mouse can come a little after the mouse button is let go */
            if (key >= AI_SETTINGS_MENU_KEY_DEFAULTS || SDL_GetTicks() - popup_swallow_time < 250) {
                if (key >= AI_SETTINGS_MENU_KEY_DEFAULTS && key < GNW_INPUT_PRESS) {
                    popup_swallow = false;
                }

                event_release = false;

                continue;
            }

            popup_swallow = false;
        }

        if (popup_row >= 0) {
            const bool cell_key =
                (key >= AI_SETTINGS_MENU_KEY_CELL &&
                 key < AI_SETTINGS_MENU_KEY_CELL + static_cast<int32_t>(ColorPalette_Colors.size())) ||
                (key >= GNW_INPUT_PRESS + AI_SETTINGS_MENU_KEY_CELL &&
                 key < GNW_INPUT_PRESS + AI_SETTINGS_MENU_KEY_CELL + static_cast<int32_t>(ColorPalette_Colors.size()));

            /* the grid of colors takes Esc and Return for itself and closes on a click anywhere outside it */
            if (key == GNW_KB_KEY_ESCAPE || key == GNW_KB_KEY_RETURN) {
                CloseColorGrid();

                continue;
            }

            if (!cell_key) {
                int32_t mouse_x;
                int32_t mouse_y;

                mouse_get_position(&mouse_x, &mouse_y);

                const bool inside = mouse_x >= popup_screen.ulx && mouse_x < popup_screen.lrx &&
                                    mouse_y >= popup_screen.uly && mouse_y < popup_screen.lry;

                if ((mouse_get_buttons() & 3) && !inside) {
                    CloseColorGrid();

                    popup_swallow = true;
                    popup_swallow_time = SDL_GetTicks();

                    continue;
                }

                if (key > 0) {
                    continue;
                }
            }
        }

        if (key_row >= 0 && ProcessKeyCapture(key)) {
            continue;
        }

        if (text_edit) {
            if (key == GNW_KB_KEY_RETURN) {
                FinishEdit(true);
                continue;
            }

            if (key == GNW_KB_KEY_ESCAPE) {
                FinishEdit(false);
                continue;
            }

            /* also keeps the cursor blinking */
            if (text_edit->ProcessKeyPress(key)) {
                continue;
            }

            /* a click anywhere else takes the typed value and goes on to whatever was clicked */
            if (key > 0) {
                FinishEdit(true);
            }
        }

        if (key >= GNW_INPUT_PRESS) {
            if (!event_release) {
                const int32_t value = key - GNW_INPUT_PRESS;

                if (value == GNW_KB_KEY_RETURN) {
                    button_ok->PlaySound();
                } else if (value == GNW_KB_KEY_ESCAPE) {
                    button_cancel->PlaySound();
                } else if (value == AI_SETTINGS_MENU_KEY_DEFAULTS) {
                    button_defaults->PlaySound();
                } else if (value == AI_SETTINGS_MENU_KEY_DEFAULT_COLORS && button_default_colors) {
                    button_default_colors->PlaySound();
                } else if (!row_buttons.empty()) {
                    row_buttons[0]->PlaySound();
                }
            }

            event_release = true;
            key = -1;
        }

        if (key == GNW_KB_KEY_RETURN) {
            event_done = true;

        } else if (key == GNW_KB_KEY_ESCAPE) {
            event_cancel = true;

        } else if (key >= AI_SETTINGS_MENU_KEY_TAB && key < AI_SETTINGS_MENU_KEY_TAB + model.GetTabCount()) {
            ChangeTab(key - AI_SETTINGS_MENU_KEY_TAB);

        } else if (key == AI_SETTINGS_MENU_KEY_DEFAULTS) {
            if (model.IsRestoreAvailable()) {
                model.RestoreDefaults(in_game);
                info_text.clear();

                DrawRows();
                DrawInfo();

                Redraw();
            }

        } else if (key == AI_SETTINGS_MENU_KEY_DEFAULT_COLORS) {
            model.RestoreDefaultColors();
            info_text = _(de2f);

            DrawRows();
            DrawInfo();

            Redraw();

        } else if (key >= AI_SETTINGS_MENU_KEY_PREVIOUS && key < AI_SETTINGS_MENU_KEY_PREVIOUS + GetRowCount()) {
            if (!model.IsLocked(key - AI_SETTINGS_MENU_KEY_PREVIOUS)) {
                Step(key - AI_SETTINGS_MENU_KEY_PREVIOUS, -1);
            }

        } else if (key >= AI_SETTINGS_MENU_KEY_NEXT && key < AI_SETTINGS_MENU_KEY_NEXT + GetRowCount()) {
            if (!model.IsLocked(key - AI_SETTINGS_MENU_KEY_NEXT)) {
                Step(key - AI_SETTINGS_MENU_KEY_NEXT, 1);
            }

        } else if (key >= AI_SETTINGS_MENU_KEY_ACTION && key < AI_SETTINGS_MENU_KEY_ACTION + GetRowCount()) {
            const int32_t row = key - AI_SETTINGS_MENU_KEY_ACTION;

            model.RunRowAction(row);

            info_row = row;
            info_text.clear();

            DrawRows();
            DrawInfo();

            Redraw();

        } else if (key >= AI_SETTINGS_MENU_KEY_COLOR && key < AI_SETTINGS_MENU_KEY_COLOR + GetRowCount()) {
            if (popup_row < 0 && !model.IsLocked(key - AI_SETTINGS_MENU_KEY_COLOR) &&
                !model.IsColorLocked(key - AI_SETTINGS_MENU_KEY_COLOR)) {
                OpenColorGrid(key - AI_SETTINGS_MENU_KEY_COLOR);
            }

        } else if (popup_row >= 0 && key >= AI_SETTINGS_MENU_KEY_CELL &&
                   key < AI_SETTINGS_MENU_KEY_CELL + static_cast<int32_t>(ColorPalette_Colors.size())) {
            model.SetRowColor(popup_row, ColorPalette_Colors[key - AI_SETTINGS_MENU_KEY_CELL]);

            CloseColorGrid();

        } else if (key >= AI_SETTINGS_MENU_KEY_FIELD && key < AI_SETTINGS_MENU_KEY_FIELD + GetRowCount()) {
            const int32_t row = key - AI_SETTINGS_MENU_KEY_FIELD;

            if (model.IsLocked(row)) {
                /* nothing to change, the description says why */

            } else if (model.IsKey(row)) {
                StartKeyCapture(row);

            } else if (model.IsChoice(row)) {
                Step(row, 1);

            } else {
                StartEdit(row);
            }
        }
    }

    MouseWheel_Reset();

    return event_done;
}

/* The AI screen of the preferences and the Options Menu: one button for each dialog about the computer players. The
 * dialogs keep or drop their changes themselves. The strategies are those of a game being played, so there is no
 * button for them outside a game or without computer players.
 */
class AiPreferencesMenu : public Window {
    static constexpr int32_t ButtonCount{4};
    static constexpr int32_t ButtonWidth{100};
    static constexpr int32_t ButtonHeight{30};
    static constexpr int32_t ButtonsUly{45};
    static constexpr int32_t ButtonsStep{46};
    /* the dialogs of the settings are the left column, those of the computer players of a game the right one */
    static constexpr int32_t ButtonsPerColumn{2};
    static constexpr int32_t Left{20};
    static constexpr int32_t Right{285};
    static constexpr int32_t InfoUly{160};
    static constexpr int32_t InfoHeight{29};
    static constexpr int32_t ButtonRowUly{193};

    enum : int32_t {
        KEY_ECONOMY = 1000,
        KEY_RESEARCH = 1001,
        KEY_STRATEGY = 1002,
        KEY_DIFFICULTY = 1003,
    };

    WindowInfo window;
    bool in_game;
    bool strategy_available;
    bool difficulty_available;
    Button* buttons[ButtonCount]{};
    Button* button_done{nullptr};
    std::unique_ptr<uint8_t[]> info_background;
    int32_t hover{-1};
    bool exit_menu{false};

    Button* CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption, int32_t r_value,
                         ResourceID sfx, bool can_disable);
    [[nodiscard]] Rect GetButtonBounds(int32_t index) const;
    [[nodiscard]] const char* GetDescription(int32_t index) const;
    void DrawInfo(const char* text);
    void ProcessHover();

public:
    explicit AiPreferencesMenu(bool in_game);
    ~AiPreferencesMenu() override;

    void Run();
};

AiPreferencesMenu::AiPreferencesMenu(bool in_game)
    : Window(HELPFRAM, GameManager_GetDialogWindowCenterMode()),
      in_game(in_game),
      strategy_available(in_game && AiStrategyModel().GetRowCount() > 0),
      difficulty_available(!in_game || AiDifficultyModel(true).GetComputerCount() > 0) {
    Cursor_SetCursor(CURSOR_HAND);
    SetFlags(WINDOW_MODAL);
    Add();
    FillWindowInfo(&window);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, _(d77f), Left, 10, Right - Left, 18, COLOR_GREEN, true);

    const char* const captions[ButtonCount] = {_(d857), _(d885), _(d859), _(deef)};

    for (int32_t i = 0; i < ButtonCount; ++i) {
        buttons[i] = CreateButton(SBLNK_UP, SBLNK_DN, GetButtonBounds(i).ulx, GetButtonBounds(i).uly, captions[i],
                                  KEY_ECONOMY + i, KCARG0, i >= 2);
    }

    /* keep the background of the description, it changes with the button under the mouse */
    const int32_t info_width = Right - Left;

    info_background = std::make_unique<uint8_t[]>(info_width * InfoHeight);

    buf_to_buf(&window.buffer[InfoUly * window.width + Left], info_width, InfoHeight, window.width,
               info_background.get(), info_width);

    auto done = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(HELPOK_U));

    button_done = CreateButton(HELPOK_U, HELPOK_D, (window.width - (done ? done->width : 70)) / 2, ButtonRowUly,
                               _(da62), GNW_KB_KEY_RETURN, NDONE0, false);

    if (!strategy_available) {
        buttons[2]->Disable(false);
    }

    if (!difficulty_available) {
        buttons[3]->Disable(false);
    }

    DrawInfo(_(d763));

    win_draw_rect(window.id, &window.window);
}

AiPreferencesMenu::~AiPreferencesMenu() {
    for (auto button : buttons) {
        delete button;
    }

    delete button_done;

    MouseEvent::Clear();
}

Button* AiPreferencesMenu::CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption,
                                        int32_t r_value, ResourceID sfx, bool can_disable) {
    Button* button = new (std::nothrow) Button(up, down, ulx, uly);

    /* the dimmed look has to be there before the caption is drawn */
    if (can_disable) {
        button->CopyUpDisabled(up);
        button->CopyDownDisabled(down);
    }

    button->SetCaption(caption, 2, 2);
    button->SetRValue(r_value);
    button->SetPValue(GNW_INPUT_PRESS + r_value);
    button->SetSfx(sfx);
    button->RegisterButton(window.id);

    return button;
}

Rect AiPreferencesMenu::GetButtonBounds(int32_t index) const {
    const int32_t column_gap = (window.width - 2 * ButtonWidth) / 3;
    const int32_t ulx = column_gap + (index / ButtonsPerColumn) * (ButtonWidth + column_gap);
    const int32_t uly = ButtonsUly + (index % ButtonsPerColumn) * ButtonsStep;

    return {ulx, uly, ulx + ButtonWidth, uly + ButtonHeight};
}

const char* AiPreferencesMenu::GetDescription(int32_t index) const {
    if (index == 0) {
        return _(d86b);
    }

    if (index == 1) {
        return _(d886);
    }

    if (index == 3) {
        return !difficulty_available ? _(d86f) : in_game ? _(def0) : _(def8);
    }

    return strategy_available ? _(d86d) : in_game ? _(d86f) : _(d86e);
}

void AiPreferencesMenu::DrawInfo(const char* text) {
    const int32_t width = Right - Left;

    buf_to_buf(info_background.get(), width, InfoHeight, width, &window.buffer[InfoUly * window.width + Left],
               window.width);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, text, Left, InfoUly, width, InfoHeight, COLOR_YELLOW, true);
}

void AiPreferencesMenu::ProcessHover() {
    int32_t x;
    int32_t y;

    mouse_get_position(&x, &y);

    /* the mouse is in screen coordinates, the window rectangle of WindowInfo starts at 0 */
    x -= ulx;
    y -= uly;

    int32_t index = -1;

    for (int32_t i = 0; i < ButtonCount; ++i) {
        const Rect bounds = GetButtonBounds(i);

        if (x >= bounds.ulx && x < bounds.lrx && y >= bounds.uly && y < bounds.lry) {
            index = i;
        }
    }

    if (index != hover) {
        hover = index;

        DrawInfo(index >= 0 ? GetDescription(index) : _(d763));

        win_draw_rect(window.id, &window.window);
    }
}

void AiPreferencesMenu::Run() {
    bool event_release = false;

    while (!exit_menu) {
        int32_t key = get_input();

        if (key > 0 && key < GNW_INPUT_PRESS) {
            event_release = false;
        }

        ProcessHover();

        if (key >= GNW_INPUT_PRESS) {
            if (!event_release) {
                const int32_t value = key - GNW_INPUT_PRESS;

                if (value == GNW_KB_KEY_RETURN) {
                    button_done->PlaySound();

                } else if (value >= KEY_ECONOMY && value < KEY_ECONOMY + ButtonCount) {
                    buttons[value - KEY_ECONOMY]->PlaySound();
                }
            }

            event_release = true;
            key = -1;
        }

        switch (key) {
            case GNW_KB_KEY_RETURN:
            case GNW_KB_KEY_ESCAPE: {
                exit_menu = true;
            } break;

            case KEY_ECONOMY: {
                AiEconomyMenu_Edit(in_game);
            } break;

            case KEY_RESEARCH: {
                AiResearchMenu_Edit(in_game);
            } break;

            case KEY_STRATEGY: {
                if (strategy_available) {
                    AiStrategyMenu_Edit();
                }
            } break;

            case KEY_DIFFICULTY: {
                if (difficulty_available) {
                    AiDifficultyMenu_Edit(in_game);
                }
            } break;

            default:
                break;
        }
    }
}

}  // namespace

/* the teams whose values the dialogs offer: the computer players of a game, all teams for new games */
static std::vector<int32_t> AiSettingsMenu_GetTeams(bool in_game) {
    std::vector<int32_t> teams;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (!in_game || UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
            teams.push_back(team);
        }
    }

    return teams;
}

template <typename Rows>
static bool AiSettingsMenu_Run(typename Rows::TeamConfigs& configs, bool in_game) {
    AiTeamSettingsModel<Rows> model(configs, AiSettingsMenu_GetTeams(in_game));
    AiSettingsMenu menu(model, in_game);
    const bool result = menu.Run();

    if (result) {
        configs = model.configs;
    }

    return result;
}

std::unique_ptr<SettingsDialogModel> AiEconomyMenu_MakeModel() {
    return std::make_unique<AiTeamSettingsModel<AiEconomyRows>>(AiEconomyTeamConfigs(), AiSettingsMenu_GetTeams(false));
}

std::unique_ptr<SettingsDialogModel> AiResearchMenu_MakeModel() {
    return std::make_unique<AiTeamSettingsModel<AiResearchRows>>(AiResearchTeamConfigs(),
                                                                 AiSettingsMenu_GetTeams(false));
}

bool AiEconomyMenu_Menu(AiEconomyTeamConfigs& configs, bool in_game) {
    return AiSettingsMenu_Run<AiEconomyRows>(configs, in_game);
}

bool AiResearchMenu_Menu(AiResearchTeamConfigs& configs, bool in_game) {
    return AiSettingsMenu_Run<AiResearchRows>(configs, in_game);
}

void AiLoadoutMenu_Edit() {
    AiLoadoutModel model;
    bool result;

    if (model.GetRowCount() == 0) {
        DialogMenu_Menu(_(dd63));

        return;
    }

    {
        AiSettingsMenu menu(model, false);

        result = menu.Run();
    }

    if (result) {
        const std::string warning = model.Apply();

        if (!warning.empty()) {
            DialogMenu_Menu(warning.c_str());
        }
    }
}

void AiStrategyMenu_Edit() {
    AiStrategyModel model;
    bool result;

    if (model.GetRowCount() == 0) {
        return;
    }

    {
        AiSettingsMenu menu(model, true);

        result = menu.Run();
    }

    if (result) {
        model.Apply();
    }
}

void AiDifficultyMenu_Edit(bool in_game) {
    AiDifficultyModel model(in_game);
    bool result;

    if (in_game && model.GetComputerCount() == 0) {
        return;
    }

    {
        AiSettingsMenu menu(model, in_game);

        result = menu.Run();
    }

    if (result) {
        model.Apply();
    }
}

void AiPreferencesMenu_Menu(bool in_game) {
    AiPreferencesMenu menu(in_game);

    menu.Run();
}

/* opens a dialog of settings and keeps its values when it is accepted */
static void SettingsPagesMenu_Edit(SettingsPagesModel& model) {
    bool result;

    {
        AiSettingsMenu menu(model, false);

        result = menu.Run();
    }

    if (result) {
        model.Apply();
    }
}

void DisplaysMenu_Edit() { SettingsPagesMenu_Edit(*SettingsPages_MakeDisplays()); }

void ControlsMenu_Edit() { SettingsPagesMenu_Edit(*SettingsPages_MakeControls()); }

void EliminationMenu_Edit(bool in_game) { SettingsPagesMenu_Edit(*SettingsPages_MakeRules(in_game)); }

void AiEconomyMenu_Edit(bool in_game) {
    AiEconomyTeamConfigs configs = in_game ? AiEconomy_GetTeamConfigs() : AiEconomy_GetSettingsTeamConfigs();

    if (AiEconomyMenu_Menu(configs, in_game)) {
        if (in_game) {
            AiEconomy_SetTeamConfigs(configs);

        } else {
            AiEconomy_SetSettingsTeamConfigs(configs);
        }
    }
}

void AiResearchMenu_Edit(bool in_game) {
    AiResearchTeamConfigs configs = in_game ? AiResearch_GetTeamConfigs() : AiResearch_GetSettingsTeamConfigs();

    if (AiResearchMenu_Menu(configs, in_game)) {
        if (in_game) {
            AiResearch_SetTeamConfigs(configs);

        } else {
            AiResearch_SetSettingsTeamConfigs(configs);
        }
    }
}
