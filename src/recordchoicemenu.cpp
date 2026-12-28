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

#include "recordchoicemenu.hpp"

#include <array>
#include <cstdio>
#include <memory>

#include "autoplay.hpp"
#include "button.hpp"
#include "game_manager.hpp"
#include "gamerecord.hpp"
#include "menu.hpp"
#include "popupmenu.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "text.hpp"
#include "window_manager.hpp"

namespace {

/* Layout inside the HELPFRAM frame: the question, then a box with a title and an explanation for each choice. */
constexpr int32_t RecordChoiceMenu_Ulx{20};
constexpr int32_t RecordChoiceMenu_Width{265};
constexpr int32_t RecordChoiceMenu_QuestionUly{10};
constexpr int32_t RecordChoiceMenu_QuestionHeight{56};
constexpr int32_t RecordChoiceMenu_ChoicesUly{68};
constexpr int32_t RecordChoiceMenu_ChoiceHeight{40};
constexpr int32_t RecordChoiceMenu_TitleHeight{12};
constexpr int32_t RecordChoiceMenu_TextUlx{44};
constexpr int32_t RecordChoiceMenu_ChoiceCount{3};
constexpr int32_t RecordChoiceMenu_KeyChoice{1000};

class RecordChoiceMenu : public PopupMenu {
    std::array<std::string, RecordChoiceMenu_ChoiceCount> texts;
    std::array<std::unique_ptr<Button>, RecordChoiceMenu_ChoiceCount> rows;
    std::unique_ptr<Button> button_ok;
    std::unique_ptr<Button> button_cancel;
    /* the choice that loses nothing */
    int32_t choice{GAME_RECORD_CHOICE_COPY};

    void DrawBoxes();

public:
    RecordChoiceMenu(const std::string& question, int32_t turn);

    [[nodiscard]] bool Run(GameRecordChoice& result);
};

RecordChoiceMenu::RecordChoiceMenu(const std::string& question, int32_t turn)
    : PopupMenu("", GameManager_GetDialogWindowCenterMode(), true) {
    const char* const titles[RecordChoiceMenu_ChoiceCount] = {_(e2bf), _(e2c1), _(e2c3)};
    char text[300];

    snprintf(text, sizeof(text), _(e2c0), turn);

    texts = {text, _(e2c2), _(e2c4)};

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, question.c_str(), RecordChoiceMenu_Ulx, RecordChoiceMenu_QuestionUly,
                 RecordChoiceMenu_Width, RecordChoiceMenu_QuestionHeight, GNW_TEXT_OUTLINE | 0xFF, true);

    for (int32_t i = 0; i < RecordChoiceMenu_ChoiceCount; ++i) {
        const int32_t uly = RecordChoiceMenu_ChoicesUly + i * RecordChoiceMenu_ChoiceHeight;
        const int32_t width = RecordChoiceMenu_Ulx + RecordChoiceMenu_Width - RecordChoiceMenu_TextUlx;

        Text_TextBox(window.buffer, window.width, titles[i], RecordChoiceMenu_TextUlx, uly, width,
                     RecordChoiceMenu_TitleHeight, GNW_TEXT_OUTLINE | COLOR_YELLOW, false);
        Text_TextBox(window.buffer, window.width, texts[i].c_str(), RecordChoiceMenu_TextUlx,
                     uly + RecordChoiceMenu_TitleHeight, width,
                     RecordChoiceMenu_ChoiceHeight - RecordChoiceMenu_TitleHeight - 2, GNW_TEXT_OUTLINE | 0xFF, false);

        rows[i] = std::make_unique<Button>(RecordChoiceMenu_Ulx, uly, RecordChoiceMenu_Width,
                                           RecordChoiceMenu_ChoiceHeight - 2);
        rows[i]->SetRValue(RecordChoiceMenu_KeyChoice + i);
        rows[i]->SetSfx(KCARG0);
        rows[i]->RegisterButton(window.id);
    }

    button_cancel.reset(CreateButton(XFRCAN_U, XFRCAN_D, 85, _(2879), GNW_KB_KEY_ESCAPE, NCANC0));
    button_ok.reset(CreateButton(HELPOK_U, HELPOK_D, 155, _(755f), GNW_KB_KEY_RETURN, NDONE0));

    DrawBoxes();
}

void RecordChoiceMenu::DrawBoxes() {
    for (int32_t i = 0; i < RecordChoiceMenu_ChoiceCount; ++i) {
        WindowManager_LoadSimpleImage(i == choice ? CHECKED : UNCHKED, RecordChoiceMenu_Ulx,
                                      RecordChoiceMenu_ChoicesUly + i * RecordChoiceMenu_ChoiceHeight, true, &window);
    }

    Draw();
}

bool RecordChoiceMenu::Run(GameRecordChoice& result) {
    for (;;) {
        const int32_t key = get_input();

        if (key == GNW_KB_KEY_RETURN) {
            result = static_cast<GameRecordChoice>(choice);

            return true;
        }

        if (key == GNW_KB_KEY_ESCAPE) {
            return false;
        }

        if (key == GNW_INPUT_PRESS + GNW_KB_KEY_RETURN) {
            button_ok->PlaySound();

        } else if (key == GNW_INPUT_PRESS + GNW_KB_KEY_ESCAPE) {
            button_cancel->PlaySound();
        }

        for (int32_t i = 0; i < RecordChoiceMenu_ChoiceCount; ++i) {
            if (key == RecordChoiceMenu_KeyChoice + i || key == '1' + i) {
                choice = i;
                DrawBoxes();
            }
        }

        GameManager_ProcessState(true);
    }
}

[[nodiscard]] bool RecordChoiceMenu_Ask(const std::filesystem::path& save, const std::filesystem::path& record,
                                        const GameRecordCut& cut, int32_t turn, const std::string& question) {
    GameRecordChoice choice{GAME_RECORD_CHOICE_COPY};

    if (!RecordChoiceMenu(question, turn).Run(choice)) {
        return false;
    }

    GameRecord_SetChoice(save, record, cut, choice);

    return true;
}

}  // namespace

bool RecordChoiceMenu_AskForSave(const SaveFileInfo& save) {
    std::filesystem::path record;
    GameRecordCut cut;
    char text[400];

    GameRecord_ClearChoice();

    /* the players of a network game load it together */
    if (Remote_IsNetworkGame || save.save_file_category == MISSION_CATEGORY_MULTI || Autoplay_IsOn() ||
        !GameRecord_FindRecord(SaveLoad_GetGameRecordState(save.file_path), save.turn, record, cut) ||
        cut.last_lost_turn < 0) {
        return true;
    }

    snprintf(text, sizeof(text), _(e2bd), save.turn, cut.last_lost_turn);

    return RecordChoiceMenu_Ask(save.file_path, record, cut, save.turn, text);
}

bool RecordChoiceMenu_AskForRestart(const std::filesystem::path& save, const std::filesystem::path& record,
                                    int32_t turn, const std::string& note) {
    GameRecordCut cut;
    char text[400];

    GameRecord_ClearChoice();

    if (!GameRecordFolder_FindCut(record, turn, 0, cut) || cut.last_lost_turn < 0) {
        snprintf(text, sizeof(text), _(df9f), turn);

        return OKCancelMenu_Menu((text + note).c_str());
    }

    snprintf(text, sizeof(text), _(e2be), turn, cut.last_lost_turn);

    return RecordChoiceMenu_Ask(save, record, cut, turn, text + note);
}
