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
#include <cmath>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "aieconomy.hpp"
#include "aisettingsmenu.hpp"
#include "eventspanel.hpp"
#include "gametest.hpp"
#include "language.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "text.h"
#include "textwrap.hpp"
#include "turnevents.hpp"

namespace {

/* the widths of the glyphs of the font of the dialogs, 10 pixels high: the game scales the font the same way */
std::map<uint32_t, int32_t> GlyphWidths;

int32_t GetGlyphWidth(const uint32_t glyph) {
    const auto it = GlyphWidths.find(glyph);

    return it != GlyphWidths.end() ? it->second : GlyphWidths['?'];
}

int32_t GetWidth(const char* str) {
    int32_t result{0};

    while (const uint32_t glyph = SDL_StepUTF8(&str, nullptr)) {
        result += GetGlyphWidth(glyph);
    }

    return result;
}

void LoadFont() {
    std::ifstream file(std::filesystem::path(MAX_TESTS_SOURCE_DIR) / "src/assets/fonts/FONT5.sfd");
    std::string line;
    int32_t glyph{-1};

    while (std::getline(file, line)) {
        if (line.starts_with("Encoding: ") && std::isdigit(static_cast<unsigned char>(line[10]))) {
            glyph = std::stoi(line.substr(line.find(' ', 10)));

        } else if (line.starts_with("Width: ") && glyph >= 0) {
            GlyphWidths[glyph] = static_cast<int32_t>(std::lround(std::stoi(line.substr(7)) / 409.6));
        }
    }
}

class SettingsPagesTest : public GameTest {
protected:
    text_width_func old_width{Text_GetWidth};
    std::string old_locale{ResourceManager_GetSystemLocale()};

    void SetUp() override {
        GameTest::SetUp();
        LoadGameData();
        LoadFont();
        ASSERT_GT(GlyphWidths.size(), 200u);
        Text_GetWidth = GetWidth;
    }

    void TearDown() override {
        Text_GetWidth = old_width;
        SetLocale(old_locale);
        GameTest::TearDown();
    }

    static void SetLocale(const std::string& locale) {
        ResourceManager_SetSystemLocale(locale);
        LoadGameData();
    }

    static std::vector<std::unique_ptr<SettingsPagesModel>> MakeDialogs() {
        std::vector<std::unique_ptr<SettingsPagesModel>> result;

        result.push_back(SettingsPages_MakeRules(false));
        result.push_back(SettingsPages_MakeDisplays());
        result.push_back(SettingsPages_MakeControls());

        return result;
    }

    /* the row of the open tab with the setting */
    static int32_t FindRow(const SettingsPagesModel& model, const std::string& setting) {
        int32_t row{0};

        for (const auto& group : model.GetPages()[model.GetTab()].groups) {
            for (const auto& data : group.rows) {
                if (data.setting == setting) {
                    return row;
                }

                ++row;
            }
        }

        ADD_FAILURE() << setting << " is not on the tab";

        return 0;
    }

    /* the text is not wider than the room for it */
    static void CheckText(const std::string& text, int32_t room, const std::string& what) {
        EXPECT_LE(GetWidth(text.c_str()), room) << what << ": " << text;
    }

    /* the frame is not higher than the smallest screen and every text of every tab has the room it needs */
    static void CheckDialog(SettingsDialogModel& model, const std::string& language) {
        for (int32_t tab = 0; tab < std::max(1, model.GetTabCount()); ++tab) {
            model.SetTab(tab);

            const SettingsLayout layout = SettingsDialog_MakeLayout(model);
            const std::vector<SettingsRowParts> parts = SettingsDialog_PlaceRows(model, layout, 0);
            const std::vector<SettingsGroup> groups = model.GetGroups(tab);
            const std::string what = language + ", " + model.GetTitle() + ", " + model.GetTabName(tab);
            const int32_t help_width = layout.help.lrx - layout.help.ulx - 2 * SETTINGSDIALOG_TEXT_MARGIN;

            EXPECT_LE(layout.height, SETTINGSLAYOUT_MAX_HEIGHT) << what;

            /* the tabs of the teams may have only their colors and numbers */
            if (model.GetTabCount() > 0) {
                const int32_t color_width =
                    model.GetTabColor(tab) >= 0 ? SETTINGSDIALOG_TEXT_MARGIN + SETTINGSDIALOG_SWATCH_WIDTH : 0;

                EXPECT_TRUE(model.GetTabCount() > 5 || SettingsDialog_HasTabNames(model, layout)) << what;
                CheckText(model.GetShortTabName(tab),
                          layout.tabs[tab].lrx - layout.tabs[tab].ulx - 4 - color_width, what);
            }

            for (size_t group = 0; group < groups.size(); ++group) {
                if (!groups[group].name.empty()) {
                    CheckText(groups[group].name,
                              layout.headings[group].lrx - layout.headings[group].ulx - SETTINGSDIALOG_TEXT_MARGIN,
                              what);
                }
            }

            ASSERT_EQ(static_cast<int32_t>(parts.size()), model.GetRowCount());

            for (int32_t row = 0; row < model.GetRowCount(); ++row) {
                const std::string row_what = what + ", " + model.GetLabel(row);

                CheckText(model.GetLabel(row), parts[row].label.lrx - parts[row].label.ulx, what);

                if (!model.IsSwitch(row)) {
                    for (const auto& text : model.GetTexts(row)) {
                        CheckText(text, parts[row].field.lrx - parts[row].field.ulx - 2, row_what);
                    }
                }

                EXPECT_LE(
                    TextWrap_SplitText(model.GetDescription(row), language, 100, help_width, GetGlyphWidth).size(),
                    static_cast<size_t>(model.GetHelpLines()))
                    << row_what;
            }
        }
    }
};

TEST_F(SettingsPagesTest, EverySettingIsOnOnePageOnly) {
    std::set<std::string> settings;

    for (const auto& model : MakeDialogs()) {
        for (const auto& page : model->GetPages()) {
            for (const auto& group : page.groups) {
                EXPECT_FALSE(group.rows.empty());

                for (const auto& row : group.rows) {
                    EXPECT_TRUE(settings.insert(row.setting).second) << row.setting << " is there twice";
                    EXPECT_NE(ResourceManager_GetSettings()->GetNumericValue(row.setting, -987654), -987654)
                        << row.setting << " is not a setting";
                }
            }
        }
    }

    EXPECT_EQ(settings.size(), 174u);
}

/* Reset color changes the open tab only: no other tab may show the same color */
TEST_F(SettingsPagesTest, NoColorIsOnTwoTabs) {
    std::map<int32_t, std::string> tabs;

    for (const auto& model : MakeDialogs()) {
        for (int32_t tab = 0; tab < model->GetTabCount(); ++tab) {
            const std::string name = std::string(model->GetTitle()) + ", " + model->GetTabName(tab);

            for (const auto& group : model->GetPages()[tab].groups) {
                for (const auto& row : group.rows) {
                    if (row.color >= 0) {
                        EXPECT_EQ(tabs.emplace(row.color, name).first->second, name) << row.setting;
                    }
                }
            }
        }
    }
}

TEST_F(SettingsPagesTest, DefaultsChangeTheOpenTabOnly) {
    /* no color button has it by default */
    constexpr int32_t unused_color{100};

    for (const auto& model : MakeDialogs()) {
        std::vector<std::vector<int32_t>> defaults(model->GetTabCount());

        for (int32_t tab = 0; tab < model->GetTabCount(); ++tab) {
            model->SetTab(tab);

            for (int32_t row = 0; row < model->GetRowCount(); ++row) {
                defaults[tab].push_back(model->GetValue(row));

                if (!model->IsKey(row)) {
                    model->Step(row, 1);
                    EXPECT_NE(model->GetValue(row), defaults[tab][row]) << model->GetLabel(row);
                }

                if (model->GetRowColor(row) >= 0) {
                    model->SetRowColor(row, unused_color);
                }
            }
        }

        /* the first tab is put back, the others keep their values and colors */
        model->SetTab(0);
        model->RestoreDefaults(false);
        model->RestoreDefaultColors();

        for (int32_t tab = 0; tab < model->GetTabCount(); ++tab) {
            model->SetTab(tab);

            for (int32_t row = 0; row < model->GetRowCount(); ++row) {
                if (!model->IsKey(row)) {
                    EXPECT_EQ(model->GetValue(row) == defaults[tab][row], tab == 0) << model->GetLabel(row);
                }

                if (model->GetRowColor(row) >= 0) {
                    EXPECT_EQ(model->GetRowColor(row) == unused_color, tab != 0) << model->GetLabel(row);
                }
            }
        }
    }
}

/* the dialog calls Apply when it is accepted: until then nothing changes, then the changes of all tabs are kept */
TEST_F(SettingsPagesTest, ChangesAreKeptWhenTheyAreApplied) {
    const auto settings = ResourceManager_GetSettings();
    const auto model = SettingsPages_MakeDisplays();
    std::vector<std::pair<std::string, int32_t>> old_values;

    for (int32_t tab = 0; tab < model->GetTabCount(); ++tab) {
        const std::string setting = model->GetPages()[tab].groups[0].rows[0].setting;

        old_values.emplace_back(setting, settings->GetNumericValue(setting));

        model->SetTab(tab);
        model->Step(0, 1);
    }

    for (const auto& [setting, value] : old_values) {
        EXPECT_EQ(settings->GetNumericValue(setting), value) << setting;
    }

    model->Apply();

    for (const auto& [setting, value] : old_values) {
        EXPECT_NE(settings->GetNumericValue(setting), value) << setting;
    }
}

/* Original game keeps the switches that are no rules: crash and bug reports, saves and the replay */
TEST_F(SettingsPagesTest, OriginalGameLocksTheRulesOnly) {
    Set("original_game", 1);

    const auto model = SettingsPages_MakeRules(false);
    const std::set<std::string> free{"crash_report_prompt", "bug_report_marking", "autosave_backups", "game_record"};

    for (int32_t tab = 0; tab < model->GetTabCount(); ++tab) {
        model->SetTab(tab);

        int32_t row{0};

        for (const auto& group : model->GetPages()[tab].groups) {
            for (const auto& data : group.rows) {
                if (free.contains(data.setting)) {
                    EXPECT_FALSE(model->IsLocked(row)) << data.setting;
                }

                ++row;
            }
        }
    }

    model->SetTab(0);
    EXPECT_TRUE(model->IsLocked(FindRow(*model, "eliminate_units")));
    EXPECT_FALSE(model->IsRestoreAvailable());

    model->SetTab(model->GetTabCount() - 1);
    EXPECT_TRUE(model->IsRestoreAvailable());
}

TEST_F(SettingsPagesTest, EverythingFitsInSixLanguages) {
    for (const std::string language : {"en-US", "fr-FR", "de-DE", "it-IT", "es-ES", "ru-RU"}) {
        SetLocale(language);

        for (const auto& model : MakeDialogs()) {
            CheckDialog(*model, language);
        }

        CheckDialog(*AiEconomyMenu_MakeModel(), language);
        CheckDialog(*AiResearchMenu_MakeModel(), language);

        for (const char* caption : {_(d717), _(de2e), _(2879), _(da62), _(d781)}) {
            CheckText(caption, SETTINGSLAYOUT_BUTTON_WIDTH - 8, language);
        }

        /* the check boxes of the events panel, with three digits */
        for (int32_t kind = 0; kind < TURN_EVENT_KIND_COUNT; ++kind) {
            CheckText(std::string(EventsPanel_GetKindName(kind)) + "999", EVENTS_PANEL_KIND_ROOM, language);
        }
    }
}

/* every value of the economy is on the dialog once */
TEST_F(SettingsPagesTest, EveryEconomyValueIsInOneGroup) {
    std::set<int32_t> values;

    for (const auto& group : AiEconomy_GetGroups()) {
        for (const int32_t value : group.values) {
            EXPECT_TRUE(values.insert(value).second) << value;
        }
    }

    EXPECT_EQ(static_cast<int32_t>(values.size()), AI_ECONOMY_COUNT);
}

}  // namespace
