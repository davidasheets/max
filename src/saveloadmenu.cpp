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

#include "saveloadmenu.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <vector>

#include "access.hpp"
#include "ai.hpp"
#include "autosavemenu.hpp"
#include "bugreportmenu.hpp"
#include "button.hpp"
#include "flicsmgr.hpp"
#include "game_manager.hpp"
#include "gamerecordmenu.hpp"
#include "hash.hpp"
#include "helpmenu.hpp"
#include "menu.hpp"
#include "message_manager.hpp"
#include "missionmanager.hpp"
#include "mouseevent.hpp"
#include "mousewheel.hpp"
#include "randomizer.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "savequeue.hpp"
#include "settings.hpp"
#include "sound_manager.hpp"
#include "teamunits.hpp"
#include "text.hpp"
#include "textedit.hpp"
#include "units_manager.hpp"
#include "window_manager.hpp"

#define SAVESLOT_MENU_TITLE_COUNT 8

/* arrows, Load, Help, Return or Cancel, Quit, Save, Autosaves, Reports and Records */
static constexpr int32_t SaveLoadMenu_ButtonCount{10};

/* the row above the slots: the Records button (item 318) and the Autosaves button left of the title, the Reports button
 * (item 278) right of it
 */
static constexpr int32_t SaveLoadMenu_RecordsButtonUlx{525};
static constexpr int32_t SaveLoadMenu_AutosavesButtonUlx{120};
static constexpr int32_t SaveLoadMenu_ReportsButtonUlx{420};
static constexpr int32_t SaveLoadMenu_TopButtonsUly{6};

class SaveSlot {
    const char* SaveLoadMenu_SaveTypeTitles[SAVESLOT_MENU_TITLE_COUNT] = {_(494c), _(8b45), _(2682), _(4bf8),
                                                                          _(dea8), _(8a2c), _(2fcb), _(3bc3)};

public:
    WinID wid;
    int32_t ulx;
    int32_t uly;
    int32_t width;
    int32_t height;
    uint8_t* image_up;
    uint8_t* image_down;
    ButtonID bid;
    char file_name[15];
    char save_name[30];
    /* the turn and the date of the save, shown instead of the file name */
    char details[40];
    char in_use;
    uint32_t save_file_type;
    TextEdit* text_edit;

    SaveSlot();
    ~SaveSlot();

    void Deinit();
    void InitTextEdit(WinID wid);
    void UpdateTextEdit(uint8_t* image);
    void SetImageDownForTextEdit();
    void SetImageUpForTextEdit();
    void EnterTextEditField();
    void LeaveTextEditField();
    void AcceptEditedText();
    void DrawSaveSlot(int32_t game_file_type);
};

static int32_t SaveLoadMenu_FirstSaveSlotOnPage = SaveLoadMenu_FirstSaveSlot;
int32_t SaveLoadMenu_SaveSlot;
uint8_t SaveLoadMenu_GameState;
uint16_t SaveLoadMenu_TurnTimer;

static char SaveLoadMenu_SaveSlotTextEditBuffer[30];

static std::string SaveLoadMenu_GetSaveDetails(const SaveFileInfo& info);
static void SaveLoadMenu_DrawSaveSlotResource(uint8_t* image, int32_t width, ResourceID id, const char* title,
                                              int32_t font_num);
static Button* SaveLoadMenu_CreateButton(WinID wid, ResourceID up, ResourceID down, int32_t ulx, int32_t uly,
                                         const char* caption, int32_t r_value);
static void SaveLoadMenu_Init(const MissionCategory mission_category, SaveSlot* slots, int32_t num_buttons,
                              Button* buttons[], Flic** flc, bool is_saving_allowed, int32_t first_slot_on_page,
                              bool mode);
static void SaveLoadMenu_EventLoadSlotClick(SaveSlot* slots, int32_t* save_slot_index, int32_t key,
                                            int32_t is_saving_allowed);
static void SaveLoadMenu_EventSaveLoadSlotClick(SaveSlot* slots, int32_t save_slot_index, int32_t is_saving_allowed);

Button* SaveLoadMenu_CreateButton(WinID wid, ResourceID up, ResourceID down, int32_t ulx, int32_t uly,
                                  const char* caption, int32_t r_value) {
    Button* button;

    button = new (std::nothrow) Button(up, down, ulx, uly);

    if (caption) {
        button->SetCaption(caption);
    }

    button->SetFlags(0x0);
    button->SetRValue(r_value);
    button->RegisterButton(wid);
    button->Enable();

    return button;
}

/* "T147 2026-11-09 14:03": the turn read from the save (left out when unknown) and the time the file was written. */
std::string SaveLoadMenu_GetSaveDetails(const SaveFileInfo& info) {
    std::string result;
    char text[40];
    SDL_PathInfo path_info;
    SDL_DateTime date_time;

    if (info.turn >= 0) {
        snprintf(text, sizeof(text), "T%i ", info.turn);
        result += text;
    }

    if (SDL_GetPathInfo(info.file_path.string().c_str(), &path_info) &&
        SDL_TimeToDateTime(path_info.modify_time, &date_time, true)) {
        snprintf(text, sizeof(text), "%04d-%02d-%02d %02d:%02d", date_time.year, date_time.month, date_time.day,
                 date_time.hour, date_time.minute);
        result += text;
    }

    return result;
}

void SaveLoadMenu_DrawSaveSlotResource(uint8_t* image, int32_t width, ResourceID id, const char* title,
                                       int32_t font_num) {
    struct ImageSimpleHeader* image_header;
    int32_t buffer_position;

    Text_SetFont(font_num);

    image_header = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_ReadResource(id));

    buffer_position = image_header->uly * width + image_header->ulx;

    buf_to_buf(&image_header->transparent_color, image_header->width, image_header->height, image_header->width,
               &image[buffer_position], width);

    buffer_position += ((image_header->height - Text_GetHeight()) / 2) * width;

    if (font_num == GNW_TEXT_FONT_2) {
        int32_t offset = (image_header->width - Text_GetWidth(title)) / 2;
        if (offset > 5) {
            buffer_position += offset;
        } else {
            buffer_position += 5;
        }
    } else {
        buffer_position += 5;
    }

    Text_Blit(&image[buffer_position], title, image_header->width - 10, width, COLOR_GREEN);

    delete[] image_header;
}

/* Makes the game of a save file the mission to load, returns \p save_slot if that worked and 0 if not. */
int32_t SaveLoadMenu_SelectSaveFile(const SaveFileInfo& save_file_info, const int32_t save_slot) {
    int32_t result = 0;

    switch (save_file_info.version) {
        case static_cast<uint32_t>(SmartFileFormat::V70): {
            std::string hash;

            if (save_file_info.save_file_category == MISSION_CATEGORY_CUSTOM) {
                hash = "MISSION_CATEGORY_CUSTOM";

            } else if (save_file_info.save_file_category == MISSION_CATEGORY_HOT_SEAT) {
                hash = "MISSION_CATEGORY_HOT_SEAT";

            } else if (save_file_info.save_file_category == MISSION_CATEGORY_MULTI) {
                hash = "MISSION_CATEGORY_MULTI";

            } else {
                hash = save_file_info.mission;
            }

            if (ResourceManager_GetMissionManager()->LoadMission(
                    static_cast<MissionCategory>(save_file_info.save_file_category), hash)) {
                ResourceManager_GetMissionManager()->GetMission()->SetMission(save_file_info.file_path);

                result = save_slot;
            }
        } break;
        case static_cast<uint32_t>(SmartFileFormat::V71):
        case static_cast<uint32_t>(SmartFileFormat::OLD_V71):
        case static_cast<uint32_t>(SmartFileFormat::OLD_V72):
        case static_cast<uint32_t>(SmartFileFormat::OLD_V73):
        case static_cast<uint32_t>(SmartFileFormat::OLD_V74):
        case static_cast<uint32_t>(SmartFileFormat::OWN):
        case static_cast<uint32_t>(SmartFileFormat::OWN_LARGE): {
            /// \todo language
            auto mission = std::make_shared<Mission>();

            if (mission && mission->LoadBinaryBuffer(save_file_info.script)) {
                if (ResourceManager_GetMissionManager()->LoadMission(mission)) {
                    ResourceManager_GetMissionManager()->GetMission()->SetMission(save_file_info.file_path);

                    result = save_slot;
                }
            }
        } break;
    }

    const auto mission = ResourceManager_GetMissionManager()->GetMission();

    if (mission && mission->GetMission().empty()) {
        mission->SetMission(save_file_info.file_path);
    }

    return result;
}

void SaveLoadMenu_Init(const MissionCategory mission_category, SaveSlot* slots, int32_t num_buttons, Button* buttons[],
                       Flic** flc, bool is_saving_allowed, int32_t first_slot_on_page, bool mode) {
    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    uint8_t save_game_type;
    ImageSimpleHeader* image_up;
    ImageSimpleHeader* image_down;
    int32_t image_up_size;
    int32_t image_down_size;
    char text_slot_index[8];
    WindowInfo slot_window;
    std::vector<ButtonID> button_list(num_buttons);

    mouse_hide();

    if (mode) {
        WindowManager_LoadBigImage(LOADPIC, window, window->width, true, false, -1, -1, true);
    }

    Text_SetFont(GNW_TEXT_FONT_5);

    Text_TextBox(window->buffer, window->width, is_saving_allowed ? _(5426) : _(63e7),
                 WindowManager_ScaleUlx(window, 229), WindowManager_ScaleUly(window, 5), 181, 21, COLOR_GREEN, true);

    for (int32_t i = 0; i < num_buttons; ++i) {
        struct SaveFileInfo save_file_info;

        const auto save_file_category = SaveLoad_GetSaveFileCategory(mission_category);

        if (SaveLoad_GetSaveFileInfo(save_file_category, first_slot_on_page + i, save_file_info) &&
            SaveLoad_IsSaveFileFormatSupported(save_file_info.version)) {
            slots[i].in_use = true;
            SDL_utf8strlcpy(slots[i].file_name, save_file_info.file_name.c_str(), sizeof(slots[i].file_name));
            SDL_utf8strlcpy(slots[i].save_name, save_file_info.save_name.c_str(), sizeof(slots[i].save_name));
            SDL_utf8strlcpy(slots[i].details, SaveLoadMenu_GetSaveDetails(save_file_info).c_str(),
                            sizeof(slots[i].details));
            slots[i].save_file_type = save_file_info.save_file_category;

        } else if (save_file_info.unsupported) {
            /* the slot is not free: the file could be a game of another version of the port */
            slots[i].in_use = true;
            SDL_utf8strlcpy(slots[i].file_name, save_file_info.file_name.c_str(), sizeof(slots[i].file_name));
            SDL_utf8strlcpy(slots[i].save_name, _(b1e7), sizeof(slots[i].save_name));
            slots[i].details[0] = '\0';
            slots[i].save_file_type = mission_category;

        } else {
            std::string file_name;

            (void)SaveLoad_GetFilePath(save_file_category, first_slot_on_page + i, &file_name);

            slots[i].in_use = false;
            SDL_utf8strlcpy(slots[i].file_name, file_name.c_str(), sizeof(slots[i].file_name));
            slots[i].save_name[0] = '\0';
            slots[i].details[0] = '\0';
            slots[i].save_file_type = mission_category;
        }

        image_up =
            reinterpret_cast<ImageSimpleHeader*>(ResourceManager_ReadResource(static_cast<ResourceID>(FILE1_UP + i)));
        image_down =
            reinterpret_cast<ImageSimpleHeader*>(ResourceManager_ReadResource(static_cast<ResourceID>(FILE1_DN + i)));

        image_up_size = image_up->width * image_up->height;
        image_down_size = image_down->width * image_down->height;

        slots[i].image_up = new (std::nothrow) uint8_t[image_up_size];
        slots[i].image_down = new (std::nothrow) uint8_t[image_down_size];

        memcpy(slots[i].image_up, &image_up->transparent_color, image_up_size);
        memcpy(slots[i].image_down, &image_down->transparent_color, image_down_size);

        Text_SetFont(GNW_TEXT_FONT_1);

        snprintf(text_slot_index, sizeof(text_slot_index), "%d", first_slot_on_page + i);

        slot_window.buffer = slots[i].image_up;
        slot_window.width = image_up->width;
        Text_TextBox(&slot_window, text_slot_index, 0, 0, 40, 70, true, true, FontColor(165, 177, 199));

        slot_window.buffer = slots[i].image_down;
        slot_window.width = image_down->width;
        Text_TextBox(&slot_window, text_slot_index, 0, 0, 40, 70, true, true, FontColor(5, 58, 199));

        Text_SetFont(GNW_TEXT_FONT_5);

        slots[i].ulx = WindowManager_ScaleUlx(window, 402 * (i / 5) + 16);
        slots[i].uly = WindowManager_ScaleUly(window, 76 * (i % 5) + 44);
        slots[i].width = image_up->width;
        slots[i].height = image_up->height;

        slots[i].DrawSaveSlot(slots[i].save_file_type);

        slots[i].bid =
            win_register_button(window->id, slots[i].ulx, slots[i].uly, image_up->width, image_up->height, -1, -1,
                                1001 + i, 1011 + i, slots[i].image_up, slots[i].image_down, nullptr, 0x1);

        delete[] image_up;
        delete[] image_down;

        slots[i].InitTextEdit(window->id);
        button_list[i] = slots[i].bid;
    }

    win_group_radio_buttons(num_buttons, button_list.data());

    for (int32_t i = 0; i < SaveLoadMenu_ButtonCount; ++i) {
        buttons[i] = nullptr;
    }

    buttons[0] = SaveLoadMenu_CreateButton(window->id, MNUUAROU, MNUUAROD, WindowManager_ScaleUlx(window, 33),
                                           WindowManager_ScaleUly(window, 438), nullptr, 329);
    buttons[1] = SaveLoadMenu_CreateButton(window->id, MNUDAROU, MNUDAROD, WindowManager_ScaleUlx(window, 63),
                                           WindowManager_ScaleUly(window, 438), nullptr, 337);

    Text_SetFont(GNW_TEXT_FONT_1);
    buttons[2] = SaveLoadMenu_CreateButton(window->id, MNUBTN6U, MNUBTN6D, WindowManager_ScaleUlx(window, 514),
                                           WindowManager_ScaleUly(window, 438), _(f846), 1023);
    buttons[3] = SaveLoadMenu_CreateButton(window->id, MNUBTN5U, MNUBTN5D, WindowManager_ScaleUlx(window, 465),
                                           WindowManager_ScaleUly(window, 438), _(278f), 1021);
    buttons[4] =
        SaveLoadMenu_CreateButton(window->id, MNUBTN4U, MNUBTN4D, WindowManager_ScaleUlx(window, 354),
                                  WindowManager_ScaleUly(window, 438), is_saving_allowed ? _(6b01) : _(f752), 1000);

    if (is_saving_allowed) {
        buttons[5] = SaveLoadMenu_CreateButton(window->id, MNUBTN3U, MNUBTN3D, WindowManager_ScaleUlx(window, 243),
                                               WindowManager_ScaleUly(window, 438), _(d4ac), 1024);
        buttons[6] = SaveLoadMenu_CreateButton(window->id, MNUBTN2U, MNUBTN2D, WindowManager_ScaleUlx(window, 132),
                                               WindowManager_ScaleUly(window, 438), _(1509), 1022);
    }

    /* the autosave and its backups can be loaded, in a game and from the main menu */
    if (!Remote_IsNetworkGame && mission_category != MISSION_CATEGORY_MULTI) {
        buttons[7] = SaveLoadMenu_CreateButton(
            window->id, SBLNK_UP, SBLNK_DN, WindowManager_ScaleUlx(window, SaveLoadMenu_AutosavesButtonUlx),
            WindowManager_ScaleUly(window, SaveLoadMenu_TopButtonsUly), _(d782), 1026);

        /* the bug reports of the game folder, whose games can be loaded too */
        buttons[8] = SaveLoadMenu_CreateButton(
            window->id, SBLNK_UP, SBLNK_DN, WindowManager_ScaleUlx(window, SaveLoadMenu_ReportsButtonUlx),
            WindowManager_ScaleUly(window, SaveLoadMenu_TopButtonsUly), _(e279), 1027);

        /* the game records, to look at and delete */
        buttons[9] = SaveLoadMenu_CreateButton(
            window->id, SBLNK_UP, SBLNK_DN, WindowManager_ScaleUlx(window, SaveLoadMenu_RecordsButtonUlx),
            WindowManager_ScaleUly(window, SaveLoadMenu_TopButtonsUly), _(df47), 1028);
    }

    win_draw(window->id);

    if (mode) {
        *flc = flicsmgr_construct(FILESFLC, window, window->width, WindowManager_ScaleUlx(window, 256),
                                  WindowManager_ScaleUly(window, 104), 2, false);
    }

    mouse_show();
}

void SaveLoadMenu_EventLoadSlotClick(SaveSlot* slots, int32_t* save_slot_index, int32_t key,
                                     int32_t is_saving_allowed) {
    ResourceManager_GetSoundManager().PlaySfx(KCARG0);

    if (*save_slot_index >= 0) {
        if (*save_slot_index != key) {
            slots[*save_slot_index].text_edit->SetEditedText(slots[*save_slot_index].save_name);
        }
        slots[*save_slot_index].LeaveTextEditField();
        slots[*save_slot_index].SetImageDownForTextEdit();
        slots[*save_slot_index].SetImageUpForTextEdit();
    }

    *save_slot_index = key;

    slots[*save_slot_index].SetImageDownForTextEdit();

    if (is_saving_allowed) {
        if (!strlen(slots[*save_slot_index].save_name)) {
            slots[*save_slot_index].text_edit->SetEditedText(SaveLoadMenu_SaveSlotTextEditBuffer);
        }

        slots[*save_slot_index].text_edit->EnterTextEditField();
    }
}

void SaveLoadMenu_EventSaveLoadSlotClick(SaveSlot* slots, int32_t save_slot_index, int32_t is_saving_allowed) {
    ResourceManager_GetSoundManager().PlaySfx(KCARG0);
    win_set_button_rest_state(slots[save_slot_index].bid, 1, 0);

    if (is_saving_allowed) {
        slots[save_slot_index].EnterTextEditField();
    }
}

int32_t SaveLoadMenu_MenuLoop(const MissionCategory mission_category, const bool is_saving_allowed) {
    const auto menu_team_names = menu_get_team_names();
    SaveSlot slots[SaveLoadMenu_SaveSlotsPerPage];
    Button* buttons[SaveLoadMenu_ButtonCount];
    Flic* flc;
    int32_t result;
    int32_t save_slot_index;
    uint64_t time_stamp;
    bool exit_loop;
    int32_t key;
    const int32_t slot_count = sizeof(slots) / sizeof(SaveSlot);

    result = 0;
    flc = nullptr;
    save_slot_index = -1;

    SaveLoadMenu_SaveSlotTextEditBuffer[0] = '\0';

    /* a save that waits for the computer players can be given up */
    if (is_saving_allowed && SaveQueue_HasPending()) {
        char message[300];

        snprintf(message, sizeof(message), _(d84d), SaveQueue_GetPendingName().c_str());

        if (OKCancelMenu_Menu(message)) {
            SaveQueue_Cancel();
        }
    }

    SaveLoadMenu_Init(mission_category, slots, slot_count, buttons, &flc, is_saving_allowed,
                      SaveLoadMenu_FirstSaveSlotOnPage, true);

    time_stamp = timer_get();
    exit_loop = false;

    MouseWheel_Reset();

    /* the pages the wheel still has to turn, one page per notch like the arrow buttons (positive = next page) */
    int32_t wheel_pages = 0;
    bool is_wheel_key;

    do {
        if (Remote_GameState == 1) {
            Remote_UiProcessNetPackets();
        }

        key = get_input();

        {
            const int32_t notches = MouseWheel_TakeNotches();

            if (notches != 0 && MouseWheel_IsOver(WindowManager_GetWindow(WINDOW_MAIN_WINDOW)->window)) {
                wheel_pages -= notches;
            }
        }

        is_wheel_key = false;

        if (key < 0 && wheel_pages != 0) {
            key = wheel_pages > 0 ? GNW_KB_KEY_PAGEDOWN : GNW_KB_KEY_PAGEUP;
            wheel_pages += wheel_pages > 0 ? -1 : 1;
            is_wheel_key = true;
        }

        if (save_slot_index >= 0) {
            switch (key) {
                case GNW_KB_KEY_PAGEUP:
                case GNW_KB_KEY_PAGEDOWN: {
                    slots[save_slot_index].text_edit->ProcessKeyPress(GNW_KB_KEY_ESCAPE);
                } break;
                default: {
                    if (slots[save_slot_index].text_edit->ProcessKeyPress(key)) {
                        if (key == GNW_KB_KEY_RETURN && is_saving_allowed) {
                            key = 1022;
                        } else {
                            key = -1;
                        }
                    }
                } break;
            }
        }

        if (key >= 0) {
            if (key >= 1001 && key <= 1010) {
                SaveLoadMenu_EventLoadSlotClick(slots, &save_slot_index, key - 1001, is_saving_allowed);
            } else if (key >= 1011 && key <= 1020) {
                if (is_saving_allowed) {
                    SaveLoadMenu_EventSaveLoadSlotClick(slots, save_slot_index, is_saving_allowed);
                } else {
                    key = 1023;
                }
            }

            switch (key) {
                case GNW_KB_KEY_PAGEUP:
                case GNW_KB_KEY_PAGEDOWN: {
                    if (!is_wheel_key) {
                        ResourceManager_GetSoundManager().PlaySfx(KCARG0);
                    }

                    if ((key != GNW_KB_KEY_PAGEUP || SaveLoadMenu_FirstSaveSlotOnPage != 1) &&
                        (key != GNW_KB_KEY_PAGEDOWN ||
                         SaveLoadMenu_FirstSaveSlotOnPage != (SaveLoadMenu_SaveSlotLimit))) {
                        for (int32_t i = 0; i < SaveLoadMenu_ButtonCount; ++i) {
                            delete buttons[i];
                        }

                        for (int32_t i = 0; i < slot_count; ++i) {
                            slots[i].Deinit();
                        }

                        if (key == GNW_KB_KEY_PAGEUP) {
                            if (SaveLoadMenu_FirstSaveSlotOnPage > slot_count) {
                                SaveLoadMenu_FirstSaveSlotOnPage -= slot_count;
                            }
                        } else {
                            SaveLoadMenu_FirstSaveSlotOnPage += slot_count;
                        }

                        SaveLoadMenu_Init(mission_category, slots, slot_count, buttons, &flc, is_saving_allowed,
                                          SaveLoadMenu_FirstSaveSlotOnPage, false);
                        save_slot_index = -1;
                    }
                } break;

                case 1022: {
                    ResourceManager_GetSoundManager().PlaySfx(FSAVE);

                    if (save_slot_index >= 0) {
                        slots[save_slot_index].text_edit->ProcessKeyPress(GNW_KB_KEY_RETURN);
                        slots[save_slot_index].AcceptEditedText();

                        if (Remote_IsNetworkGame) {
                            Remote_SendNetPacket_16(slots[save_slot_index].file_name, slots[save_slot_index].save_name);
                        }

                        if (mission_category == MISSION_CATEGORY_TRAINING ||
                            mission_category == MISSION_CATEGORY_SCENARIO ||
                            mission_category == MISSION_CATEGORY_CAMPAIGN ||
                            mission_category == MISSION_CATEGORY_MULTI_PLAYER_SCENARIO) {
                            GameManager_TurnCounter = 1;

                            if (mission_category == MISSION_CATEGORY_MULTI_PLAYER_SCENARIO) {
                                for (int32_t i = 0; i < 4; ++i) {
                                    if (UnitsManager_TeamInfo[i].team_type) {
                                        ResourceManager_GetSettings()->SetStringValue(menu_team_name_setting[i],
                                                                                      menu_team_names[i]);
                                    }
                                }
                            }
                        }

                        /* during a turn of the computer players or while units move the save waits for a stable
                         * moment, see savequeue.hpp
                         */
                        SaveQueue_Save(slots[save_slot_index].file_name, slots[save_slot_index].save_name, true);
                        slots[save_slot_index].in_use = true;
                        slots[save_slot_index].save_file_type = mission_category;

                        /* the turn and date of the save just written, or of the old one while the new one waits */
                        {
                            struct SaveFileInfo written_info;

                            slots[save_slot_index].details[0] = '\0';

                            if (SaveLoad_GetSaveFileInfo(SaveLoad_GetSaveFileCategory(mission_category),
                                                         SaveLoadMenu_FirstSaveSlotOnPage + save_slot_index,
                                                         written_info)) {
                                SDL_utf8strlcpy(slots[save_slot_index].details,
                                                SaveLoadMenu_GetSaveDetails(written_info).c_str(),
                                                sizeof(slots[save_slot_index].details));
                            }
                        }
                        slots[save_slot_index].DrawSaveSlot(slots[save_slot_index].save_file_type);
                        win_draw(WindowManager_GetWindow(WINDOW_MAIN_WINDOW)->id);
                        SaveLoadMenu_SaveSlot = SaveLoadMenu_FirstSaveSlotOnPage + save_slot_index;
                    }

                } break;

                case 1000: {
                    ResourceManager_GetSoundManager().PlaySfx(FCANC);
                    exit_loop = true;
                } break;

                case 1021: {
                    ResourceManager_GetSoundManager().PlaySfx(FHELP);
                    if (is_saving_allowed) {
                        HelpMenu_Menu("SAVELOAD_SETUP", WINDOW_MAIN_WINDOW, Remote_IsNetworkGame == false);
                    } else {
                        HelpMenu_Menu("LOAD_SETUP", WINDOW_MAIN_WINDOW);
                    }
                } break;

                case 1023: {
                    ResourceManager_GetSoundManager().PlaySfx(FLOAD);
                    if (is_saving_allowed && Remote_IsNetworkGame) {
                        int32_t game_state;

                        game_state = GameManager_GameState;
                        GameManager_GameState = GAME_STATE_10_LOAD_GAME;
                        MessageManager_DrawMessage(_(1fc6), MESSAGE_BOX_WARNING, MESSAGE_BOX_MODAL, true);
                        GameManager_GameState = game_state;
                    } else if (save_slot_index != -1 && slots[save_slot_index].in_use) {
                        struct SaveFileInfo save_file_info;
                        const int32_t save_slot = SaveLoadMenu_FirstSaveSlotOnPage + save_slot_index;
                        const auto save_file_category = SaveLoad_GetSaveFileCategory(mission_category);

                        const bool readable =
                            SaveLoad_GetSaveFileInfo(save_file_category, save_slot, save_file_info);

                        if (readable || save_file_info.unsupported) {
                            if (save_file_info.damaged || save_file_info.unsupported) {
                                /* the menu stays open, another slot can be chosen */
                                const int32_t game_state = GameManager_GameState;

                                GameManager_GameState = GAME_STATE_10_LOAD_GAME;
                                MessageManager_DrawMessage(save_file_info.unsupported ? _(b1e8) : _(d897),
                                                           MESSAGE_BOX_WARNING, MESSAGE_BOX_MODAL, true);
                                GameManager_GameState = game_state;

                                break;
                            }

                            result = SaveLoadMenu_SelectSaveFile(save_file_info, save_slot);
                        }

                        exit_loop = true;
                    }
                } break;

                case 1026: {
                    ResourceManager_GetSoundManager().PlaySfx(KCARG0);

                    if (buttons[7]) {
                        struct SaveFileInfo save_file_info;

                        if (AutosaveMenu_Menu(mission_category, save_file_info)) {
                            result = SaveLoadMenu_SelectSaveFile(save_file_info, SaveLoadMenu_AutosaveSlot);
                            exit_loop = true;
                        }
                    }
                } break;

                case 1027:
                case 1028: {
                    ResourceManager_GetSoundManager().PlaySfx(KCARG0);

                    if (buttons[8]) {
                        struct SaveFileInfo save_file_info;

                        /* the viewers take the whole screen: the buttons and slots of this one go meanwhile */
                        for (int32_t i = 0; i < SaveLoadMenu_ButtonCount; ++i) {
                            delete buttons[i];
                            buttons[i] = nullptr;
                        }

                        for (int32_t i = 0; i < slot_count; ++i) {
                            slots[i].Deinit();
                        }

                        if (flc) {
                            flicsmgr_delete(flc);
                            SDL_free(flc);
                            flc = nullptr;
                        }

                        bool is_loading = false;

                        if (key == 1028) {
                            GameRecordMenu_Menu();

                        } else {
                            is_loading = BugReportMenu_Menu(save_file_info);
                        }

                        if (is_loading) {
                            result = SaveLoadMenu_SelectSaveFile(save_file_info, SaveLoadMenu_AutosaveSlot);
                            exit_loop = true;

                        } else {
                            SaveLoadMenu_Init(mission_category, slots, slot_count, buttons, &flc, is_saving_allowed,
                                              SaveLoadMenu_FirstSaveSlotOnPage, true);
                            save_slot_index = -1;
                        }

                        MouseWheel_Reset();
                    }
                } break;

                case 1024: {
                    ResourceManager_GetSoundManager().PlaySfx(FQUIT);
                    GameManager_GameState = GAME_STATE_3_MAIN_MENU;
                    exit_loop = true;
                } break;

                case GNW_KB_KEY_SHIFT_DIVIDE: {
                    if (is_saving_allowed) {
                        HelpMenu_Menu("SAVELOAD_SETUP", WINDOW_MAIN_WINDOW, Remote_IsNetworkGame == false);
                    } else {
                        HelpMenu_Menu("LOAD_SETUP", WINDOW_MAIN_WINDOW);
                    }
                } break;

                case GNW_KB_KEY_ESCAPE: {
                    exit_loop = true;
                } break;

                case GNW_KB_KEY_LALT_P: {
                    PauseMenu_Menu();
                } break;
            }
        }

        if (flc && timer_elapsed_time(time_stamp) >= TIMER_FPS_TO_MS(12.5)) {
            time_stamp = timer_get();
            flicsmgr_advance_animation(flc);
        }

        if (Remote_IsNetworkGame) {
            GameManager_ProcessState(false);

        } else if (GameManager_GameState != GAME_STATE_3_MAIN_MENU &&
                   GameManager_GameState != GAME_STATE_6_GAME_SETUP &&
                   GameManager_GameState != GAME_STATE_10_LOAD_GAME) {
            GameManager_DrawTurnTimer(GameManager_TurnTimerValue, true);
        }

    } while (!exit_loop);

    {
        for (int32_t i = 0; i < SaveLoadMenu_ButtonCount; ++i) {
            delete buttons[i];
        }
    }

    if (flc) {
        flicsmgr_delete(flc);
        SDL_free(flc);
    }

    MouseEvent::Clear();
    MouseWheel_Reset();

    if (!Remote_IsNetworkGame) {
        Remote_PauseTimeStamp = timer_get();
    }

    return result;
}

static bool SaveLoadMenu_StageBackup(const std::filesystem::path& save_path);
static void SaveLoadMenu_CommitBackup(const std::filesystem::path& save_path);
static void SaveLoadMenu_DiscardBackup(const std::filesystem::path& save_path);

bool SaveLoadMenu_SaveCopy(const std::filesystem::path& path, const char* save_name) {
    char team_types[PLAYER_TEAM_MAX - 1];

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        team_types[team] = UnitsManager_TeamInfo[team].team_type;
    }

    const bool result = SaveLoad_Save(path, save_name, Remote_RngSeed);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        UnitsManager_TeamInfo[team].team_type = team_types[team];
    }

    return result;
}

void SaveLoadMenu_Save(const char* file_name, const char* save_name, bool play_voice, bool backup, bool reseed) {
    SmartString filename{file_name};
    std::filesystem::path filepath;
    char team_types[PLAYER_TEAM_MAX - 1];
    uint32_t rng_seed;

    filepath = (ResourceManager_FilePathGamePref / filename.GetCStr()).lexically_normal();

    const bool backup_staged = backup && SaveLoadMenu_StageBackup(filepath);

    GameManager_GuiSwitchTeam(GameManager_PlayerTeam);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        team_types[team] = UnitsManager_TeamInfo[team].team_type;
    }

    const bool deterministic = SaveQueue_IsOn();

    if (Remote_IsNetworkGame) {
        /* the network lobby compares this value between the peers' copies, so it carries the units' checksum too */
        rng_seed = Remote_RngSeed + GameManager_GetUnitsChecksum();

    } else if (deterministic) {
        /* the seed follows from the game: a game that goes on after the save and a load of the save draw the same
         * random numbers, also after later autosaves
         */
        rng_seed = Remote_RngSeed * 2654435761u + static_cast<uint32_t>(GameManager_TurnCounter) * 40503u + 0x9E3779B9u;

    } else {
        rng_seed = time(nullptr);
    }

    if (!deterministic || reseed) {
        for (int32_t i = 0, limit = strlen(file_name); i < limit; ++i) {
            rng_seed += file_name[i];
        }

    } else {
        /* the autosave right after loading keeps the seed the load has just set, the generator has not moved yet */
        rng_seed = Remote_RngSeed;
    }

    const bool saved = SaveLoad_Save(filepath, save_name, rng_seed);

    if (backup_staged) {
        if (saved) {
            SaveLoadMenu_CommitBackup(filepath);

        } else {
            SaveLoadMenu_DiscardBackup(filepath);
        }
    }

    if (saved) {
        /* the game goes on with the random numbers a load of this save starts with, so that both continue alike */
        if (deterministic && reseed) {
            Remote_RngSeed = rng_seed;
            Randomizer_SetSeed(rng_seed);
        }

        if (play_voice) {
            ResourceManager_GetSoundManager().PlayVoice(V_M013, V_F013);
        }

    } else {
        SDL_Log("Error: saving the game to %s failed, the previous save is kept.", filepath.string().c_str());

        MessageManager_DrawMessage(_(d896), MESSAGE_BOX_WARNING, MESSAGE_BOX_MODELESS);
    }

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        UnitsManager_TeamInfo[team].team_type = team_types[team];
    }
}

SaveSlot::SaveSlot() {
    wid = -1;
    ulx = -1;
    uly = -1;
    width = -1;
    height = -1;
    image_up = nullptr;
    image_down = nullptr;
    bid = -1;
    file_name[0] = '\0';
    save_name[0] = '\0';
    details[0] = '\0';
    in_use = false;
    save_file_type = 0;
    text_edit = nullptr;
}

SaveSlot::~SaveSlot() { Deinit(); }

void SaveSlot::Deinit() {
    /* a slot taken down already (the Reports and Records buttons take the slots down) */
    if (bid == -1 && !text_edit && !image_up && !image_down) {
        return;
    }

    WindowInfo window;
    Image* image = new (std::nothrow) Image(ulx, uly, width, height);

    window.id = wid;
    window.buffer = win_get_buf(wid);
    window.width = win_width(wid);

    image->Copy(&window);

    win_delete_button(bid);

    image->Write(&window);

    delete text_edit;
    delete image;
    delete[] image_up;
    delete[] image_down;

    bid = -1;
    text_edit = nullptr;
    image_up = nullptr;
    image_down = nullptr;
}

void SaveSlot::InitTextEdit(WinID wid) {
    WindowInfo window;

    this->wid = wid;

    window.id = wid;
    window.buffer = image_up;
    window.width = width;
    window.window.ulx = ulx;
    window.window.uly = uly;
    window.window.lrx = ulx + width;
    window.window.lry = uly + height;

    text_edit =
        new (std::nothrow) TextEdit(&window, save_name, sizeof(save_name), 45, 39, 143, 17, 0x01, GNW_TEXT_FONT_5);
    text_edit->LoadBgImage();
    text_edit->DrawFullText(false);
}

void SaveSlot::UpdateTextEdit(uint8_t* image) {
    WindowInfo window;

    window.id = wid;
    window.buffer = image;
    window.width = width;
    window.window.ulx = ulx;
    window.window.uly = uly;
    window.window.lrx = ulx + width;
    window.window.lry = uly + height;

    text_edit->UpdateWindow(&window);
    text_edit->DrawFullText();
}

void SaveSlot::SetImageDownForTextEdit() { UpdateTextEdit(image_down); }

void SaveSlot::SetImageUpForTextEdit() { UpdateTextEdit(image_up); }

void SaveSlot::EnterTextEditField() { text_edit->EnterTextEditField(); }

void SaveSlot::LeaveTextEditField() { text_edit->LeaveTextEditField(); }

void SaveSlot::AcceptEditedText() { text_edit->AcceptEditedText(); }

void SaveSlot::DrawSaveSlot(int32_t game_file_type) {
    const char* filename;
    const char* filetype;
    /* a save in the slot shows its turn and date in the small font, an empty slot the file it will be saved to */
    const bool show_details = in_use && details[0] != '\0';
    const char* name_down = show_details ? details : file_name;
    const int32_t name_font = show_details ? GNW_TEXT_FONT_2 : GNW_TEXT_FONT_5;

    if (in_use) {
        filename = show_details ? details : file_name;
        filetype = SaveLoadMenu_SaveTypeTitles[game_file_type];
    } else {
        filename = "";
        filetype = "";
    }

    SaveLoadMenu_DrawSaveSlotResource(image_up, width, FNAME_UP, filename, name_font);
    SaveLoadMenu_DrawSaveSlotResource(image_up, width, FTYPE_UP, filetype, GNW_TEXT_FONT_2);

    SaveLoadMenu_DrawSaveSlotResource(image_down, width, FNAME_DN, name_down, name_font);
    SaveLoadMenu_DrawSaveSlotResource(image_down, width, FTYPE_DN, SaveLoadMenu_SaveTypeTitles[game_file_type],
                                      GNW_TEXT_FONT_2);
}

int32_t SaveLoadMenu_GetAutosaveBackupLimit() {
    const int32_t limit = static_cast<int32_t>(ResourceManager_GetSettings()->GetNumericValue("autosave_backups"));

    return std::clamp(limit, 1, SaveLoadMenu_AutosaveBackupsMax);
}

std::filesystem::path SaveLoadMenu_GetAutosaveBackupPath(const std::filesystem::path& save_path, int32_t index) {
    auto result = save_path.parent_path() / save_path.stem();

    /* .bak, .ba1, .ba2, ... */
    result.replace_extension(index == 0 ? std::string(".bak") : ".ba" + std::to_string(index));

    return result;
}

/* The backup of the current save is staged next to it as "<save>.bak.new" before the new save is written: a hard
 * link where the file system allows it (no space needed, the old content stays reachable after the save replaces
 * the file), else a copy that is only kept when complete.
 */
static std::filesystem::path SaveLoadMenu_GetStagedBackupPath(const std::filesystem::path& save_path) {
    return std::filesystem::path(save_path.string() + ".bak.new");
}

static bool SaveLoadMenu_StageBackup(const std::filesystem::path& save_path) {
    const auto staged_path = SaveLoadMenu_GetStagedBackupPath(save_path);
    std::error_code ec;

    std::filesystem::remove(staged_path, ec);

    if (!std::filesystem::exists(save_path, ec)) {
        return false;
    }

    ec.clear();
    std::filesystem::create_hard_link(save_path, staged_path, ec);

    if (ec) {
        ec.clear();
        std::filesystem::copy_file(save_path, staged_path, std::filesystem::copy_options::overwrite_existing, ec);

        if (ec) {
            SDL_Log(_(3889), ec.message().c_str());

            std::filesystem::remove(staged_path, ec);

            return false;
        }
    }

    return true;
}

/* After a successful save: the older backups move up one place and the staged one becomes .bak. */
static void SaveLoadMenu_CommitBackup(const std::filesystem::path& save_path) {
    const int32_t limit = SaveLoadMenu_GetAutosaveBackupLimit();
    std::error_code ec;

    // Backups beyond the limit, such as after the limit was lowered, are deleted
    for (int32_t i = limit; i < SaveLoadMenu_AutosaveBackupsMax; ++i) {
        std::filesystem::remove(SaveLoadMenu_GetAutosaveBackupPath(save_path, i), ec);
    }

    // Rotate backups: ba(n-2)->ba(n-1), ..., ba1->ba2, bak->ba1
    for (int32_t i = limit - 1; i >= 1; --i) {
        const auto from_path = SaveLoadMenu_GetAutosaveBackupPath(save_path, i - 1);
        const auto to_path = SaveLoadMenu_GetAutosaveBackupPath(save_path, i);

        if (std::filesystem::exists(from_path, ec)) {
            std::filesystem::rename(from_path, to_path, ec);
        }
    }

    std::filesystem::rename(SaveLoadMenu_GetStagedBackupPath(save_path),
                            SaveLoadMenu_GetAutosaveBackupPath(save_path, 0), ec);

    if (ec) {
        SDL_Log(_(3889), ec.message().c_str());
    }
}

/* A failed save keeps the old file in the slot and the backups as they were. */
static void SaveLoadMenu_DiscardBackup(const std::filesystem::path& save_path) {
    std::error_code ec;

    std::filesystem::remove(SaveLoadMenu_GetStagedBackupPath(save_path), ec);
}

void SaveLoadMenu_CreateBackup(const char* file_name) {
    const auto save_path = std::filesystem::path(file_name).lexically_normal();

    if (SaveLoadMenu_StageBackup(save_path)) {
        SaveLoadMenu_CommitBackup(save_path);
    }
}
