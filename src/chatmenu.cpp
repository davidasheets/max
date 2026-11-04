/* Copyright (c) 2022 M.A.X. Port Team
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

#include "chatmenu.hpp"

#include "button.hpp"
#include "cursor.hpp"
#include "game_manager.hpp"
#include "helpmenu.hpp"
#include "image.hpp"
#include "menu.hpp"
#include "message_manager.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "text.hpp"
#include "textedit.hpp"
#include "units_manager.hpp"
#include "window.hpp"
#include "window_manager.hpp"

/* The 4 places of the team buttons and the names next to them. Each page shows 4 teams: 1 to 4, or 5 to 8 when one of
 * the teams 5 to 8 plays with a person on another computer.
 */
static constexpr int32_t ChatMenu_SlotCount{4};
static constexpr int32_t ChatMenu_ButtonUlx[ChatMenu_SlotCount]{25, 222, 25, 222};
static constexpr int32_t ChatMenu_ButtonUly[ChatMenu_SlotCount]{14, 14, 49, 49};
static constexpr int32_t ChatMenu_NameUlx[ChatMenu_SlotCount]{66, 262, 66, 262};
static constexpr int32_t ChatMenu_NameUly[ChatMenu_SlotCount]{22, 22, 57, 57};
static constexpr int32_t ChatMenu_NameWidth{130};
static constexpr int32_t ChatMenu_NameHeight{10};

/* key values of the team buttons (plus the team) and of the page button */
static constexpr int32_t ChatMenu_TeamKey{1001};
static constexpr int32_t ChatMenu_PageKey{1020};

/* the button images of the teams 1 to 4, the teams 5 to 8 use the gray ones with the name in their color */
static constexpr ResourceID ChatMenu_ButtonUp[ChatMenu_SlotCount]{CHTRED_U, CHTGRN_U, CHTBLU_U, CHTGRY_U};
static constexpr ResourceID ChatMenu_ButtonDown[ChatMenu_SlotCount]{CHTRED_D, CHTGRN_D, CHTBLU_D, CHTGRY_D};

class ChatMenu : public Window {
    WindowInfo window;
    Button* button_cancel;
    Button* button_send;
    Button* button_help;
    Button* button_page{nullptr};
    Button* button_team[ChatMenu_SlotCount]{};
    /* the window image under the names, the names of the other page are drawn there */
    Image* name_backgrounds[ChatMenu_SlotCount]{};
    TextEdit* text_edit;
    uint16_t team;
    int32_t team_offset{0};
    bool event_click_done_cancel;
    bool event_release;
    char text[60];

    bool ProcessKey(int32_t key);
    void DrawMessage();
    void InitTeamButtons();
    void StoreTargets();
    [[nodiscard]] static bool HasSecondPage();

public:
    ChatMenu(uint16_t team);
    ~ChatMenu();

    void Run();
};

ChatMenu::ChatMenu(uint16_t team) : Window(CHATWNDO, WINDOW_MAIN_MAP) {
    Cursor_SetCursor(CURSOR_HAND);
    Text_SetFont(GNW_TEXT_FONT_5);

    this->team = team;
    event_release = false;

    Add();
    FillWindowInfo(&window);

    for (int32_t slot = 0; slot < ChatMenu_SlotCount; ++slot) {
        name_backgrounds[slot] = new (std::nothrow)
            Image(ChatMenu_NameUlx[slot], ChatMenu_NameUly[slot], ChatMenu_NameWidth, ChatMenu_NameHeight);
        name_backgrounds[slot]->Copy(&window);
    }

    button_cancel = new (std::nothrow) Button(CHTCAN_U, CHTCAN_D, 139, 125);
    button_send = new (std::nothrow) Button(CHTSND_U, CHTSND_D, 229, 125);
    button_help = new (std::nothrow) Button(CHTHLP_U, CHTHLP_D, 202, 125);

    button_send->SetCaption(_(f6f4));
    button_send->SetRValue(GNW_KB_KEY_RETURN);
    button_send->SetPValue(GNW_KB_KEY_RETURN + GNW_INPUT_PRESS);
    button_send->SetSfx(NDONE0);
    button_send->RegisterButton(window.id);

    button_cancel->SetCaption(_(0de3));
    button_cancel->SetRValue(GNW_KB_KEY_ESCAPE);
    button_cancel->SetPValue(GNW_KB_KEY_ESCAPE + GNW_INPUT_PRESS);
    button_cancel->SetSfx(NCANC0);
    button_cancel->RegisterButton(window.id);

    button_help->SetRValue(1000);
    button_help->SetPValue(1000 + GNW_INPUT_PRESS);
    button_help->SetSfx(NHELP0);
    button_help->RegisterButton(window.id);

    /* the page button, like the cancel button left of it */
    if (HasSecondPage()) {
        button_page = new (std::nothrow) Button(CHTCAN_U, CHTCAN_D, 25, 125);

        button_page->SetRValue(ChatMenu_PageKey);
        button_page->SetPValue(ChatMenu_PageKey + GNW_INPUT_PRESS);
        button_page->SetSfx(KCARG0);
    }

    InitTeamButtons();

    text[0] = '\0';
    text_edit = new (std::nothrow) TextEdit(&window, text, sizeof(text), 25, 87, 380, 25, 0xA2, GNW_TEXT_FONT_5);
    text_edit->SetMode(0);
    text_edit->LoadBgImage();
    text_edit->SetEditedText(text);
    text_edit->DrawFullText();
    text_edit->EnterTextEditField();

    DrawMessage();
}

ChatMenu::~ChatMenu() {
    delete button_cancel;
    delete button_send;
    delete button_help;
    delete button_page;

    for (auto button : button_team) {
        delete button;
    }

    for (auto image : name_backgrounds) {
        delete image;
    }

    delete text_edit;

    GameManager_ProcessTick(true);
}

bool ChatMenu::HasSecondPage() {
    for (int32_t i = ChatMenu_SlotCount; i < PLAYER_TEAM_MAX - 1; ++i) {
        if (UnitsManager_TeamInfo[i].team_type == TEAM_TYPE_REMOTE) {
            return true;
        }
    }

    return false;
}

/* the toggles of the page shown are kept for the teams while the other page is shown */
void ChatMenu::StoreTargets() {
    for (int32_t slot = 0; slot < ChatMenu_SlotCount; ++slot) {
        const int32_t team_index = team_offset + slot;

        if (button_team[slot] && UnitsManager_TeamInfo[team_index].team_type == TEAM_TYPE_REMOTE) {
            GameManager_MultiChatTargets[team_index] = win_button_down(button_team[slot]->GetId());
        }
    }
}

void ChatMenu::InitTeamButtons() {
    for (int32_t slot = 0; slot < ChatMenu_SlotCount; ++slot) {
        const int32_t team_index = team_offset + slot;
        const bool is_remote_team = UnitsManager_TeamInfo[team_index].team_type == TEAM_TYPE_REMOTE;
        const int32_t image = team_offset ? ChatMenu_SlotCount - 1 : slot;

        delete button_team[slot];

        button_team[slot] = new (std::nothrow) Button(ChatMenu_ButtonUp[image], ChatMenu_ButtonDown[image],
                                                      ChatMenu_ButtonUlx[slot], ChatMenu_ButtonUly[slot]);

        if (is_remote_team) {
            button_team[slot]->SetPValue(ChatMenu_TeamKey + team_index);
            button_team[slot]->SetRValue(ChatMenu_TeamKey + team_index);
            button_team[slot]->SetFlags(0x01);
            button_team[slot]->SetSfx(KCARG0);
        }

        button_team[slot]->RegisterButton(window.id);

        if (is_remote_team) {
            button_team[slot]->SetRestState(GameManager_MultiChatTargets[team_index]);
        }
    }

    if (button_page) {
        Text_SetFont(GNW_TEXT_FONT_5);
        /* the button is small, the caption names the teams only */
        button_page->SetCaption(team_offset ? _(d88a) : _(d889));
        button_page->RegisterButton(window.id);
    }
}

bool ChatMenu::ProcessKey(int32_t key) {
    if (key > 0 && key < GNW_INPUT_PRESS) {
        event_click_done_cancel = false;
    }

    if (key >= ChatMenu_TeamKey && key < ChatMenu_TeamKey + PLAYER_TEAM_MAX - 1) {
        const int32_t slot = key - ChatMenu_TeamKey - team_offset;

        if (slot >= 0 && slot < ChatMenu_SlotCount && button_team[slot]) {
            button_team[slot]->PlaySound();
        }

        DrawMessage();

        return true;
    }

    switch (key) {
        case GNW_KB_KEY_LALT_P: {
            PauseMenu_Menu();
        } break;

        case GNW_KB_KEY_RETURN: {
            text_edit->AcceptEditedText();

            StoreTargets();

            for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_MAX - 1; ++i) {
                if (UnitsManager_TeamInfo[i].team_type == TEAM_TYPE_REMOTE && GameManager_MultiChatTargets[i]) {
                    Remote_SendNetPacket_18(team, i, text);
                }
            }

            MessageManager_AddMessage(text, LIPS);
            text_edit->LeaveTextEditField();
            event_click_done_cancel = true;

        } break;

        case GNW_KB_KEY_ESCAPE: {
            text_edit->LeaveTextEditField();
            event_click_done_cancel = true;

        } break;

        case 1000: {
            HelpMenu_Menu("CHAT_MENU_SETUP", WINDOW_MAIN_MAP);
        } break;

        case ChatMenu_PageKey: {
            if (button_page) {
                StoreTargets();

                team_offset = team_offset ? 0 : ChatMenu_SlotCount;

                InitTeamButtons();
                DrawMessage();
            }
        } break;

        default: {
            if (key < GNW_INPUT_PRESS) {
                text_edit->ProcessKeyPress(key);

            } else if (!event_release) {
                event_release = true;

                switch (key) {
                    case GNW_INPUT_PRESS + GNW_KB_KEY_RETURN: {
                        button_send->PlaySound();
                    } break;

                    case GNW_INPUT_PRESS + 1000: {
                        button_help->PlaySound();
                    } break;

                    case GNW_INPUT_PRESS + GNW_KB_KEY_ESCAPE: {
                        button_cancel->PlaySound();
                    } break;

                    case GNW_INPUT_PRESS + ChatMenu_PageKey: {
                        if (button_page) {
                            button_page->PlaySound();
                        }
                    } break;
                }
            }
        } break;
    }

    return true;
}

void ChatMenu::DrawMessage() {
    for (int32_t slot = 0; slot < ChatMenu_SlotCount; ++slot) {
        const int32_t team_index = team_offset + slot;

        name_backgrounds[slot]->Write(&window);

        if (UnitsManager_TeamInfo[team_index].team_type == TEAM_TYPE_REMOTE) {
            const auto team_name = ResourceManager_GetSettings()->GetStringValue(menu_team_name_setting[team_index]);
            const bool is_target = win_button_down(button_team[slot]->GetId());
            /* on the second page the gray buttons do not show the team, the name is in its color */
            const int32_t color =
                is_target ? 0xFF : (team_offset ? ResourceManager_GetTeamDisplayColor(team_index) : COLOR_RED);

            Text_TextBox(window.buffer, window.width, team_name.c_str(), ChatMenu_NameUlx[slot], ChatMenu_NameUly[slot],
                         ChatMenu_NameWidth, ChatMenu_NameHeight, color, true);
        }
    }

    win_draw_rect(window.id, &window.window);
}

void ChatMenu::Run() {
    int32_t key;

    event_click_done_cancel = false;

    while (!event_click_done_cancel) {
        key = get_input();

        if (GameManager_RequestMenuExit) {
            key = GNW_KB_KEY_ESCAPE;
        }

        ProcessKey(key);
        GameManager_ProcessState(true);
    }
}

void ChatMenu_Menu(uint16_t team) { ChatMenu(team).Run(); }
