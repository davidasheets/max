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
#include <vector>

#include "aieconomy.hpp"
#include "ailoadout.hpp"
#include "aiplayer.hpp"
#include "airesearch.hpp"
#include "aiteams.hpp"
#include "button.hpp"
#include "cargomenu.hpp"
#include "chooseplayermenu.hpp"
#include "cursor.hpp"
#include "elimination.hpp"
#include "enums.hpp"
#include "game_manager.hpp"
#include "gameruleshandler.hpp"
#include "grbuf.h"
#include "hotkeys.hpp"
#include "input.h"
#include "loadout.hpp"
#include "menu.hpp"
#include "missionmanager.hpp"
#include "mouse.h"
#include "mouseevent.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "teammissionsupplies.hpp"
#include "text.hpp"
#include "textedit.hpp"
#include "units_manager.hpp"
#include "window.hpp"
#include "window_manager.hpp"

namespace {

/* What one of the dialogs edits: a list of rows, each a number or a choice, and the description of the row in use. */
class AiSettingsModel {
public:
    virtual ~AiSettingsModel() = default;

    [[nodiscard]] virtual const char* GetTitle() const = 0;
    [[nodiscard]] virtual int32_t GetRowCount() const = 0;
    /* the number of rows the layout of the dialog is chosen for, for models whose row count changes (see
     * AiSettingsMenu::WantsReopen)
     */
    [[nodiscard]] virtual int32_t GetLayoutRowCount() const { return GetRowCount(); }
    [[nodiscard]] virtual const char* GetLabel(int32_t row) const = 0;
    [[nodiscard]] virtual std::string GetText(int32_t row) const = 0;
    [[nodiscard]] virtual const char* GetDescription(int32_t row) const = 0;
    [[nodiscard]] virtual int32_t GetValue(int32_t row) const = 0;
    /* clamps to the range of the row */
    virtual void SetValue(int32_t row, int32_t value) = 0;
    /* choices cycle through their values and cannot be typed in */
    [[nodiscard]] virtual bool IsChoice(int32_t row) const = 0;
    /* inactive rows are shown dimmed */
    [[nodiscard]] virtual bool IsActive(int32_t row) const { return true; }
    /* locked rows are shown dimmed and cannot be changed, GetDescription tells why */
    [[nodiscard]] virtual bool IsLocked(int32_t row) const { return false; }
    /* key rows show a key and capture the next key press when clicked, they have no arrows */
    [[nodiscard]] virtual bool IsKey(int32_t row) const { return false; }
    /* the keys of the rows are SDL scancodes, any key can be pressed, instead of an upper-case letter or digit */
    [[nodiscard]] virtual bool UsesScancodes() const { return false; }
    /* the text that says why \p key (an upper-case letter or digit, or a scancode) cannot be the key of the row, empty
     * if it can
     */
    [[nodiscard]] virtual std::string CheckKey(int32_t row, int32_t key) const { return {}; }
    /* the color of a small square before the value, -1 for none */
    [[nodiscard]] virtual int32_t GetSwatchColor(int32_t row) const { return -1; }
    /* the caption of the button that puts the rows back, and whether the labels are too long for the short layouts */
    [[nodiscard]] virtual const char* GetRestoreCaption() const { return _(d717); }
    [[nodiscard]] virtual bool HasLongLabels() const { return false; }
    /* pixels the labels get on top of those of the layout, taken from the value fields */
    [[nodiscard]] virtual int32_t GetExtraLabelWidth() const { return 0; }
    /* the caption of a small button between the label and the field of every row, nullptr for none */
    [[nodiscard]] virtual const char* GetRowActionCaption() const { return nullptr; }
    /* what the button of the row does; the dialog draws itself again afterwards */
    virtual void RunRowAction(int32_t row) {}
    virtual void Step(int32_t row, int32_t direction) = 0;
    virtual void RestoreDefaults(bool in_game) = 0;
};

/* The rows of the AI targeting values, row 0 is the mode. */
struct AiTargetingRows {
    using Config = AiTargetingConfig;
    using TeamConfigs = AiTargetingTeamConfigs;

    static constexpr int32_t RowCount{AI_WEIGHT_COUNT + 1};
    static constexpr int32_t PresetCount{0};

    /* one page of rows */
    static constexpr int32_t PageCount{1};
    static constexpr int32_t PageRowCount{RowCount};
    static int32_t GetPageRows(int32_t page) { return RowCount; }
    static int32_t GetPageValue(int32_t page, int32_t row) { return row; }
    static const char* GetPageName(int32_t page) { return ""; }

    static const char* GetTitle() { return _(d700); }
    static const char* GetLabel(int32_t row) { return row == 0 ? _(d714) : AiTargeting_GetWeightName(row - 1); }

    static std::string GetText(const Config& config, int32_t row) {
        return row == 0 ? std::string(AiTargeting_GetModeName(config.mode))
                        : std::format("{}", config.weights[row - 1]);
    }

    static const char* GetDescription(const Config& config, int32_t row) {
        if (row == 0) {
            return config.mode == AI_TARGETING_BALANCED       ? _(d715)
                   : config.mode == AI_TARGETING_FREE_FOR_ALL ? _(d716)
                                                              : _(d718);
        }

        return AiTargeting_GetWeightDescription(row - 1);
    }

    static int32_t GetValue(const Config& config, int32_t row) {
        return row == 0 ? config.mode : config.weights[row - 1];
    }

    static void SetValue(Config& config, int32_t row, int32_t value) {
        if (row == 0) {
            config.mode = std::clamp(value, 0, AI_TARGETING_MODE_COUNT - 1);

        } else {
            const auto& info = AiTargeting_GetWeightInfo(row - 1);

            config.weights[row - 1] = std::clamp(value, info.minimum, info.maximum);
        }
    }

    static bool IsChoice(int32_t row) { return row == 0; }

    /* the weights do nothing in classic games */
    static bool IsActive(const Config& config, int32_t row) { return row == 0 || config.mode != AI_TARGETING_CLASSIC; }

    static void Step(Config& config, int32_t row, int32_t direction) {
        if (row == 0) {
            config.mode = (config.mode + direction + AI_TARGETING_MODE_COUNT) % AI_TARGETING_MODE_COUNT;

        } else {
            SetValue(config, row, config.weights[row - 1] + direction * AiTargeting_GetWeightInfo(row - 1).step);
        }
    }

    static void RestoreDefaults(Config& config, bool in_game) {
        const int32_t mode = config.mode;

        /* the mode stays, the weights go back to the settings (in a game) or to the built-in values */
        config = in_game ? AiTargeting_GetSettingsConfig(AI_TEAMS_ALL) : AiTargeting_GetDefaultConfig();
        config.mode = mode;
    }
};

/* The rows of the AI economy values. */
struct AiEconomyRows {
    using Config = AiEconomyConfig;
    using TeamConfigs = AiEconomyTeamConfigs;

    static constexpr int32_t RowCount{AI_ECONOMY_COUNT};
    static constexpr int32_t PresetCount{AI_ECONOMY_PRESET_COUNT};

    /* two pages of related rows, see AiEconomy_GetPageValue() */
    static constexpr int32_t PageCount{AI_ECONOMY_PAGE_COUNT};
    static constexpr int32_t PageRowCount{AI_ECONOMY_PAGE_ROWS};
    static int32_t GetPageRows(int32_t page) { return AiEconomy_GetPageRows(page); }
    static int32_t GetPageValue(int32_t page, int32_t row) { return AiEconomy_GetPageValue(page, row); }
    static const char* GetPageName(int32_t page) { return AiEconomy_GetPageName(page); }

    static const char* GetTitle() { return _(d730); }
    static const char* GetLabel(int32_t row) { return AiEconomy_GetValueName(row); }

    static std::string GetText(const Config& config, int32_t row) {
        return AiEconomy_GetValueText(row, config.values[row]);
    }

    static const char* GetDescription(const Config& config, int32_t row) { return AiEconomy_GetValueDescription(row); }
    static int32_t GetValue(const Config& config, int32_t row) { return config.values[row]; }

    static void SetValue(Config& config, int32_t row, int32_t value) {
        const auto& info = AiEconomy_GetValueInfo(row);

        config.values[row] = std::clamp(value, info.minimum, info.maximum);
    }

    static bool IsChoice(int32_t row) {
        return row == AI_ECONOMY_FIRST || row == AI_ECONOMY_SURVEY_COORDINATION || row == AI_ECONOMY_MINE_COVER ||
               row == AI_ECONOMY_MATERIAL_PRIORITY || row == AI_ECONOMY_SURVEY_FIRST || row == AI_ECONOMY_BUILD_SPEED;
    }
    static bool IsActive(const Config& config, int32_t row) { return true; }

    static void Step(Config& config, int32_t row, int32_t direction) {
        const auto& info = AiEconomy_GetValueInfo(row);

        if (IsChoice(row)) {
            const int32_t count = info.maximum - info.minimum + 1;

            config.values[row] = info.minimum + (config.values[row] - info.minimum + direction + count) % count;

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

    /* one page of rows */
    static constexpr int32_t PageCount{1};
    static constexpr int32_t PageRowCount{RowCount};
    static int32_t GetPageRows(int32_t page) { return RowCount; }
    static int32_t GetPageValue(int32_t page, int32_t row) { return row; }
    static const char* GetPageName(int32_t page) { return ""; }

    static const char* GetTitle() { return _(d878); }
    static const char* GetLabel(int32_t row) { return AiResearch_GetValueName(row); }

    static std::string GetText(const Config& config, int32_t row) {
        return AiResearch_GetValueText(row, config.values[row]);
    }

    static const char* GetDescription(const Config& config, int32_t row) { return AiResearch_GetValueDescription(row); }
    static int32_t GetValue(const Config& config, int32_t row) { return config.values[row]; }

    static void SetValue(Config& config, int32_t row, int32_t value) {
        const auto& info = AiResearch_GetValueInfo(row);

        config.values[row] = std::clamp(value, info.minimum, info.maximum);
    }

    static bool IsChoice(int32_t row) { return false; }
    static bool IsActive(const Config& config, int32_t row) { return true; }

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

/* The values of all computer players and of single teams. With more than one team to choose from, row 0 picks whose
 * values the other rows show. A team without values of its own shows those of all computer players dimmed, changing
 * one of them gives the team a copy of its own. Values that have presets get a Preset row after the team row: the
 * arrows step through the presets, Custom is shown while the values match none.
 */
template <typename Rows>
class AiTeamSettingsModel : public AiSettingsModel {
    using Config = typename Rows::Config;

    std::vector<int32_t> teams;
    size_t team_index{0};
    int32_t page{0};

    [[nodiscard]] int32_t GetTeam() const { return teams[team_index]; }
    [[nodiscard]] bool HasTeamRow() const { return teams.size() > 1; }
    [[nodiscard]] bool IsTeamRow(int32_t row) const { return HasTeamRow() && row == 0; }
    [[nodiscard]] static constexpr bool HasPresetRow() { return Rows::PresetCount > 0; }
    [[nodiscard]] bool IsPresetRow(int32_t row) const { return HasPresetRow() && row == (HasTeamRow() ? 1 : 0); }
    /* values on more than one page get a Page row after the preset row */
    [[nodiscard]] static constexpr bool HasPageRow() { return Rows::PageCount > 1; }
    [[nodiscard]] int32_t GetFirstValueRow() const {
        return (HasTeamRow() ? 1 : 0) + (HasPresetRow() ? 1 : 0) + (HasPageRow() ? 1 : 0);
    }
    [[nodiscard]] bool IsPageRow(int32_t row) const { return HasPageRow() && row == GetFirstValueRow() - 1; }
    [[nodiscard]] int32_t GetValueRow(int32_t row) const { return Rows::GetPageValue(page, row - GetFirstValueRow()); }
    [[nodiscard]] int32_t FindPreset() const {
        if constexpr (Rows::PresetCount > 0) {
            return Rows::FindPreset(GetConfig());

        } else {
            return -1;
        }
    }

    /* a team gets values of its own, all computer players change their shared values */
    void ApplyPreset(int32_t preset) {
        if constexpr (Rows::PresetCount > 0) {
            Rows::ApplyPreset(GetWritableConfig(), std::clamp(preset, 0, Rows::PresetCount - 1));
        }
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
    }

    [[nodiscard]] const char* GetTitle() const override { return Rows::GetTitle(); }
    [[nodiscard]] int32_t GetRowCount() const override { return Rows::GetPageRows(page) + GetFirstValueRow(); }
    /* the layout fits the page with the most rows */
    [[nodiscard]] int32_t GetLayoutRowCount() const override { return Rows::PageRowCount + GetFirstValueRow(); }

    [[nodiscard]] const char* GetLabel(int32_t row) const override {
        return IsTeamRow(row)     ? _(d74f)
               : IsPresetRow(row) ? _(d78d)
               : IsPageRow(row)   ? _(d8b6)
                                  : Rows::GetLabel(GetValueRow(row));
    }

    [[nodiscard]] std::string GetText(int32_t row) const override {
        if (IsTeamRow(row)) {
            const int32_t team = GetTeam();

            return AiTeams_IsTeam(team) ? std::format("{} {}: {}", _(d751), team + 1, menu_get_team_color_name(team))
                                        : std::string(_(d750));
        }

        if (IsPresetRow(row)) {
            if constexpr (Rows::PresetCount > 0) {
                const int32_t preset = FindPreset();

                return preset >= 0 ? std::string(Rows::GetPresetName(preset)) : std::string(_(d85a));

            } else {
                return {};
            }
        }

        if (IsPageRow(row)) {
            return Rows::GetPageName(page);
        }

        return Rows::GetText(GetConfig(), GetValueRow(row));
    }

    /* team colors such as blue are hard to read as text on black */
    [[nodiscard]] int32_t GetSwatchColor(int32_t row) const override {
        return IsTeamRow(row) && AiTeams_IsTeam(GetTeam()) ? ResourceManager_GetTeamDisplayColor(GetTeam()) : -1;
    }

    [[nodiscard]] const char* GetDescription(int32_t row) const override {
        if (IsTeamRow(row)) {
            return !AiTeams_IsTeam(GetTeam()) ? _(d752) : HasOwnValues() ? _(d753) : _(d754);
        }

        if (IsPresetRow(row)) {
            if constexpr (Rows::PresetCount > 0) {
                const int32_t preset = FindPreset();

                return preset >= 0 ? Rows::GetPresetDescription(preset) : _(d85b);

            } else {
                return "";
            }
        }

        if (IsPageRow(row)) {
            return _(d8b7);
        }

        return Rows::GetDescription(GetConfig(), GetValueRow(row));
    }

    [[nodiscard]] int32_t GetValue(int32_t row) const override {
        if (IsPresetRow(row)) {
            return FindPreset();
        }

        if (IsPageRow(row)) {
            return page;
        }

        return IsTeamRow(row) ? static_cast<int32_t>(team_index) : Rows::GetValue(GetConfig(), GetValueRow(row));
    }

    void SetValue(int32_t row, int32_t value) override {
        if (IsPresetRow(row)) {
            ApplyPreset(value);

        } else if (IsPageRow(row)) {
            page = std::clamp(value, 0, Rows::PageCount - 1);

        } else if (!IsTeamRow(row)) {
            Rows::SetValue(GetWritableConfig(), GetValueRow(row), value);
        }
    }

    [[nodiscard]] bool IsChoice(int32_t row) const override {
        return IsTeamRow(row) || IsPresetRow(row) || IsPageRow(row) || Rows::IsChoice(GetValueRow(row));
    }

    [[nodiscard]] bool IsActive(int32_t row) const override {
        if (IsTeamRow(row) || IsPresetRow(row) || IsPageRow(row)) {
            return true;
        }

        return Rows::IsActive(GetConfig(), GetValueRow(row)) && (!AiTeams_IsTeam(GetTeam()) || HasOwnValues());
    }

    void Step(int32_t row, int32_t direction) override {
        if (IsTeamRow(row)) {
            team_index = (team_index + teams.size() + direction) % teams.size();

        } else if (IsPageRow(row)) {
            page = (page + direction + Rows::PageCount) % Rows::PageCount;

        } else if (IsPresetRow(row)) {
            if constexpr (Rows::PresetCount > 0) {
                const int32_t current = FindPreset();

                /* from Custom the arrows go to the first or the last preset */
                ApplyPreset(current < 0 ? (direction > 0 ? 0 : Rows::PresetCount - 1)
                                        : (current + direction + Rows::PresetCount) % Rows::PresetCount);
            }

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
class AiStrategyModel : public AiSettingsModel {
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
    [[nodiscard]] bool HasLongLabels() const override { return true; }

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

/* The saved loadout of every computer team of the new game (the Custom Game Menu), a row per team: "AI choice" (the
 * computer player buys for its strategy) or one of the saved loadouts.
 *
 * For a team whose clan is chosen, the dialog estimates what the loadout will spend: the credits of the game plus the
 * clan's bonus. Clans with loadout rules (Axis Inc. gets more constructors and engineers) get other free units, and
 * cargo the loadout put into free units the team does not get cannot be bought. The estimate uses the cost the
 * loadout file records. Loadouts that will be cut or leave credits unspent are flagged and listed when the dialog is
 * accepted.
 */
class AiLoadoutModel : public AiSettingsModel {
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

    [[nodiscard]] bool HasLongLabels() const override { return true; }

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

/* The rules of the game: the rule that eliminates nearly dead teams, see elimination.hpp, the three rules of
 * repairupgrade.hpp, and two rules that are read from the settings at any time. The first six rows are those of the
 * game: new games take them from the settings, so a dialog opened for a game being played (\p in_game) shows and
 * changes the running game instead, where they are locked if the game cannot have them.
 */
class EliminationModel : public AiSettingsModel {
    static constexpr int32_t RowCount{16};
    static constexpr int32_t GameRowCount{12};

    int32_t values[RowCount]{};
    bool in_game;
    bool elimination_locked;
    bool rules_locked;
    bool auto_bulldozers_locked;
    bool auto_repair_locked;
    bool auto_supply_locked;

public:
    explicit EliminationModel(bool in_game)
        : in_game(in_game),
          elimination_locked(in_game && !Elimination_IsAvailable()),
          rules_locked(in_game && !RepairUpgrade_AreRulesAvailable()),
          auto_bulldozers_locked(in_game && !AutoBulldozers_IsAvailable()),
          auto_repair_locked(in_game && !AutoRepair_IsAvailable()),
          auto_supply_locked(in_game && !AutoSupply_IsAvailable()) {
        const auto settings = ResourceManager_GetSettings();

        if (in_game) {
            values[0] = Elimination_GetUnits();
            values[1] = Elimination_GetTurns();
            values[2] = Elimination_GetHumans() ? 1 : 0;
            values[3] = RepairUpgrade_IsOn() ? 1 : 0;
            values[4] = BuilderSupply_IsOn() ? 1 : 0;
            values[5] = BulldozerFix_IsOn() ? 1 : 0;
            values[6] = TransportBuilders_IsOn() ? 1 : 0;
            values[7] = FactoryProgress_IsOn() ? 1 : 0;
            values[8] = MiningSpare_IsOn() ? 1 : 0;
            values[9] = AutoBulldozers_IsOn() ? 1 : 0;
            values[10] = AutoRepair_IsOn() ? 1 : 0;
            values[11] = AutoSupply_IsOn() ? 1 : 0;

        } else {
            values[0] = settings->GetNumericValue("eliminate_units");
            values[1] = settings->GetNumericValue("eliminate_turns");
            values[2] = settings->GetNumericValue("eliminate_humans");
            values[3] = settings->GetNumericValue("repair_upgrades");
            values[4] = settings->GetNumericValue("supply_busy_builders");
            values[5] = settings->GetNumericValue("bulldozer_pile_fix");
            values[6] = settings->GetNumericValue("transport_builders");
            values[7] = settings->GetNumericValue("factory_keeps_progress");
            values[8] = settings->GetNumericValue("mining_spare_capacity");
            values[9] = settings->GetNumericValue("auto_bulldozers");
            values[10] = settings->GetNumericValue("auto_repair");
            values[11] = settings->GetNumericValue("auto_supply");
        }

        values[12] = settings->GetNumericValue("repair_lost_units");
        values[13] = settings->GetNumericValue("safe_save");
        values[14] = settings->GetNumericValue("mark_lost_production");
        values[15] = settings->GetNumericValue("mark_full_storage");

        for (int32_t row = 0; row < RowCount; ++row) {
            SetValue(row, values[row]);
        }
    }

    /* writes the values to the running game or to the settings that new games take them from, the last two rows
     * always go to the settings
     */
    void Apply() const {
        const auto settings = ResourceManager_GetSettings();

        if (in_game) {
            if (!elimination_locked) {
                Elimination_SetRules(values[0], values[1], values[2] != 0);
            }

            if (!rules_locked) {
                RepairUpgrade_SetOn(values[3] != 0);
                BuilderSupply_SetOn(values[4] != 0);
                BulldozerFix_SetOn(values[5] != 0);
                TransportBuilders_SetOn(values[6] != 0);
                FactoryProgress_SetOn(values[7] != 0);
                MiningSpare_SetOn(values[8] != 0);
            }

            if (!auto_bulldozers_locked) {
                AutoBulldozers_SetOn(values[9] != 0);
            }

            if (!auto_repair_locked) {
                AutoRepair_SetOn(values[10] != 0);
            }

            if (!auto_supply_locked) {
                AutoSupply_SetOn(values[11] != 0);
            }

        } else {
            settings->SetNumericValue("eliminate_units", values[0]);
            settings->SetNumericValue("eliminate_turns", values[1]);
            settings->SetNumericValue("eliminate_humans", values[2]);
            settings->SetNumericValue("repair_upgrades", values[3]);
            settings->SetNumericValue("supply_busy_builders", values[4]);
            settings->SetNumericValue("bulldozer_pile_fix", values[5]);
            settings->SetNumericValue("transport_builders", values[6]);
            settings->SetNumericValue("factory_keeps_progress", values[7]);
            settings->SetNumericValue("mining_spare_capacity", values[8]);
            settings->SetNumericValue("auto_bulldozers", values[9]);
            settings->SetNumericValue("auto_repair", values[10]);
            settings->SetNumericValue("auto_supply", values[11]);
        }

        settings->SetNumericValue("repair_lost_units", values[12]);
        settings->SetNumericValue("safe_save", values[13]);
        settings->SetNumericValue("mark_lost_production", values[14]);
        settings->SetNumericValue("mark_full_storage", values[15]);
    }

    [[nodiscard]] const char* GetTitle() const override { return _(d7a8); }
    [[nodiscard]] int32_t GetRowCount() const override { return RowCount; }

    [[nodiscard]] const char* GetLabel(int32_t row) const override {
        return row == 0    ? _(d79f)
               : row == 1  ? _(d7a2)
               : row == 2  ? _(d7a4)
               : row == 3  ? _(d7c9)
               : row == 4  ? _(d7cb)
               : row == 5  ? _(d7cd)
               : row == 6  ? _(d887)
               : row == 7  ? _(dd71)
               : row == 8  ? _(dd73)
               : row == 9  ? _(dd75)
               : row == 10 ? _(dda7)
               : row == 11 ? _(ddad)
               : row == 12 ? _(d84a)
               : row == 13 ? _(d84e)
               : row == 14 ? _(dd9c)
                           : _(dd9e);
    }

    [[nodiscard]] std::string GetText(int32_t row) const override {
        if (row == 0) {
            return values[0] == 0 ? std::string(_(d7a0)) : std::format("{}", values[0]);
        }

        if (row == 1) {
            return std::format("{}", values[1]);
        }

        return values[row] ? _(d7a6) : _(d7a5);
    }

    [[nodiscard]] const char* GetDescription(int32_t row) const override {
        if (IsLocked(row)) {
            return _(d877);
        }

        return row == 0    ? _(d7a1)
               : row == 1  ? _(d7a3)
               : row == 2  ? _(d7a7)
               : row == 3  ? _(d7ca)
               : row == 4  ? _(d7cc)
               : row == 5  ? _(d7ce)
               : row == 6  ? _(d888)
               : row == 7  ? _(dd72)
               : row == 8  ? _(dd74)
               : row == 9  ? _(dd76)
               : row == 10 ? _(dda8)
               : row == 11 ? _(ddae)
               : row == 12 ? _(d84b)
               : row == 13 ? _(d84f)
               : row == 14 ? _(dd9d)
                           : _(dd9f);
    }

    [[nodiscard]] int32_t GetValue(int32_t row) const override { return values[row]; }

    void SetValue(int32_t row, int32_t value) override {
        if (row < 0 || row >= RowCount) {
            return;
        }

        if (row == 0) {
            values[0] = std::clamp(value, 0, ELIMINATION_MAX_UNITS);

        } else if (row == 1) {
            values[1] = std::clamp(value, 1, ELIMINATION_MAX_TURNS);

        } else {
            values[row] = value != 0 ? 1 : 0;
        }
    }

    [[nodiscard]] bool IsChoice(int32_t row) const override { return row >= 2; }

    [[nodiscard]] bool IsLocked(int32_t row) const override {
        /* the auto bulldozer, auto repair and auto supply rules can be switched in every game but a network game */
        return row < 3              ? elimination_locked
               : row == 9           ? auto_bulldozers_locked
               : row == 10          ? auto_repair_locked
               : row == 11          ? auto_supply_locked
               : row < GameRowCount ? rules_locked
                                    : false;
    }

    /* without units to count the other two elimination rows do nothing */
    [[nodiscard]] bool IsActive(int32_t row) const override {
        return !IsLocked(row) && (row == 0 || row >= 3 || values[0] > 0);
    }

    [[nodiscard]] bool HasLongLabels() const override { return true; }

    void Step(int32_t row, int32_t direction) override {
        if (row >= 2) {
            values[row] = 1 - values[row];

        } else {
            SetValue(row, values[row] + direction);
        }
    }

    void RestoreDefaults(bool in_game) override {
        constexpr int32_t defaults[RowCount] = {0, 2, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};

        for (int32_t row = 0; row < RowCount; ++row) {
            if (!IsLocked(row)) {
                values[row] = defaults[row];
            }
        }
    }
};

/* The keys of the map displays, see hotkeys.hpp. They are SDL scancodes, any key that the game does not use on the map
 * can be pressed. Several displays can share a key, that is how the ground and air ranges are both shown by Shift.
 */
class TogglesModel : public AiSettingsModel {
    static constexpr int32_t Defaults[HOTKEY_COUNT] = {SDL_SCANCODE_LSHIFT,  SDL_SCANCODE_LSHIFT, SDL_SCANCODE_UNKNOWN,
                                                       SDL_SCANCODE_LCTRL,   SDL_SCANCODE_LCTRL,  SDL_SCANCODE_LALT,
                                                       SDL_SCANCODE_CAPSLOCK};

    std::array<int32_t, HOTKEY_COUNT> keys{};

public:
    TogglesModel() {
        for (int32_t action = 0; action < HOTKEY_COUNT; ++action) {
            keys[action] = Hotkeys_GetKey(action);
        }
    }

    /* the game reads the keys whenever it uses them */
    void Apply() const {
        for (int32_t action = 0; action < HOTKEY_COUNT; ++action) {
            Hotkeys_SetKey(action, keys[action]);
        }

        (void)ResourceManager_GetSettings()->Save();
    }

    [[nodiscard]] const char* GetTitle() const override { return _(d856); }
    [[nodiscard]] int32_t GetRowCount() const override { return HOTKEY_COUNT; }
    [[nodiscard]] const char* GetLabel(int32_t row) const override { return Hotkeys_GetActionName(row); }
    [[nodiscard]] std::string GetText(int32_t row) const override { return Hotkeys_GetKeyName(keys[row]); }

    [[nodiscard]] const char* GetDescription(int32_t row) const override {
        switch (row) {
            case HOTKEY_OWN_GROUND_RANGE:
                return _(d870);
            case HOTKEY_OWN_AIR_RANGE:
                return _(d871);
            case HOTKEY_OWN_SCAN_RANGE:
                return _(d872);
            case HOTKEY_ENEMY_GROUND_RANGE:
                return _(d873);
            case HOTKEY_ENEMY_AIR_RANGE:
                return _(d874);
            case HOTKEY_ENEMY_SCAN_RANGE:
                return _(d875);
            default:
                return _(d876);
        }
    }

    [[nodiscard]] int32_t GetValue(int32_t row) const override { return keys[row]; }

    void SetValue(int32_t row, int32_t value) override {
        keys[row] = Hotkeys_IsAllowed(value) ? Hotkeys_Normalize(value) : 0;
    }

    [[nodiscard]] bool IsChoice(int32_t row) const override { return false; }
    [[nodiscard]] bool IsKey(int32_t row) const override { return true; }
    [[nodiscard]] bool UsesScancodes() const override { return true; }
    [[nodiscard]] bool HasLongLabels() const override { return true; }

    /* the game uses some keys on the map */
    [[nodiscard]] std::string CheckKey(int32_t row, int32_t key) const override {
        return Hotkeys_IsAllowed(key) ? std::string() : std::string(_(d765));
    }

    void Step(int32_t row, int32_t direction) override {}

    void RestoreDefaults(bool in_game) override {
        for (int32_t action = 0; action < HOTKEY_COUNT; ++action) {
            keys[action] = Defaults[action];
        }
    }
};

/* The switches of the quick actions and of the extra displays, and the keys of the quick actions. A switch that is off
 * removes the feature from the game, see the settings of the same names. The first page holds the actions, the second
 * the displays of units in enemy range and the auto units, the third the buttons of the commands (Move units, Follow)
 * and the speed of the computer turns.
 * Row 0 is the Page row; the dialog is opened again when the page changes, as the pages have different numbers of rows.
 */
class ActionsModel : public AiSettingsModel {
    static constexpr int32_t ValueCount{30};
    static constexpr int32_t PageCount{3};
    /* the values of the first page, then those of the second page, the last ones are those of the third page */
    static constexpr int32_t FirstPageValues{14};
    static constexpr int32_t SecondPageValues{13};

    struct Row {
        const char* setting;
        int32_t default_value;
        bool is_key;
        /* the value of the switch that a key belongs to */
        int32_t switch_row;
        /* the number of values of a row that is not a key: 2 for a switch, more for a choice */
        int32_t choices;
    };

    static constexpr Row Rows[ValueCount] = {{"quick_fill_empty", 1, false, -1, 2},
                                             {"key_fill", 'Q', true, 0, 2},
                                             {"key_empty", 'E', true, 0, 2},
                                             {"quick_repeat_build", 1, false, -1, 2},
                                             {"key_repeat_build", 'C', true, 3, 2},
                                             {"square_build_button", 1, false, -1, 2},
                                             {"max_material_button", 1, false, -1, 2},
                                             {"connector_transfer", 1, false, -1, 2},
                                             {"unit_info_lines", 1, false, -1, 2},
                                             {"upgrade_cost_hints", 1, false, -1, 2},
                                             {"economy_report", 1, false, -1, 2},
                                             {"start_new_buildings", 1, false, -1, 2},
                                             {"cycle_buttons", 1, false, -1, 2},
                                             {"build_rate_checkboxes", 1, false, -1, 2},
                                             {"auto_units_avoid_danger", 1, false, -1, 2},
                                             {"auto_units_abandon_action", 1, false, -1, 2},
                                             {"mark_in_selected_enemy_range", 1, false, -1, 2},
                                             {"mark_in_enemy_range", 0, false, -1, 2},
                                             {"mark_hidden_in_enemy_range", 0, false, -1, 2},
                                             {"end_turn_checklist", 1, false, -1, 2},
                                             {"end_turn_confirm", 0, false, -1, 2},
                                             {"auto_area_draw", 1, false, -1, 2},
                                             {"turn_overview", 0, false, -1, 2},
                                             {"storage_bar_buildings", 0, false, -1, 2},
                                             {"storage_bar_units", 0, false, -1, 2},
                                             {"storage_bar_mining", 3, false, -1, 4},
                                             {"auto_badge", 1, false, -1, 2},
                                             {"move_units_button", 1, false, -1, 2},
                                             {"follow_button", 1, false, -1, 2},
                                             {"fast_computer_turns", 1, false, -1, 2}};

    int32_t values[ValueCount];
    int32_t page{0};

    [[nodiscard]] static bool IsPageRow(int32_t row) { return row == 0; }
    /* the value a row of the page shows */
    [[nodiscard]] int32_t GetValueIndex(int32_t row) const { return row - 1 + GetPageFirstValue(page); }
    /* the index of the first value of a page */
    [[nodiscard]] static int32_t GetPageFirstValue(int32_t page) {
        return page == 0 ? 0 : (page == 1 ? FirstPageValues : FirstPageValues + SecondPageValues);
    }
    /* the number of values of a page */
    [[nodiscard]] static int32_t GetPageValueCount(int32_t page) {
        return page == 0 ? FirstPageValues
                         : (page == 1 ? SecondPageValues : ValueCount - FirstPageValues - SecondPageValues);
    }
    /* a key is a character code, a switch is 0 or 1, a choice is one of its values */
    [[nodiscard]] static int32_t Sanitize(const Row& row, int32_t value) {
        if (row.is_key) {
            return std::clamp(value, 0, 255);
        }

        return row.choices > 2 ? std::clamp(value, 0, row.choices - 1) : (value != 0 ? 1 : 0);
    }

public:
    ActionsModel() {
        const auto settings = ResourceManager_GetSettings();

        for (int32_t value = 0; value < ValueCount; ++value) {
            values[value] = settings->GetNumericValue(Rows[value].setting, Rows[value].default_value);

            values[value] = Sanitize(Rows[value], values[value]);
        }
    }

    /* writes the values to the settings, the game reads them whenever it uses them */
    void Apply() const {
        const auto settings = ResourceManager_GetSettings();

        for (int32_t value = 0; value < ValueCount; ++value) {
            settings->SetNumericValue(Rows[value].setting, values[value]);
        }

        (void)settings->Save();
    }

    [[nodiscard]] const char* GetTitle() const override { return _(d831); }

    [[nodiscard]] int32_t GetRowCount() const override { return 1 + GetPageValueCount(page); }

    /* all pages use the layout of the rows of the first page */
    [[nodiscard]] int32_t GetLayoutRowCount() const override { return FirstPageValues; }

    /* "Mark range of selected" is longer than the labels of the other dialogs, the values are short */
    [[nodiscard]] int32_t GetExtraLabelWidth() const override { return 12; }

    [[nodiscard]] const char* GetLabel(int32_t row) const override {
        if (IsPageRow(row)) {
            return _(d8b6);
        }

        switch (GetValueIndex(row)) {
            case 0:
                return _(d832);
            case 1:
                return _(d834);
            case 2:
                return _(d836);
            case 3:
                return _(d838);
            case 4:
                return _(d83a);
            case 5:
                return _(d83c);
            case 6:
                return _(d83e);
            case 7:
                return _(d840);
            case 8:
                return _(d842);
            case 9:
                return _(d844);
            case 10:
                return _(d846);
            case 11:
                return _(d8a8);
            case 12:
                return _(dd8a);
            case 13:
                return _(dd8c);
            case 14:
                return _(dd91);
            case 15:
                return _(ddf8);
            case 16:
                return _(dd93);
            case 17:
                return _(dd96);
            case 18:
                return _(dd99);
            case 19:
                return _(dda0);
            case 21:
                return _(ddb0);
            case 22:
                return _(ddb4);
            case 23:
                return _(ddc7);
            case 24:
                return _(ddc9);
            case 25:
                return _(ddcb);
            case 26:
                return _(ddcd);
            case 27:
                return _(dddd);
            case 28:
                return _(ddf2);
            case 29:
                return _(ddfa);
            default:
                return _(dda2);
        }
    }

    [[nodiscard]] std::string GetText(int32_t row) const override {
        if (IsPageRow(row)) {
            return page == 0 ? _(dd8e) : (page == 1 ? _(dd8f) : _(ddf4));
        }

        const int32_t value = GetValueIndex(row);

        if (Rows[value].is_key) {
            return values[value] == 0 ? std::string(_(d761)) : std::string(1, static_cast<char>(values[value]));
        }

        if (Rows[value].choices > 2) {
            /* the cargo the bar of the mining stations shows */
            switch (values[value]) {
                case 0:
                    return _(ddcf);
                case 1:
                    return _(ddd0);
                case 2:
                    return _(ddd1);
                default:
                    return _(ddd2);
            }
        }

        return values[value] ? _(d748) : _(d747);
    }

    [[nodiscard]] const char* GetDescription(int32_t row) const override {
        if (IsPageRow(row)) {
            return _(dd90);
        }

        switch (GetValueIndex(row)) {
            case 0:
                return _(d833);
            case 1:
                return _(d835);
            case 2:
                return _(d837);
            case 3:
                return _(d839);
            case 4:
                return _(d83b);
            case 5:
                return _(d83d);
            case 6:
                return _(d83f);
            case 7:
                return _(d841);
            case 8:
                return _(d843);
            case 9:
                return _(d845);
            case 10:
                return _(d847);
            case 11:
                return _(d8a9);
            case 12:
                return _(dd8b);
            case 13:
                return _(dd8d);
            case 14:
                return _(dd92);
            case 15:
                return _(ddf9);
            case 16:
                return _(dd94);
            case 17:
                return _(dd97);
            case 18:
                return _(dd9a);
            case 19:
                return _(dda1);
            case 21:
                return _(ddb1);
            case 22:
                return _(ddb5);
            case 23:
                return _(ddc8);
            case 24:
                return _(ddca);
            case 25:
                return _(ddcc);
            case 26:
                return _(ddce);
            case 27:
                return _(ddde);
            case 28:
                return _(ddf3);
            case 29:
                return _(ddfb);
            default:
                return _(dda3);
        }
    }

    [[nodiscard]] int32_t GetValue(int32_t row) const override {
        return IsPageRow(row) ? page : values[GetValueIndex(row)];
    }

    void SetValue(int32_t row, int32_t value) override {
        if (IsPageRow(row)) {
            page = std::clamp(value, 0, PageCount - 1);

            return;
        }

        const int32_t index = GetValueIndex(row);

        values[index] = Sanitize(Rows[index], value);
    }

    [[nodiscard]] bool IsChoice(int32_t row) const override {
        return IsPageRow(row) || !Rows[GetValueIndex(row)].is_key;
    }

    [[nodiscard]] bool IsKey(int32_t row) const override { return !IsPageRow(row) && Rows[GetValueIndex(row)].is_key; }

    /* a key row does nothing while its switch is off */
    [[nodiscard]] bool IsActive(int32_t row) const override {
        if (IsPageRow(row)) {
            return true;
        }

        const int32_t switch_row = Rows[GetValueIndex(row)].switch_row;

        return switch_row < 0 || values[switch_row] != 0;
    }

    /* the quick keys differ from each other and from the keys of the map and the popup menu, except that the key a row
     * has by default is always allowed for it
     */
    [[nodiscard]] std::string CheckKey(int32_t row, int32_t key) const override {
        const int32_t index = GetValueIndex(row);
        bool used = key != Rows[index].default_value && !GameManager_IsQuickKeyAvailable(key);

        for (int32_t other = 0; other < ValueCount; ++other) {
            used = used || (other != index && Rows[other].is_key && values[other] == key);
        }

        if (used) {
            char text[80];

            SDL_snprintf(text, sizeof(text), _(d849), static_cast<int>(key));

            return text;
        }

        return {};
    }

    void Step(int32_t row, int32_t direction) override {
        if (IsPageRow(row)) {
            page = (page + direction + PageCount) % PageCount;

        } else if (!Rows[GetValueIndex(row)].is_key) {
            const int32_t index = GetValueIndex(row);
            const int32_t choices = Rows[index].choices;

            /* a switch toggles whichever way the arrow points, a choice steps through its values */
            values[index] = choices > 2 ? (values[index] + direction + choices) % choices : 1 - values[index];
        }
    }

    /* the values of all pages */
    void RestoreDefaults(bool in_game) override {
        for (int32_t value = 0; value < ValueCount; ++value) {
            values[value] = Rows[value].default_value;
        }
    }
};

/* Where things go in the dialog frame. Short lists use the frame of the game's message boxes, longer ones the frame of
 * the preferences.
 */
struct AiSettingsLayout {
    ResourceID frame;
    int32_t left;
    int32_t right;
    Rect title;
    int32_t rows_uly;
    int32_t row_height;
    int32_t label_width;
    int32_t info_uly;
    int32_t info_height;
    int32_t buttons_uly;
    int32_t buttons_ulx[3];
};

constexpr AiSettingsLayout AiSettingsMenu_SmallLayout{HELPFRAM, 20, 285, {20, 10, 285, 22}, 25, 16, 112,
                                                      170,      22, 193, {45, 115, 185}};
constexpr AiSettingsLayout AiSettingsMenu_LargeLayout{PREFSPIC, 30, 370, {108, 12, 292, 29}, 50, 20, 150,
                                                      290,      80, 383, {95, 168, 241}};
/* The strategies of the computer players: a team and its clan as the label, the strategy in a field of its own. */
constexpr AiSettingsLayout AiSettingsMenu_LongLabelLayout{PREFSPIC, 30, 370, {108, 12, 292, 29}, 60, 24, 165,
                                                          290,      80, 383, {95, 168, 241}};
/* Many rows: the rows start higher and the information box is shorter, so that every row keeps 16 pixels. */
constexpr AiSettingsLayout AiSettingsMenu_TallLayout{PREFSPIC, 30, 370, {108, 12, 292, 29}, 38, 20, 150,
                                                     336,      44, 383, {95, 168, 241}};
/* Long labels and many rows (the Rules dialog has 16): the rows start higher and the information box is shorter, as in
 * the tall layout, so that every row keeps 16 pixels and none runs into the information box.
 */
constexpr AiSettingsLayout AiSettingsMenu_TallLongLabelLayout{PREFSPIC, 30, 370, {108, 12, 292, 29}, 38, 20, 165,
                                                              336,      44, 383, {95, 168, 241}};
constexpr int32_t AiSettingsMenu_SmallLayoutRows{9};
constexpr int32_t AiSettingsMenu_LargeLayoutRows{14};
constexpr int32_t AiSettingsMenu_MaxRows{20};

const AiSettingsLayout& AiSettingsMenu_GetLayout(const AiSettingsModel& model);

/* the layout of the model with the extra width of its labels */
AiSettingsLayout AiSettingsMenu_GetModelLayout(const AiSettingsModel& model) {
    AiSettingsLayout layout = AiSettingsMenu_GetLayout(model);

    layout.label_width += model.GetExtraLabelWidth();

    return layout;
}

const AiSettingsLayout& AiSettingsMenu_GetLayout(const AiSettingsModel& model) {
    if (model.HasLongLabels()) {
        return model.GetLayoutRowCount() <= AiSettingsMenu_LargeLayoutRows ? AiSettingsMenu_LongLabelLayout
                                                                           : AiSettingsMenu_TallLongLabelLayout;
    }

    if (model.GetLayoutRowCount() <= AiSettingsMenu_SmallLayoutRows) {
        return AiSettingsMenu_SmallLayout;
    }

    return model.GetLayoutRowCount() <= AiSettingsMenu_LargeLayoutRows ? AiSettingsMenu_LargeLayout
                                                                       : AiSettingsMenu_TallLayout;
}

enum : int32_t {
    AI_SETTINGS_MENU_KEY_DEFAULTS = 1000,
    AI_SETTINGS_MENU_KEY_PREVIOUS = 1100,
    AI_SETTINGS_MENU_KEY_NEXT = AI_SETTINGS_MENU_KEY_PREVIOUS + AiSettingsMenu_MaxRows,
    AI_SETTINGS_MENU_KEY_FIELD = AI_SETTINGS_MENU_KEY_NEXT + AiSettingsMenu_MaxRows,
    AI_SETTINGS_MENU_KEY_ACTION = AI_SETTINGS_MENU_KEY_FIELD + AiSettingsMenu_MaxRows,
};

/* the row action button sits at the right end of the label column */
constexpr int32_t AiSettingsMenu_ActionGap{4};

class AiSettingsMenu : public Window {
    AiSettingsModel& model;
    const AiSettingsLayout layout;
    WindowInfo window;
    bool in_game;
    int32_t row_count;
    int32_t row_height;
    int32_t arrow_width;
    int32_t arrow_height;
    int32_t info_row{0};
    Button* button_ok{nullptr};
    Button* button_cancel{nullptr};
    Button* button_defaults{nullptr};
    std::string info_text;
    /* the row the mouse is over, -1 for none */
    int32_t hover_row{-1};
    std::vector<Button*> row_buttons;
    TextEdit* text_edit{nullptr};
    int32_t edit_row{-1};
    /* the key row that waits for a key press */
    int32_t key_row{-1};
    /* the keys that were held when a scancode capture started, only keys pressed from then on count */
    std::array<bool, SDL_SCANCODE_COUNT> held_keys{};
    char edit_buffer[12]{};
    std::unique_ptr<uint8_t[]> info_background;
    /* the background of the labels, a page change draws other labels */
    std::unique_ptr<uint8_t[]> label_background;
    bool event_done{false};
    bool event_cancel{false};
    /* the rows of the model changed in number, the dialog was left to be opened again for the new rows */
    bool reopen{false};

    Button* CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption, int32_t r_value,
                         ResourceID sfx);
    [[nodiscard]] int32_t GetRowUly(int32_t row) const { return layout.rows_uly + row * row_height; }
    /* the room the labels have, less where rows have an action button */
    [[nodiscard]] int32_t GetLabelWidth() const;
    int32_t action_width{0};
    [[nodiscard]] Rect GetFieldBounds(int32_t row) const;
    void DrawRow(int32_t row);
    void DrawRows();
    void DrawInfo();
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
    AiSettingsMenu(AiSettingsModel& model, bool in_game);
    ~AiSettingsMenu() override;

    bool Run();

    /* a model whose page has other rows than the one before wants a dialog of its own for them: Run() returned false
     * without the player having cancelled
     */
    [[nodiscard]] bool WantsReopen() const { return reopen; }
};

AiSettingsMenu::AiSettingsMenu(AiSettingsModel& model, bool in_game)
    : Window(AiSettingsMenu_GetLayout(model).frame, GameManager_GetDialogWindowCenterMode()),
      model(model),
      layout(AiSettingsMenu_GetModelLayout(model)),
      in_game(in_game),
      row_count(std::min(model.GetRowCount(), AiSettingsMenu_MaxRows)),
      row_height(layout.row_height) {
    /* more rows than the layout has room for get closer together; the row height follows the largest page (the layout
     * row count), so that the rows do not move when the page changes and a shorter page just ends earlier
     */
    const int32_t layout_rows = std::min(std::max(model.GetLayoutRowCount(), row_count), AiSettingsMenu_MaxRows);

    if (layout_rows > 0 && layout.rows_uly + layout_rows * row_height > layout.info_uly) {
        row_height = std::max(16, (layout.info_uly - layout.rows_uly) / layout_rows);
    }

    Cursor_SetCursor(CURSOR_HAND);
    SetFlags(WINDOW_MODAL);
    Add();
    FillWindowInfo(&window);

    auto arrow = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(UPGLFT_U));

    arrow_width = arrow ? arrow->width : 18;
    arrow_height = arrow ? arrow->height : 17;

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, model.GetTitle(), layout.title.ulx, layout.title.uly,
                 layout.title.lrx - layout.title.ulx, layout.title.lry - layout.title.uly, COLOR_GREEN, true);

    /* keep the background of the description, it changes with the row in use */
    const int32_t info_width = layout.right - layout.left;

    info_background = std::make_unique<uint8_t[]>(info_width * layout.info_height);

    buf_to_buf(&window.buffer[layout.info_uly * window.width + layout.left], info_width, layout.info_height,
               window.width, info_background.get(), info_width);

    label_background = std::make_unique<uint8_t[]>(layout.label_width * row_count * row_height);

    buf_to_buf(&window.buffer[layout.rows_uly * window.width + layout.left], layout.label_width, row_count * row_height,
               window.width, label_background.get(), layout.label_width);

    for (int32_t row = 0; row < row_count; ++row) {
        const int32_t uly = GetRowUly(row);
        const int32_t arrow_uly = uly + std::max(0, (row_height - arrow_height) / 2);
        const Rect field = GetFieldBounds(row);

        /* the value of a key row is a key, the arrows have nothing to step through */
        Button* previous = nullptr;
        Button* next = nullptr;

        if (!model.IsKey(row)) {
            previous = new (std::nothrow) Button(UPGLFT_U, UPGLFT_D, field.ulx - arrow_width - 2, arrow_uly);
            next = new (std::nothrow) Button(UPGRGT_U, UPGRGT_D, field.lrx + 2, arrow_uly);
        }

        Button* value = new (std::nothrow) Button(field.ulx, field.uly, field.lrx - field.ulx, field.lry - field.uly);

        Button* action = nullptr;

        if (model.GetRowActionCaption()) {
            auto image = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(UNTBTN_U));
            const int32_t action_height = image ? image->height : 21;

            action_width = image ? image->width : 42;
            action = new (std::nothrow) Button(UNTBTN_U, UNTBTN_D, layout.left + layout.label_width - action_width,
                                               uly + std::max(0, (row_height - action_height) / 2));
            action->SetCaption(model.GetRowActionCaption(), 2, 2);
        }

        const int32_t r_values[] = {AI_SETTINGS_MENU_KEY_PREVIOUS + row, AI_SETTINGS_MENU_KEY_NEXT + row,
                                    AI_SETTINGS_MENU_KEY_FIELD + row, AI_SETTINGS_MENU_KEY_ACTION + row};
        Button* const buttons[] = {previous, next, value, action};

        for (int32_t i = 0; i < 4; ++i) {
            if (!buttons[i]) {
                continue;
            }

            buttons[i]->SetRValue(r_values[i]);
            buttons[i]->SetPValue(GNW_INPUT_PRESS + r_values[i]);
            buttons[i]->SetSfx(KCARG0);

            if (i < 2) {
                buttons[i]->Copy(window.id);
            }

            if (i == 3) {
                buttons[i]->SetSfx(NDONE0);
            }

            buttons[i]->RegisterButton(window.id);

            row_buttons.push_back(buttons[i]);
        }
    }

    DrawRows();

    button_defaults = CreateButton(HELPOK_U, HELPOK_D, layout.buttons_ulx[0], layout.buttons_uly,
                                   model.GetRestoreCaption(), AI_SETTINGS_MENU_KEY_DEFAULTS, KCARG0);
    button_cancel =
        CreateButton(HELPOK_U, HELPOK_D, layout.buttons_ulx[1], layout.buttons_uly, _(2879), GNW_KB_KEY_ESCAPE, NCANC0);
    button_ok =
        CreateButton(HELPOK_U, HELPOK_D, layout.buttons_ulx[2], layout.buttons_uly, _(da62), GNW_KB_KEY_RETURN, NDONE0);

    DrawInfo();

    win_draw_rect(window.id, &window.window);
}

AiSettingsMenu::~AiSettingsMenu() {
    if (text_edit) {
        text_edit->LeaveTextEditField();
        delete text_edit;
    }

    delete button_ok;
    delete button_cancel;
    delete button_defaults;

    for (auto button : row_buttons) {
        delete button;
    }

    MouseEvent::Clear();
}

Button* AiSettingsMenu::CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption,
                                     int32_t r_value, ResourceID sfx) {
    Button* button = new (std::nothrow) Button(up, down, ulx, uly);

    if (caption) {
        button->SetCaption(caption, 2, 2);
    }

    button->SetRValue(r_value);
    button->SetPValue(GNW_INPUT_PRESS + r_value);
    button->SetSfx(sfx);
    button->RegisterButton(window.id);

    return button;
}

Rect AiSettingsMenu::GetFieldBounds(int32_t row) const {
    const int32_t uly = GetRowUly(row);
    const int32_t height = std::min(row_height - 3, 15);
    const int32_t top = uly + (row_height - height) / 2;
    const int32_t ulx = layout.left + layout.label_width + arrow_width + 4;
    const int32_t lrx = layout.right - arrow_width - 2;

    return {ulx, top, lrx, top + height};
}

int32_t AiSettingsMenu::GetLabelWidth() const {
    return action_width > 0 ? layout.label_width - action_width - AiSettingsMenu_ActionGap : layout.label_width;
}

void AiSettingsMenu::DrawRow(int32_t row) {
    const Rect field = GetFieldBounds(row);
    const int32_t width = field.lrx - field.ulx;
    const int32_t height = field.lry - field.uly;
    const std::string text = row == key_row ? std::string("?") : model.GetText(row);

    buf_fill(&window.buffer[field.uly * window.width + field.ulx], width, height, window.width, COLOR_BLACK);

    const int32_t swatch_color = model.GetSwatchColor(row);
    int32_t text_ulx = field.ulx;

    if (swatch_color >= 0 && height > 6) {
        const int32_t size = height - 6;

        buf_fill(&window.buffer[(field.uly + 3) * window.width + field.ulx + 4], size * 2, size, window.width,
                 swatch_color);

        /* the text is centered right of the swatch */
        text_ulx = field.ulx + 4 + size * 2 + 2;
    }

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, text.c_str(), text_ulx, field.uly, field.lrx - text_ulx, height,
                 row == key_row        ? COLOR_YELLOW
                 : model.IsActive(row) ? 0xA2
                                       : COLOR_ROMAN_SILVER,
                 true);
}

void AiSettingsMenu::DrawRows() {
    /* the labels too: they change with the page of a dialog with pages */
    /* not under the action buttons, they would be painted over */
    buf_to_buf(label_background.get(), GetLabelWidth(), row_count * row_height, layout.label_width,
               &window.buffer[layout.rows_uly * window.width + layout.left], window.width);

    Text_SetFont(GNW_TEXT_FONT_5);

    for (int32_t row = 0; row < row_count; ++row) {
        Text_TextBox(window.buffer, window.width, model.GetLabel(row), layout.left, GetRowUly(row), GetLabelWidth(),
                     row_height, GNW_TEXT_OUTLINE | 0xFF, false);
    }

    for (int32_t row = 0; row < row_count; ++row) {
        DrawRow(row);
    }
}

void AiSettingsMenu::DrawInfo() {
    const int32_t width = layout.right - layout.left;

    buf_to_buf(info_background.get(), width, layout.info_height, width,
               &window.buffer[layout.info_uly * window.width + layout.left], window.width);

    Text_SetFont(GNW_TEXT_FONT_5);
    std::string text = info_text;

    if (text.empty()) {
        /* the description of the row the mouse is over, or else of the row in use */
        text = model.GetDescription(hover_row >= 0 ? hover_row : info_row);
    }

    Text_TextBox(window.buffer, window.width, text.c_str(), layout.left, layout.info_uly, width, layout.info_height,
                 COLOR_YELLOW, true);
}

/* the row whose label, arrows or field contain the point, -1 for none */
int32_t AiSettingsMenu::GetRowAt(int32_t x, int32_t y) const {
    if (x < layout.left || x >= layout.right) {
        return -1;
    }

    for (int32_t row = 0; row < row_count; ++row) {
        const int32_t uly = GetRowUly(row);

        if (y >= uly && y < uly + row_height) {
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
    if (key_row >= 0 || text_edit) {
        return;
    }

    int32_t x;
    int32_t y;

    mouse_get_position(&x, &y);

    const int32_t row = GetRowAt(x - ulx, y - uly);

    if (row == hover_row) {
        return;
    }

    hover_row = row;
    info_text.clear();

    DrawInfo();

    win_draw_rect(window.id, &window.window);
}

void AiSettingsMenu::Step(int32_t row, int32_t direction) {
    info_row = row;
    info_text.clear();

    model.Step(row, direction);

    if (std::min(model.GetRowCount(), AiSettingsMenu_MaxRows) != row_count) {
        reopen = true;
        event_cancel = true;

        return;
    }

    /* a choice can change how the other rows are shown */
    DrawRows();
    DrawInfo();

    win_draw_rect(window.id, &window.window);
}

void AiSettingsMenu::StartEdit(int32_t row) {
    const Rect field = GetFieldBounds(row);

    info_row = row;
    info_text.clear();
    edit_row = row;

    SDL_snprintf(edit_buffer, sizeof(edit_buffer), "%i", model.GetValue(row));

    buf_fill(&window.buffer[field.uly * window.width + field.ulx], field.lrx - field.ulx, field.lry - field.uly,
             window.width, COLOR_BLACK);

    /* string mode, the number mode does not take a minus sign */
    text_edit =
        new (std::nothrow) TextEdit(&window, edit_buffer, 7, field.ulx + 3, field.uly + 1, field.lrx - field.ulx - 6,
                                    field.lry - field.uly - 1, 0xA2, GNW_TEXT_FONT_5);
    text_edit->SetMode(TEXTEDIT_MODE_STR);
    text_edit->LoadBgImage();
    text_edit->SetEditedText(edit_buffer);
    text_edit->DrawFullText();
    text_edit->EnterTextEditField();

    DrawInfo();

    win_draw_rect(window.id, &window.window);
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

    win_draw_rect(window.id, &window.window);
}

/* the next key press is the key of the row */
void AiSettingsMenu::StartKeyCapture(int32_t row) {
    const int32_t old_row = key_row;

    info_row = row;
    key_row = row;
    info_text = model.UsesScancodes() ? _(d764) : _(d848);

    if (model.UsesScancodes()) {
        for (int32_t scancode = 0; scancode < SDL_SCANCODE_COUNT; ++scancode) {
            held_keys[scancode] = input_is_scancode_pressed(scancode);
        }
    }

    if (old_row >= 0) {
        DrawRow(old_row);
    }

    DrawRow(row);
    DrawInfo();

    win_draw_rect(window.id, &window.window);
}

void AiSettingsMenu::FinishKeyCapture() {
    key_row = -1;
    info_text.clear();

    DrawRows();
    DrawInfo();

    win_draw_rect(window.id, &window.window);
}

/* Returns true if the key was taken. Letters and digits set the key, Del and Backspace clear it, Esc keeps the old one,
 * a click or any other control ends the capture and is handled as usual. A key that is not allowed is refused and the
 * capture goes on.
 */
bool AiSettingsMenu::ProcessKeyCapture(int32_t key) {
    if (model.UsesScancodes()) {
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

            win_draw_rect(window.id, &window.window);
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

                    win_draw_rect(window.id, &window.window);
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

    while (!event_done && !event_cancel) {
        int32_t key = get_input();

        if (key > 0 && key < GNW_INPUT_PRESS) {
            event_release = false;
        }

        ProcessHover();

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

        } else if (key == AI_SETTINGS_MENU_KEY_DEFAULTS) {
            model.RestoreDefaults(in_game);
            info_text.clear();

            DrawRows();
            DrawInfo();

            win_draw_rect(window.id, &window.window);

        } else if (key >= AI_SETTINGS_MENU_KEY_PREVIOUS && key < AI_SETTINGS_MENU_KEY_PREVIOUS + row_count) {
            if (!model.IsLocked(key - AI_SETTINGS_MENU_KEY_PREVIOUS)) {
                Step(key - AI_SETTINGS_MENU_KEY_PREVIOUS, -1);
            }

        } else if (key >= AI_SETTINGS_MENU_KEY_NEXT && key < AI_SETTINGS_MENU_KEY_NEXT + row_count) {
            if (!model.IsLocked(key - AI_SETTINGS_MENU_KEY_NEXT)) {
                Step(key - AI_SETTINGS_MENU_KEY_NEXT, 1);
            }

        } else if (key >= AI_SETTINGS_MENU_KEY_ACTION && key < AI_SETTINGS_MENU_KEY_ACTION + row_count) {
            const int32_t row = key - AI_SETTINGS_MENU_KEY_ACTION;

            model.RunRowAction(row);

            info_row = row;
            info_text.clear();

            DrawRows();
            DrawInfo();

            win_draw_rect(window.id, &window.window);

        } else if (key >= AI_SETTINGS_MENU_KEY_FIELD && key < AI_SETTINGS_MENU_KEY_FIELD + row_count) {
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
    static constexpr int32_t ButtonsUly{30};
    static constexpr int32_t ButtonsStep{32};
    static constexpr int32_t Left{20};
    static constexpr int32_t Right{285};
    static constexpr int32_t InfoUly{160};
    static constexpr int32_t InfoHeight{29};
    static constexpr int32_t ButtonRowUly{193};

    enum : int32_t {
        KEY_ECONOMY = 1000,
        KEY_TARGETING = 1001,
        KEY_RESEARCH = 1002,
        KEY_STRATEGY = 1003,
    };

    WindowInfo window;
    bool in_game;
    bool strategy_available;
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
      strategy_available(in_game && AiStrategyModel().GetRowCount() > 0) {
    Cursor_SetCursor(CURSOR_HAND);
    SetFlags(WINDOW_MODAL);
    Add();
    FillWindowInfo(&window);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, _(d77f), Left, 10, Right - Left, 18, COLOR_GREEN, true);

    const char* const captions[ButtonCount] = {_(d857), _(d858), _(d885), _(d859)};

    for (int32_t i = 0; i < ButtonCount; ++i) {
        buttons[i] = CreateButton(SBLNK_UP, SBLNK_DN, GetButtonBounds(i).ulx, GetButtonBounds(i).uly, captions[i],
                                  KEY_ECONOMY + i, KCARG0, i == 3);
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
    const int32_t ulx = (window.width - ButtonWidth) / 2;
    const int32_t uly = ButtonsUly + index * ButtonsStep;

    return {ulx, uly, ulx + ButtonWidth, uly + ButtonHeight};
}

const char* AiPreferencesMenu::GetDescription(int32_t index) const {
    if (index == 0) {
        return _(d86b);
    }

    if (index == 1) {
        return _(d86c);
    }

    if (index == 2) {
        return _(d886);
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

            case KEY_TARGETING: {
                AiTargetingMenu_Edit(in_game);
            } break;

            case KEY_RESEARCH: {
                AiResearchMenu_Edit(in_game);
            } break;

            case KEY_STRATEGY: {
                if (strategy_available) {
                    AiStrategyMenu_Edit();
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
    bool result;
    bool reopen;

    /* pages with different numbers of rows (the AI economy pages) leave the dialog and open it again for the new rows
     */
    do {
        AiSettingsMenu menu(model, in_game);

        result = menu.Run();
        reopen = menu.WantsReopen();
    } while (reopen);

    if (result) {
        configs = model.configs;
    }

    return result;
}

bool AiTargetingMenu_Menu(AiTargetingTeamConfigs& configs, bool in_game) {
    return AiSettingsMenu_Run<AiTargetingRows>(configs, in_game);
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

void AiPreferencesMenu_Menu(bool in_game) {
    AiPreferencesMenu menu(in_game);

    menu.Run();
}

void TogglesMenu_Edit() {
    TogglesModel model;
    bool result;

    {
        AiSettingsMenu menu(model, false);

        result = menu.Run();
    }

    if (result) {
        model.Apply();
    }
}

void ActionsMenu_Edit() {
    ActionsModel model;
    bool result;
    bool reopen;

    /* the pages have different numbers of rows, a page change leaves the dialog and opens it again for the new rows */
    do {
        AiSettingsMenu menu(model, false);

        result = menu.Run();
        reopen = menu.WantsReopen();
    } while (reopen);

    if (result) {
        model.Apply();
    }
}

void EliminationMenu_Edit(bool in_game) {
    EliminationModel model(in_game);
    bool result;

    {
        AiSettingsMenu menu(model, false);

        result = menu.Run();
    }

    if (result) {
        model.Apply();
    }
}

void AiTargetingMenu_Edit(bool in_game) {
    AiTargetingTeamConfigs configs = in_game ? AiTargeting_GetTeamConfigs() : AiTargeting_GetSettingsTeamConfigs();

    if (AiTargetingMenu_Menu(configs, in_game)) {
        if (in_game) {
            AiTargeting_SetTeamConfigs(configs);

        } else {
            AiTargeting_SetSettingsTeamConfigs(configs);
        }
    }
}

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
