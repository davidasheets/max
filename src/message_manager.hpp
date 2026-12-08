/* Copyright (c) 2021 M.A.X. Port Team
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

#ifndef MESSAGE_MANAGER_HPP
#define MESSAGE_MANAGER_HPP

#include <string>

#include "messagekinds.hpp"
#include "smartfile.hpp"
#include "unitinfo.hpp"

class World;

/**
 * \brief Selects the background tint of the in-game message box.
 *
 * The tint tables behind these styles are built per tileset, so the resulting hue is not fixed. Pick a style by the
 * meaning of the message, never by the color a particular tileset happens to produce.
 */
enum MessageBoxStyle : uint8_t {
    MESSAGE_BOX_INFO,     ///< Ordinary status text. Darkened background on every tileset.
    MESSAGE_BOX_NOTICE,   ///< Gameplay events worth attention: unit built, enemy spotted, chat.
    MESSAGE_BOX_WARNING,  ///< Failures and errors: network faults, invalid orders, save/load problems.
    MESSAGE_BOX_STYLE_COUNT
};

/**
 * \brief Selects how a message reaches the player.
 */
enum MessageBoxMode : uint8_t {
    MESSAGE_BOX_MODELESS,  ///< Paints the in-game message box and returns at once; the caller keeps running.
    MESSAGE_BOX_MODAL,     ///< Opens a WINDOW_MODAL dialog that runs its own event loop until dismissed.
};

void MessageManager_AddMessage(const char* text, ResourceID id);
/**
 * \brief Logs a message with the unit and the place it is about (an alert) and shows it in the message box.
 *
 * \param kind The kind of the message for the filter of the Messages tab (item 113), derived from what the entry holds
 * when it is MESSAGE_KIND_DERIVE.
 */
void MessageManager_DrawMessage(const char* text, const MessageBoxStyle style, UnitInfo* unit, Point point,
                                MessageKind kind = MESSAGE_KIND_DERIVE);
void MessageManager_DrawMessage(const char* text, const MessageBoxStyle style, const MessageBoxMode mode,
                                bool center_align_text = false, bool save_to_log = false);
void MessageManager_DrawMessageBox();
void MessageManager_ClearMessageBox();
void MessageManager_DrawTextMessage(WindowInfo* window, uint8_t* buffer, int32_t width, int32_t left_margin,
                                    int32_t top_margin, char* text, int32_t color, bool screen_refresh);
void MessageManager_LoadMessageLogs(SmartFileReader& file);
void MessageManager_SaveMessageLogs(SmartFileWriter& file);
void MessageManager_ClearMessageLogs();

/**
 * \brief Generates color lookup tables for semi-transparent message box backgrounds using tileset-specific RGB weights
 * from World instance.
 *
 * \param world Pointer to fully loaded World instance.
 */
void MessageManager_BuildMessageBoxColorTables(const World* world);

class MessageLogEntry : public SmartObject {
    ResourceID id;
    char* text;
    SmartPointer<UnitInfo> unit;
    Point point;
    bool is_alert_message;
    /* not saved: a loaded entry derives its kind from what it holds, see MessageKinds_Derive() */
    MessageKind kind;
    /* the turn of the message (item 206), kept in the save extension "message_turns"; 0 when not known */
    int32_t turn{0};

public:
    /* \p team is the team whose log the entry is in */
    MessageLogEntry(SmartFileReader& file, uint16_t team);
    MessageLogEntry(const char* text, ResourceID id);
    MessageLogEntry(const char* text, UnitInfo* unit, Point point, MessageKind kind = MESSAGE_KIND_DERIVE);

    virtual ~MessageLogEntry();

    void FileSave(SmartFileWriter& file);

    UnitInfo* GetUnit() const;
    Point GetPosition() const;
    char* GetCStr() const;
    ResourceID GetIcon() const;
    MessageKind GetKind() const;
    int32_t GetTurn() const;
    void SetTurn(int32_t value);
    void Select();

    /* an alert has a position, the other entries do not */
    bool HasPosition() const;

    /* centers the map on the unit of the entry if it is alive and visible to the player, else on its place; does
     * nothing for an entry without a position
     */
    void GoTo() const;
};

extern bool MessageManager_MessageBox_IsActive;
extern uint32_t MessageManager_DrawCount; /* number of modeless messages drawn so far */
extern SmartList<MessageLogEntry> MessageManager_TeamMessageLog[PLAYER_TEAM_MAX - 1];

/* item 206: the turns of the messages of all logs for the save extension "message_turns" (one array of turns per team,
 * in the order of the log), and back; a log whose count does not match keeps no turns
 */
[[nodiscard]] std::string MessageManager_SaveTurns();
void MessageManager_LoadTurns(const std::string& text);

#endif /* MESSAGE_MANAGER_HPP */
