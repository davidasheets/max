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
#include "aifavorite.hpp"
#include "airules.hpp"
#include "airesearch.hpp"
#include "aiteams.hpp"
#include "button.hpp"
#include "cargomenu.hpp"
#include "chooseplayermenu.hpp"
#include "color.h"
#include "colorpalette.hpp"
#include "cursor.hpp"
#include "elimination.hpp"
#include "enums.hpp"
#include "gamerecord.hpp"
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
#include "mousewheel.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "saveloadmenu.hpp"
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
    /* the key of the row is an SDL scancode, any key can be pressed, instead of an upper-case letter or digit */
    [[nodiscard]] virtual bool UsesScancodes(int32_t row) const { return false; }
    /* the text that says why \p key (an upper-case letter or digit, or a scancode) cannot be the key of the row, empty
     * if it can
     */
    [[nodiscard]] virtual std::string CheckKey(int32_t row, int32_t key) const { return {}; }
    /* the color of a small square before the value, -1 for none */
    [[nodiscard]] virtual int32_t GetSwatchColor(int32_t row) const { return -1; }
    /* whether any row of the dialog, on any page, has a color button right of its arrows; the value fields of all rows
     * are narrower then, so that they line up
     */
    [[nodiscard]] virtual bool HasColorButtons() const { return false; }
    /* a row of the open page has one */
    [[nodiscard]] bool HasPageColorButtons() const {
        for (int32_t row = 0; row < GetRowCount(); ++row) {
            if (GetRowColor(row) >= 0) {
                return true;
            }
        }

        return false;
    }
    /* the palette index of the color button of the row, -1 for a row without one; a click on the button opens the grid
     * of colors, a click on one of them calls SetRowColor
     */
    [[nodiscard]] virtual int32_t GetRowColor(int32_t row) const { return -1; }
    virtual void SetRowColor(int32_t row, int32_t color) {}
    /* the color button of the row is shown dimmed and does nothing, as another row of the dialog overrides the color;
     * the text that says so is shown while the mouse is over the button
     */
    [[nodiscard]] virtual bool IsColorLocked(int32_t row) const { return false; }
    [[nodiscard]] virtual const char* GetColorDescription(int32_t row) const { return _(ddfd); }
    /* the page of a dialog with pages, a page change opens the dialog again for the rows of the new page */
    [[nodiscard]] virtual int32_t GetPage() const { return 0; }
    /* the number of pages and the row that changes the page, -1 for a dialog without pages (the mouse wheel changes
     * the page like the arrows of that row) */
    [[nodiscard]] virtual int32_t GetPageIndex() const { return 0; }
    [[nodiscard]] virtual int32_t GetPageCount() const { return 1; }
    [[nodiscard]] virtual int32_t GetPageRow() const { return -1; }
    /* the caption of the button that puts the rows back, and whether the labels are too long for the short layouts */
    [[nodiscard]] virtual const char* GetRestoreCaption() const { return _(d717); }
    /* the button that puts the rows back is dimmed and does nothing when there is nothing it may change */
    [[nodiscard]] virtual bool IsRestoreAvailable() const { return true; }
    [[nodiscard]] virtual bool HasLongLabels() const { return false; }
    /* pixels the labels get on top of those of the layout, taken from the value fields */
    [[nodiscard]] virtual int32_t GetExtraLabelWidth() const { return 0; }
    /* the caption of a small button between the label and the field of every row, nullptr for none */
    [[nodiscard]] virtual const char* GetRowActionCaption() const { return nullptr; }
    /* what the button of the row does; the dialog draws itself again afterwards */
    virtual void RunRowAction(int32_t row) {}
    virtual void Step(int32_t row, int32_t direction) = 0;
    /* the values of the rows, not the colors */
    virtual void RestoreDefaults(bool in_game) = 0;
    /* the colors of the color buttons, a dialog with color buttons has a button for it */
    virtual void RestoreDefaultColors() {}
};

/* The rows of the AI economy values. */
struct AiEconomyRows {
    using Config = AiEconomyConfig;
    using TeamConfigs = AiEconomyTeamConfigs;

    static constexpr int32_t RowCount{AI_ECONOMY_COUNT};
    static constexpr int32_t PresetCount{AI_ECONOMY_PRESET_COUNT};

    /* three pages of related rows, see AiEconomy_GetPageValue() */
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

    static bool IsChoice(int32_t row) {
        return row == AI_ECONOMY_FIRST || row == AI_ECONOMY_SURVEY_COORDINATION || row == AI_ECONOMY_MINE_COVER ||
               row == AI_ECONOMY_MATERIAL_PRIORITY || row == AI_ECONOMY_SURVEY_FIRST || row == AI_ECONOMY_BUILD_SPEED ||
               row == AI_ECONOMY_ARTILLERY || row == AI_ECONOMY_RADAR_COVER || row == AI_ECONOMY_ECOSPHERES_EARLY ||
               row == AI_ECONOMY_STEALTH_WATCH || row == AI_ECONOMY_POINTS_CHASE || row == AI_ECONOMY_ECOSPHERE_COVER;
    }
    static bool IsActive(const Config& config, int32_t row) { return true; }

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
/* the label of the Page row: "Page 2 of 4" */
static std::string AiSettings_GetPageLabel(int32_t page, int32_t page_count) {
    char text[64];

    SDL_snprintf(text, sizeof(text), _(de2d), page + 1, page_count);

    return text;
}

template <typename Rows>
class AiTeamSettingsModel : public AiSettingsModel {
    using Config = typename Rows::Config;

    std::vector<int32_t> teams;
    size_t team_index{0};
    int32_t page{0};
    /* the text of the label of the Page row */
    mutable std::string page_label;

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
    [[nodiscard]] int32_t GetPageIndex() const override { return page; }
    [[nodiscard]] int32_t GetPageCount() const override { return Rows::PageCount; }
    [[nodiscard]] int32_t GetPageRow() const override { return HasPageRow() ? GetFirstValueRow() - 1 : -1; }
    /* the layout fits the page with the most rows */
    [[nodiscard]] int32_t GetLayoutRowCount() const override { return Rows::PageRowCount + GetFirstValueRow(); }

    [[nodiscard]] const char* GetLabel(int32_t row) const override {
        return IsTeamRow(row)     ? _(d74f)
               : IsPresetRow(row) ? _(d78d)
               : IsPageRow(row)   ? (page_label = AiSettings_GetPageLabel(page, Rows::PageCount)).c_str()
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

/* The level of the computer players of the running game: the row "Computer" chooses all computer players (the level of
 * the game) or one team, which can have a level of its own or follow the game. The new values are in force from the
 * next computer turn and saved with the game. Campaign and network games keep the values they started with.
 *
 * Outside a game (More Preferences from the main menu, AI on the Options Menu) there are no computer players: the
 * dialog has only the row of all computers, which is the setting "opponent" the next game starts with. The cheating
 * level went with the klei1984 merge (item 268).
 */
class AiDifficultyModel : public AiSettingsModel {
    /* the row of the cheating level went with the klei1984 merge (item 268) */
    enum : int32_t { ROW_TEAM, ROW_LEVEL, ROW_COUNT };

    std::vector<int32_t> teams;
    size_t team_index{0};
    int32_t game_level;
    std::array<int32_t, PLAYER_TEAM_ALIEN> levels;
    const int32_t original_game_level;
    const std::array<int32_t, PLAYER_TEAM_ALIEN> original_levels;
    const bool in_game;
    const bool locked;
    /* the rows of the dialog start at ROW_LEVEL outside a game, there is no row to choose a computer player */
    const int32_t row_offset;
    mutable std::string text;

    [[nodiscard]] static std::array<int32_t, PLAYER_TEAM_ALIEN> GetTeamLevels() {
        std::array<int32_t, PLAYER_TEAM_ALIEN> values;

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
            values[team] = AiDifficulty_GetTeamLevel(team);
        }

        return values;
    }

    [[nodiscard]] int32_t GetTeam() const { return teams[team_index]; }
    [[nodiscard]] bool IsAll() const { return !AiTeams_IsTeam(GetTeam()); }

public:
    explicit AiDifficultyModel(bool in_game)
        : game_level(AiDifficulty_GetGameLevel()),
          levels(GetTeamLevels()),
          original_game_level(game_level),
          original_levels(levels),
          in_game(in_game),
          locked(in_game && !Ai_IsCustomGameSetup()),
          row_offset(in_game ? 0 : 1) {
        teams.push_back(AI_TEAMS_ALL);

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
            if (in_game && UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
                teams.push_back(team);
            }
        }
    }

    [[nodiscard]] int32_t GetComputerCount() const { return static_cast<int32_t>(teams.size()) - 1; }

    /* gives the changed values to the game, or to the settings of the next game outside a game */
    void Apply() const {
        if (locked) {
            return;
        }

        if (game_level != original_game_level) {
            AiDifficulty_SetGameLevel(game_level);
        }


        if (!in_game) {
            return;
        }

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
            if (levels[team] != original_levels[team]) {
                AiDifficulty_SetTeamLevel(team, levels[team]);
            }
        }
    }

    [[nodiscard]] const char* GetTitle() const override { return _(deef); }
    [[nodiscard]] int32_t GetRowCount() const override { return ROW_COUNT - row_offset; }

    [[nodiscard]] const char* GetLabel(int32_t row) const override {
        row += row_offset;

        return row == ROW_TEAM ? _(d74f) : _(deed);
    }

    [[nodiscard]] std::string GetText(int32_t row) const override {
        const int32_t team = GetTeam();

        row += row_offset;

        if (row == ROW_TEAM) {
            return AiTeams_IsTeam(team) ? std::format("{} {}: {}", _(d751), team + 1, menu_get_team_color_name(team))
                                        : std::string(_(d750));
        }

        if (IsAll()) {
            return AiDifficulty_GetLevelName(game_level);
        }

        const int32_t value = levels[team];

        if (value != AI_DIFFICULTY_GAME) {
            return AiDifficulty_GetLevelName(value);
        }

        /* the value of the game that the team follows */
        return std::format("{} ({})", _(dee8), AiDifficulty_GetLevelName(game_level));
    }

    [[nodiscard]] const char* GetDescription(int32_t row) const override {
        row += row_offset;

        if (row == ROW_TEAM) {
            return IsAll() ? _(d752) : _(def7);
        }

        if (locked) {
            return _(def5);
        }

        return IsAll() ? _(def1) : _(def2);
    }

    [[nodiscard]] int32_t GetValue(int32_t row) const override {
        row += row_offset;

        if (row == ROW_TEAM) {
            return static_cast<int32_t>(team_index);
        }

        if (IsAll()) {
            return game_level;
        }

        /* the level of a team as a choice (0 is Game) */
        return AiDifficulty_ToChoice(levels[GetTeam()]);
    }

    void SetValue(int32_t row, int32_t value) override {
        row += row_offset;

        if (row == ROW_TEAM) {
            team_index = static_cast<size_t>(std::clamp(value, 0, static_cast<int32_t>(teams.size()) - 1));

        } else if (IsAll()) {
            game_level = std::clamp(value, 0, AI_DIFFICULTY_LEVEL_COUNT - 1);

        } else {
            levels[GetTeam()] = AiDifficulty_FromChoice(std::clamp(value, 0, AI_DIFFICULTY_LEVEL_COUNT));
        }
    }

    [[nodiscard]] bool IsChoice(int32_t row) const override { return true; }
    [[nodiscard]] bool IsLocked(int32_t row) const override { return locked && row + row_offset != ROW_TEAM; }

    /* team colors such as blue are hard to read as text on black */
    [[nodiscard]] int32_t GetSwatchColor(int32_t row) const override {
        return row + row_offset == ROW_TEAM && AiTeams_IsTeam(GetTeam())
                   ? ResourceManager_GetTeamDisplayColor(GetTeam())
                   : -1;
    }

    [[nodiscard]] const char* GetRestoreCaption() const override { return _(d781); }
    /* the descriptions need the larger information box of the dialogs with long labels */
    [[nodiscard]] bool HasLongLabels() const override { return true; }

    void Step(int32_t row, int32_t direction) override {
        row += row_offset;

        if (row == ROW_TEAM) {
            team_index = (team_index + teams.size() + direction) % teams.size();

            return;
        }

        /* the game's value has no "Game" choice, a team's has it first */
        const int32_t count = AI_DIFFICULTY_LEVEL_COUNT + (IsAll() ? 0 : 1);

        SetValue(row - row_offset, (GetValue(row - row_offset) + direction + count) % count);
    }

    /* back to the values the dialog was opened with */
    void RestoreDefaults(bool in_game) override {
        game_level = original_game_level;
        levels = original_levels;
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

/* One row of a SettingsPagesModel: a setting, what it is and how it is shown. */
enum SettingsRowKind : int32_t {
    /* 0 or 1, shown as On and Off, or Yes and No */
    SETTINGS_ROW_SWITCH,
    /* the values min_value to max_value, each with a name */
    SETTINGS_ROW_CHOICE,
    /* the values min_value to max_value, typed or stepped; the lowest is shown as Off when it is 0 */
    SETTINGS_ROW_NUMBER,
    /* an upper-case letter or digit, 0 for none */
    SETTINGS_ROW_KEY,
    /* an SDL scancode, any key, 0 for none */
    SETTINGS_ROW_SCANCODE,
};

struct SettingsRow {
    const char* setting;
    int32_t default_value;
    SettingsRowKind kind;
    /* language keys of the label and of the description of the row */
    uint32_t label;
    uint32_t description;
    int32_t min_value;
    int32_t max_value;
    /* the language keys of the names of a choice, max_value - min_value + 1 of them */
    const uint32_t* names;
    /* the overlay color of the row (OverlayColorIndex), -1 for none: the row has a color button */
    int32_t color;
    /* the setting of a switch or number whose value must not be 0 for the row to do anything, the row is dimmed
     * otherwise; the switch may be a row of the dialog or a setting of another one
     */
    const char* needs;
    /* the rows of a group are locked together, see RulesModel */
    int32_t group;
    /* the switch of the dialog that, while it is on, overrides the color of the row: the color button is dimmed */
    const char* color_overridden_by;
};

struct SettingsPage {
    uint32_t name;
    std::vector<SettingsRow> rows;
};

/* the language key (hexadecimal, as the _ macro takes it) of a text */
#define SETTINGS_TEXT(key) 0x##key

SettingsRow SettingsRow_Switch(const char* setting, int32_t default_value, uint32_t label, uint32_t description,
                               int32_t color = -1, const char* needs = nullptr, int32_t group = 0,
                               const char* color_overridden_by = nullptr) {
    return {setting, default_value, SETTINGS_ROW_SWITCH, label, description, 0, 1, nullptr, color,
            needs,   group,         color_overridden_by};
}

SettingsRow SettingsRow_Choice(const char* setting, int32_t default_value, uint32_t label, uint32_t description,
                               const uint32_t* names, int32_t count, const char* needs = nullptr) {
    return {setting, default_value, SETTINGS_ROW_CHOICE, label, description, 0, count - 1, names, -1, needs,
            0,       nullptr};
}

SettingsRow SettingsRow_Number(const char* setting, int32_t default_value, uint32_t label, uint32_t description,
                               int32_t min_value, int32_t max_value, const char* needs = nullptr, int32_t group = 0) {
    return {setting, default_value, SETTINGS_ROW_NUMBER, label, description, min_value, max_value, nullptr, -1, needs,
            group,   nullptr};
}

SettingsRow SettingsRow_Key(const char* setting, int32_t default_value, uint32_t label, uint32_t description,
                            const char* needs = nullptr) {
    return {setting, default_value, SETTINGS_ROW_KEY, label, description, 0, 255, nullptr, -1, needs, 0, nullptr};
}

SettingsRow SettingsRow_Scancode(const char* setting, int32_t default_value, uint32_t label, uint32_t description,
                                 int32_t color = -1, const char* needs = nullptr) {
    return {
        setting, default_value, SETTINGS_ROW_SCANCODE, label, description, 0, SDL_SCANCODE_COUNT, nullptr, color, needs,
        0,       nullptr};
}

const char* SettingsText(uint32_t key) { return ResourceManager_GetLanguageEntry(key).c_str(); }

/* the names of the grid lines emphasis and of the cargo the bars of mining stations show */
constexpr uint32_t SettingsNames_Grid[] = {SETTINGS_TEXT(d76f), SETTINGS_TEXT(d770), SETTINGS_TEXT(d771)};
/* in the order of SurveyNumberStyle */
constexpr uint32_t SettingsNames_SurveyNumbers[] = {SETTINGS_TEXT(e2ac), SETTINGS_TEXT(e2ad), SETTINGS_TEXT(e2ae)};
constexpr uint32_t SettingsNames_PathStyle[] = {SETTINGS_TEXT(e2b6), SETTINGS_TEXT(e2b7), SETTINGS_TEXT(e2b8)};
constexpr uint32_t SettingsNames_UnitMenus[] = {SETTINGS_TEXT(e2cf), SETTINGS_TEXT(e2d1), SETTINGS_TEXT(e2d2)};
constexpr uint32_t SettingsNames_MoveTime[] = {SETTINGS_TEXT(de1f), SETTINGS_TEXT(de20)};
/* item 244b: what a builder does at a square of its line that a unit stands on */
constexpr uint32_t SettingsNames_FillOnArrival[] = {SETTINGS_TEXT(df8a), SETTINGS_TEXT(df8b), SETTINGS_TEXT(df8c)};
constexpr uint32_t SettingsNames_LineUnits[] = {SETTINGS_TEXT(e274), SETTINGS_TEXT(e275)};
constexpr uint32_t SettingsNames_Mining[] = {SETTINGS_TEXT(ddcf), SETTINGS_TEXT(ddd0), SETTINGS_TEXT(ddd1),
                                             SETTINGS_TEXT(ddd2)};

/* The dialogs that edit the settings of this port, one table of pages of rows each: a Page row first when there is
 * more than one page, then the rows of the page. A row is a switch, a choice with names, a number or a key, and may
 * have a color button (the colors are shared by the rows that have the same overlay, such as the two upgradable rows).
 * The values are kept in the model and written when the dialog is accepted. All pages of a dialog use the layout of the
 * page with the most rows, and the dialog is opened again when the page changes, as the pages have other rows.
 */
class SettingsPagesModel : public AiSettingsModel {
    const uint32_t title;
    const bool long_labels;
    const int32_t extra_label_width;
    bool has_colors{false};
    bool has_scancodes{false};
    int32_t page{0};
    /* the text of the label of the Page row */
    mutable std::string page_label;
    /* the values of all rows of all pages in order, the first value of each page */
    std::vector<int32_t> values;
    std::vector<size_t> page_first;
    std::array<int32_t, OVERLAY_COLOR_COUNT> colors{};

    [[nodiscard]] bool HasPageRow() const { return pages.size() > 1; }
    [[nodiscard]] size_t GetValueIndex(int32_t row) const {
        return page_first[page] + static_cast<size_t>(row - (HasPageRow() ? 1 : 0));
    }
    /* the value of the setting of a row of the dialog, nullptr if the dialog has none */
    [[nodiscard]] const int32_t* FindValue(const char* setting) const {
        size_t index = 0;

        for (const auto& page_rows : pages) {
            for (const auto& row : page_rows.rows) {
                if (SDL_strcmp(row.setting, setting) == 0) {
                    return &values[index];
                }

                ++index;
            }
        }

        return nullptr;
    }

protected:
    [[nodiscard]] bool IsPageRow(int32_t row) const { return HasPageRow() && row == 0; }
    std::vector<SettingsPage> pages;

    /* what the dialog starts with, from the settings or from the game being played */
    [[nodiscard]] virtual int32_t LoadValue(const SettingsRow& row) const {
        return ResourceManager_GetSettings()->GetNumericValue(row.setting, row.default_value);
    }

    /* rows that cannot be changed, they keep their value when the defaults are restored */
    [[nodiscard]] virtual bool IsRowLocked(const SettingsRow& row) const { return false; }

    [[nodiscard]] int32_t GetSetting(const char* setting) const {
        const int32_t* value = FindValue(setting);

        return value ? *value : 0;
    }

    [[nodiscard]] const SettingsRow& GetRowData(int32_t row) const {
        return pages[page].rows[GetValueIndex(row) - page_first[page]];
    }

    /* a value of the kind of the row: a switch is 0 or 1, a choice or number is between its limits, a key is a letter
     * or digit or 0, a scancode one the game does not use
     */
    [[nodiscard]] static int32_t Sanitize(const SettingsRow& row, int32_t value) {
        switch (row.kind) {
            case SETTINGS_ROW_SWITCH:
                return value != 0 ? 1 : 0;

            case SETTINGS_ROW_SCANCODE:
                return Hotkeys_IsAllowed(value) ? Hotkeys_Normalize(value) : 0;

            default:
                return std::clamp(value, row.min_value, row.max_value);
        }
    }

public:
    /* Reads the values of all rows and the colors, called once the rows are known, the constructor of a model that has
     * its own rows calls it. */
    void Load() {
        const auto settings = ResourceManager_GetSettings();

        values.clear();
        page_first.clear();

        for (const auto& page_rows : pages) {
            page_first.push_back(values.size());

            for (const auto& row : page_rows.rows) {
                values.push_back(Sanitize(row, LoadValue(row)));

                has_colors = has_colors || row.color >= 0;
                has_scancodes = has_scancodes || row.kind == SETTINGS_ROW_SCANCODE;
            }
        }

        for (size_t overlay = 0; overlay < colors.size(); ++overlay) {
            colors[overlay] =
                std::clamp<int32_t>(settings->GetNumericValue(ColorPalette_Overlays[overlay].setting_key,
                                                              ColorPalette_Overlays[overlay].default_color),
                                    0, PALETTE_SIZE - 1);
        }
    }

protected:
    /* the values and colors of the dialog to the settings, for the models that write them to the game as well */
    void WriteSettings(bool skip_group_rows) const {
        const auto settings = ResourceManager_GetSettings();
        size_t index = 0;

        for (const auto& page_rows : pages) {
            for (const auto& row : page_rows.rows) {
                if (!skip_group_rows || row.group == 0) {
                    settings->SetNumericValue(row.setting, values[index]);
                }

                ++index;
            }
        }

        for (const auto& page_rows : pages) {
            for (const auto& row : page_rows.rows) {
                if (row.color >= 0) {
                    settings->SetNumericValue(ColorPalette_Overlays[row.color].setting_key, colors[row.color]);
                }
            }
        }

        if (has_scancodes) {
            Hotkeys_Reload();
        }

        (void)settings->Save();
    }

public:
    SettingsPagesModel(uint32_t title, std::vector<SettingsPage> pages, bool long_labels,
                       int32_t extra_label_width)
        : title(title),
          long_labels(long_labels),
          extra_label_width(extra_label_width),
          pages(std::move(pages)) {}

    /* writes the values to the settings, the game reads them whenever it uses them */
    virtual void Apply() { WriteSettings(false); }

    [[nodiscard]] const char* GetTitle() const override { return SettingsText(title); }

    [[nodiscard]] int32_t GetRowCount() const override {
        return (HasPageRow() ? 1 : 0) + static_cast<int32_t>(pages[page].rows.size());
    }

    /* all pages use the layout of the page with the most rows */
    [[nodiscard]] int32_t GetLayoutRowCount() const override {
        size_t most = 0;

        for (const auto& page_rows : pages) {
            most = std::max(most, page_rows.rows.size());
        }

        return (HasPageRow() ? 1 : 0) + static_cast<int32_t>(most);
    }

    [[nodiscard]] int32_t GetPage() const override { return page; }
    [[nodiscard]] int32_t GetPageIndex() const override { return page; }
    [[nodiscard]] int32_t GetPageCount() const override { return static_cast<int32_t>(pages.size()); }
    [[nodiscard]] int32_t GetPageRow() const override { return HasPageRow() ? 0 : -1; }
    [[nodiscard]] bool HasLongLabels() const override { return long_labels; }
    [[nodiscard]] int32_t GetExtraLabelWidth() const override { return extra_label_width; }
    [[nodiscard]] bool HasColorButtons() const override { return has_colors; }

    [[nodiscard]] const char* GetLabel(int32_t row) const override {
        if (IsPageRow(row)) {
            page_label = AiSettings_GetPageLabel(page, static_cast<int32_t>(pages.size()));

            return page_label.c_str();
        }

        return SettingsText(GetRowData(row).label);
    }

    [[nodiscard]] std::string GetText(int32_t row) const override {
        if (IsPageRow(row)) {
            return SettingsText(pages[page].name);
        }

        const SettingsRow& data = GetRowData(row);
        const int32_t value = values[GetValueIndex(row)];

        switch (data.kind) {
            case SETTINGS_ROW_SWITCH:
                return value ? _(d748) : _(d747);

            case SETTINGS_ROW_CHOICE:
                return SettingsText(data.names[value - data.min_value]);

            case SETTINGS_ROW_NUMBER:
                return (value == 0 && data.min_value == 0) ? std::string(_(d7a0)) : std::format("{}", value);

            case SETTINGS_ROW_KEY:
                return value == 0 ? std::string(_(d761)) : std::string(1, static_cast<char>(value));

            default:
                return Hotkeys_GetKeyName(value);
        }
    }

    [[nodiscard]] const char* GetDescription(int32_t row) const override {
        if (IsPageRow(row)) {
            return _(ddfc);
        }

        return IsLocked(row) ? _(d877) : SettingsText(GetRowData(row).description);
    }

    [[nodiscard]] int32_t GetValue(int32_t row) const override {
        return IsPageRow(row) ? page : values[GetValueIndex(row)];
    }

    void SetValue(int32_t row, int32_t value) override {
        if (row < 0 || row >= GetRowCount()) {
            return;
        }

        if (IsPageRow(row)) {
            page = std::clamp(value, 0, static_cast<int32_t>(pages.size()) - 1);

            return;
        }

        values[GetValueIndex(row)] = Sanitize(GetRowData(row), value);
    }

    [[nodiscard]] bool IsChoice(int32_t row) const override {
        return IsPageRow(row) || GetRowData(row).kind == SETTINGS_ROW_SWITCH ||
               GetRowData(row).kind == SETTINGS_ROW_CHOICE;
    }

    [[nodiscard]] bool IsKey(int32_t row) const override {
        return !IsPageRow(row) &&
               (GetRowData(row).kind == SETTINGS_ROW_KEY || GetRowData(row).kind == SETTINGS_ROW_SCANCODE);
    }

    [[nodiscard]] bool UsesScancodes(int32_t row) const override {
        return !IsPageRow(row) && GetRowData(row).kind == SETTINGS_ROW_SCANCODE;
    }

    [[nodiscard]] bool IsLocked(int32_t row) const override { return !IsPageRow(row) && IsRowLocked(GetRowData(row)); }

    /* a row does nothing while its switch is off, or while it is locked */
    [[nodiscard]] bool IsActive(int32_t row) const override {
        if (IsPageRow(row)) {
            return true;
        }

        const SettingsRow& data = GetRowData(row);

        if (IsRowLocked(data)) {
            return false;
        }

        if (!data.needs) {
            return true;
        }

        const int32_t* value = FindValue(data.needs);

        return (value ? *value : ResourceManager_GetSettings()->GetNumericValue(data.needs, 1)) != 0;
    }

    /* the letter keys differ from each other and from the keys of the map and the popup menu, except that the key a row
     * has by default is always allowed for it; the other keys must be ones the game does not use on the map
     */
    [[nodiscard]] std::string CheckKey(int32_t row, int32_t key) const override {
        const SettingsRow& data = GetRowData(row);

        if (data.kind == SETTINGS_ROW_SCANCODE) {
            return Hotkeys_IsAllowed(key) ? std::string() : std::string(_(d765));
        }

        bool used = key != data.default_value && !GameManager_IsQuickKeyAvailable(key);
        size_t index = 0;

        for (const auto& page_rows : pages) {
            for (const auto& other : page_rows.rows) {
                used = used || (other.kind == SETTINGS_ROW_KEY && index != GetValueIndex(row) && values[index] == key);

                ++index;
            }
        }

        if (used) {
            char text[80];

            SDL_snprintf(text, sizeof(text), _(d849), static_cast<int>(key));

            return text;
        }

        return {};
    }

    [[nodiscard]] int32_t GetRowColor(int32_t row) const override {
        if (IsPageRow(row) || GetRowData(row).color < 0) {
            return -1;
        }

        return colors[GetRowData(row).color];
    }

    void SetRowColor(int32_t row, int32_t color) override {
        if (!IsPageRow(row) && GetRowData(row).color >= 0) {
            colors[GetRowData(row).color] = std::clamp(color, 0, PALETTE_SIZE - 1);
        }
    }

    /* the color of the row is overridden by a switch of the dialog that is on (item 136) */
    [[nodiscard]] bool IsColorLocked(int32_t row) const override {
        if (IsPageRow(row) || !GetRowData(row).color_overridden_by) {
            return false;
        }

        return GetSetting(GetRowData(row).color_overridden_by) != 0;
    }

    /* what the overriding switch does, the description of its row */
    [[nodiscard]] const char* GetColorDescription(int32_t row) const override {
        if (IsColorLocked(row)) {
            const char* const setting = GetRowData(row).color_overridden_by;

            for (const auto& page_rows : pages) {
                for (const auto& other : page_rows.rows) {
                    if (SDL_strcmp(other.setting, setting) == 0) {
                        return SettingsText(other.description);
                    }
                }
            }
        }

        return _(ddfd);
    }

    void Step(int32_t row, int32_t direction) override {
        if (IsPageRow(row)) {
            const int32_t count = static_cast<int32_t>(pages.size());

            page = (page + direction + count) % count;

            return;
        }

        const SettingsRow& data = GetRowData(row);
        int32_t& value = values[GetValueIndex(row)];

        if (data.kind == SETTINGS_ROW_SWITCH) {
            /* a switch toggles whichever way the arrow points */
            value = 1 - value;

        } else if (data.kind == SETTINGS_ROW_CHOICE) {
            const int32_t count = data.max_value - data.min_value + 1;

            value = data.min_value + (value - data.min_value + direction + count) % count;

        } else if (data.kind == SETTINGS_ROW_NUMBER) {
            value = Sanitize(data, value + direction);
        }
    }

    /* the values of all pages, but not those of locked rows; the colors have a button of their own */
    void RestoreDefaults(bool in_game) override {
        size_t index = 0;

        for (const auto& page_rows : pages) {
            for (const auto& row : page_rows.rows) {
                if (!IsRowLocked(row)) {
                    values[index] = Sanitize(row, row.default_value);
                }

                ++index;
            }
        }
    }

    /* the colors of all pages */
    void RestoreDefaultColors() override {
        for (size_t overlay = 0; overlay < colors.size(); ++overlay) {
            colors[overlay] = ColorPalette_Overlays[overlay].default_color;
        }
    }
};

/* The rules of the game: the rule that eliminates nearly dead teams, see elimination.hpp, the rules of
 * repairupgrade.hpp and the auto units, and the settings read at any time. The rows of a group are those of the game:
 * new games take them from the settings, so a dialog opened for a game being played (\p in_game) shows and changes the
 * running game instead, where they are locked if the game cannot have them. The other rows are always settings, among
 * them the two switches of the auto units that keep out of enemy fire, they are preferences and not saved with the
 * game.
 */
class RulesModel : public SettingsPagesModel {
    static constexpr int32_t GROUP_ELIMINATION{1};
    static constexpr int32_t GROUP_RULES{2};
    static constexpr int32_t GROUP_AUTO_BULLDOZERS{3};
    static constexpr int32_t GROUP_AUTO_REPAIR{4};
    static constexpr int32_t GROUP_AUTO_SUPPLY{5};
    static constexpr int32_t GROUP_AUTO_SCOUTING{6};
    static constexpr int32_t GROUP_SURVEYOR_COVERAGE{7};
    static constexpr int32_t GROUP_GAME_RECORD{8};
    static constexpr int32_t GROUP_AI_FAVORITE{9};
    static constexpr int32_t GROUP_AI_RULES{10};

    bool in_game;
    /* "Original game" is on (in the game being played, or in the settings for the dialog of a new game): every row is
     * locked, shows the value that is kept, and the rules are off
     */
    bool original_game;
    bool elimination_locked;
    bool rules_locked;
    bool auto_bulldozers_locked;
    bool auto_repair_locked;
    bool auto_supply_locked;
    bool auto_scouting_locked;
    bool ai_favorite_locked;
    bool ai_rules_locked;

    static std::vector<SettingsPage> MakePages() {
        return {{SETTINGS_TEXT(ddfe),
                 {SettingsRow_Number("eliminate_units", 0, SETTINGS_TEXT(d79f), SETTINGS_TEXT(d7a1), 0,
                                     ELIMINATION_MAX_UNITS, nullptr, GROUP_ELIMINATION),
                  SettingsRow_Number("eliminate_turns", 2, SETTINGS_TEXT(d7a2), SETTINGS_TEXT(d7a3), 1,
                                     ELIMINATION_MAX_TURNS, "eliminate_units", GROUP_ELIMINATION),
                  SettingsRow_Switch("eliminate_humans", 0, SETTINGS_TEXT(d7a4), SETTINGS_TEXT(d7a7), -1,
                                     "eliminate_units", GROUP_ELIMINATION)}},
                /* The rules of the units and buildings are on three pages, and the turrets have one: no page has more
                 * rows than the dialog shows with its information box (8 and the Page row), and the Builders page has
                 * room for the rules of constructors that come.
                 */
                {SETTINGS_TEXT(ddff),
                 {SettingsRow_Switch("repair_upgrades", 0, SETTINGS_TEXT(d7c9), SETTINGS_TEXT(d7ca), -1, nullptr,
                                     GROUP_RULES),
                  SettingsRow_Switch("mining_spare_capacity", 1, SETTINGS_TEXT(dd73), SETTINGS_TEXT(dd74), -1, nullptr,
                                     GROUP_RULES)}},
                {SETTINGS_TEXT(dea5),
                 {SettingsRow_Switch("supply_busy_builders", 1, SETTINGS_TEXT(d7cb), SETTINGS_TEXT(d7cc), -1, nullptr,
                                     GROUP_RULES),
                  SettingsRow_Switch("target_clearing_bulldozers", 1, SETTINGS_TEXT(de30), SETTINGS_TEXT(de31), -1,
                                     nullptr, GROUP_RULES),
                  SettingsRow_Switch("line_builders_wait", 1, SETTINGS_TEXT(de32), SETTINGS_TEXT(de33), -1, nullptr,
                                     GROUP_RULES),
                  SettingsRow_Switch("transport_builders", 1, SETTINGS_TEXT(d887), SETTINGS_TEXT(d888), -1, nullptr,
                                     GROUP_RULES)}},
                /* the rules of the builders are on two pages: the workers and what they do on the first, what
                 * constructors and engineers build and how they are supplied on the second (the pages hold eight rows
                 * with the information box, nine rows of one page did not fit)
                 */
                {SETTINGS_TEXT(deb2),
                 {SettingsRow_Switch("auto_transfer", 0, SETTINGS_TEXT(deb3), SETTINGS_TEXT(deb4), -1, nullptr,
                                     GROUP_RULES),
                  SettingsRow_Switch("auto_transfer_button", 0, SETTINGS_TEXT(deb5), SETTINGS_TEXT(deb6), -1,
                                     "auto_transfer", GROUP_RULES),
                  SettingsRow_Switch("constructor_roads", 0, SETTINGS_TEXT(deb7), SETTINGS_TEXT(deb8), -1, nullptr,
                                     GROUP_RULES),
                  SettingsRow_Switch("constructor_platforms", 0, SETTINGS_TEXT(deb9), SETTINGS_TEXT(deba), -1, nullptr,
                                     GROUP_RULES),
                  SettingsRow_Switch("constructor_bridges", 0, SETTINGS_TEXT(df01), SETTINGS_TEXT(df02), -1, nullptr,
                                     GROUP_RULES),
                  SettingsRow_Switch("small_mining_station", 0, SETTINGS_TEXT(df24), SETTINGS_TEXT(df25), -1, nullptr,
                                     GROUP_RULES)}},
                {SETTINGS_TEXT(dea4),
                 {SettingsRow_Switch("turrets_abort_attack", 0, SETTINGS_TEXT(dea6), SETTINGS_TEXT(dea7), -1, nullptr,
                                     GROUP_RULES),
                  SettingsRow_Switch("turrets_target_buildings", 0, SETTINGS_TEXT(dea9), SETTINGS_TEXT(deaa), -1,
                                     nullptr, GROUP_RULES),
                  SettingsRow_Switch("units_target_buildings", 0, SETTINGS_TEXT(deab), SETTINGS_TEXT(deac), -1, nullptr,
                                     GROUP_RULES),
                  SettingsRow_Switch("building_attack_button", 0, SETTINGS_TEXT(dead), SETTINGS_TEXT(deae), -1,
                                     "turrets_target_buildings", GROUP_RULES),
                  /* a preference, not a rule the game stores: no group, so the dialog shows and writes the setting
                   * also during a game (bug: with GROUP_RULES it showed the stored rules, which lack it, so "No") */
                  SettingsRow_Switch("auto_sentry_turrets", 0, SETTINGS_TEXT(dea2), SETTINGS_TEXT(dea3))}},
                {SETTINGS_TEXT(de00),
                 {SettingsRow_Switch("auto_bulldozers", 1, SETTINGS_TEXT(dd75), SETTINGS_TEXT(dd76), -1, nullptr,
                                     GROUP_AUTO_BULLDOZERS),
                  SettingsRow_Switch("auto_repair", 1, SETTINGS_TEXT(dda7), SETTINGS_TEXT(dda8), -1, nullptr,
                                     GROUP_AUTO_REPAIR),
                  SettingsRow_Switch("auto_repair_busy_builders", 0, SETTINGS_TEXT(df07), SETTINGS_TEXT(df08), -1,
                                     "auto_repair"),
                  SettingsRow_Switch("auto_supply", 1, SETTINGS_TEXT(ddad), SETTINGS_TEXT(ddae), -1, nullptr,
                                     GROUP_AUTO_SUPPLY),
                  SettingsRow_Switch("auto_scouting", 1, SETTINGS_TEXT(de1a), SETTINGS_TEXT(de1c), -1, nullptr,
                                     GROUP_AUTO_SCOUTING),
                  SettingsRow_Switch("auto_survey_coordination", 1, SETTINGS_TEXT(d7c6), SETTINGS_TEXT(de7d)),
                  SettingsRow_Switch("surveyor_coverage", 0, SETTINGS_TEXT(dee6), SETTINGS_TEXT(dee7), -1, nullptr,
                                     GROUP_SURVEYOR_COVERAGE)}},
                /* the favorite unit of the computer players (item 367) */
                {SETTINGS_TEXT(df90),
                 {SettingsRow_Switch("ai_favorite", 0, SETTINGS_TEXT(df91), SETTINGS_TEXT(df92), -1, nullptr,
                                     GROUP_AI_FAVORITE),
                  SettingsRow_Number("ai_favorite_chance", 50, SETTINGS_TEXT(df93), SETTINGS_TEXT(df94), 1, 100,
                                     "ai_favorite", GROUP_AI_FAVORITE),
                  SettingsRow_Number("ai_favorite_gold", 60, SETTINGS_TEXT(df96), SETTINGS_TEXT(df97), 1, 100,
                                     "ai_favorite", GROUP_AI_FAVORITE),
                  SettingsRow_Switch("ai_favorite_by_strategy", 0, SETTINGS_TEXT(df98), SETTINGS_TEXT(df99), -1,
                                     "ai_favorite", GROUP_AI_FAVORITE),
                  SettingsRow_Switch("ai_favorite_tank", 1, SETTINGS_TEXT(c0b2), SETTINGS_TEXT(df95), -1,
                                     "ai_favorite", GROUP_AI_FAVORITE),
                  SettingsRow_Switch("ai_favorite_launcher", 1, SETTINGS_TEXT(f5c8), SETTINGS_TEXT(df95), -1,
                                     "ai_favorite", GROUP_AI_FAVORITE),
                  SettingsRow_Switch("ai_favorite_assault_gun", 1, SETTINGS_TEXT(baf1), SETTINGS_TEXT(df95), -1,
                                     "ai_favorite", GROUP_AI_FAVORITE),
                  SettingsRow_Switch("ai_favorite_bomber", 1, SETTINGS_TEXT(62eb), SETTINGS_TEXT(df95), -1,
                                     "ai_favorite", GROUP_AI_FAVORITE),
                  SettingsRow_Switch("ai_favorite_scout", 1, SETTINGS_TEXT(8a1d), SETTINGS_TEXT(df95), -1,
                                     "ai_favorite", GROUP_AI_FAVORITE)}},
                /* which of the rules of the other pages the computer players use too (item 366) */
                {SETTINGS_TEXT(df9b),
                 {SettingsRow_Switch("ai_repair_upgrades", 1, SETTINGS_TEXT(d7c9), SETTINGS_TEXT(df9c), -1,
                                     "repair_upgrades", GROUP_AI_RULES),
                  SettingsRow_Switch("ai_auto_transfer", 0, SETTINGS_TEXT(deb3), SETTINGS_TEXT(df9d), -1,
                                     "auto_transfer", GROUP_AI_RULES),
                  SettingsRow_Switch("ai_auto_supply", 0, SETTINGS_TEXT(ddad), SETTINGS_TEXT(df9e), -1, "auto_supply",
                                     GROUP_AI_RULES)}},
                /* what auto units do about enemy fire: the Automation page has the auto modes, with the four rows of
                 * the safety it held nine rows (item 165)
                 */
                {SETTINGS_TEXT(defe),
                 {SettingsRow_Switch("auto_units_avoid_danger", 1, SETTINGS_TEXT(dd91), SETTINGS_TEXT(dd92)),
                  SettingsRow_Switch("auto_units_abandon_action", 1, SETTINGS_TEXT(ddf8), SETTINGS_TEXT(ddf9), -1,
                                     "auto_units_avoid_danger"),
                  SettingsRow_Switch("auto_units_attack_history", 0, SETTINGS_TEXT(defa), SETTINGS_TEXT(defb), -1,
                                     "auto_units_avoid_danger"),
                  SettingsRow_Number("auto_units_attack_history_turns", 10, SETTINGS_TEXT(defc), SETTINGS_TEXT(defd), 2,
                                     100, "auto_units_attack_history")}},
                {SETTINGS_TEXT(de01),
                 {SettingsRow_Switch("repair_lost_units", 1, SETTINGS_TEXT(d84a), SETTINGS_TEXT(d84b)),
                  SettingsRow_Switch("safe_save", 1, SETTINGS_TEXT(d84e), SETTINGS_TEXT(d84f)),
                  SettingsRow_Number("autosave_backups", 6, SETTINGS_TEXT(de84), SETTINGS_TEXT(de85), 1,
                                     SaveLoadMenu_AutosaveBackupsMax),
                  /* belongs to the game, but no rule: every game can switch it, a network game too (item 318) */
                  SettingsRow_Switch("game_record", 1, SETTINGS_TEXT(df44), SETTINGS_TEXT(df45), -1, nullptr,
                                     GROUP_GAME_RECORD)}}};
    }

protected:
    [[nodiscard]] int32_t LoadValue(const SettingsRow& row) const override {
        if (!in_game || row.group == 0) {
            return SettingsPagesModel::LoadValue(row);
        }

        const std::string_view key = row.setting;

        if (key == "eliminate_units") {
            return Elimination_GetUnits();
        }

        if (key == "eliminate_turns") {
            return Elimination_GetTurns();
        }

        if (key == "eliminate_humans") {
            return Elimination_GetHumans() ? 1 : 0;
        }

        if (key == "game_record") {
            return GameRecord_IsOn() ? 1 : 0;
        }

        if (row.group == GROUP_AI_FAVORITE) {
            return AiFavorite_GetStoredValue(row.setting);
        }

        if (row.group == GROUP_AI_RULES) {
            return AiRules_GetStoredValue(row.setting);
        }

        /* what the game has stored, also while "Original game" is on and the rules are off */
        return Rules_GetStoredSwitch(row.setting) ? 1 : 0;
    }

    /* the Safety rows (repair of lost units, safe save, the number of autosave backups, the game record) protect
     * against bugs and lost saves and are not rules of the game: "Original game" leaves them as they are */
    [[nodiscard]] static bool IsSafetyRow(const SettingsRow& row) {
        const std::string_view key = row.setting ? row.setting : "";

        return key == "repair_lost_units" || key == "safe_save" || key == "autosave_backups" ||
               key == "game_record";
    }

    /* the building attack button needs one of the two rules that shoot at buildings: the row is dimmed while both are
     * off (it has the first one as its switch, the second one is checked here)
     */
    [[nodiscard]] bool IsActive(int32_t row) const override {
        if (!IsPageRow(row) && SDL_strcmp(GetRowData(row).setting, "building_attack_button") == 0) {
            return !IsRowLocked(GetRowData(row)) &&
                   (GetSetting("turrets_target_buildings") != 0 || GetSetting("units_target_buildings") != 0);
        }

        /* the number of turns of the attack history needs the history, which needs avoiding fire (item 165) */
        if (!IsPageRow(row) && SDL_strcmp(GetRowData(row).setting, "auto_units_attack_history_turns") == 0) {
            return !IsRowLocked(GetRowData(row)) && GetSetting("auto_units_attack_history") != 0 &&
                   GetSetting("auto_units_avoid_danger") != 0;
        }

        return SettingsPagesModel::IsActive(row);
    }

    [[nodiscard]] bool IsRowLocked(const SettingsRow& row) const override {
        if (original_game && !IsSafetyRow(row)) {
            return true;
        }

        switch (row.group) {
            case GROUP_ELIMINATION:
                return elimination_locked;
            case GROUP_RULES:
                return rules_locked;
            case GROUP_AUTO_BULLDOZERS:
                return auto_bulldozers_locked;
            case GROUP_AUTO_REPAIR:
                return auto_repair_locked;
            case GROUP_AUTO_SUPPLY:
                return auto_supply_locked;
            case GROUP_AUTO_SCOUTING:
                return auto_scouting_locked;
            case GROUP_AI_FAVORITE:
                return ai_favorite_locked;
            case GROUP_AI_RULES:
                return ai_rules_locked;
            default:
                return false;
        }
    }

public:
    explicit RulesModel(bool in_game)
        : SettingsPagesModel(SETTINGS_TEXT(d7a8), MakePages(), true, 0),
          in_game(in_game),
          original_game(in_game ? OriginalGame_IsOn()
                                : ResourceManager_GetSettings()->GetNumericValue("original_game") != 0),
          elimination_locked(in_game && !Elimination_IsAvailable()),
          rules_locked(in_game && !RepairUpgrade_AreRulesAvailable()),
          auto_bulldozers_locked(in_game && !AutoBulldozers_IsAvailable()),
          auto_repair_locked(in_game && !AutoRepair_IsAvailable()),
          auto_supply_locked(in_game && !AutoSupply_IsAvailable()),
          auto_scouting_locked(in_game && !AutoScouting_IsAvailable()),
          ai_favorite_locked(in_game && !AiFavorite_IsAvailable()),
          ai_rules_locked(in_game && !AiRules_IsAvailable()) {
        Load();
    }

    /* while "Original game" is on every row says so, instead of its own description */
    [[nodiscard]] const char* GetDescription(int32_t row) const override {
        /* the page row has no row data (item 135) */
        return !IsPageRow(row) && original_game && !IsSafetyRow(GetRowData(row))
                   ? _(de57)
                   : SettingsPagesModel::GetDescription(row);
    }

    [[nodiscard]] bool IsRestoreAvailable() const override { return !original_game; }

    /* writes the rows of the game to the running game or to the settings that new games take them from, the other rows
     * always go to the settings
     */
    void Apply() override {
        WriteSettings(in_game);

        if (!in_game) {
            return;
        }

        if (!elimination_locked) {
            Elimination_SetRules(GetSetting("eliminate_units"), GetSetting("eliminate_turns"),
                                 GetSetting("eliminate_humans") != 0);
        }

        if (!rules_locked) {
            RepairUpgrade_SetOn(GetSetting("repair_upgrades") != 0);
            BuilderSupply_SetOn(GetSetting("supply_busy_builders") != 0);
            ClearingTarget_SetOn(GetSetting("target_clearing_bulldozers") != 0);
            LineBuilders_SetOn(GetSetting("line_builders_wait") != 0);
            TransportBuilders_SetOn(GetSetting("transport_builders") != 0);
            MiningSpare_SetOn(GetSetting("mining_spare_capacity") != 0);
            TurretsAbortAttack_SetOn(GetSetting("turrets_abort_attack") != 0);
            TurretsTargetBuildings_SetOn(GetSetting("turrets_target_buildings") != 0);
            UnitsTargetBuildings_SetOn(GetSetting("units_target_buildings") != 0);
            BuildingAttackButton_SetOn(GetSetting("building_attack_button") != 0);
            AutoTransfer_SetOn(GetSetting("auto_transfer") != 0);
            AutoTransferButton_SetOn(GetSetting("auto_transfer_button") != 0);
            ConstructorRoads_SetOn(GetSetting("constructor_roads") != 0);
            ConstructorPlatforms_SetOn(GetSetting("constructor_platforms") != 0);
            ConstructorBridges_SetOn(GetSetting("constructor_bridges") != 0);
            SmallMiningStation_SetOn(GetSetting("small_mining_station") != 0);
        }

        if (!auto_bulldozers_locked) {
            AutoBulldozers_SetOn(GetSetting("auto_bulldozers") != 0);
        }

        if (!auto_repair_locked) {
            AutoRepair_SetOn(GetSetting("auto_repair") != 0);
        }

        if (!auto_supply_locked) {
            AutoSupply_SetOn(GetSetting("auto_supply") != 0);
        }

        if (!auto_scouting_locked) {
            AutoScouting_SetOn(GetSetting("auto_scouting") != 0);
        }

        if (!ai_favorite_locked) {
            int32_t units = 0;

            for (int32_t i = 0; i < FAVORITE_UNIT_COUNT; ++i) {
                if (GetSetting(AiFavorite_GetSettingName(i)) != 0) {
                    units |= 1 << i;
                }
            }

            AiFavorite_SetRules(GetSetting("ai_favorite") != 0, GetSetting("ai_favorite_chance"),
                                GetSetting("ai_favorite_gold"), GetSetting("ai_favorite_by_strategy") != 0, units);
        }

        if (!ai_rules_locked) {
            for (int32_t i = 0; i < AI_RULE_COUNT; ++i) {
                const AiRule rule = static_cast<AiRule>(i);

                AiRules_SetOn(rule, GetSetting(AiRules_GetSettingName(rule)) != 0);
            }
        }

        /* available in every game, a network game too (it only changes where the player's surveyors go) */
        SurveyorCoverage_SetOn(GetSetting("surveyor_coverage") != 0);

        GameRecord_SetOn(GetSetting("game_record") != 0);
    }
};

/* The dialog of the switches, choices and colors of everything that only changes what is drawn or written on the
 * screen. The colors of the marks are on the rows that use them.
 */
std::vector<SettingsPage> DisplaysModel_MakePages() {
    return {
        {SETTINGS_TEXT(ddc5),
         {SettingsRow_Switch("mark_off_buildings", 0, SETTINGS_TEXT(d74b), SETTINGS_TEXT(d85c),
                             OVERLAY_COLOR_OFF_BUILDINGS),
          SettingsRow_Switch("mark_off_generators", 0, SETTINGS_TEXT(d74e), SETTINGS_TEXT(d85d),
                             OVERLAY_COLOR_OFF_GENERATORS),
          SettingsRow_Switch("mark_rubble", 0, SETTINGS_TEXT(d755), SETTINGS_TEXT(d85e), OVERLAY_COLOR_DEBRIS),
          SettingsRow_Switch("show_rubble_material", 0, SETTINGS_TEXT(d766), SETTINGS_TEXT(d85f), -1, "mark_rubble"),
          SettingsRow_Switch("flash_rubble_bulldozer", 1, SETTINGS_TEXT(de0e), SETTINGS_TEXT(de0f), -1, "mark_rubble"),
          SettingsRow_Switch("mark_upgradable_buildings", 0, SETTINGS_TEXT(d76c), SETTINGS_TEXT(d860),
                             OVERLAY_COLOR_UPGRADABLE),
          SettingsRow_Switch("mark_upgradable_units", 0, SETTINGS_TEXT(d76d), SETTINGS_TEXT(d861),
                             OVERLAY_COLOR_UPGRADABLE),
          SettingsRow_Switch("mark_idle_constructors", 0, SETTINGS_TEXT(d76e), SETTINGS_TEXT(d862),
                             OVERLAY_COLOR_IDLE_BUILDERS),
          SettingsRow_Switch("mark_idle_engineers", 0, SETTINGS_TEXT(dd6a), SETTINGS_TEXT(dd6b),
                             OVERLAY_COLOR_IDLE_ENGINEERS),
          SettingsRow_Switch("mark_idle_surveyors", 0, SETTINGS_TEXT(dd6f), SETTINGS_TEXT(dd70),
                             OVERLAY_COLOR_IDLE_SURVEYORS),
          SettingsRow_Choice("grid_emphasis", 0, SETTINGS_TEXT(d852), SETTINGS_TEXT(d865), SettingsNames_Grid, 3),
          SettingsRow_Choice("clear_survey_numbers", 1, SETTINGS_TEXT(de9e), SETTINGS_TEXT(de9f),
                             SettingsNames_SurveyNumbers, 3),
          SettingsRow_Switch("build_countdown", 1, SETTINGS_TEXT(df03), SETTINGS_TEXT(df04),
                             OVERLAY_COLOR_BUILD_COUNTDOWN),
          SettingsRow_Switch("strategic_view", 1, SETTINGS_TEXT(df71), SETTINGS_TEXT(df72))}},
        {SETTINGS_TEXT(ddc6),
         {SettingsRow_Switch("range_grid_lines", 0, SETTINGS_TEXT(dfd4), SETTINGS_TEXT(dfd5)),
          SettingsRow_Switch("auto_badge", 1, SETTINGS_TEXT(ddcd), SETTINGS_TEXT(ddce), OVERLAY_COLOR_AUTO_BADGE),
          SettingsRow_Switch("ignored_badge", 1, SETTINGS_TEXT(e26c), SETTINGS_TEXT(e26d), OVERLAY_COLOR_IGNORED_BADGE),
          SettingsRow_Switch("sentry_badge", 1, SETTINGS_TEXT(e26f), SETTINGS_TEXT(e270), OVERLAY_COLOR_SENTRY_BADGE),
          SettingsRow_Switch("sentry_badge_turret_u", 0, SETTINGS_TEXT(e2af), SETTINGS_TEXT(e2b0), -1, "sentry_badge"),
          SettingsRow_Switch("auto_area_draw", 1, SETTINGS_TEXT(ddb0), SETTINGS_TEXT(ddb1), OVERLAY_COLOR_AUTO_AREA),
          SettingsRow_Switch("follow_line", 1, SETTINGS_TEXT(de12), SETTINGS_TEXT(de13), OVERLAY_COLOR_FOLLOW_LINE),
          SettingsRow_Switch("rally_line", 1, SETTINGS_TEXT(de89), SETTINGS_TEXT(de8a), OVERLAY_COLOR_RALLY_POINT),
          SettingsRow_Switch("show_other_build_lines", 1, SETTINGS_TEXT(dec6), SETTINGS_TEXT(dec7)),
          SettingsRow_Switch("build_line_numbers", 1, SETTINGS_TEXT(e2b9), SETTINGS_TEXT(e2ba),
                             OVERLAY_COLOR_BUILD_LINES),
          SettingsRow_Choice("path_style", 0, SETTINGS_TEXT(e2b4), SETTINGS_TEXT(e2b5), SettingsNames_PathStyle, 3),
          SettingsRow_Switch("show_unit_names", 0, SETTINGS_TEXT(e2bb), SETTINGS_TEXT(e2bc))}},
        /* what is known of the enemies and their fire, split off the status marks (items 322, 323 and 357) */
        {SETTINGS_TEXT(e2a5),
         {SettingsRow_Switch("mark_in_selected_enemy_range", 1, SETTINGS_TEXT(dd93), SETTINGS_TEXT(dd94),
                             OVERLAY_COLOR_IN_RANGE),
          SettingsRow_Switch("mark_in_enemy_range", 0, SETTINGS_TEXT(dd96), SETTINGS_TEXT(dd97),
                             OVERLAY_COLOR_IN_RANGE),
          SettingsRow_Switch("mark_hidden_in_enemy_range", 0, SETTINGS_TEXT(dd99), SETTINGS_TEXT(dd9a),
                             OVERLAY_COLOR_HIDDEN_IN_RANGE),
          SettingsRow_Switch("minimap_attack_markers", 1, SETTINGS_TEXT(de7b), SETTINGS_TEXT(de7c),
                             OVERLAY_COLOR_ATTACK_MARKERS),
          SettingsRow_Switch("fog_memory", 0, SETTINGS_TEXT(e2a6), SETTINGS_TEXT(e2a7)),
          SettingsRow_Switch("fog_memory_mines", 0, SETTINGS_TEXT(e2a8), SETTINGS_TEXT(e2a9)),
          SettingsRow_Switch("stop_danger", 0, SETTINGS_TEXT(e2aa), SETTINGS_TEXT(e2ab))}},
        /* the marks and bars of the stores (items 48, 59, 136), split off the status marks (item 136) */
        {SETTINGS_TEXT(de96),
         {SettingsRow_Switch("mark_lost_production", 1, SETTINGS_TEXT(de10), SETTINGS_TEXT(dd9d)),
          SettingsRow_Switch("mark_full_storage", 1, SETTINGS_TEXT(de11), SETTINGS_TEXT(dd9f),
                             OVERLAY_COLOR_FULL_STORAGE),
          SettingsRow_Switch("storage_bar_buildings", 0, SETTINGS_TEXT(de15), SETTINGS_TEXT(ddc8),
                             OVERLAY_COLOR_STORAGE_BUILDINGS, nullptr, 0, "storage_bar_cargo_colors"),
          SettingsRow_Switch("storage_bar_units", 0, SETTINGS_TEXT(ddc9), SETTINGS_TEXT(ddca),
                             OVERLAY_COLOR_STORAGE_UNITS, nullptr, 0, "storage_bar_cargo_colors"),
          SettingsRow_Switch("storage_bar_cargo_colors", 0, SETTINGS_TEXT(dea0), SETTINGS_TEXT(dea1)),
          SettingsRow_Choice("storage_bar_mining", 3, SETTINGS_TEXT(ddcb), SETTINGS_TEXT(ddcc), SettingsNames_Mining, 4,
                             "storage_bar_buildings")}},
        {SETTINGS_TEXT(de02),
         {SettingsRow_Choice("unit_menu_style", 0, SETTINGS_TEXT(e2cd), SETTINGS_TEXT(e2ce),
                             SettingsNames_UnitMenus, 3),
          SettingsRow_Switch("unit_info_lines", 1, SETTINGS_TEXT(d842), SETTINGS_TEXT(d843)),
          SettingsRow_Switch("upgrade_cost_hints", 1, SETTINGS_TEXT(d844), SETTINGS_TEXT(d845)),
          SettingsRow_Switch("turn_overview", 0, SETTINGS_TEXT(ddb4), SETTINGS_TEXT(ddb5)),
          SettingsRow_Switch("economy_report", 1, SETTINGS_TEXT(d846), SETTINGS_TEXT(d847)),
          SettingsRow_Switch("research_details", 1, SETTINGS_TEXT(de93), SETTINGS_TEXT(de94)),
          SettingsRow_Switch("research_default_topic", 1, SETTINGS_TEXT(dec0), SETTINGS_TEXT(dec1)),
          SettingsRow_Switch("research_balance_buttons", 1, SETTINGS_TEXT(dec2), SETTINGS_TEXT(dec3)),
          SettingsRow_Switch("remember_display_buttons", 1, SETTINGS_TEXT(dec4), SETTINGS_TEXT(dec5)),
          SettingsRow_Switch("site_info", 1, SETTINGS_TEXT(de97), SETTINGS_TEXT(de98))}},
        /* what the game tells the player in words (items 340 to 342), split off Panels, reports */
        {SETTINGS_TEXT(dfd3),
         {SettingsRow_Switch("cursor_reasons", 1, SETTINGS_TEXT(dfcd), SETTINGS_TEXT(dfce)),
          SettingsRow_Switch("auto_unit_reasons", 1, SETTINGS_TEXT(dfd1), SETTINGS_TEXT(dfd2)),
          SettingsRow_Switch("idle_cost_message", 1, SETTINGS_TEXT(dfcf), SETTINGS_TEXT(dfd0)),
          SettingsRow_Switch("lead_change_messages", 1, SETTINGS_TEXT(e298), SETTINGS_TEXT(e299)),
          SettingsRow_Switch("message_filter", 1, SETTINGS_TEXT(de75), SETTINGS_TEXT(de76)),
          SettingsRow_Switch("message_turn_column", 1, SETTINGS_TEXT(df38), SETTINGS_TEXT(df39))}},
        {SETTINGS_TEXT(d850),
         {SettingsRow_Switch("warn_trapped_builder", 1, SETTINGS_TEXT(d772), SETTINGS_TEXT(d863)),
          SettingsRow_Switch("warn_debris_overflow", 1, SETTINGS_TEXT(d773), SETTINGS_TEXT(d864)),
          SettingsRow_Switch("end_turn_confirm", 0, SETTINGS_TEXT(dda2), SETTINGS_TEXT(dda3)),
          SettingsRow_Switch("crash_report_prompt", 1, SETTINGS_TEXT(df09), SETTINGS_TEXT(df0a)),
          SettingsRow_Switch("bug_report_marking", 1, SETTINGS_TEXT(e291), SETTINGS_TEXT(e292))}}};
}

/* The dialog of the quick actions and the buttons: they only give a faster way to do something the game allows. */
std::vector<SettingsPage> ControlsModel_MakePages() {
    return {
        {SETTINGS_TEXT(de03),
         {SettingsRow_Switch("quick_fill_empty", 1, SETTINGS_TEXT(d832), SETTINGS_TEXT(d833)),
          SettingsRow_Switch("quick_repeat_build", 1, SETTINGS_TEXT(d838), SETTINGS_TEXT(d839)),
          SettingsRow_Switch("square_build_button", 1, SETTINGS_TEXT(d83c), SETTINGS_TEXT(d83d)),
          SettingsRow_Switch("max_material_button", 1, SETTINGS_TEXT(d83e), SETTINGS_TEXT(d83f)),
          SettingsRow_Switch("connector_transfer", 1, SETTINGS_TEXT(d840), SETTINGS_TEXT(d841)),
          SettingsRow_Switch("start_new_buildings", 1, SETTINGS_TEXT(d8a8), SETTINGS_TEXT(d8a9)),
          SettingsRow_Switch("build_rate_checkboxes", 1, SETTINGS_TEXT(dd8c), SETTINGS_TEXT(dd8d)),
          SettingsRow_Switch("build_exact_transfer", 1, SETTINGS_TEXT(df27), SETTINGS_TEXT(df28)),
          SettingsRow_Switch("follow_button", 1, SETTINGS_TEXT(ddf2), SETTINGS_TEXT(ddf3)),
          SettingsRow_Switch("factory_rally", 1, SETTINGS_TEXT(de87), SETTINGS_TEXT(de88))}},
        /* the lines and series of the builders, split off Unit actions (item 244b), and other builder rows */
        {SETTINGS_TEXT(e271),
         {SettingsRow_Switch("chained_paths", 1, SETTINGS_TEXT(df3a), SETTINGS_TEXT(df3b)),
          SettingsRow_Switch("constructor_series", 1, SETTINGS_TEXT(debb), SETTINGS_TEXT(debc)),
          SettingsRow_Choice("line_units_in_way", 0, SETTINGS_TEXT(e272), SETTINGS_TEXT(e273), SettingsNames_LineUnits,
                             2),
          SettingsRow_Switch("line_move_own_units", 1, SETTINGS_TEXT(e276), SETTINGS_TEXT(e277)),
          SettingsRow_Switch("quick_clone_build", 1, SETTINGS_TEXT(df7c), SETTINGS_TEXT(df7d)),
          SettingsRow_Switch("build_speed_price", 1, SETTINGS_TEXT(df80), SETTINGS_TEXT(df81)),
          SettingsRow_Switch("set_turn_mirror", 1, SETTINGS_TEXT(df82), SETTINGS_TEXT(df83)),
          SettingsRow_Choice("fill_on_arrival", 1, SETTINGS_TEXT(df84), SETTINGS_TEXT(df85),
                             SettingsNames_FillOnArrival, 3)}},
        {SETTINGS_TEXT(de04),
         {SettingsRow_Switch("cycle_buttons", 1, SETTINGS_TEXT(dd8a), SETTINGS_TEXT(dd8b)),
          SettingsRow_Switch("end_turn_checklist", 1, SETTINGS_TEXT(de14), SETTINGS_TEXT(dda1)),
          SettingsRow_Switch("move_units_button", 1, SETTINGS_TEXT(dddd), SETTINGS_TEXT(ddde)),
          SettingsRow_Switch("ai_turn_buttons", 1, SETTINGS_TEXT(df33), SETTINGS_TEXT(df34)),
          SettingsRow_Switch("behavior_button", 1, SETTINGS_TEXT(df3d), SETTINGS_TEXT(df3e)),
          SettingsRow_Switch("wheel_scrolls_lists", 1, SETTINGS_TEXT(de40), SETTINGS_TEXT(de41)),
          SettingsRow_Switch("map_middle_drag", 1, SETTINGS_TEXT(df86), SETTINGS_TEXT(df87)),
          SettingsRow_Switch("random_map_button", 1, SETTINGS_TEXT(de7e), SETTINGS_TEXT(de7f)),
          SettingsRow_Switch("map_editor_button", 1, SETTINGS_TEXT(de80), SETTINGS_TEXT(de81)),
          SettingsRow_Switch("ai_loadout_button", 1, SETTINGS_TEXT(de82), SETTINGS_TEXT(de83)),
          SettingsRow_Switch("start_site_parity_button", 1, SETTINGS_TEXT(de9b), SETTINGS_TEXT(de9c)),
          SettingsRow_Switch("key_reference", 1, SETTINGS_TEXT(dec8), SETTINGS_TEXT(dec9))}},
        {SETTINGS_TEXT(de1e),
         {SettingsRow_Switch("fast_computer_turns", 1, SETTINGS_TEXT(ddfa), SETTINGS_TEXT(ddfb)),
          SettingsRow_Switch("fast_own_end_turn", 0, SETTINGS_TEXT(e29c), SETTINGS_TEXT(e29d), -1,
                             "fast_computer_turns"),
          SettingsRow_Switch("watch_ai", 1, SETTINGS_TEXT(df35), SETTINGS_TEXT(df37), -1, "fast_computer_turns"),
          SettingsRow_Switch("slow_ai_in_view", 1, SETTINGS_TEXT(dee4), SETTINGS_TEXT(dee5), -1, "fast_computer_turns"),
          SettingsRow_Switch("slow_ai_in_scan", 0, SETTINGS_TEXT(df05), SETTINGS_TEXT(df06), -1, "fast_computer_turns"),
          SettingsRow_Choice("queued_moves_time", 1, SETTINGS_TEXT(de2b), SETTINGS_TEXT(de2c), SettingsNames_MoveTime,
                             2),
          SettingsRow_Switch("shift_waypoints", 1, SETTINGS_TEXT(df17), SETTINGS_TEXT(df18)),
          SettingsRow_Choice("auto_move_time_scouts", 0, SETTINGS_TEXT(de21), SETTINGS_TEXT(de26),
                             SettingsNames_MoveTime, 2),
          SettingsRow_Choice("auto_move_time_surveyors", 0, SETTINGS_TEXT(de22), SETTINGS_TEXT(de27),
                             SettingsNames_MoveTime, 2),
          SettingsRow_Choice("auto_move_time_repair", 0, SETTINGS_TEXT(de23), SETTINGS_TEXT(de28),
                             SettingsNames_MoveTime, 2),
          SettingsRow_Choice("auto_move_time_supply", 0, SETTINGS_TEXT(de24), SETTINGS_TEXT(de29),
                             SettingsNames_MoveTime, 2),
          SettingsRow_Choice("auto_move_time_bulldozers", 0, SETTINGS_TEXT(de25), SETTINGS_TEXT(de2a),
                             SettingsNames_MoveTime, 2)}}};
}

/* The dialog of the keys: the letter keys of the quick actions, and the keys of the map displays (see hotkeys.hpp),
 * which are SDL scancodes: any key that the game does not use on the map can be pressed. Several displays can share a
 * key, that is how the ground and air ranges are both shown by Shift.
 */
std::vector<SettingsPage> KeysModel_MakePages() {
    return {{SETTINGS_TEXT(dd8e),
             {SettingsRow_Key("key_fill", 'Q', SETTINGS_TEXT(d834), SETTINGS_TEXT(d835), "quick_fill_empty"),
              SettingsRow_Key("key_empty", 'E', SETTINGS_TEXT(d836), SETTINGS_TEXT(d837), "quick_fill_empty"),
              SettingsRow_Key("key_repeat_build", 'C', SETTINGS_TEXT(d83a), SETTINGS_TEXT(d83b), "quick_repeat_build"),
              SettingsRow_Key("key_clone_build", 'K', SETTINGS_TEXT(df7e), SETTINGS_TEXT(df7f), "quick_clone_build"),
              SettingsRow_Key("key_ignore", 'I', SETTINGS_TEXT(e26a), SETTINGS_TEXT(e26b)),
              SettingsRow_Scancode("hotkey_group_store", SDL_SCANCODE_LCTRL, SETTINGS_TEXT(de5a), SETTINGS_TEXT(de5c)),
              SettingsRow_Scancode("hotkey_group_select", SDL_SCANCODE_LALT, SETTINGS_TEXT(de5b), SETTINGS_TEXT(de5d)),
              SettingsRow_Scancode("hotkey_key_list", SDL_SCANCODE_F9, SETTINGS_TEXT(dec8), SETTINGS_TEXT(deca), -1,
                                   "key_reference"),
              SettingsRow_Scancode("hotkey_building_set", SDL_SCANCODE_F10, SETTINGS_TEXT(df15), SETTINGS_TEXT(df16)),
              SettingsRow_Scancode("hotkey_watch_ai", SDL_SCANCODE_F11, SETTINGS_TEXT(df2f), SETTINGS_TEXT(df30)),
              SettingsRow_Scancode("hotkey_fast_ai", SDL_SCANCODE_INSERT, SETTINGS_TEXT(df31), SETTINGS_TEXT(df32)),
              SettingsRow_Switch("build_hotkeys_on", 1, SETTINGS_TEXT(e24f), SETTINGS_TEXT(e251)),
              SettingsRow_Switch("build_hotkeys_clear", 0, SETTINGS_TEXT(e252), SETTINGS_TEXT(e253), -1,
                                 "build_hotkeys_on")}},
            {SETTINGS_TEXT(de05),
             {SettingsRow_Scancode("hotkey_own_ground_range", SDL_SCANCODE_LSHIFT, SETTINGS_TEXT(d75a),
                                   SETTINGS_TEXT(d870), OVERLAY_COLOR_RANGE_OWN_GROUND),
              SettingsRow_Scancode("hotkey_own_air_range", SDL_SCANCODE_LSHIFT, SETTINGS_TEXT(d75b),
                                   SETTINGS_TEXT(d871), OVERLAY_COLOR_RANGE_OWN_AIR),
              SettingsRow_Scancode("hotkey_own_scan_range", SDL_SCANCODE_UNKNOWN, SETTINGS_TEXT(d75c),
                                   SETTINGS_TEXT(d872), OVERLAY_COLOR_RANGE_OWN_SCAN),
              SettingsRow_Scancode("hotkey_enemy_ground_range", SDL_SCANCODE_LCTRL, SETTINGS_TEXT(d75d),
                                   SETTINGS_TEXT(d873), OVERLAY_COLOR_RANGE_ENEMY_GROUND),
              SettingsRow_Scancode("hotkey_enemy_air_range", SDL_SCANCODE_LCTRL, SETTINGS_TEXT(d75e),
                                   SETTINGS_TEXT(d874), OVERLAY_COLOR_RANGE_ENEMY_AIR),
              SettingsRow_Scancode("hotkey_enemy_scan_range", SDL_SCANCODE_LALT, SETTINGS_TEXT(d75f),
                                   SETTINGS_TEXT(d875), OVERLAY_COLOR_RANGE_ENEMY_SCAN),
              SettingsRow_Scancode("hotkey_survey_toggle", SDL_SCANCODE_TAB, SETTINGS_TEXT(d760), SETTINGS_TEXT(d876)),
              SettingsRow_Scancode("hotkey_paths_toggle", SDL_SCANCODE_GRAVE, SETTINGS_TEXT(e2b2),
                                   SETTINGS_TEXT(e2b3)),
              SettingsRow_Scancode("hotkey_bug_report", SDL_SCANCODE_F12, SETTINGS_TEXT(de16), SETTINGS_TEXT(de17))}}};
}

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
    AI_SETTINGS_MENU_KEY_DEFAULT_COLORS = 1001,
    AI_SETTINGS_MENU_KEY_PREVIOUS = 1100,
    AI_SETTINGS_MENU_KEY_NEXT = AI_SETTINGS_MENU_KEY_PREVIOUS + AiSettingsMenu_MaxRows,
    AI_SETTINGS_MENU_KEY_FIELD = AI_SETTINGS_MENU_KEY_NEXT + AiSettingsMenu_MaxRows,
    AI_SETTINGS_MENU_KEY_ACTION = AI_SETTINGS_MENU_KEY_FIELD + AiSettingsMenu_MaxRows,
    AI_SETTINGS_MENU_KEY_COLOR = AI_SETTINGS_MENU_KEY_ACTION + AiSettingsMenu_MaxRows,
    /* the colors of the grid */
    AI_SETTINGS_MENU_KEY_CELL = AI_SETTINGS_MENU_KEY_COLOR + AiSettingsMenu_MaxRows,
};

/* the row action button sits at the right end of the label column */
constexpr int32_t AiSettingsMenu_ActionGap{4};

/* The color button of a row, right of the arrows at the end of the row, and the grid of colors that a click on it
 * opens: 8 columns and 4 rows of cells with 2 pixels between them, in a black box.
 */
constexpr int32_t AiSettingsMenu_ColorWidth{20};
constexpr int32_t AiSettingsMenu_ColorGap{2};
constexpr int32_t AiSettingsMenu_GridColumns{8};
constexpr int32_t AiSettingsMenu_CellWidth{14};
constexpr int32_t AiSettingsMenu_CellHeight{12};
constexpr int32_t AiSettingsMenu_CellGap{2};
/* white in the fixed range of the palette, the light edge of the color buttons and the frame of the color in use */
constexpr int32_t AiSettingsMenu_LightColor{0xFF};
static_assert(AI_SETTINGS_MENU_KEY_CELL + 32 <= GNW_INPUT_PRESS);

class AiSettingsMenu : public Window {
    AiSettingsModel& model;
    const AiSettingsLayout layout;
    WindowInfo window;
    bool in_game;
    int32_t row_count;
    int32_t row_height;
    int32_t arrow_width;
    int32_t arrow_height;
    int32_t page;
    int32_t info_row{0};
    Button* button_ok{nullptr};
    Button* button_cancel{nullptr};
    Button* button_defaults{nullptr};
    /* only in dialogs with color buttons */
    Button* button_default_colors{nullptr};
    std::string info_text;
    /* the row the mouse is over, -1 for none, and whether it is over the color button of the row */
    int32_t hover_row{-1};
    bool hover_color{false};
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
    /* the background of the color buttons */
    std::unique_ptr<uint8_t[]> color_background;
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
    /* the rows of the model changed in number, the dialog was left to be opened again for the new rows */
    bool reopen{false};

    Button* CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption, int32_t r_value,
                         ResourceID sfx, bool can_disable = false);
    [[nodiscard]] int32_t GetRowUly(int32_t row) const { return layout.rows_uly + row * row_height; }
    /* the room the labels have, less where rows have an action button */
    [[nodiscard]] int32_t GetLabelWidth() const;
    int32_t action_width{0};
    [[nodiscard]] Rect GetFieldBounds(int32_t row) const;
    [[nodiscard]] Rect GetColorBounds(int32_t row) const;
    void DrawColorButton(int32_t row);
    void DrawColorGrid();
    void OpenColorGrid(int32_t row);
    void CloseColorGrid();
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
      row_height(layout.row_height),
      page(model.GetPage()) {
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

    if (model.HasColorButtons()) {
        const int32_t color_ulx = layout.right - AiSettingsMenu_ColorWidth;

        color_background = std::make_unique<uint8_t[]>(AiSettingsMenu_ColorWidth * row_count * row_height);

        buf_to_buf(&window.buffer[layout.rows_uly * window.width + color_ulx], AiSettingsMenu_ColorWidth,
                   row_count * row_height, window.width, color_background.get(), AiSettingsMenu_ColorWidth);
    }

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

        Button* color = nullptr;

        if (model.GetRowColor(row) >= 0) {
            const Rect bounds = GetColorBounds(row);

            color = new (std::nothrow) Button(bounds.ulx, bounds.uly, bounds.lrx - bounds.ulx, bounds.lry - bounds.uly);
        }

        const int32_t r_values[] = {AI_SETTINGS_MENU_KEY_PREVIOUS + row, AI_SETTINGS_MENU_KEY_NEXT + row,
                                    AI_SETTINGS_MENU_KEY_FIELD + row, AI_SETTINGS_MENU_KEY_ACTION + row,
                                    AI_SETTINGS_MENU_KEY_COLOR + row};
        Button* const buttons[] = {previous, next, value, action, color};

        for (int32_t i = 0; i < 5; ++i) {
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

            if (i == 4) {
                buttons[i]->SetSfx(MBUTT0);
            }

            buttons[i]->RegisterButton(window.id);

            row_buttons.push_back(buttons[i]);
        }
    }

    DrawRows();

    /* a page with color buttons has four buttons: Defaults, Default colors, Cancel and Done, half a step further
     * apart to each side
     */
    const int32_t step = layout.buttons_ulx[1] - layout.buttons_ulx[0];
    const bool has_page_colors = model.HasPageColorButtons();
    const int32_t shift = has_page_colors ? step / 2 : 0;
    int32_t buttons_ulx[3] = {layout.buttons_ulx[0] - shift, layout.buttons_ulx[1] + step - shift,
                              layout.buttons_ulx[2] + step - shift};

    if (!has_page_colors) {
        buttons_ulx[1] = layout.buttons_ulx[1];
        buttons_ulx[2] = layout.buttons_ulx[2];
    }

    button_defaults = CreateButton(HELPOK_U, HELPOK_D, buttons_ulx[0], layout.buttons_uly, model.GetRestoreCaption(),
                                   AI_SETTINGS_MENU_KEY_DEFAULTS, KCARG0, !model.IsRestoreAvailable());

    if (!model.IsRestoreAvailable()) {
        button_defaults->Disable(false);
    }

    if (has_page_colors) {
        button_default_colors = CreateButton(HELPOK_U, HELPOK_D, buttons_ulx[0] + step, layout.buttons_uly, _(de2e),
                                             AI_SETTINGS_MENU_KEY_DEFAULT_COLORS, KCARG0);
    }

    button_cancel =
        CreateButton(HELPOK_U, HELPOK_D, buttons_ulx[1], layout.buttons_uly, _(2879), GNW_KB_KEY_ESCAPE, NCANC0);
    button_ok =
        CreateButton(HELPOK_U, HELPOK_D, buttons_ulx[2], layout.buttons_uly, _(da62), GNW_KB_KEY_RETURN, NDONE0);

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
    delete button_default_colors;

    for (auto button : popup_buttons) {
        delete button;
    }

    if (popup_window) {
        win_delete(popup_window);
    }

    for (auto button : row_buttons) {
        delete button;
    }

    MouseEvent::Clear();
}

Button* AiSettingsMenu::CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption,
                                     int32_t r_value, ResourceID sfx, bool can_disable) {
    Button* button = new (std::nothrow) Button(up, down, ulx, uly);

    /* the dimmed look has to be there before the caption is drawn */
    if (can_disable) {
        button->CopyUpDisabled(up);
        button->CopyDownDisabled(down);
    }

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
    /* the fields of all rows leave room for the color buttons when any row has one, so that they line up */
    const int32_t color_room = model.HasColorButtons() ? AiSettingsMenu_ColorWidth + AiSettingsMenu_ColorGap : 0;
    const int32_t lrx = layout.right - arrow_width - 2 - color_room;

    return {ulx, top, lrx, top + height};
}

/* the color button of a row, as high as the value field, at the right end of the row */
Rect AiSettingsMenu::GetColorBounds(int32_t row) const {
    const Rect field = GetFieldBounds(row);
    const int32_t ulx = layout.right - AiSettingsMenu_ColorWidth;

    return {ulx, field.uly, ulx + AiSettingsMenu_ColorWidth, field.lry};
}

/* the color of the row in a box with a black frame, a light edge above and left and a dark one below and right */
void AiSettingsMenu::DrawColorButton(int32_t row) {
    const Rect bounds = GetColorBounds(row);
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
    const Rect button = GetColorBounds(row);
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

    win_draw_rect(window.id, &window.window);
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

    win_draw_rect(window.id, &window.window);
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

    if (model.GetRowColor(row) >= 0) {
        DrawColorButton(row);
    }
}

void AiSettingsMenu::DrawRows() {
    /* the labels too: they change with the page of a dialog with pages */
    /* not under the action buttons, they would be painted over */
    buf_to_buf(label_background.get(), GetLabelWidth(), row_count * row_height, layout.label_width,
               &window.buffer[layout.rows_uly * window.width + layout.left], window.width);

    if (color_background) {
        buf_to_buf(color_background.get(), AiSettingsMenu_ColorWidth, row_count * row_height, AiSettingsMenu_ColorWidth,
                   &window.buffer[layout.rows_uly * window.width + layout.right - AiSettingsMenu_ColorWidth],
                   window.width);
    }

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
        /* the description of the row the mouse is over, or else of the row in use, or what the color button does */
        text = hover_color ? model.GetColorDescription(hover_row)
                           : model.GetDescription(hover_row >= 0 ? hover_row : info_row);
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
        const Rect bounds = GetColorBounds(row);

        over_color = x >= bounds.ulx && x < bounds.lrx && y >= bounds.uly && y < bounds.lry;
    }

    if (row == hover_row && over_color == hover_color) {
        return;
    }

    hover_row = row;
    hover_color = over_color;
    info_text.clear();

    DrawInfo();

    win_draw_rect(window.id, &window.window);
}

void AiSettingsMenu::Step(int32_t row, int32_t direction) {
    info_row = row;
    info_text.clear();

    model.Step(row, direction);

    if (std::min(model.GetRowCount(), AiSettingsMenu_MaxRows) != row_count || model.GetPage() != page) {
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

    MouseWheel_Reset();

    while (!event_done && !event_cancel) {
        int32_t key = get_input();

        /* in a dialog with pages the wheel turns the page like the arrows of the Page row, down for the next page, up
         * for the previous one, and stops at the first and the last page. A page change opens the dialog again, which
         * forgets the wheel turns, so that one notch changes one page.
         */
        {
            const int32_t notches = MouseWheel_TakeNotches();
            const int32_t page_row = model.GetPageRow();
            int32_t x;
            int32_t y;

            GetCursorPosition(x, y);

            if (notches != 0 && page_row >= 0 && !popup_swallow && popup_row < 0 && key_row < 0 && !text_edit &&
                x >= window.window.ulx && x < window.window.lrx && y >= window.window.uly && y < window.window.lry) {
                const int32_t direction = notches < 0 ? 1 : -1;
                const int32_t new_page = model.GetPageIndex() + direction;

                if (new_page >= 0 && new_page < model.GetPageCount() && !model.IsLocked(page_row)) {
                    Step(page_row, direction);

                    continue;
                }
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

        } else if (key == AI_SETTINGS_MENU_KEY_DEFAULTS) {
            if (model.IsRestoreAvailable()) {
                model.RestoreDefaults(in_game);
                info_text.clear();

                DrawRows();
                DrawInfo();

                win_draw_rect(window.id, &window.window);
            }

        } else if (key == AI_SETTINGS_MENU_KEY_DEFAULT_COLORS) {
            model.RestoreDefaultColors();
            info_text = _(de2f);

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

        } else if (key >= AI_SETTINGS_MENU_KEY_COLOR && key < AI_SETTINGS_MENU_KEY_COLOR + row_count) {
            if (popup_row < 0 && !model.IsLocked(key - AI_SETTINGS_MENU_KEY_COLOR) &&
                !model.IsColorLocked(key - AI_SETTINGS_MENU_KEY_COLOR)) {
                OpenColorGrid(key - AI_SETTINGS_MENU_KEY_COLOR);
            }

        } else if (popup_row >= 0 && key >= AI_SETTINGS_MENU_KEY_CELL &&
                   key < AI_SETTINGS_MENU_KEY_CELL + static_cast<int32_t>(ColorPalette_Colors.size())) {
            model.SetRowColor(popup_row, ColorPalette_Colors[key - AI_SETTINGS_MENU_KEY_CELL]);

            CloseColorGrid();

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

/* Opens a dialog of pages and keeps its values when it is accepted. A page change leaves the dialog and opens it again
 * for the rows of the new page.
 */
static void SettingsPagesMenu_Edit(SettingsPagesModel& model) {
    bool result;
    bool reopen;

    do {
        AiSettingsMenu menu(model, false);

        result = menu.Run();
        reopen = menu.WantsReopen();
    } while (reopen);

    if (result) {
        model.Apply();
    }
}

void KeysMenu_Edit() {
    SettingsPagesModel model(SETTINGS_TEXT(de07), KeysModel_MakePages(), true, 0);

    model.Load();

    SettingsPagesMenu_Edit(model);
}

void DisplaysMenu_Edit() {
    /* "Mark range of selected" and "Storage bars: buildings" are longer than the labels of the other dialogs, the
     * values are short
     */
    SettingsPagesModel model(SETTINGS_TEXT(de05), DisplaysModel_MakePages(), false, 12);

    model.Load();

    SettingsPagesMenu_Edit(model);
}

void ControlsMenu_Edit() {
    SettingsPagesModel model(SETTINGS_TEXT(de06), ControlsModel_MakePages(), true, 0);

    model.Load();

    SettingsPagesMenu_Edit(model);
}

void EliminationMenu_Edit(bool in_game) {
    RulesModel model(in_game);

    SettingsPagesMenu_Edit(model);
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
