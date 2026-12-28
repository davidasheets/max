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

#ifndef SETTINGSPAGES_HPP
#define SETTINGSPAGES_HPP

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "colorpalette.hpp"
#include "rect.h"
#include "settingslayout.hpp"

/* What the settings dialogs of this port edit (Rules, Displays and Controls of More Preferences): tabs with groups of
 * rows, a row for each setting. The dialog that shows them is in aisettingsmenu.cpp, the AI dialogs use it too.
 */

/* rows of the open tab that belong together */
struct SettingsGroup {
    /* the heading, may be empty */
    std::string name;
    int32_t column;
    int32_t row_count;
};

/* What one of the dialogs edits: a list of rows, each a switch, a number, a choice or a key, and the description of
 * the row in use. A dialog with tabs has the rows of the open one.
 */
class SettingsDialogModel {
public:
    virtual ~SettingsDialogModel() = default;

    [[nodiscard]] virtual const char* GetTitle() const = 0;

    /* the tabs, 0 for a dialog without them */
    [[nodiscard]] virtual int32_t GetTabCount() const { return 0; }
    [[nodiscard]] virtual int32_t GetTab() const { return 0; }
    virtual void SetTab(int32_t tab) {}
    [[nodiscard]] virtual std::string GetTabName(int32_t tab) const { return {}; }
    /* for all tabs when the names do not fit, see SettingsDialog_HasTabNames() */
    [[nodiscard]] virtual std::string GetShortTabName(int32_t tab) const { return GetTabName(tab); }
    /* the color of a small square before the name, -1 for none */
    [[nodiscard]] virtual int32_t GetTabColor(int32_t tab) const { return -1; }
    /* shown while the mouse is over no row and none was used, nullptr for the description of the first row */
    [[nodiscard]] virtual const char* GetTabDescription() const { return nullptr; }
    /* the groups of \p tab, their rows are the rows of the tab in order */
    [[nodiscard]] virtual std::vector<SettingsGroup> GetGroups(int32_t tab) const {
        return {{std::string(), 0, GetRowCount()}};
    }
    [[nodiscard]] virtual int32_t GetColumnCount() const { return 1; }
    /* the lines the longest description needs */
    [[nodiscard]] virtual int32_t GetHelpLines() const { return 4; }

    [[nodiscard]] virtual int32_t GetRowCount() const = 0;
    [[nodiscard]] virtual const char* GetLabel(int32_t row) const = 0;
    [[nodiscard]] virtual std::string GetText(int32_t row) const = 0;
    /* the texts that the field of the row has to have room for */
    [[nodiscard]] virtual std::vector<std::string> GetTexts(int32_t row) const { return {GetText(row)}; }
    [[nodiscard]] virtual const char* GetDescription(int32_t row) const = 0;
    [[nodiscard]] virtual int32_t GetValue(int32_t row) const = 0;
    /* clamps to the range of the row */
    virtual void SetValue(int32_t row, int32_t value) = 0;
    /* a switch has a check box and no field */
    [[nodiscard]] virtual bool IsSwitch(int32_t row) const { return false; }
    /* choices cycle through their values and cannot be typed in */
    [[nodiscard]] virtual bool IsChoice(int32_t row) const = 0;
    /* inactive rows are shown dimmed */
    [[nodiscard]] virtual bool IsActive(int32_t row) const { return true; }
    /* locked rows are shown dimmed and cannot be changed, GetDescription tells why */
    [[nodiscard]] virtual bool IsLocked(int32_t row) const { return false; }
    /* how many rows of the tab, one above the other, this one depends on: it stands further to the right */
    [[nodiscard]] virtual int32_t GetIndent(int32_t row) const { return 0; }
    /* key rows show a key and capture the next key press when clicked, they have no arrows */
    [[nodiscard]] virtual bool IsKey(int32_t row) const { return false; }
    /* the key of the row is an SDL scancode, any key can be pressed, instead of an upper-case letter or digit */
    [[nodiscard]] virtual bool UsesScancodes(int32_t row) const { return false; }
    /* the text that says why \p key (an upper-case letter or digit, or a scancode) cannot be the key of the row, empty
     * if it can
     */
    [[nodiscard]] virtual std::string CheckKey(int32_t row, int32_t key) const { return {}; }
    /* the color of a small square before the label, -1 for none */
    [[nodiscard]] virtual int32_t GetSwatchColor(int32_t row) const { return -1; }
    /* the palette index of the color button of the row, -1 for a row without one; a click on the button opens the grid
     * of colors, a click on one of them calls SetRowColor
     */
    [[nodiscard]] virtual int32_t GetRowColor(int32_t row) const { return -1; }
    virtual void SetRowColor(int32_t row, int32_t color) {}
    /* a row of the open tab has a color button */
    [[nodiscard]] bool HasColors() const;
    /* the color button of the row is shown dimmed and does nothing, as another row of the dialog overrides the color;
     * the text that says so is shown while the mouse is over the button
     */
    [[nodiscard]] virtual bool IsColorLocked(int32_t row) const { return false; }
    [[nodiscard]] virtual const char* GetColorDescription(int32_t row) const;
    /* the caption of the button that puts the rows of the open tab back */
    [[nodiscard]] virtual const char* GetRestoreCaption() const;
    /* the button that puts the rows back is dimmed and does nothing when there is nothing it may change */
    [[nodiscard]] virtual bool IsRestoreAvailable() const { return true; }
    /* the caption of a small button between the label and the field of every row, nullptr for none */
    [[nodiscard]] virtual const char* GetRowActionCaption() const { return nullptr; }
    /* what the button of the row does; the dialog draws itself again afterwards */
    virtual void RunRowAction(int32_t row) {}
    virtual void Step(int32_t row, int32_t direction) = 0;
    /* the values of the rows of the open tab, not the colors */
    virtual void RestoreDefaults(bool in_game) = 0;
    /* the colors of the color buttons of the open tab, a tab with color buttons has a button for it */
    virtual void RestoreDefaultColors() {}
};

/* the check box of a switch and an arrow of a field, and the gap between the parts of a row */
constexpr int32_t SETTINGSDIALOG_BOX_WIDTH{18};
constexpr int32_t SETTINGSDIALOG_GAP{3};
/* the room of a number that is typed in, and what a text gets besides its width */
constexpr int32_t SETTINGSDIALOG_NUMBER_WIDTH{50};
constexpr int32_t SETTINGSDIALOG_TEXT_MARGIN{8};
/* the small square in the color of a team, and the color button at the end of a row */
constexpr int32_t SETTINGSDIALOG_SWATCH_WIDTH{14};
constexpr int32_t SETTINGSDIALOG_COLOR_WIDTH{20};
constexpr int32_t SETTINGSDIALOG_LINE_HEIGHT{10};

/* where the parts of a row are */
struct SettingsRowParts {
    Rect bounds;
    /* the check box, empty for a row with a field */
    Rect box;
    Rect label;
    /* the field without its arrows, empty for a switch */
    Rect field;
    Rect action;
    Rect color;
    bool has_arrows;
};

/* the layout of the dialog of \p model with its open tab */
[[nodiscard]] SettingsLayout SettingsDialog_MakeLayout(const SettingsDialogModel& model);

/* whether the names of all tabs have room, beside the square of the tabs with a color */
[[nodiscard]] bool SettingsDialog_HasTabNames(const SettingsDialogModel& model, const SettingsLayout& layout);

/* The parts of the rows of the open tab, with the widths of the texts in the current font. \p action_width is the width
 * of the button that every row has, 0 without one.
 */
[[nodiscard]] std::vector<SettingsRowParts> SettingsDialog_PlaceRows(const SettingsDialogModel& model,
                                                                     const SettingsLayout& layout,
                                                                     int32_t action_width);

/* One row of a SettingsPagesModel: a setting, what it is and how it is shown. */
enum SettingsRowKind : int32_t {
    /* 0 or 1, a check box */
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

struct SettingsRowGroup {
    /* the language key of the heading */
    uint32_t name;
    int32_t column;
    std::vector<SettingsRow> rows;
};

struct SettingsPage {
    /* the language key of the name of the tab */
    uint32_t name;
    std::vector<SettingsRowGroup> groups;
};

/* The dialogs that edit the settings of this port, one table of tabs with groups of rows each. A row is a switch, a
 * choice with names, a number or a key, and may have a color button. The values are kept in the model and written when
 * the dialog is accepted. Two rows with the same overlay share its color, they stand on the same tab, so that no tab
 * changes another one.
 */
class SettingsPagesModel : public SettingsDialogModel {
    const uint32_t title;
    bool has_scancodes{false};
    int32_t tab{0};
    /* the values of all rows of all tabs in order, the first value of each tab */
    std::vector<int32_t> values;
    std::vector<size_t> tab_first;
    std::array<int32_t, OVERLAY_COLOR_COUNT> colors{};

    [[nodiscard]] size_t GetValueIndex(int32_t row) const { return tab_first[tab] + static_cast<size_t>(row); }
    /* the value of the setting of a row of the dialog, nullptr if the dialog has none */
    [[nodiscard]] const int32_t* FindValue(const char* setting) const;
    /* the row of the open tab with the setting, -1 if there is none */
    [[nodiscard]] int32_t FindRow(const char* setting) const;

protected:
    const std::vector<SettingsPage> pages;
    /* the rows of all tabs in order */
    std::vector<SettingsRow> rows;

    /* Reads the values of all rows and the colors, the constructor of a model that has its own rows calls it. */
    void Load();

    /* what the dialog starts with, from the settings or from the game being played */
    [[nodiscard]] virtual int32_t LoadValue(const SettingsRow& row) const;

    /* rows that cannot be changed, they keep their value when the defaults are restored */
    [[nodiscard]] virtual bool IsRowLocked(const SettingsRow& row) const { return false; }

    [[nodiscard]] int32_t GetSetting(const char* setting) const;
    [[nodiscard]] const SettingsRow& GetRowData(int32_t row) const { return rows[GetValueIndex(row)]; }

    /* the values and colors of the dialog to the settings, for the models that write them to the game as well */
    void WriteSettings(bool skip_group_rows) const;

public:
    SettingsPagesModel(uint32_t title, std::vector<SettingsPage> pages);

    [[nodiscard]] const std::vector<SettingsPage>& GetPages() const { return pages; }

    /* writes the values to the settings, the game reads them whenever it uses them */
    virtual void Apply() { WriteSettings(false); }

    [[nodiscard]] const char* GetTitle() const override;
    [[nodiscard]] int32_t GetTabCount() const override { return static_cast<int32_t>(pages.size()); }
    [[nodiscard]] int32_t GetTab() const override { return tab; }
    void SetTab(int32_t tab) override;
    [[nodiscard]] std::string GetTabName(int32_t tab) const override;
    [[nodiscard]] std::vector<SettingsGroup> GetGroups(int32_t tab) const override;
    [[nodiscard]] int32_t GetColumnCount() const override { return 2; }
    [[nodiscard]] int32_t GetHelpLines() const override { return 7; }
    [[nodiscard]] int32_t GetRowCount() const override;
    [[nodiscard]] const char* GetLabel(int32_t row) const override;
    [[nodiscard]] std::string GetText(int32_t row) const override;
    [[nodiscard]] std::vector<std::string> GetTexts(int32_t row) const override;
    [[nodiscard]] const char* GetDescription(int32_t row) const override;
    [[nodiscard]] int32_t GetValue(int32_t row) const override { return values[GetValueIndex(row)]; }
    void SetValue(int32_t row, int32_t value) override;
    [[nodiscard]] bool IsSwitch(int32_t row) const override { return GetRowData(row).kind == SETTINGS_ROW_SWITCH; }
    [[nodiscard]] bool IsChoice(int32_t row) const override {
        return GetRowData(row).kind == SETTINGS_ROW_SWITCH || GetRowData(row).kind == SETTINGS_ROW_CHOICE;
    }
    [[nodiscard]] bool IsKey(int32_t row) const override {
        return GetRowData(row).kind == SETTINGS_ROW_KEY || GetRowData(row).kind == SETTINGS_ROW_SCANCODE;
    }
    [[nodiscard]] bool UsesScancodes(int32_t row) const override {
        return GetRowData(row).kind == SETTINGS_ROW_SCANCODE;
    }
    [[nodiscard]] bool IsLocked(int32_t row) const override { return IsRowLocked(GetRowData(row)); }
    [[nodiscard]] bool IsActive(int32_t row) const override;
    [[nodiscard]] int32_t GetIndent(int32_t row) const override;
    [[nodiscard]] std::string CheckKey(int32_t row, int32_t key) const override;
    [[nodiscard]] int32_t GetRowColor(int32_t row) const override;
    void SetRowColor(int32_t row, int32_t color) override;
    [[nodiscard]] bool IsColorLocked(int32_t row) const override;
    [[nodiscard]] const char* GetColorDescription(int32_t row) const override;
    [[nodiscard]] bool IsRestoreAvailable() const override;
    void Step(int32_t row, int32_t direction) override;
    void RestoreDefaults(bool in_game) override;
    void RestoreDefaultColors() override;
};

/* The rules of the game: outside a game the settings that new games start with, during a game (\p in_game) the game
 * being played, where the rules are locked if the game cannot have them.
 */
[[nodiscard]] std::unique_ptr<SettingsPagesModel> SettingsPages_MakeRules(bool in_game);
/* everything that only changes what is drawn or written on the screen */
[[nodiscard]] std::unique_ptr<SettingsPagesModel> SettingsPages_MakeDisplays();
/* the quick actions, the buttons and the keys: a faster way to do something the game allows */
[[nodiscard]] std::unique_ptr<SettingsPagesModel> SettingsPages_MakeControls();

#endif /* SETTINGSPAGES_HPP */
