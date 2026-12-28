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

#include "settingspages.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <format>
#include <string_view>
#include <utility>

#include "ai.hpp"
#include "aifavorite.hpp"
#include "airules.hpp"
#include "elimination.hpp"
#include "game_manager.hpp"
#include "gamerecord.hpp"
#include "hotkeys.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "saveloadmenu.hpp"
#include "settings.hpp"
#include "text.h"

namespace {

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

/* a value of the kind of the row: a switch is 0 or 1, a choice or number is between its limits, a key is a letter or
 * digit or 0, a scancode one the game does not use
 */
int32_t SettingsRow_Sanitize(const SettingsRow& row, int32_t value) {
    switch (row.kind) {
        case SETTINGS_ROW_SWITCH:
            return value != 0 ? 1 : 0;

        case SETTINGS_ROW_SCANCODE:
            return Hotkeys_IsAllowed(value) ? Hotkeys_Normalize(value) : 0;

        default:
            return std::clamp(value, row.min_value, row.max_value);
    }
}

}  // namespace

bool SettingsDialogModel::HasColors() const {
    for (int32_t row = 0; row < GetRowCount(); ++row) {
        if (GetRowColor(row) >= 0) {
            return true;
        }
    }

    return false;
}

const char* SettingsDialogModel::GetColorDescription(int32_t row) const { return _(ddfd); }

const char* SettingsDialogModel::GetRestoreCaption() const { return _(d717); }

SettingsLayout SettingsDialog_MakeLayout(const SettingsDialogModel& model) {
    const int32_t tab_count = std::max(1, model.GetTabCount());
    std::vector<std::vector<SettingsLayoutGroup>> tabs(tab_count);

    for (int32_t tab = 0; tab < tab_count; ++tab) {
        for (const auto& group : model.GetGroups(tab)) {
            tabs[tab].push_back({!group.name.empty(), group.column, group.row_count});
        }
    }

    return SettingsLayout_Make(tabs, model.GetTab(), model.GetTabCount() > 0, model.GetColumnCount(),
                               model.GetHelpLines(), SETTINGSDIALOG_LINE_HEIGHT);
}

bool SettingsDialog_HasTabNames(const SettingsDialogModel& model, const SettingsLayout& layout) {
    for (int32_t tab = 0; tab < model.GetTabCount(); ++tab) {
        const int32_t color_width =
            model.GetTabColor(tab) >= 0 ? SETTINGSDIALOG_TEXT_MARGIN + SETTINGSDIALOG_SWATCH_WIDTH : 0;

        if (Text_GetWidth(model.GetTabName(tab).c_str()) + color_width + SETTINGSDIALOG_GAP >
            layout.tabs[tab].lrx - layout.tabs[tab].ulx) {
            return false;
        }
    }

    return true;
}

/* the width of the field and the arrows of a row that all its values fit in, 0 for a switch */
static int32_t SettingsDialog_GetFieldNeed(const SettingsDialogModel& model, int32_t row) {
    if (model.IsSwitch(row)) {
        return 0;
    }

    int32_t need = model.IsChoice(row) ? 0 : SETTINGSDIALOG_NUMBER_WIDTH;

    for (const auto& text : model.GetTexts(row)) {
        need = std::max(need, Text_GetWidth(text.c_str()) + SETTINGSDIALOG_TEXT_MARGIN);
    }

    return need + (model.IsKey(row) ? 0 : 2 * SETTINGSDIALOG_BOX_WIDTH);
}

std::vector<SettingsRowParts> SettingsDialog_PlaceRows(const SettingsDialogModel& model, const SettingsLayout& layout,
                                                       int32_t action_width) {
    const int32_t row_count = static_cast<int32_t>(layout.rows.size());
    std::vector<SettingsRowParts> parts;

    /* the fields of a column line up, the rows of a column have the same left edge */
    for (int32_t first = 0; first < row_count;) {
        std::vector<SettingsLayoutField> fields;
        const int32_t column_ulx = layout.rows[first].ulx;
        const int32_t row_width = layout.rows[first].lrx - column_ulx;
        int32_t last = first;
        int32_t color_width{0};

        for (; last < row_count && layout.rows[last].ulx == column_ulx; ++last) {
            if (model.GetRowColor(last) >= 0) {
                color_width = SETTINGSDIALOG_COLOR_WIDTH + SETTINGSDIALOG_GAP;
            }
        }

        for (int32_t row = first; row < last; ++row) {
            int32_t other = model.GetIndent(row) * SETTINGSLAYOUT_INDENT + color_width;

            other += model.GetSwatchColor(row) >= 0 ? SETTINGSDIALOG_SWATCH_WIDTH + SETTINGSDIALOG_GAP : 0;
            other += action_width > 0 ? action_width + SETTINGSDIALOG_GAP : 0;

            fields.push_back({Text_GetWidth(model.GetLabel(row)) + SETTINGSDIALOG_GAP,
                              SettingsDialog_GetFieldNeed(model, row), other});
        }

        const std::vector<int32_t> widths = SettingsLayout_GetFieldWidths(fields, row_width);

        for (int32_t row = first; row < last; ++row) {
            const Rect& bounds = layout.rows[row];
            const int32_t field_uly = bounds.uly + 1;
            const int32_t field_lry = bounds.lry - 1;
            int32_t left = bounds.ulx + model.GetIndent(row) * SETTINGSLAYOUT_INDENT;
            int32_t right = bounds.lrx;
            SettingsRowParts part{};

            part.bounds = bounds;

            if (model.GetRowColor(row) >= 0) {
                part.color = {right - SETTINGSDIALOG_COLOR_WIDTH, field_uly, right, field_lry};
            }

            right -= color_width;

            if (model.IsSwitch(row)) {
                part.box = {left, bounds.uly, left + SETTINGSDIALOG_BOX_WIDTH, bounds.lry};
                left = part.box.lrx + SETTINGSDIALOG_GAP;

            } else {
                const int32_t arrow_width = model.IsKey(row) ? 0 : SETTINGSDIALOG_BOX_WIDTH;

                part.has_arrows = arrow_width > 0;
                part.field = {right - widths[row - first] + arrow_width, field_uly, right - arrow_width, field_lry};
                right = part.field.ulx - arrow_width - SETTINGSDIALOG_GAP;
            }

            if (action_width > 0) {
                part.action = {right - action_width, bounds.uly, right, bounds.lry};
                right = part.action.ulx - SETTINGSDIALOG_GAP;
            }

            part.label = {left, bounds.uly, std::max(left, right), bounds.lry};

            parts.push_back(part);
        }

        first = last;
    }

    return parts;
}

SettingsPagesModel::SettingsPagesModel(uint32_t title, std::vector<SettingsPage> pages)
    : title(title), pages(std::move(pages)) {
    for (const auto& page : this->pages) {
        tab_first.push_back(rows.size());

        for (const auto& group : page.groups) {
            rows.insert(rows.end(), group.rows.begin(), group.rows.end());
        }
    }

    tab_first.push_back(rows.size());
}

const int32_t* SettingsPagesModel::FindValue(const char* setting) const {
    for (size_t index = 0; index < rows.size(); ++index) {
        if (SDL_strcmp(rows[index].setting, setting) == 0) {
            return &values[index];
        }
    }

    return nullptr;
}

int32_t SettingsPagesModel::FindRow(const char* setting) const {
    for (int32_t row = 0; row < GetRowCount(); ++row) {
        if (SDL_strcmp(GetRowData(row).setting, setting) == 0) {
            return row;
        }
    }

    return -1;
}

int32_t SettingsPagesModel::LoadValue(const SettingsRow& row) const {
    return ResourceManager_GetSettings()->GetNumericValue(row.setting, row.default_value);
}

int32_t SettingsPagesModel::GetSetting(const char* setting) const {
    const int32_t* value = FindValue(setting);

    return value ? *value : 0;
}

void SettingsPagesModel::Load() {
    const auto settings = ResourceManager_GetSettings();

    values.clear();

    for (const auto& row : rows) {
        values.push_back(SettingsRow_Sanitize(row, LoadValue(row)));

        has_scancodes = has_scancodes || row.kind == SETTINGS_ROW_SCANCODE;
    }

    for (size_t overlay = 0; overlay < colors.size(); ++overlay) {
        colors[overlay] =
            std::clamp<int32_t>(settings->GetNumericValue(ColorPalette_Overlays[overlay].setting_key,
                                                          ColorPalette_Overlays[overlay].default_color),
                                0, PALETTE_SIZE - 1);
    }
}

void SettingsPagesModel::WriteSettings(bool skip_group_rows) const {
    const auto settings = ResourceManager_GetSettings();

    for (size_t index = 0; index < rows.size(); ++index) {
        const SettingsRow& row = rows[index];

        if (!skip_group_rows || row.group == 0) {
            settings->SetNumericValue(row.setting, values[index]);
        }

        if (row.color >= 0) {
            settings->SetNumericValue(ColorPalette_Overlays[row.color].setting_key, colors[row.color]);
        }
    }

    if (has_scancodes) {
        Hotkeys_Reload();
    }

    (void)settings->Save();
}

const char* SettingsPagesModel::GetTitle() const { return SettingsText(title); }

void SettingsPagesModel::SetTab(int32_t tab) { this->tab = std::clamp(tab, 0, GetTabCount() - 1); }

std::string SettingsPagesModel::GetTabName(int32_t tab) const { return SettingsText(pages[tab].name); }

std::vector<SettingsGroup> SettingsPagesModel::GetGroups(int32_t tab) const {
    std::vector<SettingsGroup> result;

    for (const auto& group : pages[tab].groups) {
        result.push_back({SettingsText(group.name), group.column, static_cast<int32_t>(group.rows.size())});
    }

    return result;
}

int32_t SettingsPagesModel::GetRowCount() const { return static_cast<int32_t>(tab_first[tab + 1] - tab_first[tab]); }

const char* SettingsPagesModel::GetLabel(int32_t row) const { return SettingsText(GetRowData(row).label); }

std::string SettingsPagesModel::GetText(int32_t row) const {
    const SettingsRow& data = GetRowData(row);
    const int32_t value = GetValue(row);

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

std::vector<std::string> SettingsPagesModel::GetTexts(int32_t row) const {
    const SettingsRow& data = GetRowData(row);
    std::vector<std::string> result{GetText(row)};

    if (data.kind == SETTINGS_ROW_CHOICE) {
        for (int32_t value = data.min_value; value <= data.max_value; ++value) {
            result.emplace_back(SettingsText(data.names[value - data.min_value]));
        }
    }

    return result;
}

const char* SettingsPagesModel::GetDescription(int32_t row) const {
    return IsLocked(row) ? _(d877) : SettingsText(GetRowData(row).description);
}

void SettingsPagesModel::SetValue(int32_t row, int32_t value) {
    if (row >= 0 && row < GetRowCount()) {
        values[GetValueIndex(row)] = SettingsRow_Sanitize(GetRowData(row), value);
    }
}

/* a row does nothing while its switch is off, or while it is locked */
bool SettingsPagesModel::IsActive(int32_t row) const {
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

int32_t SettingsPagesModel::GetIndent(int32_t row) const {
    int32_t indent{0};

    while (row >= 0 && GetRowData(row).needs) {
        row = FindRow(GetRowData(row).needs);

        if (row >= 0) {
            ++indent;
        }
    }

    return indent;
}

/* the letter keys differ from each other and from the keys of the map and the popup menu, except that the key a row has
 * by default is always allowed for it; the other keys must be ones the game does not use on the map
 */
std::string SettingsPagesModel::CheckKey(int32_t row, int32_t key) const {
    const SettingsRow& data = GetRowData(row);

    if (data.kind == SETTINGS_ROW_SCANCODE) {
        return Hotkeys_IsAllowed(key) ? std::string() : std::string(_(d765));
    }

    bool used = key != data.default_value && !GameManager_IsQuickKeyAvailable(key);

    for (size_t index = 0; index < rows.size(); ++index) {
        used = used || (rows[index].kind == SETTINGS_ROW_KEY && index != GetValueIndex(row) && values[index] == key);
    }

    if (used) {
        char text[80];

        SDL_snprintf(text, sizeof(text), _(d849), static_cast<int>(key));

        return text;
    }

    return {};
}

int32_t SettingsPagesModel::GetRowColor(int32_t row) const {
    return GetRowData(row).color < 0 ? -1 : colors[GetRowData(row).color];
}

void SettingsPagesModel::SetRowColor(int32_t row, int32_t color) {
    if (GetRowData(row).color >= 0) {
        colors[GetRowData(row).color] = std::clamp(color, 0, PALETTE_SIZE - 1);
    }
}

/* the color of the row is overridden by a switch of the dialog that is on (item 136) */
bool SettingsPagesModel::IsColorLocked(int32_t row) const {
    return GetRowData(row).color_overridden_by && GetSetting(GetRowData(row).color_overridden_by) != 0;
}

/* what the overriding switch does, the description of its row */
const char* SettingsPagesModel::GetColorDescription(int32_t row) const {
    if (IsColorLocked(row)) {
        for (const auto& other : rows) {
            if (SDL_strcmp(other.setting, GetRowData(row).color_overridden_by) == 0) {
                return SettingsText(other.description);
            }
        }
    }

    return SettingsDialogModel::GetColorDescription(row);
}

/* a tab whose rows are all locked has nothing to put back */
bool SettingsPagesModel::IsRestoreAvailable() const {
    for (int32_t row = 0; row < GetRowCount(); ++row) {
        if (!IsLocked(row)) {
            return true;
        }
    }

    return false;
}

void SettingsPagesModel::Step(int32_t row, int32_t direction) {
    const SettingsRow& data = GetRowData(row);
    int32_t& value = values[GetValueIndex(row)];

    if (data.kind == SETTINGS_ROW_SWITCH) {
        value = 1 - value;

    } else if (data.kind == SETTINGS_ROW_CHOICE) {
        const int32_t count = data.max_value - data.min_value + 1;

        value = data.min_value + (value - data.min_value + direction + count) % count;

    } else if (data.kind == SETTINGS_ROW_NUMBER) {
        value = SettingsRow_Sanitize(data, value + direction);
    }
}

void SettingsPagesModel::RestoreDefaults(bool in_game) {
    for (int32_t row = 0; row < GetRowCount(); ++row) {
        if (!IsLocked(row)) {
            SetValue(row, GetRowData(row).default_value);
        }
    }
}

void SettingsPagesModel::RestoreDefaultColors() {
    for (int32_t row = 0; row < GetRowCount(); ++row) {
        if (GetRowData(row).color >= 0) {
            SetRowColor(row, ColorPalette_Overlays[GetRowData(row).color].default_color);
        }
    }
}

namespace {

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
        return {
            {SETTINGS_TEXT(dee8),
             {{SETTINGS_TEXT(ddfe), 0,
               {SettingsRow_Number("eliminate_units", 0, SETTINGS_TEXT(d79f), SETTINGS_TEXT(d7a1), 0,
                                   ELIMINATION_MAX_UNITS, nullptr, GROUP_ELIMINATION),
                SettingsRow_Number("eliminate_turns", 2, SETTINGS_TEXT(d7a2), SETTINGS_TEXT(d7a3), 1,
                                   ELIMINATION_MAX_TURNS, "eliminate_units", GROUP_ELIMINATION),
                SettingsRow_Switch("eliminate_humans", 0, SETTINGS_TEXT(d7a4), SETTINGS_TEXT(d7a7), -1,
                                   "eliminate_units", GROUP_ELIMINATION)}},
              {SETTINGS_TEXT(d7aa), 0,
               {SettingsRow_Switch("repair_upgrades", 0, SETTINGS_TEXT(d7c9), SETTINGS_TEXT(d7ca), -1, nullptr,
                                   GROUP_RULES),
                SettingsRow_Switch("mining_spare_capacity", 1, SETTINGS_TEXT(dd73), SETTINGS_TEXT(dd74), -1, nullptr,
                                   GROUP_RULES)}},
              {SETTINGS_TEXT(dea4), 1,
               {SettingsRow_Switch("turrets_abort_attack", 0, SETTINGS_TEXT(dea6), SETTINGS_TEXT(dea7), -1, nullptr,
                                   GROUP_RULES),
                SettingsRow_Switch("turrets_target_buildings", 0, SETTINGS_TEXT(dea9), SETTINGS_TEXT(deaa), -1,
                                   nullptr, GROUP_RULES),
                SettingsRow_Switch("units_target_buildings", 0, SETTINGS_TEXT(deab), SETTINGS_TEXT(deac), -1, nullptr,
                                   GROUP_RULES),
                SettingsRow_Switch("building_attack_button", 0, SETTINGS_TEXT(dead), SETTINGS_TEXT(deae), -1,
                                   "turrets_target_buildings", GROUP_RULES),
                /* a preference, not a rule the game stores: no group, so it shows the setting in a game */
                SettingsRow_Switch("auto_sentry_turrets", 0, SETTINGS_TEXT(dea2), SETTINGS_TEXT(dea3))}}}},
            {SETTINGS_TEXT(dea5),
             {{SETTINGS_TEXT(e2de), 0,
               {SettingsRow_Switch("supply_busy_builders", 1, SETTINGS_TEXT(d7cb), SETTINGS_TEXT(d7cc), -1, nullptr,
                                   GROUP_RULES),
                SettingsRow_Switch("target_clearing_bulldozers", 1, SETTINGS_TEXT(de30), SETTINGS_TEXT(de31), -1,
                                   nullptr, GROUP_RULES),
                SettingsRow_Switch("line_builders_wait", 1, SETTINGS_TEXT(de32), SETTINGS_TEXT(de33), -1, nullptr,
                                   GROUP_RULES),
                SettingsRow_Switch("transport_builders", 1, SETTINGS_TEXT(d887), SETTINGS_TEXT(d888), -1, nullptr,
                                   GROUP_RULES)}},
              {SETTINGS_TEXT(ddcf), 0,
               {SettingsRow_Switch("auto_transfer", 0, SETTINGS_TEXT(deb3), SETTINGS_TEXT(deb4), -1, nullptr,
                                   GROUP_RULES),
                SettingsRow_Switch("auto_transfer_button", 0, SETTINGS_TEXT(deb5), SETTINGS_TEXT(deb6), -1,
                                   "auto_transfer", GROUP_RULES)}},
              {SETTINGS_TEXT(e2df), 1,
               {SettingsRow_Switch("constructor_roads", 0, SETTINGS_TEXT(deb7), SETTINGS_TEXT(deb8), -1, nullptr,
                                   GROUP_RULES),
                SettingsRow_Switch("constructor_platforms", 0, SETTINGS_TEXT(deb9), SETTINGS_TEXT(deba), -1, nullptr,
                                   GROUP_RULES),
                SettingsRow_Switch("constructor_bridges", 0, SETTINGS_TEXT(df01), SETTINGS_TEXT(df02), -1, nullptr,
                                   GROUP_RULES),
                SettingsRow_Switch("small_mining_station", 0, SETTINGS_TEXT(df24), SETTINGS_TEXT(df25), -1, nullptr,
                                   GROUP_RULES)}}}},
            {SETTINGS_TEXT(e2d8),
             {{SETTINGS_TEXT(e2e0), 0,
               {SettingsRow_Switch("auto_bulldozers", 1, SETTINGS_TEXT(dd75), SETTINGS_TEXT(dd76), -1, nullptr,
                                   GROUP_AUTO_BULLDOZERS),
                SettingsRow_Switch("auto_repair", 1, SETTINGS_TEXT(dda7), SETTINGS_TEXT(dda8), -1, nullptr,
                                   GROUP_AUTO_REPAIR),
                SettingsRow_Switch("auto_repair_busy_builders", 0, SETTINGS_TEXT(df07), SETTINGS_TEXT(df08), -1,
                                   "auto_repair"),
                SettingsRow_Switch("auto_supply", 1, SETTINGS_TEXT(ddad), SETTINGS_TEXT(ddae), -1, nullptr,
                                   GROUP_AUTO_SUPPLY),
                SettingsRow_Switch("auto_scouting", 1, SETTINGS_TEXT(de1a), SETTINGS_TEXT(de1c), -1, nullptr,
                                   GROUP_AUTO_SCOUTING)}},
              {SETTINGS_TEXT(d73b), 0,
               {SettingsRow_Switch("auto_survey_coordination", 1, SETTINGS_TEXT(d7c6), SETTINGS_TEXT(de7d)),
                SettingsRow_Switch("surveyor_coverage", 0, SETTINGS_TEXT(dee6), SETTINGS_TEXT(dee7), -1, nullptr,
                                   GROUP_SURVEYOR_COVERAGE)}},
              /* what auto units do about enemy fire (item 165) */
              {SETTINGS_TEXT(e2e1), 1,
               {SettingsRow_Switch("auto_units_avoid_danger", 1, SETTINGS_TEXT(dd91), SETTINGS_TEXT(dd92)),
                SettingsRow_Switch("auto_units_abandon_action", 1, SETTINGS_TEXT(ddf8), SETTINGS_TEXT(ddf9), -1,
                                   "auto_units_avoid_danger"),
                SettingsRow_Switch("auto_units_attack_history", 0, SETTINGS_TEXT(defa), SETTINGS_TEXT(defb), -1,
                                   "auto_units_avoid_danger"),
                SettingsRow_Number("auto_units_attack_history_turns", 10, SETTINGS_TEXT(defc), SETTINGS_TEXT(defd), 2,
                                   100, "auto_units_attack_history")}}}},
            {SETTINGS_TEXT(e2d7),
             {/* which of the rules of the other tabs the computer players use too (item 366) */
              {SETTINGS_TEXT(e2e2), 0,
               {SettingsRow_Switch("ai_repair_upgrades", 1, SETTINGS_TEXT(d7c9), SETTINGS_TEXT(df9c), -1,
                                   "repair_upgrades", GROUP_AI_RULES),
                SettingsRow_Switch("ai_auto_transfer", 0, SETTINGS_TEXT(deb3), SETTINGS_TEXT(df9d), -1,
                                   "auto_transfer", GROUP_AI_RULES),
                SettingsRow_Switch("ai_auto_supply", 0, SETTINGS_TEXT(ddad), SETTINGS_TEXT(df9e), -1, "auto_supply",
                                   GROUP_AI_RULES)}},
              /* the favorite unit of the computer players (item 367) */
              {SETTINGS_TEXT(df90), 1,
               {SettingsRow_Switch("ai_favorite", 0, SETTINGS_TEXT(df91), SETTINGS_TEXT(df92), -1, nullptr,
                                   GROUP_AI_FAVORITE),
                SettingsRow_Number("ai_favorite_chance", 50, SETTINGS_TEXT(df93), SETTINGS_TEXT(df94), 1, 100,
                                   "ai_favorite", GROUP_AI_FAVORITE),
                SettingsRow_Number("ai_favorite_gold", 60, SETTINGS_TEXT(df96), SETTINGS_TEXT(df97), 1, 100,
                                   "ai_favorite", GROUP_AI_FAVORITE),
                SettingsRow_Switch("ai_favorite_by_strategy", 0, SETTINGS_TEXT(df98), SETTINGS_TEXT(df99), -1,
                                   "ai_favorite", GROUP_AI_FAVORITE),
                SettingsRow_Switch("ai_favorite_tank", 1, SETTINGS_TEXT(c0b2), SETTINGS_TEXT(df95), -1, "ai_favorite",
                                   GROUP_AI_FAVORITE),
                SettingsRow_Switch("ai_favorite_launcher", 1, SETTINGS_TEXT(f5c8), SETTINGS_TEXT(df95), -1,
                                   "ai_favorite", GROUP_AI_FAVORITE),
                SettingsRow_Switch("ai_favorite_assault_gun", 1, SETTINGS_TEXT(baf1), SETTINGS_TEXT(df95), -1,
                                   "ai_favorite", GROUP_AI_FAVORITE),
                SettingsRow_Switch("ai_favorite_bomber", 1, SETTINGS_TEXT(62eb), SETTINGS_TEXT(df95), -1,
                                   "ai_favorite", GROUP_AI_FAVORITE),
                SettingsRow_Switch("ai_favorite_scout", 1, SETTINGS_TEXT(8a1d), SETTINGS_TEXT(df95), -1,
                                   "ai_favorite", GROUP_AI_FAVORITE)}}}},
            {SETTINGS_TEXT(de01),
             {{SETTINGS_TEXT(e2e3), 0,
               {SettingsRow_Switch("safe_save", 1, SETTINGS_TEXT(d84e), SETTINGS_TEXT(d84f)),
                SettingsRow_Number("autosave_backups", 6, SETTINGS_TEXT(de84), SETTINGS_TEXT(de85), 1,
                                   SaveLoadMenu_AutosaveBackupsMax),
                /* belongs to the game, but no rule: every game can switch it, a network game too (item 318) */
                SettingsRow_Switch("game_record", 1, SETTINGS_TEXT(df44), SETTINGS_TEXT(df45), -1, nullptr,
                                   GROUP_GAME_RECORD)}},
              {SETTINGS_TEXT(e2e4), 1,
               {SettingsRow_Switch("repair_lost_units", 1, SETTINGS_TEXT(d84a), SETTINGS_TEXT(d84b)),
                SettingsRow_Switch("crash_report_prompt", 1, SETTINGS_TEXT(df09), SETTINGS_TEXT(df0a)),
                SettingsRow_Switch("bug_report_marking", 1, SETTINGS_TEXT(e291), SETTINGS_TEXT(e292))}}}}};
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

    /* the rows of the Safety tab protect against bugs and lost saves and are not rules of the game: "Original game"
     * leaves them as they are
     */
    [[nodiscard]] static bool IsSafetyRow(const SettingsRow& row) {
        const std::string_view key = row.setting ? row.setting : "";

        return key == "repair_lost_units" || key == "safe_save" || key == "autosave_backups" ||
               key == "game_record" || key == "crash_report_prompt" || key == "bug_report_marking";
    }

    /* the building attack button needs one of the two rules that shoot at buildings: the row is dimmed while both are
     * off (it has the first one as its switch, the second one is checked here)
     */
    [[nodiscard]] bool IsActive(int32_t row) const override {
        if (SDL_strcmp(GetRowData(row).setting, "building_attack_button") == 0) {
            return !IsRowLocked(GetRowData(row)) &&
                   (GetSetting("turrets_target_buildings") != 0 || GetSetting("units_target_buildings") != 0);
        }

        /* the number of turns of the attack history needs the history, which needs avoiding fire (item 165) */
        if (SDL_strcmp(GetRowData(row).setting, "auto_units_attack_history_turns") == 0) {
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
        : SettingsPagesModel(SETTINGS_TEXT(d7a8), MakePages()),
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
        return original_game && !IsSafetyRow(GetRowData(row)) ? _(de57) : SettingsPagesModel::GetDescription(row);
    }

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

/* The colors of the marks are on the rows that use them. */
class DisplaysModel : public SettingsPagesModel {
    static std::vector<SettingsPage> MakePages() {
        return {
            {SETTINGS_TEXT(decd),
             {{SETTINGS_TEXT(df1c), 0,
               {SettingsRow_Switch("mark_off_buildings", 0, SETTINGS_TEXT(d74b), SETTINGS_TEXT(d85c),
                                   OVERLAY_COLOR_OFF_BUILDINGS),
                SettingsRow_Switch("mark_off_generators", 0, SETTINGS_TEXT(d74e), SETTINGS_TEXT(d85d),
                                   OVERLAY_COLOR_OFF_GENERATORS),
                SettingsRow_Switch("mark_upgradable_buildings", 0, SETTINGS_TEXT(d76c), SETTINGS_TEXT(d860),
                                   OVERLAY_COLOR_UPGRADABLE_BUILDINGS),
                SettingsRow_Switch("build_countdown", 1, SETTINGS_TEXT(df03), SETTINGS_TEXT(df04),
                                   OVERLAY_COLOR_BUILD_COUNTDOWN)}},
              {SETTINGS_TEXT(d755), 0,
               {SettingsRow_Switch("mark_rubble", 0, SETTINGS_TEXT(d755), SETTINGS_TEXT(d85e), OVERLAY_COLOR_DEBRIS),
                SettingsRow_Switch("show_rubble_material", 0, SETTINGS_TEXT(d766), SETTINGS_TEXT(d85f), -1,
                                   "mark_rubble"),
                SettingsRow_Switch("flash_rubble_bulldozer", 1, SETTINGS_TEXT(de0e), SETTINGS_TEXT(de0f), -1,
                                   "mark_rubble")}},
              /* items 48, 59, 136 */
              {SETTINGS_TEXT(e2e5), 1,
               {SettingsRow_Switch("mark_lost_production", 1, SETTINGS_TEXT(de10), SETTINGS_TEXT(dd9d)),
                SettingsRow_Switch("mark_full_storage", 1, SETTINGS_TEXT(de11), SETTINGS_TEXT(dd9f),
                                   OVERLAY_COLOR_FULL_STORAGE),
                SettingsRow_Switch("storage_bar_buildings", 0, SETTINGS_TEXT(de15), SETTINGS_TEXT(ddc8),
                                   OVERLAY_COLOR_STORAGE_BUILDINGS, nullptr, 0, "storage_bar_cargo_colors"),
                SettingsRow_Choice("storage_bar_mining", 3, SETTINGS_TEXT(ddcb), SETTINGS_TEXT(ddcc),
                                   SettingsNames_Mining, 4, "storage_bar_buildings"),
                SettingsRow_Switch("storage_bar_units", 0, SETTINGS_TEXT(ddc9), SETTINGS_TEXT(ddca),
                                   OVERLAY_COLOR_STORAGE_UNITS, nullptr, 0, "storage_bar_cargo_colors"),
                SettingsRow_Switch("storage_bar_cargo_colors", 0, SETTINGS_TEXT(dea0), SETTINGS_TEXT(dea1))}},
              {SETTINGS_TEXT(decd), 1,
               {SettingsRow_Choice("grid_emphasis", 0, SETTINGS_TEXT(d852), SETTINGS_TEXT(d865), SettingsNames_Grid,
                                   3),
                SettingsRow_Choice("clear_survey_numbers", 1, SETTINGS_TEXT(de9e), SETTINGS_TEXT(de9f),
                                   SettingsNames_SurveyNumbers, 3),
                SettingsRow_Switch("range_grid_lines", 0, SETTINGS_TEXT(dfd4), SETTINGS_TEXT(dfd5)),
                SettingsRow_Switch("strategic_view", 1, SETTINGS_TEXT(df71), SETTINGS_TEXT(df72)),
                SettingsRow_Switch("show_unit_names", 0, SETTINGS_TEXT(e2bb), SETTINGS_TEXT(e2bc))}}}},
            {SETTINGS_TEXT(df1b),
             {{SETTINGS_TEXT(e2e6), 0,
               {SettingsRow_Switch("mark_idle_constructors", 0, SETTINGS_TEXT(d76e), SETTINGS_TEXT(d862),
                                   OVERLAY_COLOR_IDLE_BUILDERS),
                SettingsRow_Switch("mark_idle_engineers", 0, SETTINGS_TEXT(dd6a), SETTINGS_TEXT(dd6b),
                                   OVERLAY_COLOR_IDLE_ENGINEERS),
                SettingsRow_Switch("mark_idle_surveyors", 0, SETTINGS_TEXT(dd6f), SETTINGS_TEXT(dd70),
                                   OVERLAY_COLOR_IDLE_SURVEYORS),
                SettingsRow_Switch("mark_upgradable_units", 0, SETTINGS_TEXT(d76d), SETTINGS_TEXT(d861),
                                   OVERLAY_COLOR_UPGRADABLE_UNITS)}},
              {SETTINGS_TEXT(e2e7), 0,
               {SettingsRow_Switch("auto_badge", 1, SETTINGS_TEXT(ddcd), SETTINGS_TEXT(ddce),
                                   OVERLAY_COLOR_AUTO_BADGE),
                SettingsRow_Switch("ignored_badge", 1, SETTINGS_TEXT(e26c), SETTINGS_TEXT(e26d),
                                   OVERLAY_COLOR_IGNORED_BADGE),
                SettingsRow_Switch("sentry_badge", 1, SETTINGS_TEXT(e26f), SETTINGS_TEXT(e270),
                                   OVERLAY_COLOR_SENTRY_BADGE),
                SettingsRow_Switch("sentry_badge_turret_u", 0, SETTINGS_TEXT(e2af), SETTINGS_TEXT(e2b0), -1,
                                   "sentry_badge")}},
              {SETTINGS_TEXT(e2e8), 1,
               {SettingsRow_Choice("path_style", 0, SETTINGS_TEXT(e2b4), SETTINGS_TEXT(e2b5), SettingsNames_PathStyle,
                                   3),
                SettingsRow_Switch("follow_line", 1, SETTINGS_TEXT(de12), SETTINGS_TEXT(de13),
                                   OVERLAY_COLOR_FOLLOW_LINE),
                SettingsRow_Switch("rally_line", 1, SETTINGS_TEXT(de89), SETTINGS_TEXT(de8a),
                                   OVERLAY_COLOR_RALLY_POINT),
                SettingsRow_Switch("auto_area_draw", 1, SETTINGS_TEXT(ddb0), SETTINGS_TEXT(ddb1),
                                   OVERLAY_COLOR_AUTO_AREA),
                SettingsRow_Switch("show_other_build_lines", 1, SETTINGS_TEXT(dec6), SETTINGS_TEXT(dec7)),
                SettingsRow_Switch("build_line_numbers", 1, SETTINGS_TEXT(e2b9), SETTINGS_TEXT(e2ba),
                                   OVERLAY_COLOR_BUILD_LINES)}},
              {SETTINGS_TEXT(e2e9), 1,
               {SettingsRow_Choice("unit_menu_style", 0, SETTINGS_TEXT(e2cd), SETTINGS_TEXT(e2ce),
                                   SettingsNames_UnitMenus, 3),
                SettingsRow_Switch("unit_info_lines", 1, SETTINGS_TEXT(d842), SETTINGS_TEXT(d843)),
                SettingsRow_Switch("upgrade_cost_hints", 1, SETTINGS_TEXT(d844), SETTINGS_TEXT(d845))}}}},
            {SETTINGS_TEXT(e2a5),
             {{SETTINGS_TEXT(e2ea), 0,
               {SettingsRow_Switch("mark_in_selected_enemy_range", 1, SETTINGS_TEXT(dd93), SETTINGS_TEXT(dd94),
                                   OVERLAY_COLOR_IN_RANGE),
                SettingsRow_Switch("mark_in_enemy_range", 0, SETTINGS_TEXT(dd96), SETTINGS_TEXT(dd97),
                                   OVERLAY_COLOR_IN_RANGE),
                SettingsRow_Switch("mark_hidden_in_enemy_range", 0, SETTINGS_TEXT(dd99), SETTINGS_TEXT(dd9a),
                                   OVERLAY_COLOR_HIDDEN_IN_RANGE),
                SettingsRow_Switch("stop_danger", 0, SETTINGS_TEXT(e2aa), SETTINGS_TEXT(e2ab))}},
              /* what is known of the enemies and their fire (items 322, 323 and 357) */
              {SETTINGS_TEXT(e2eb), 1,
               {SettingsRow_Switch("fog_memory", 0, SETTINGS_TEXT(e2a6), SETTINGS_TEXT(e2a7)),
                SettingsRow_Switch("fog_memory_mines", 0, SETTINGS_TEXT(e2a8), SETTINGS_TEXT(e2a9)),
                SettingsRow_Switch("minimap_attack_markers", 1, SETTINGS_TEXT(de7b), SETTINGS_TEXT(de7c),
                                   OVERLAY_COLOR_ATTACK_MARKERS)}}}},
            {SETTINGS_TEXT(e2d9),
             {{SETTINGS_TEXT(e2ec), 0,
               {SettingsRow_Switch("research_details", 1, SETTINGS_TEXT(de93), SETTINGS_TEXT(de94)),
                SettingsRow_Switch("research_default_topic", 1, SETTINGS_TEXT(dec0), SETTINGS_TEXT(dec1)),
                SettingsRow_Switch("research_balance_buttons", 1, SETTINGS_TEXT(dec2), SETTINGS_TEXT(dec3))}},
              {SETTINGS_TEXT(dacc), 1,
               {SettingsRow_Switch("turn_overview", 0, SETTINGS_TEXT(ddb4), SETTINGS_TEXT(ddb5)),
                SettingsRow_Switch("economy_report", 1, SETTINGS_TEXT(d846), SETTINGS_TEXT(d847)),
                SettingsRow_Switch("site_info", 1, SETTINGS_TEXT(de97), SETTINGS_TEXT(de98))}},
              {SETTINGS_TEXT(e2ed), 1,
               {SettingsRow_Switch("remember_display_buttons", 1, SETTINGS_TEXT(dec4), SETTINGS_TEXT(dec5))}}}},
            {SETTINGS_TEXT(e2da),
             {/* what the game tells the player in words (items 340 to 342) */
              {SETTINGS_TEXT(e2ee), 0,
               {SettingsRow_Switch("cursor_reasons", 1, SETTINGS_TEXT(dfcd), SETTINGS_TEXT(dfce)),
                SettingsRow_Switch("auto_unit_reasons", 1, SETTINGS_TEXT(dfd1), SETTINGS_TEXT(dfd2)),
                SettingsRow_Switch("idle_cost_message", 1, SETTINGS_TEXT(dfcf), SETTINGS_TEXT(dfd0)),
                SettingsRow_Switch("lead_change_messages", 1, SETTINGS_TEXT(e298), SETTINGS_TEXT(e299))}},
              {SETTINGS_TEXT(e2ef), 0,
               {SettingsRow_Switch("message_filter", 1, SETTINGS_TEXT(de75), SETTINGS_TEXT(de76)),
                SettingsRow_Switch("message_turn_column", 1, SETTINGS_TEXT(df38), SETTINGS_TEXT(df39)),
                SettingsRow_Switch("events_panel", 1, SETTINGS_TEXT(e302), SETTINGS_TEXT(e303))}},
              {SETTINGS_TEXT(d850), 1,
               {SettingsRow_Switch("warn_trapped_builder", 1, SETTINGS_TEXT(d772), SETTINGS_TEXT(d863)),
                SettingsRow_Switch("warn_debris_overflow", 1, SETTINGS_TEXT(d773), SETTINGS_TEXT(d864)),
                SettingsRow_Switch("end_turn_confirm", 0, SETTINGS_TEXT(dda2), SETTINGS_TEXT(dda3))}}}}};
    }

public:
    DisplaysModel() : SettingsPagesModel(SETTINGS_TEXT(de05), MakePages()) { Load(); }
};

/* The switches of the quick actions and of the buttons, and the keys: the letter keys of the quick actions, and the
 * keys of the map displays (see hotkeys.hpp), which are SDL scancodes: any key that the game does not use on the map
 * can be pressed. Several displays can share a key, that is how the ground and air ranges are both shown by Shift.
 */
class ControlsModel : public SettingsPagesModel {
    static std::vector<SettingsPage> MakePages() {
        return {
            {SETTINGS_TEXT(e2db),
             {{SETTINGS_TEXT(e2f0), 0,
               {SettingsRow_Switch("square_build_button", 1, SETTINGS_TEXT(d83c), SETTINGS_TEXT(d83d)),
                SettingsRow_Switch("build_rate_checkboxes", 1, SETTINGS_TEXT(dd8c), SETTINGS_TEXT(dd8d)),
                SettingsRow_Switch("build_exact_transfer", 1, SETTINGS_TEXT(df27), SETTINGS_TEXT(df28)),
                SettingsRow_Switch("build_speed_price", 1, SETTINGS_TEXT(df80), SETTINGS_TEXT(df81)),
                SettingsRow_Switch("set_turn_mirror", 1, SETTINGS_TEXT(df82), SETTINGS_TEXT(df83))}},
              {SETTINGS_TEXT(ddcf), 0,
               {SettingsRow_Switch("max_material_button", 1, SETTINGS_TEXT(d83e), SETTINGS_TEXT(d83f)),
                SettingsRow_Switch("connector_transfer", 1, SETTINGS_TEXT(d840), SETTINGS_TEXT(d841)),
                SettingsRow_Switch("transfer_proxy", 1, SETTINGS_TEXT(e306), SETTINGS_TEXT(e307)),
                SettingsRow_Choice("fill_on_arrival", 1, SETTINGS_TEXT(df84), SETTINGS_TEXT(df85),
                                   SettingsNames_FillOnArrival, 3)}},
              {SETTINGS_TEXT(e2f1), 1,
               {SettingsRow_Switch("quick_fill_empty", 1, SETTINGS_TEXT(d832), SETTINGS_TEXT(d833)),
                SettingsRow_Switch("quick_repeat_build", 1, SETTINGS_TEXT(d838), SETTINGS_TEXT(d839)),
                SettingsRow_Switch("quick_clone_build", 1, SETTINGS_TEXT(df7c), SETTINGS_TEXT(df7d)),
                SettingsRow_Switch("follow_button", 1, SETTINGS_TEXT(ddf2), SETTINGS_TEXT(ddf3)),
                SettingsRow_Switch("factory_rally", 1, SETTINGS_TEXT(de87), SETTINGS_TEXT(de88)),
                SettingsRow_Switch("start_new_buildings", 1, SETTINGS_TEXT(d8a8), SETTINGS_TEXT(d8a9))}},
              {SETTINGS_TEXT(e2b8), 1,
               {SettingsRow_Switch("chained_paths", 1, SETTINGS_TEXT(df3a), SETTINGS_TEXT(df3b)),
                SettingsRow_Switch("constructor_series", 1, SETTINGS_TEXT(debb), SETTINGS_TEXT(debc)),
                SettingsRow_Choice("line_units_in_way", 0, SETTINGS_TEXT(e272), SETTINGS_TEXT(e273),
                                   SettingsNames_LineUnits, 2),
                SettingsRow_Switch("line_move_own_units", 1, SETTINGS_TEXT(e276), SETTINGS_TEXT(e277))}}}},
            {SETTINGS_TEXT(e2dc),
             {{SETTINGS_TEXT(e2f2), 0,
               {SettingsRow_Switch("fast_computer_turns", 1, SETTINGS_TEXT(ddfa), SETTINGS_TEXT(ddfb)),
                SettingsRow_Switch("fast_own_end_turn", 0, SETTINGS_TEXT(e29c), SETTINGS_TEXT(e29d), -1,
                                   "fast_computer_turns"),
                SettingsRow_Switch("watch_ai", 1, SETTINGS_TEXT(df35), SETTINGS_TEXT(df37), -1, "fast_computer_turns"),
                SettingsRow_Switch("slow_ai_in_view", 1, SETTINGS_TEXT(dee4), SETTINGS_TEXT(dee5), -1,
                                   "fast_computer_turns"),
                SettingsRow_Switch("slow_ai_in_scan", 0, SETTINGS_TEXT(df05), SETTINGS_TEXT(df06), -1,
                                   "fast_computer_turns"),
                SettingsRow_Switch("ai_turn_buttons", 1, SETTINGS_TEXT(df33), SETTINGS_TEXT(df34))}},
              {SETTINGS_TEXT(de1e), 0,
               {SettingsRow_Switch("move_units_button", 1, SETTINGS_TEXT(dddd), SETTINGS_TEXT(ddde)),
                SettingsRow_Switch("shift_waypoints", 1, SETTINGS_TEXT(df17), SETTINGS_TEXT(df18))}},
              {SETTINGS_TEXT(e2f3), 1,
               {SettingsRow_Choice("auto_move_time_scouts", 0, SETTINGS_TEXT(de21), SETTINGS_TEXT(de26),
                                   SettingsNames_MoveTime, 2),
                SettingsRow_Choice("auto_move_time_surveyors", 0, SETTINGS_TEXT(de22), SETTINGS_TEXT(de27),
                                   SettingsNames_MoveTime, 2),
                SettingsRow_Choice("auto_move_time_repair", 0, SETTINGS_TEXT(de23), SETTINGS_TEXT(de28),
                                   SettingsNames_MoveTime, 2),
                SettingsRow_Choice("auto_move_time_supply", 0, SETTINGS_TEXT(de24), SETTINGS_TEXT(de29),
                                   SettingsNames_MoveTime, 2),
                SettingsRow_Choice("auto_move_time_bulldozers", 0, SETTINGS_TEXT(de25), SETTINGS_TEXT(de2a),
                                   SettingsNames_MoveTime, 2),
                SettingsRow_Choice("queued_moves_time", 1, SETTINGS_TEXT(de2b), SETTINGS_TEXT(de2c),
                                   SettingsNames_MoveTime, 2)}}}},
            {SETTINGS_TEXT(e2dd),
             {{SETTINGS_TEXT(e2f4), 0,
               {SettingsRow_Switch("cycle_buttons", 1, SETTINGS_TEXT(dd8a), SETTINGS_TEXT(dd8b)),
                SettingsRow_Switch("end_turn_checklist", 1, SETTINGS_TEXT(de14), SETTINGS_TEXT(dda1)),
                SettingsRow_Switch("behavior_button", 1, SETTINGS_TEXT(df3d), SETTINGS_TEXT(df3e))}},
              {SETTINGS_TEXT(e2f5), 0,
               {SettingsRow_Switch("wheel_scrolls_lists", 1, SETTINGS_TEXT(de40), SETTINGS_TEXT(de41)),
                SettingsRow_Switch("map_middle_drag", 1, SETTINGS_TEXT(df86), SETTINGS_TEXT(df87)),
                SettingsRow_Switch("key_reference", 1, SETTINGS_TEXT(dec8), SETTINGS_TEXT(dec9))}},
              {SETTINGS_TEXT(e2f6), 1,
               {SettingsRow_Switch("random_map_button", 1, SETTINGS_TEXT(de7e), SETTINGS_TEXT(de7f)),
                SettingsRow_Switch("map_editor_button", 1, SETTINGS_TEXT(de80), SETTINGS_TEXT(de81)),
                SettingsRow_Switch("ai_loadout_button", 1, SETTINGS_TEXT(de82), SETTINGS_TEXT(de83)),
                SettingsRow_Switch("start_site_parity_button", 1, SETTINGS_TEXT(de9b), SETTINGS_TEXT(de9c))}}}},
            {SETTINGS_TEXT(de07),
             {{SETTINGS_TEXT(e2e0), 0,
               {SettingsRow_Key("key_fill", 'Q', SETTINGS_TEXT(d834), SETTINGS_TEXT(d835), "quick_fill_empty"),
                SettingsRow_Key("key_empty", 'E', SETTINGS_TEXT(d836), SETTINGS_TEXT(d837), "quick_fill_empty"),
                SettingsRow_Key("key_repeat_build", 'C', SETTINGS_TEXT(d83a), SETTINGS_TEXT(d83b),
                                "quick_repeat_build"),
                SettingsRow_Key("key_clone_build", 'K', SETTINGS_TEXT(df7e), SETTINGS_TEXT(df7f), "quick_clone_build"),
                SettingsRow_Key("key_ignore", 'I', SETTINGS_TEXT(e26a), SETTINGS_TEXT(e26b))}},
              {SETTINGS_TEXT(e2f7), 0,
               {SettingsRow_Scancode("hotkey_group_store", SDL_SCANCODE_LCTRL, SETTINGS_TEXT(de5a),
                                     SETTINGS_TEXT(de5c)),
                SettingsRow_Scancode("hotkey_group_select", SDL_SCANCODE_LALT, SETTINGS_TEXT(de5b),
                                     SETTINGS_TEXT(de5d))}},
              {SETTINGS_TEXT(e24f), 0,
               {SettingsRow_Switch("build_hotkeys_on", 1, SETTINGS_TEXT(e24f), SETTINGS_TEXT(e251)),
                SettingsRow_Switch("build_hotkeys_clear", 0, SETTINGS_TEXT(e252), SETTINGS_TEXT(e253), -1,
                                   "build_hotkeys_on")}},
              {SETTINGS_TEXT(e2f8), 1,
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
                SettingsRow_Scancode("hotkey_survey_toggle", SDL_SCANCODE_TAB, SETTINGS_TEXT(d760),
                                     SETTINGS_TEXT(d876)),
                SettingsRow_Scancode("hotkey_paths_toggle", SDL_SCANCODE_GRAVE, SETTINGS_TEXT(e2b2),
                                     SETTINGS_TEXT(e2b3)),
                SettingsRow_Scancode("hotkey_events_panel", SDL_SCANCODE_HOME, SETTINGS_TEXT(e304),
                                     SETTINGS_TEXT(e305), -1, "events_panel")}},
              {SETTINGS_TEXT(de7a), 1,
               {SettingsRow_Scancode("hotkey_watch_ai", SDL_SCANCODE_F11, SETTINGS_TEXT(df2f), SETTINGS_TEXT(df30)),
                SettingsRow_Scancode("hotkey_fast_ai", SDL_SCANCODE_INSERT, SETTINGS_TEXT(df31), SETTINGS_TEXT(df32)),
                SettingsRow_Scancode("hotkey_building_set", SDL_SCANCODE_F10, SETTINGS_TEXT(df15),
                                     SETTINGS_TEXT(df16)),
                SettingsRow_Scancode("hotkey_key_list", SDL_SCANCODE_F9, SETTINGS_TEXT(dec8), SETTINGS_TEXT(deca), -1,
                                     "key_reference"),
                SettingsRow_Scancode("hotkey_bug_report", SDL_SCANCODE_F12, SETTINGS_TEXT(de16),
                                     SETTINGS_TEXT(de17))}}}}};
    }

public:
    ControlsModel() : SettingsPagesModel(SETTINGS_TEXT(de06), MakePages()) { Load(); }
};

}  // namespace

std::unique_ptr<SettingsPagesModel> SettingsPages_MakeRules(bool in_game) {
    return std::make_unique<RulesModel>(in_game);
}

std::unique_ptr<SettingsPagesModel> SettingsPages_MakeDisplays() { return std::make_unique<DisplaysModel>(); }

std::unique_ptr<SettingsPagesModel> SettingsPages_MakeControls() { return std::make_unique<ControlsModel>(); }
