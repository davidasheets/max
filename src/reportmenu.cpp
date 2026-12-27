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

#include "reportmenu.hpp"

#include <algorithm>
#include <array>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "economyreport.hpp"
#include "game_manager.hpp"
#include "gfx.hpp"
#include "helpmenu.hpp"
#include "menu.hpp"
#include "message_manager.hpp"
#include "messagekinds.hpp"
#include "mouseevent.hpp"
#include "mousewheel.hpp"
#include "remote.hpp"
#include "reportstats.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "text.hpp"
#include "timer.h"
#include "unit.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"
#include "window.hpp"
#include "window_manager.hpp"

enum {
    REPORT_TYPE_UNITS,
    REPORT_TYPE_CASUALTIES,
    REPORT_TYPE_SCORE,
    REPORT_TYPE_MESSAGES,
    REPORT_TYPE_ECONOMY,
};

static void ReportMenu_OnClick_Units(ButtonID bid, intptr_t value);

/* item 206: the width of the turn column of the Messages tab, 0 while it is switched off ("message_turn_column") */
static int32_t ReportMenu_GetTurnColumnWidth() {
    return ResourceManager_GetSettings()->GetNumericValue("message_turn_column", 1) != 0 ? 26 : 0;
}
static void ReportMenu_OnClick_Casualties(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_Score(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_Messages(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_Economy(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_PAirUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_RAirUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_PLandUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_RLandUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_PSeaUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_RSeaUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_PStationaryUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_RStationaryUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_PProductionUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_RProductionUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_PCombatUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_RCombatUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_PDamagedUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_RDamagedUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_PStealthyUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_RStealthyUnits(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_Up(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_Down(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_Help(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_PMessageKind(ButtonID bid, intptr_t value);
static void ReportMenu_OnClick_RMessageKind(ButtonID bid, intptr_t value);

static bool ReportMenu_ButtonState_AirUnits = true;
static bool ReportMenu_ButtonState_LandUnits = true;
static bool ReportMenu_ButtonState_SeaUnits = true;
static bool ReportMenu_ButtonState_StationaryUnits = true;
static bool ReportMenu_ButtonState_ProductionUnits = false;
static bool ReportMenu_ButtonState_CombatUnits = false;
static bool ReportMenu_ButtonState_DamagedUnits = false;
static bool ReportMenu_ButtonState_StealthyUnits = false;
static int32_t ReportMenu_LastTab = REPORT_TYPE_UNITS;

static const ColorIndex ReportMenu_TeamColors[PLAYER_TEAM_MAX] = {
    COLOR_RED, COLOR_GREEN, COLOR_BLUE, 0xA9, COLOR_YELLOW, COLOR_CHROME_YELLOW, 45, 241, 0xFF};

/* the number of teams in the game, the report columns were laid out for 4 */
static int32_t ReportMenu_GetTeamCount() {
    int32_t count{0};

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE) {
            ++count;
        }
    }

    return count;
}

/* The rows of the economy tab that can be shown as a chart: the five resource rows, the six unit counts and
 * what the turns left unused (item 342).
 */
enum {
    ECONOMY_ROW_MATERIAL,
    ECONOMY_ROW_FUEL,
    ECONOMY_ROW_GOLD,
    ECONOMY_ROW_POWER,
    ECONOMY_ROW_WORKERS,
    ECONOMY_ROW_TURRETS,
    ECONOMY_ROW_COMBAT_UNITS,
    ECONOMY_ROW_BUILDERS,
    ECONOMY_ROW_SUPPORT_UNITS,
    ECONOMY_ROW_AIR_UNITS,
    ECONOMY_ROW_SEA_UNITS,
    ECONOMY_ROW_IDLE_BUILDERS,
    ECONOMY_ROW_IDLE_FACTORIES,
    ECONOMY_ROW_RAW_LOST,
    ECONOMY_ROW_FUEL_LOST,
    ECONOMY_ROW_COUNT,
    ECONOMY_RESOURCE_ROW_COUNT = ECONOMY_ROW_TURRETS
};

/* the four columns of a resource row: now, used, maximum now-side, maximum used-side */
static const int32_t ReportMenu_EconomyResourceMetrics[ECONOMY_RESOURCE_ROW_COUNT][4] = {
    {ECONOMY_RAW_MINED, ECONOMY_RAW_USED, ECONOMY_RAW_MAX_MINED, ECONOMY_RAW_MAX_USED},
    {ECONOMY_FUEL_MINED, ECONOMY_FUEL_USED, ECONOMY_FUEL_MAX_MINED, ECONOMY_FUEL_MAX_USED},
    {ECONOMY_GOLD_MINED, ECONOMY_GOLD_USED, ECONOMY_GOLD_MAX_MINED, ECONOMY_GOLD_MAX_USED},
    {ECONOMY_POWER_GENERATED, ECONOMY_POWER_USED, ECONOMY_POWER_MAX_GENERATED, ECONOMY_POWER_MAX_USED},
    {ECONOMY_WORKERS_AVAILABLE, ECONOMY_WORKERS_USED, ECONOMY_WORKERS_MAX_AVAILABLE, ECONOMY_WORKERS_NEEDED}};

static const int32_t ReportMenu_EconomyUnitMetrics[ECONOMY_ROW_COUNT - ECONOMY_RESOURCE_ROW_COUNT] = {
    ECONOMY_TURRETS,       ECONOMY_COMBAT_UNITS, ECONOMY_BUILDERS,
    ECONOMY_SUPPORT_UNITS, ECONOMY_AIR_UNITS,    ECONOMY_SEA_UNITS,
    ECONOMY_IDLE_BUILDERS, ECONOMY_IDLE_FACTORIES, ECONOMY_RAW_LOST,
    ECONOMY_FUEL_LOST};

/* the colours of the four lines of a resource chart, and of the legend */
static const ColorIndex ReportMenu_EconomySeriesColors[4] = {COLOR_GREEN, COLOR_RED, COLOR_YELLOW, 0xA2};

static const char* ReportMenu_GetEconomyRowLabel(int32_t row) {
    switch (row) {
        case ECONOMY_ROW_MATERIAL:
            return _(d7ad);
        case ECONOMY_ROW_FUEL:
            return _(d7ae);
        case ECONOMY_ROW_GOLD:
            return _(d7af);
        case ECONOMY_ROW_POWER:
            return _(d7b0);
        case ECONOMY_ROW_WORKERS:
            return _(d7b1);
        case ECONOMY_ROW_TURRETS:
            return _(d7bb);
        case ECONOMY_ROW_COMBAT_UNITS:
            return _(d7bc);
        case ECONOMY_ROW_BUILDERS:
            return _(d7bd);
        case ECONOMY_ROW_SUPPORT_UNITS:
            return _(d7be);
        case ECONOMY_ROW_AIR_UNITS:
            return _(d7bf);
        case ECONOMY_ROW_IDLE_BUILDERS:
            return _(dfbc);
        case ECONOMY_ROW_IDLE_FACTORIES:
            return _(dfbd);
        case ECONOMY_ROW_RAW_LOST:
            return _(dfbe);
        case ECONOMY_ROW_FUEL_LOST:
            return _(dfbf);
        default:
            return _(d7c0);
    }
}

/* the name of a column (line) of a resource row */
static const char* ReportMenu_GetEconomySeriesLabel(int32_t row, int32_t column) {
    switch (column) {
        case 0:
            return row == ECONOMY_ROW_POWER ? _(d7b6) : row == ECONOMY_ROW_WORKERS ? _(d7b8) : _(d7b2);
        case 1:
            return _(d7b3);
        case 2:
            return row == ECONOMY_ROW_POWER ? _(d7b7) : row == ECONOMY_ROW_WORKERS ? _(d7b9) : _(d7b4);
        default:
            return row == ECONOMY_ROW_WORKERS ? _(d7ba) : _(d7b5);
    }
}

/* One line of the economy table. The lines are built when the table is drawn, scrolling moves over them. */
struct EconomyLine {
    enum Type { HEADER, SECTION, ROW, UNITS, NOTE, BLANK };

    Type type{BLANK};
    std::string text;
    std::string text2;
    std::array<int32_t, 4> values{};
    std::array<ColorIndex, 4> colors{};
    ColorIndex color{0xA2};
    /* the chart a click on the line (left, right half) opens, -1 for none */
    std::array<int32_t, 2> chart_rows{-1, -1};
};

/* the number of turns the graphs show, and the pixel scale of a turn: 60 turns fit the width of the graph */
static constexpr int32_t ReportMenu_GraphTurns = 60;

/* The frame of a graph with the turns on the x axis: the axes, the numbers at the axes and the mark of the current
 * turn. The graph area is (x1, y1) to (x2, y2), max_value is the number at the top of the y axis. */
static void ReportMenu_DrawGraphFrame(WindowInfo& window, int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                                      int32_t max_value) {
    const int32_t width = x2 - x1;
    const int32_t height = y2 - y1;
    int32_t y_min = GameManager_TurnCounter - 49;
    const int32_t y_max = GameManager_TurnCounter + 10;

    draw_line(window.buffer, window.width, x1 - 2, y1, x1 - 2, y2 + 2, COLOR_YELLOW);
    draw_line(window.buffer, window.width, x1 - 2, y2 + 2, x2 - 1, y2 + 2, COLOR_YELLOW);

    for (int32_t i = 0; i <= 10; ++i) {
        ReportStats_DrawNumber(
            &window.buffer[x1 - 4 + (y2 - ((((max_value * i) / 10) * height) / max_value) - 10) * window.width],
            (max_value * i) / 10, 34, window.width, 0x04);
    }

    if (y_min < 1) {
        y_min = 1;
    }

    {
        int32_t index;

        index = (y_min - GameManager_TurnCounter) / 10;
        index = index * 10 + GameManager_TurnCounter;

        const int32_t tick_uly = y2 + 4;

        while (index <= y_max) {
            ReportStats_DrawNumber(
                &window.buffer[((index - y_min) * width) / ReportMenu_GraphTurns + x1 + tick_uly * window.width], index,
                34, window.width, 0x04);
            index += 10;
        }
    }

    if (y_min != GameManager_TurnCounter) {
        const int32_t turn_ulx = (((GameManager_TurnCounter - y_min) * width) / ReportMenu_GraphTurns) + x1;

        draw_line(window.buffer, window.width, turn_ulx, y1, turn_ulx, y2, 0xD7);
    }
}

/* the debug view shows the economy of any team, never in network games */
static bool ReportMenu_IsEconomyDebugView() {
    return !Remote_IsNetworkGame && (GameManager_MaxSpy || GameManager_AllVisible);
}

class MessageLine : public SmartObject {
    SmartPointer<MessageLogEntry> message;
    SmartString string;

public:
    MessageLine(MessageLogEntry* message, SmartString string);
    ~MessageLine();

    const char* GetCStr() const;
    MessageLogEntry* GetMessage() const;
};

class ReportMenu : public Window {
    char radio_button_index;
    const std::array<const char*, PLAYER_TEAM_MAX> ReportMenu_TeamNames = menu_get_team_names();

    SmartArray<UnitInfo> units;
    SmartObjectArray<ResourceID> unit_types;
    SmartArray<MessageLine> message_lines;

    SmartPointer<MessageLogEntry> selected_message;

    /* the filter of the Messages tab (item 113): the kinds shown, the height of the row of switches above the lines
     * (0 without the filter), the last click on a message and whether closing the screen centers the map on the
     * selected message instead of selecting its unit
     */
    bool message_filter_enabled;
    uint32_t message_kind_mask;
    int32_t message_bar_height;
    MessageLogEntry* message_click_entry;
    uint64_t message_click_time;
    bool goto_on_exit;

    int64_t row_counts[4];
    int64_t row_indices[4];

    std::vector<EconomyLine> economy_lines;
    int32_t economy_line_height;
    int32_t economy_split_x;
    int32_t economy_chart_row;
    uint16_t economy_team;
    bool economy_chart;

    bool active_units[UNIT_END];

    bool exit_loop;

    Button* button_units;
    Button* button_casulties;
    Button* button_score;
    Button* button_messages;
    Button* button_economy;
    Button* button_air_units;
    Button* button_land_units;
    Button* button_sea_units;
    Button* button_stationary_units;
    Button* button_production_units;
    Button* button_combat_units;
    Button* button_damaged_units;
    Button* button_stealthy_units;
    Button* button_up;
    Button* button_down;
    Button* button_done;
    Button* button_help;
    Button* button_message_kinds[MESSAGE_KIND_COUNT];

    Image* report_screen_image;

    friend void ReportMenu_OnClick_Units(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_Casualties(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_Score(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_Messages(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_Economy(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_PAirUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_RAirUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_PLandUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_RLandUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_PSeaUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_RSeaUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_PStationaryUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_RStationaryUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_PProductionUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_RProductionUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_PCombatUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_RCombatUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_PDamagedUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_RDamagedUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_PStealthyUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_RStealthyUnits(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_Up(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_Down(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_Help(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_PMessageKind(ButtonID bid, intptr_t value);
    friend void ReportMenu_OnClick_RMessageKind(ButtonID bid, intptr_t value);

    void DrawUnits();
    void DrawCasualties();
    void DrawScores();
    void DrawMessages();
    void DrawEconomy();
    void DrawEconomyTable();
    void DrawEconomyChart();
    void BuildEconomyLines();
    void SelectEconomy(Point point);
    void SelectUnit(int64_t index);
    void SelectUnit(Point point);

    static int64_t GetWorkingEcoSphereCount(uint16_t team);
    static void UpdateSelectedUnitStatus(UnitInfo* unit, WindowInfo* window, int32_t ulx, int32_t uly, int32_t width,
                                         int32_t height);

    void AddUnits(SmartList<UnitInfo>* unit_list);
    int64_t GetSelectedUnitIndex();
    int64_t GetMessageIndex(MessageLogEntry* message);
    int64_t GetNextMessageIndex(MessageLogEntry* message);
    void SelectMessage(MessageLogEntry* message);
    void SelectMessage(Point point);
    void ScrollToMessage(MessageLogEntry* message);
    void DrawMessageFilter(WindowInfo* window);
    bool GetMessageFilterRect(int32_t kind, Rect* bounds);
    void SetMessageKind(ButtonID bid, bool shown);
    void UpdateMessageButtons();
    void MessageUp();
    void MessageDown();

public:
    ReportMenu();
    ~ReportMenu();

    void Run();
    void UpdateStatistics();
    void InitMessages();
    void Draw(bool draw_to_screen);
};

MessageLine::MessageLine(MessageLogEntry* message, SmartString string) : message(message), string(string) {}

MessageLine::~MessageLine() {}

const char* MessageLine::GetCStr() const { return string.GetCStr(); }

MessageLogEntry* MessageLine::GetMessage() const { return message.Get(); }

void ReportMenu_Menu() { ReportMenu().Run(); }

ReportMenu::ReportMenu() : Window(REP_FRME, GameManager_GetDialogWindowCenterMode()), units(10) {
    Rect bounds;
    WindowInfo window;
    ButtonID button_list[5];

    rect_init(&bounds, 0, 0, 90, 23);

    mouse_hide();

    Add(false);
    FillWindowInfo(&window);

    report_screen_image = new (std::nothrow) Image(20, 17, 459, 448);
    report_screen_image->Copy(&window);

    Text_SetFont(GNW_TEXT_FONT_5);

    row_counts[0] = report_screen_image->GetHeight() / 50;
    row_counts[1] = (report_screen_image->GetHeight() - 20) / 40;
    row_counts[2] = (report_screen_image->GetHeight() - 12) / Text_GetHeight();
    row_counts[3] = row_counts[2];

    message_filter_enabled = ResourceManager_GetSettings()->GetNumericValue("message_filter", 1) != 0;
    message_kind_mask = message_filter_enabled
                            ? MessageKinds_Sanitize(
                                  ResourceManager_GetSettings()->GetNumericValue("message_filter_mask",
                                                                                 MESSAGE_KIND_MASK_ALL),
                                  ResourceManager_GetSettings()->GetNumericValue("message_filter_kinds", 4))
                            : MESSAGE_KIND_MASK_ALL;
    message_bar_height = message_filter_enabled ? 2 * Text_GetHeight() : 0;
    message_click_entry = nullptr;
    message_click_time = 0;
    goto_on_exit = false;

    /* the row of switches takes the place of the first lines of the list */
    row_counts[2] = (report_screen_image->GetHeight() - 12 - message_bar_height) / Text_GetHeight();

    row_indices[0] = 0;
    row_indices[1] = 0;
    row_indices[2] = 0;
    row_indices[3] = 0;

    economy_line_height = Text_GetHeight() + 2;
    economy_split_x = 0;
    economy_chart_row = 0;
    economy_team = GameManager_PlayerTeam;
    economy_chart = false;

    /* without the Economy tab the four tabs of the original screen keep their original places */
    const bool economy_tab = ResourceManager_GetSettings()->GetNumericValue("economy_report") != 0;

    button_units = new (std::nothrow) Button(DPTMNUUP, DPTMNUDN, 509, 71);
    button_units->SetFlags(0x01);
    button_units->Copy(window.id);
    button_units->SetCaption(_(9fb6), &bounds);
    button_units->SetPFunc(&ReportMenu_OnClick_Units, reinterpret_cast<intptr_t>(this));
    button_units->SetSfx(MBUTT0);
    button_units->RegisterButton(window.id);

    button_casulties = new (std::nothrow) Button(DPTMNUUP, DPTMNUDN, 509, economy_tab ? 96 : 100);
    button_casulties->SetFlags(0x01);
    button_casulties->Copy(window.id);
    button_casulties->SetCaption(_(8787), &bounds);
    button_casulties->SetPFunc(&ReportMenu_OnClick_Casualties, reinterpret_cast<intptr_t>(this));
    button_casulties->SetSfx(MBUTT0);
    button_casulties->RegisterButton(window.id);

    button_score = new (std::nothrow) Button(DPTMNUUP, DPTMNUDN, 509, economy_tab ? 121 : 129);
    button_score->SetFlags(0x01);
    button_score->Copy(window.id);
    button_score->SetCaption(_(38e5), &bounds);
    button_score->SetPFunc(&ReportMenu_OnClick_Score, reinterpret_cast<intptr_t>(this));
    button_score->SetSfx(MBUTT0);
    button_score->RegisterButton(window.id);

    button_messages = new (std::nothrow) Button(DPTMNUUP, DPTMNUDN, 509, economy_tab ? 146 : 158);
    button_messages->SetFlags(0x01);
    button_messages->Copy(window.id);
    button_messages->SetCaption(_(04d7), &bounds);
    button_messages->SetPFunc(&ReportMenu_OnClick_Messages, reinterpret_cast<intptr_t>(this));
    button_messages->SetSfx(MBUTT0);
    button_messages->RegisterButton(window.id);

    button_economy = nullptr;

    if (economy_tab) {
        button_economy = new (std::nothrow) Button(DPTMNUUP, DPTMNUDN, 509, 171);
        button_economy->SetFlags(0x01);
        button_economy->Copy(window.id);
        button_economy->SetCaption(_(d7aa), &bounds);
        button_economy->SetPFunc(&ReportMenu_OnClick_Economy, reinterpret_cast<intptr_t>(this));
        button_economy->SetSfx(MBUTT0);
        button_economy->RegisterButton(window.id);
    }

    button_list[0] = button_units->GetId();
    button_list[1] = button_casulties->GetId();
    button_list[2] = button_score->GetId();
    button_list[3] = button_messages->GetId();

    if (button_economy) {
        button_list[4] = button_economy->GetId();
    }

    win_group_radio_buttons(button_economy ? 5 : 4, button_list);

    /* the switches of the kinds of message, shown on the Messages tab only (item 113) */
    for (int32_t kind = 0; kind < MESSAGE_KIND_COUNT; ++kind) {
        Rect kind_bounds;

        button_message_kinds[kind] = nullptr;

        if (message_filter_enabled && GetMessageFilterRect(kind, &kind_bounds)) {
            Button* kind_button = new (std::nothrow) Button(UNCHKED, CHECKED, kind_bounds.ulx, kind_bounds.uly);

            kind_button->SetFlags(0x01);
            kind_button->Copy(window.id);
            kind_button->CopyDisabled(&window);
            kind_button->SetPFunc(&ReportMenu_OnClick_PMessageKind, reinterpret_cast<intptr_t>(this));
            kind_button->SetRFunc(&ReportMenu_OnClick_RMessageKind, reinterpret_cast<intptr_t>(this));
            kind_button->SetSfx(MBUTT0);
            kind_button->RegisterButton(window.id);
            kind_button->SetRestState((message_kind_mask & (1u << kind)) != 0);
            kind_button->Disable(false);

            button_message_kinds[kind] = kind_button;
        }
    }

    Text_TextLine(&window, _(bbb4), 497, 206, 140);

    button_air_units = new (std::nothrow) Button(UNCHKED, CHECKED, 496, 218);
    button_air_units->SetFlags(0x01);
    button_air_units->Copy(window.id);
    button_air_units->SetPFunc(&ReportMenu_OnClick_PAirUnits, reinterpret_cast<intptr_t>(this));
    button_air_units->SetRFunc(&ReportMenu_OnClick_RAirUnits, reinterpret_cast<intptr_t>(this));
    button_air_units->SetSfx(MBUTT0);
    button_air_units->RegisterButton(window.id);

    Text_TextLine(&window, _(2ecc), 517, 220, 120);

    button_land_units = new (std::nothrow) Button(UNCHKED, CHECKED, 496, 236);
    button_land_units->SetFlags(0x01);
    button_land_units->Copy(window.id);
    button_land_units->SetPFunc(&ReportMenu_OnClick_PLandUnits, reinterpret_cast<intptr_t>(this));
    button_land_units->SetRFunc(&ReportMenu_OnClick_RLandUnits, reinterpret_cast<intptr_t>(this));
    button_land_units->SetSfx(MBUTT0);
    button_land_units->RegisterButton(window.id);

    Text_TextLine(&window, _(4a3b), 517, 238, 120);

    button_sea_units = new (std::nothrow) Button(UNCHKED, CHECKED, 496, 254);
    button_sea_units->SetFlags(0x01);
    button_sea_units->Copy(window.id);
    button_sea_units->SetPFunc(&ReportMenu_OnClick_PSeaUnits, reinterpret_cast<intptr_t>(this));
    button_sea_units->SetRFunc(&ReportMenu_OnClick_RSeaUnits, reinterpret_cast<intptr_t>(this));
    button_sea_units->SetSfx(MBUTT0);
    button_sea_units->RegisterButton(window.id);

    Text_TextLine(&window, _(1c43), 517, 256, 120);

    button_stationary_units = new (std::nothrow) Button(UNCHKED, CHECKED, 496, 272);
    button_stationary_units->SetFlags(0x01);
    button_stationary_units->Copy(window.id);
    button_stationary_units->SetPFunc(&ReportMenu_OnClick_PStationaryUnits, reinterpret_cast<intptr_t>(this));
    button_stationary_units->SetRFunc(&ReportMenu_OnClick_RStationaryUnits, reinterpret_cast<intptr_t>(this));
    button_stationary_units->SetSfx(MBUTT0);
    button_stationary_units->RegisterButton(window.id);

    Text_TextLine(&window, _(4393), 517, 274, 120);

    Text_TextLine(&window, _(28d5), 497, 298, 140);

    button_production_units = new (std::nothrow) Button(UNCHKED, CHECKED, 496, 312);
    button_production_units->SetFlags(0x01);
    button_production_units->Copy(window.id);
    button_production_units->SetPFunc(&ReportMenu_OnClick_PProductionUnits, reinterpret_cast<intptr_t>(this));
    button_production_units->SetRFunc(&ReportMenu_OnClick_RProductionUnits, reinterpret_cast<intptr_t>(this));
    button_production_units->SetSfx(MBUTT0);
    button_production_units->RegisterButton(window.id);

    Text_TextLine(&window, _(929b), 517, 314, 120);

    button_combat_units = new (std::nothrow) Button(UNCHKED, CHECKED, 496, 330);
    button_combat_units->SetFlags(0x01);
    button_combat_units->Copy(window.id);
    button_combat_units->SetPFunc(&ReportMenu_OnClick_PCombatUnits, reinterpret_cast<intptr_t>(this));
    button_combat_units->SetRFunc(&ReportMenu_OnClick_RCombatUnits, reinterpret_cast<intptr_t>(this));
    button_combat_units->SetSfx(MBUTT0);
    button_combat_units->RegisterButton(window.id);

    Text_TextLine(&window, _(1f97), 517, 332, 120);

    button_damaged_units = new (std::nothrow) Button(UNCHKED, CHECKED, 496, 348);
    button_damaged_units->SetFlags(0x01);
    button_damaged_units->Copy(window.id);
    button_damaged_units->SetPFunc(&ReportMenu_OnClick_PDamagedUnits, reinterpret_cast<intptr_t>(this));
    button_damaged_units->SetRFunc(&ReportMenu_OnClick_RDamagedUnits, reinterpret_cast<intptr_t>(this));
    button_damaged_units->SetSfx(MBUTT0);
    button_damaged_units->RegisterButton(window.id);

    Text_TextLine(&window, _(045b), 517, 350, 120);

    button_stealthy_units = new (std::nothrow) Button(UNCHKED, CHECKED, 496, 366);
    button_stealthy_units->SetFlags(0x01);
    button_stealthy_units->Copy(window.id);
    button_stealthy_units->SetPFunc(&ReportMenu_OnClick_PStealthyUnits, reinterpret_cast<intptr_t>(this));
    button_stealthy_units->SetRFunc(&ReportMenu_OnClick_RStealthyUnits, reinterpret_cast<intptr_t>(this));
    button_stealthy_units->SetSfx(MBUTT0);
    button_stealthy_units->RegisterButton(window.id);

    Text_TextLine(&window, _(e5ae), 517, 368, 120);

    button_up = new (std::nothrow) Button(DPTUP_UP, DPTUP_DN, 487, 426);
    button_up->CopyUpDisabled(DPTUP_X);
    button_up->Copy(window.id);
    button_up->SetRFunc(&ReportMenu_OnClick_Up, reinterpret_cast<intptr_t>(this));
    button_up->SetSfx(MBUTT0);
    button_up->RegisterButton(window.id);

    button_down = new (std::nothrow) Button(DPTDN_UP, DPTDN_DN, 516, 426);
    button_down->CopyUpDisabled(DPTDN_X);
    button_down->Copy(window.id);
    button_down->SetRFunc(&ReportMenu_OnClick_Down, reinterpret_cast<intptr_t>(this));
    button_down->SetSfx(MBUTT0);
    button_down->RegisterButton(window.id);

    button_done = new (std::nothrow) Button(DPTMNUUP, DPTMNUDN, 509, 398);
    button_done->Copy(window.id);
    button_done->SetCaption(_(64cf), &bounds);
    button_done->SetRValue(GNW_KB_KEY_ESCAPE);
    button_done->SetSfx(MBUTT0);
    button_done->RegisterButton(window.id);

    button_help = new (std::nothrow) Button(DPTHP_UP, DPTHP_DN, 543, 427);
    button_help->SetRFunc(&ReportMenu_OnClick_Help, reinterpret_cast<intptr_t>(this));
    button_help->SetSfx(MBUTT0);
    button_help->RegisterButton(window.id);

    radio_button_index = ReportMenu_LastTab;

    if (radio_button_index < REPORT_TYPE_UNITS || radio_button_index > REPORT_TYPE_ECONOMY ||
        (radio_button_index == REPORT_TYPE_ECONOMY && button_economy == nullptr)) {
        radio_button_index = REPORT_TYPE_UNITS;
    }

    UpdateStatistics();
    InitMessages();
    Draw(true);

    switch (radio_button_index) {
        case REPORT_TYPE_CASUALTIES:
            button_casulties->SetRestState(true);
            break;
        case REPORT_TYPE_SCORE:
            button_score->SetRestState(true);
            break;
        case REPORT_TYPE_MESSAGES:
            button_messages->SetRestState(true);
            break;
        case REPORT_TYPE_ECONOMY:
            if (button_economy) {
                button_economy->SetRestState(true);
            } else {
                button_units->SetRestState(true);
            }
            break;
        default:
            button_units->SetRestState(true);
            break;
    }
    button_air_units->SetRestState(ReportMenu_ButtonState_AirUnits);
    button_land_units->SetRestState(ReportMenu_ButtonState_LandUnits);
    button_sea_units->SetRestState(ReportMenu_ButtonState_SeaUnits);
    button_stationary_units->SetRestState(ReportMenu_ButtonState_StationaryUnits);

    button_production_units->SetRestState(ReportMenu_ButtonState_ProductionUnits);
    button_combat_units->SetRestState(ReportMenu_ButtonState_CombatUnits);
    button_damaged_units->SetRestState(ReportMenu_ButtonState_DamagedUnits);
    button_stealthy_units->SetRestState(ReportMenu_ButtonState_StealthyUnits);

    mouse_show();
}

ReportMenu::~ReportMenu() {
    ReportMenu_LastTab = radio_button_index;

    delete report_screen_image;
    delete button_units;
    delete button_casulties;
    delete button_score;
    delete button_messages;
    delete button_economy;
    delete button_air_units;
    delete button_land_units;
    delete button_sea_units;
    delete button_stationary_units;
    delete button_production_units;
    delete button_combat_units;
    delete button_damaged_units;
    delete button_stealthy_units;
    delete button_up;
    delete button_down;
    delete button_done;
    delete button_help;

    for (auto* kind_button : button_message_kinds) {
        delete kind_button;
    }
}

void ReportMenu::Run() {
    SmartPointer<UnitInfo> selected_unit(GameManager_SelectedUnit);
    int32_t key;
    MouseEvent mouse_event;
    int64_t index;

    if (Remote_IsNetworkGame) {
        GameManager_ProcessState(false);

    } else {
        GameManager_DrawTurnTimer(GameManager_TurnTimerValue, true);
    }

    exit_loop = false;

    MouseWheel_Reset();

    while (!exit_loop) {
        key = get_input();

        {
            /* the wheel does what the up and down arrows do (the message log moves like the up and down keys) */
            const int32_t notches = MouseWheel_TakeNotches();

            if (notches != 0 && MouseWheel_IsOver(ulx, uly, width, height)) {
                for (int32_t count = std::abs(notches); count > 0; --count) {
                    if (radio_button_index == REPORT_TYPE_MESSAGES) {
                        if (notches > 0) {
                            MessageUp();

                        } else {
                            MessageDown();
                        }

                    } else if (notches > 0) {
                        ReportMenu_OnClick_Up(0, reinterpret_cast<intptr_t>(this));

                    } else {
                        ReportMenu_OnClick_Down(0, reinterpret_cast<intptr_t>(this));
                    }
                }
            }
        }

        if (MouseEvent::PopFront(mouse_event) && mouse_event.buttons == MOUSE_PRESS_LEFT) {
            mouse_event.point.x -= ulx;
            mouse_event.point.y -= uly;

            if (mouse_event.point.x >= report_screen_image->GetULX() &&
                mouse_event.point.x <= report_screen_image->GetULX() + report_screen_image->GetWidth() &&
                mouse_event.point.y >= report_screen_image->GetULY() &&
                mouse_event.point.y <= report_screen_image->GetULY() + report_screen_image->GetHeight()) {
                switch (radio_button_index) {
                    case REPORT_TYPE_UNITS: {
                        SelectUnit(mouse_event.point);
                    } break;

                    case REPORT_TYPE_MESSAGES: {
                        SelectMessage(mouse_event.point);
                    } break;

                    case REPORT_TYPE_ECONOMY: {
                        SelectEconomy(mouse_event.point);
                    } break;
                }
            }
        }

        switch (key) {
            case GNW_KB_KEY_SHIFT_DIVIDE: {
                HelpMenu_Menu("REPORTS_SETUP", WINDOW_MAIN_WINDOW);
            } break;

            case GNW_KB_KEY_UP: {
                if (radio_button_index == REPORT_TYPE_UNITS) {
                    index = GetSelectedUnitIndex();

                    if (index > 0) {
                        SelectUnit(index - 1);
                    }

                } else if (radio_button_index == REPORT_TYPE_MESSAGES) {
                    MessageUp();
                }
            } break;

            case GNW_KB_KEY_DOWN: {
                if (radio_button_index == REPORT_TYPE_UNITS) {
                    index = GetSelectedUnitIndex();

                    if (index >= 0 && index < static_cast<int64_t>(units.GetCount()) - 1) {
                        SelectUnit(index + 1);
                    }

                } else if (radio_button_index == REPORT_TYPE_MESSAGES) {
                    MessageDown();
                }
            } break;

            case GNW_KB_KEY_LALT_P: {
                PauseMenu_Menu();
            } break;

            case GNW_KB_KEY_ESCAPE:
            case GNW_KB_KEY_KP_ENTER: {
                exit_loop = true;
            } break;
        }

        if (Remote_IsNetworkGame) {
            GameManager_ProcessState(false, false);
        }

        if (GameManager_RequestMenuExit) {
            exit_loop = true;
        }
    }

    MouseWheel_Reset();

    if (radio_button_index == REPORT_TYPE_MESSAGES && selected_message != nullptr) {
        if (goto_on_exit) {
            selected_message->GoTo();

        } else {
            selected_message->Select();
        }
    }

    if (selected_unit != GameManager_SelectedUnit) {
        GameManager_MenuUnitSelect(&*GameManager_SelectedUnit);

        if (GameManager_SelectedUnit != nullptr) {
            GameManager_UpdateMainMapView(MAP_VIEW_CENTER, GameManager_SelectedUnit->grid_x,
                                          GameManager_SelectedUnit->grid_y);
        }
    }

    if (Remote_IsNetworkGame) {
        GameManager_ProcessState(false);

    } else {
        Remote_PauseTimeStamp = timer_get();
    }
}

void ReportMenu::UpdateStatistics() {
    uint32_t unit_flags_mask;
    uint32_t unit_flags;

    unit_flags_mask = 0;

    memset(active_units, true, sizeof(active_units));

    active_units[ROAD] = false;
    active_units[CNCT_4W] = false;
    active_units[BLOCK] = false;
    active_units[WTRPLTFM] = false;
    active_units[BRIDGE] = false;

    if (ReportMenu_ButtonState_ProductionUnits) {
        memset(active_units, false, sizeof(active_units));

        active_units[CONSTRCT] = true;
        active_units[ENGINEER] = true;
        active_units[LIGHTPLT] = true;
        active_units[LANDPLT] = true;
        active_units[AIRPLT] = true;
        active_units[SHIPYARD] = true;
        active_units[TRAINHAL] = true;
    }

    if (ReportMenu_ButtonState_CombatUnits) {
        for (int32_t unit_type = 0; unit_type < UNIT_END; ++unit_type) {
            if (!UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[GameManager_PlayerTeam],
                                                   static_cast<ResourceID>(unit_type))
                     ->GetAttribute(ATTRIB_ATTACK)) {
                active_units[unit_type] = false;
            }
        }
    }

    if (ReportMenu_ButtonState_StealthyUnits) {
        for (int32_t unit_type = 0; unit_type < UNIT_END; ++unit_type) {
            if (unit_type != SUBMARNE && unit_type != COMMANDO) {
                active_units[unit_type] = false;
            }
        }
    }

    if (ReportMenu_ButtonState_AirUnits) {
        unit_flags_mask |= MOBILE_AIR_UNIT;
    }

    if (ReportMenu_ButtonState_LandUnits) {
        unit_flags_mask |= MOBILE_LAND_UNIT;
    }

    if (ReportMenu_ButtonState_SeaUnits) {
        unit_flags_mask |= MOBILE_SEA_UNIT;
    }

    if (ReportMenu_ButtonState_StationaryUnits) {
        unit_flags_mask |= STATIONARY;
    }

    for (int32_t unit_type = 0; unit_type < UNIT_END; ++unit_type) {
        unit_flags = ResourceManager_GetUnit(static_cast<ResourceID>(unit_type)).GetFlags();

        if (!(unit_flags & SELECTABLE) || (unit_flags & GROUND_COVER) || !(unit_flags & unit_flags_mask)) {
            active_units[unit_type] = false;
        }
    }

    units.Release();

    AddUnits(&UnitsManager_MobileLandSeaUnits);
    AddUnits(&UnitsManager_MobileAirUnits);
    AddUnits(&UnitsManager_StationaryUnits);

    row_indices[0] = GetSelectedUnitIndex();

    if (row_indices[0] > units.GetCount() - row_counts[0]) {
        row_indices[0] = units.GetCount() - row_counts[0];
    }

    if (row_indices[0] < 0) {
        row_indices[0] = 0;
    }

    unit_types.Clear();

    {
        int32_t team;
        ResourceID type;

        for (int32_t unit_type = 0; unit_type < UNIT_END; ++unit_type) {
            if (active_units[unit_type]) {
                for (team = PLAYER_TEAM_RED;
                     (team < PLAYER_TEAM_MAX - 1) && !UnitsManager_TeamInfo[team].casualties[unit_type]; ++team) {
                }

                if (team < PLAYER_TEAM_MAX - 1) {
                    type = static_cast<ResourceID>(unit_type);

                    unit_types.PushBack(&type);
                }
            }
        }
    }

    row_indices[1] = 0;
}

void ReportMenu::InitMessages() {
    int32_t row_limit;
    int32_t row_count;
    SmartString* rows;
    bool skip_new_paragraph;

    skip_new_paragraph = true;
    row_limit = (Text_GetHeight() + 31) / Text_GetHeight();

    message_lines.Release();

    Text_SetFont(GNW_TEXT_FONT_5);

    for (auto it = MessageManager_TeamMessageLog[GameManager_PlayerTeam].Begin(),
              it_end = MessageManager_TeamMessageLog[GameManager_PlayerTeam].End();
         it != it_end; ++it) {
        if (!MessageKinds_IsShown(message_kind_mask, (*it).GetKind())) {
            continue;
        }

        rows = Text_SplitText((*it).GetCStr(), 100,
                              report_screen_image->GetWidth() - 95 - ReportMenu_GetTurnColumnWidth(), &row_count);

        if (rows) {
            if (!skip_new_paragraph) {
                message_lines.Insert(new (std::nothrow) MessageLine(nullptr, SmartString()));
            }

            skip_new_paragraph = false;

            for (int32_t i = 0; i < (row_limit - row_count) / 2; ++i) {
                message_lines.Insert(new (std::nothrow) MessageLine(it->Get(), SmartString()));
            }

            for (int32_t i = 0; i < row_count; ++i) {
                message_lines.Insert(new (std::nothrow) MessageLine(it->Get(), rows[i]));
            }

            for (int32_t i = ((row_limit - row_count) / 2) + row_count; i < row_limit; ++i) {
                message_lines.Insert(new (std::nothrow) MessageLine(it->Get(), SmartString()));
            }

            delete[] rows;
        }
    }

    row_indices[2] = message_lines.GetCount() - row_counts[2];

    if (row_indices[2] < 0) {
        row_indices[2] = 0;
    }

    /* the selected message stays selected if it is still in the list (a change of the filter rebuilds the list) */
    if (selected_message != nullptr) {
        if (GetMessageIndex(&*selected_message) < static_cast<int64_t>(message_lines.GetCount())) {
            ScrollToMessage(&*selected_message);

        } else {
            selected_message = nullptr;
        }
    }
}

void ReportMenu::DrawUnits() {
    int64_t row_limit;
    int32_t window_ulx;
    int32_t window_uly;
    int64_t item_max;
    WindowInfo window;
    Rect bounds;
    char text[50];

    row_limit = report_screen_image->GetHeight() / row_counts[0];

    window_ulx = report_screen_image->GetULX();

    item_max = std::min(static_cast<int64_t>(units.GetCount()), row_counts[0] + row_indices[0]);

    FillWindowInfo(&window);

    window_uly = report_screen_image->GetULY() + (row_limit - 50) / 2;

    for (int64_t i = row_indices[0]; i < item_max; ++i) {
        ReportStats_DrawListItemIcon(window.buffer, window.width, units[i].GetUnitType(), GameManager_PlayerTeam,
                                     window_ulx + 16, window_uly + 25);

        units[i].GetDisplayName(text, sizeof(text));

        Text_SetFont(GNW_TEXT_FONT_5);

        Text_TextBox(window.buffer, window.width, text, window_ulx + 35, window_uly, 80, 50, 0xA2, false);

        bounds.ulx = window_ulx + 117;
        bounds.uly = window_uly;
        bounds.lrx = window_ulx + 260;
        bounds.lry = window_uly + 50;

        ReportStats_Draw(&units[i], window.id, &bounds);

        Text_SetFont(GNW_TEXT_FONT_5);

        Text_TextBox(window.buffer, window.width,
                     SmartString().Sprintf(10, "%i,%i", units[i].grid_x + 1, units[i].grid_y + 1).GetCStr(),
                     window_ulx + 265, window_uly, 40, 50, 0xA2, true);

        UpdateSelectedUnitStatus(&units[i], &window, window_ulx + 310, window_uly,
                                 report_screen_image->GetWidth() - 310, 50);

        if (GameManager_SelectedUnit == units[i]) {
            GameManager_DrawUnitSelector(window.buffer, window.width, window_ulx, window_uly + 9, window_ulx,
                                         window_uly + 9, window_ulx + 32, window_uly + 41,
                                         (units[i].flags & BUILDING) ? 0x40000 : 0x20000, units[i].flags & BUILDING);
        }

        window_uly += row_limit;
    }

    button_up->Enable(row_indices[0] > 0);
    button_down->Enable(row_indices[0] + row_counts[0] < units.GetCount());
}

void ReportMenu::DrawCasualties() {
    int32_t row_limit;
    int32_t window_ulx;
    int32_t window_uly;
    int64_t item_max;
    WindowInfo window;
    int32_t width;

    row_limit = (report_screen_image->GetHeight() - 20) / row_counts[1];

    window_ulx = report_screen_image->GetULX();

    item_max = std::min(static_cast<int64_t>(unit_types.GetCount()), row_counts[1] + row_indices[1]);

    FillWindowInfo(&window);

    Text_SetFont(GNW_TEXT_FONT_5);

    window_ulx += 145;

    width = (report_screen_image->GetWidth() - 145) / std::max(PLAYER_TEAM_LEGACY_COUNT, ReportMenu_GetTeamCount());

    /* the columns of more than 4 teams only have room for the colour names */
    const bool narrow_columns = ReportMenu_GetTeamCount() > PLAYER_TEAM_LEGACY_COUNT;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE) {
            Text_TextBox(window.buffer, window.width,
                         narrow_columns ? menu_get_team_color_name(team) : ReportMenu_TeamNames[team], window_ulx,
                         report_screen_image->GetULY(), width, Text_GetHeight() + 1, ReportMenu_TeamColors[team], true);
            window_ulx += width;
        }
    }

    window_uly = ((row_limit - 40) / 2) + report_screen_image->GetULY() + 20;

    for (int64_t i = row_indices[1]; i < item_max; ++i) {
        window_ulx = report_screen_image->GetULX();

        ReportStats_DrawListItem(window.buffer, window.width, *unit_types[i], window_ulx, window_uly, 140, 0xA2);

        window_ulx += 145;

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
            if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE) {
                ReportStats_DrawNumber(&window.buffer[window_ulx + (width / 2) + 15 + (window_uly + 11) * window.width],
                                       UnitsManager_TeamInfo[team].casualties[*unit_types[i]], (width / 2) + 15,
                                       window.width, ReportMenu_TeamColors[team]);
                window_ulx += width;
            }
        }

        window_uly += row_limit;
    }

    button_up->Enable(row_indices[1] > 0);
    button_down->Enable(row_indices[1] + row_counts[1] < unit_types.GetCount());
}

void ReportMenu::DrawScores() {
    SmartString string;
    int32_t window_ulx;
    int32_t window_uly;
    int32_t item_max;
    WindowInfo window;
    int32_t x1;
    int32_t x2;
    int32_t y1;
    int32_t y2;
    int32_t ecosphere_counts[PLAYER_TEAM_MAX - 1];
    int32_t team_score;
    int32_t max_score;
    const char* unit_name;
    int32_t width;
    int32_t height;
    int32_t y_min;
    int32_t y_max;
    int32_t ulx;
    int32_t team_points;

    max_score = 0;

    x1 = report_screen_image->GetULX() + 38;
    y1 = report_screen_image->GetULY() + 60;
    x2 = report_screen_image->GetULX() + report_screen_image->GetWidth();
    y2 = report_screen_image->GetULY() + report_screen_image->GetHeight() - 22;

    Text_SetFont(GNW_TEXT_FONT_5);

    window_ulx = report_screen_image->GetULX();
    window_uly = report_screen_image->GetULY();

    FillWindowInfo(&window);

    /* up to 4 lines of team scores fit above the graph, more teams go into two columns */
    const bool two_columns = ReportMenu_GetTeamCount() > PLAYER_TEAM_LEGACY_COUNT;
    const int32_t score_column_width = report_screen_image->GetWidth() / (two_columns ? 2 : 1);
    int32_t score_line{0};

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE) {
            ecosphere_counts[team] = GetWorkingEcoSphereCount(team);

            team_score = ecosphere_counts[team] * 10 + UnitsManager_TeamInfo[team].team_points;

            if (team_score > max_score) {
                max_score = team_score;
            }

            for (int32_t i = 0; i < 50; ++i) {
                if (UnitsManager_TeamInfo[team].score_graph[i] > max_score) {
                    max_score = UnitsManager_TeamInfo[team].score_graph[i];
                }
            }

            if (ecosphere_counts[team] == 1) {
                unit_name = _(0334);

            } else {
                unit_name = _(3baf);
            }

            string.Sprintf(70, _(13b0), ReportMenu_TeamNames[team], UnitsManager_TeamInfo[team].team_points,
                           ecosphere_counts[team], unit_name);

            const int32_t line_ulx = window_ulx + (score_line / PLAYER_TEAM_LEGACY_COUNT) * score_column_width;
            const int32_t line_uly = window_uly + (score_line % PLAYER_TEAM_LEGACY_COUNT) * 12;

            Text_Blit(&window.buffer[line_ulx + window.width * line_uly], string.GetCStr(), score_column_width,
                      window.width, ReportMenu_TeamColors[team]);

            ++score_line;
        }
    }

    if (max_score < 20) {
        max_score = 20;
    }

    max_score = ((max_score + 9) / 10) * 10;

    ReportMenu_DrawGraphFrame(window, x1, y1, x2, y2, max_score);

    width = x2 - x1;
    height = y2 - y1;

    y_min = GameManager_TurnCounter - 49;
    y_max = GameManager_TurnCounter + 10;

    if (y_min < 1) {
        y_min = 1;
    }

    if (ini_setting_victory_type == VICTORY_TYPE_SCORE) {
        window_uly = ini_setting_victory_limit;

    } else {
        window_uly = 10;

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
            if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE) {
                window_uly = std::max(static_cast<int32_t>(ecosphere_counts[team] *
                                                               (ini_setting_victory_limit - GameManager_TurnCounter) +
                                                           UnitsManager_TeamInfo[team].team_points),
                                      window_uly);
            }
        }
    }

    if (window_uly <= max_score) {
        window_uly = y2 - (window_uly * height) / max_score;

        draw_line(window.buffer, window.width, x1, window_uly, x2 - 1, window_uly, 0xD7);
    }

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE) {
            ulx = x1;

            if (y_min == GameManager_TurnCounter) {
                team_points = UnitsManager_TeamInfo[team].team_points;

            } else {
                team_points = UnitsManager_TeamInfo[team].score_graph[y_min + 49 - GameManager_TurnCounter];
            }

            team_points = y2 - (height * team_points) / max_score;

            for (int32_t i = y_min + 1; i < GameManager_TurnCounter; ++i) {
                window_ulx = ulx;
                window_uly = team_points;

                ulx = ((i - y_min) * width) / 60 + x1;

                team_points = UnitsManager_TeamInfo[team].score_graph[(i + 49) - GameManager_TurnCounter];

                team_points = y2 - (height * team_points) / max_score;

                draw_line(window.buffer, window.width, window_ulx + team, window_uly + team, ulx + team,
                          team_points + team, ReportMenu_TeamColors[team]);
            }

            if (y_min < GameManager_TurnCounter) {
                window_ulx = ulx;
                window_uly = team_points;

                ulx = ((GameManager_TurnCounter - y_min) * width) / 60 + x1;

                team_points = UnitsManager_TeamInfo[team].team_points;

                team_points = y2 - (height * team_points) / max_score;

                draw_line(window.buffer, window.width, window_ulx + team, window_uly + team, ulx + team,
                          team_points + team, ReportMenu_TeamColors[team]);
            }

            window_ulx = ulx;
            window_uly = team_points;

            ulx = ((y_max - y_min) * width) / 60 + x1;

            team_points = ecosphere_counts[team] * 10 + UnitsManager_TeamInfo[team].team_points;

            team_points = y2 - (height * team_points) / max_score;

            draw_line(window.buffer, window.width, window_ulx + team, window_uly + team, ulx + team, team_points + team,
                      ReportMenu_TeamColors[team]);
        }
    }

    button_up->Enable(false);
    button_down->Enable(false);
}

void ReportMenu::DrawMessages() {
    int32_t window_ulx;
    int32_t window_uly;
    int64_t item_max;
    WindowInfo window;
    MessageLogEntry* message1;
    MessageLogEntry* message2;
    ColorIndex color;

    Text_SetFont(GNW_TEXT_FONT_5);

    /* item 206: a first column with the turn of each message moves the other columns right */
    const int32_t turn_width = ReportMenu_GetTurnColumnWidth();

    window_ulx = report_screen_image->GetULX() + 5;
    window_uly = report_screen_image->GetULY() + 6;

    item_max = std::min<int64_t>(message_lines.GetCount(), row_counts[2] + row_indices[2]);

    FillWindowInfo(&window);

    if (message_filter_enabled) {
        DrawMessageFilter(&window);
        window_uly += message_bar_height;
    }

    if (row_indices[2] > 0) {
        message1 = message_lines[row_indices[2] - 1].GetMessage();

    } else {
        message1 = nullptr;
    }

    for (int64_t i = row_indices[2]; i < item_max; ++i) {
        message2 = message_lines[i].GetMessage();

        if (selected_message == message2) {
            color = COLOR_GREEN;

        } else {
            color = 0xA2;
        }

        Text_Blit(&window.buffer[window_ulx + turn_width + window_uly * window.width + 85], message_lines[i].GetCStr(),
                  report_screen_image->GetWidth() - 95 - turn_width, window.width, color);

        if (message2 && message2 != message1 &&
            (report_screen_image->GetULY() + report_screen_image->GetHeight() - window_uly) >= 38) {
            if (turn_width > 0 && message2->GetTurn() > 0) {
                SmartString string;

                string.Sprintf(10, "%i", message2->GetTurn());

                Text_TextBox(window.buffer, window.width, string.GetCStr(), window_ulx - 2, window_uly, turn_width, 32,
                             0xA2, true);
            }

            if (message2->GetUnit()) {
                Point position = message2->GetPosition();
                UnitInfo* unit = message2->GetUnit();
                SmartString string;

                string.Sprintf(10, "%i,%i", position.x + 1, position.y + 1);

                Text_TextBox(window.buffer, window.width, string.GetCStr(), window_ulx + turn_width + 40, window_uly,
                             40, 32, ReportMenu_TeamColors[unit->team], true);

                ReportStats_DrawListItemIcon(window.buffer, window.width, unit->GetUnitType(), unit->team,
                                             window_ulx + turn_width + 16, window_uly + 16);

            } else if (message2->GetIcon() != INVALID_ID) {
                struct ImageSimpleHeader* sprite =
                    reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(message2->GetIcon()));

                WindowManager_DecodeSimpleImage(sprite, window_ulx + turn_width, window_uly + 16 - (sprite->height / 2),
                                                true, &window);
            }
        }

        message1 = message2;

        window_uly += Text_GetHeight();
    }

    if (selected_message != nullptr) {
        int64_t start_index;
        int64_t end_index;
        int64_t image_uly;
        int64_t image_lry;
        int64_t x1;
        int64_t x2;
        int64_t y1;
        int64_t y2;

        start_index = GetMessageIndex(&*selected_message) - row_indices[2];
        end_index = GetNextMessageIndex(&*selected_message) - row_indices[2];

        image_uly = report_screen_image->GetULY();
        image_lry = report_screen_image->GetULY() + report_screen_image->GetHeight();

        x1 = report_screen_image->GetULX();
        y1 = Text_GetHeight() * start_index + image_uly + 3 + message_bar_height;
        x2 = report_screen_image->GetWidth() + x1 - 1;
        y2 = Text_GetHeight() * end_index + image_uly + 8 + message_bar_height;

        if (image_uly <= y1 && image_lry > y1) {
            draw_line(window.buffer, window.width, x1, y1, x2, y1, 0xA2);
        }

        if (image_uly <= y2 && image_lry > y1) {
            draw_line(window.buffer, window.width, x1, y2, x2, y2, 0xA2);

            draw_line(window.buffer, window.width, x1, std::max(y1, image_uly), x1, std::min(y2, image_lry), 0xA2);
            draw_line(window.buffer, window.width, x2, std::max(y1, image_uly), x2, std::min(y2, image_lry), 0xA2);
        }
    }

    button_up->Enable(row_indices[2] > 0);
    button_down->Enable(row_indices[2] + row_counts[2] < message_lines.GetCount());
}

static void ReportMenu_DrawTextRight(WindowInfo& window, int32_t right, int32_t y, const char* text, int32_t color) {
    const int32_t length = Text_GetWidth(text);

    Text_Blit(&window.buffer[(right - length) + window.width * y], text, length, window.width, color);
}

/* the text is cut off at max_width pixels */
static void ReportMenu_DrawTextClipped(WindowInfo& window, int32_t x, int32_t y, const char* text, int32_t max_width,
                                       int32_t color) {
    if (max_width > 0) {
        Text_Blit(&window.buffer[x + window.width * y], text, std::min(max_width, Text_GetWidth(text)), window.width,
                  color);
    }
}

static void ReportMenu_AddEconomyResourceRows(std::vector<EconomyLine>& lines, const EconomyStats& stats,
                                              bool chartable) {
    for (int32_t row = 0; row < ECONOMY_RESOURCE_ROW_COUNT; ++row) {
        EconomyLine line;

        line.type = EconomyLine::ROW;
        line.text = ReportMenu_GetEconomyRowLabel(row);
        line.colors.fill(0xA2);

        for (int32_t i = 0; i < 4; ++i) {
            line.values[i] = stats[ReportMenu_EconomyResourceMetrics[row][i]];
        }

        if (line.values[1] > line.values[0]) {
            /* more is used than is made now */
            line.color = COLOR_RED;
            line.colors.fill(COLOR_RED);

        } else if (line.values[3] > line.values[2]) {
            /* the buildings could use more than all mines or generators could make */
            line.colors[2] = COLOR_YELLOW;
            line.colors[3] = COLOR_YELLOW;
        }

        if (chartable) {
            line.chart_rows[0] = row;
        }

        lines.push_back(line);
    }
}

void ReportMenu::BuildEconomyLines() {
    const uint16_t team = economy_team;
    SmartString string;

    economy_lines.clear();

    {
        EconomyLine line;

        line.type = EconomyLine::HEADER;
        line.color = ReportMenu_TeamColors[team];

        string.Sprintf(70, _(d7ab), ReportMenu_TeamNames[team]);
        line.text = string.GetCStr();

        string.Sprintf(20, _(d7c4), GameManager_TurnCounter);
        line.text2 = string.GetCStr();

        economy_lines.push_back(line);
    }

    /* the team total, its rows open the history charts */
    {
        EconomyLine line;

        line.type = EconomyLine::SECTION;
        line.text = _(d7c5);
        economy_lines.push_back(line);
    }

    const EconomyStats team_stats = EconomyReport_GetCurrentStats(team);

    ReportMenu_AddEconomyResourceRows(economy_lines, team_stats, true);

    const std::array<int32_t, 2> unit_rows[] = {{ECONOMY_ROW_TURRETS, ECONOMY_ROW_SUPPORT_UNITS},
                                                {ECONOMY_ROW_COMBAT_UNITS, ECONOMY_ROW_AIR_UNITS},
                                                {ECONOMY_ROW_BUILDERS, ECONOMY_ROW_SEA_UNITS},
                                                {ECONOMY_ROW_IDLE_BUILDERS, ECONOMY_ROW_IDLE_FACTORIES},
                                                {ECONOMY_ROW_RAW_LOST, ECONOMY_ROW_FUEL_LOST}};

    for (const auto& [left_row, right_row] : unit_rows) {
        EconomyLine line;

        line.type = EconomyLine::UNITS;
        line.text = ReportMenu_GetEconomyRowLabel(left_row);
        line.text2 = ReportMenu_GetEconomyRowLabel(right_row);
        line.values[0] = team_stats[ReportMenu_EconomyUnitMetrics[left_row - ECONOMY_RESOURCE_ROW_COUNT]];
        line.values[1] = team_stats[ReportMenu_EconomyUnitMetrics[right_row - ECONOMY_RESOURCE_ROW_COUNT]];
        line.chart_rows = {left_row, right_row};

        economy_lines.push_back(line);
    }

    economy_lines.push_back(EconomyLine());

    /* one section per complex */
    const std::vector<Complex*> complexes = EconomyReport_GetComplexes(team);

    if (complexes.empty()) {
        EconomyLine line;

        line.type = EconomyLine::NOTE;
        line.text = _(d7c1);
        economy_lines.push_back(line);

    } else {
        for (size_t i = 0; i < complexes.size(); ++i) {
            EconomyLine line;

            line.type = EconomyLine::SECTION;

            string.Sprintf(70, _(d7ac), static_cast<int>(i + 1), EconomyReport_GetBuildingCount(team, complexes[i]));
            line.text = string.GetCStr();
            economy_lines.push_back(line);

            ReportMenu_AddEconomyResourceRows(economy_lines, EconomyReport_GetComplexStats(team, complexes[i]), false);

            economy_lines.push_back(EconomyLine());
        }
    }
}

void ReportMenu::DrawEconomy() {
    if (!ReportMenu_IsEconomyDebugView()) {
        economy_team = GameManager_PlayerTeam;
    }

    if (economy_chart) {
        DrawEconomyChart();

    } else {
        DrawEconomyTable();
    }
}

void ReportMenu::DrawEconomyTable() {
    WindowInfo window;
    const int32_t margin = 6;

    Text_SetFont(GNW_TEXT_FONT_5);

    FillWindowInfo(&window);

    BuildEconomyLines();

    const int32_t area_x = report_screen_image->GetULX();
    const int32_t area_y = report_screen_image->GetULY();
    const int32_t area_width = report_screen_image->GetWidth();
    const int64_t line_count = static_cast<int64_t>(economy_lines.size());

    economy_line_height = Text_GetHeight() + 2;
    row_counts[3] = std::max<int64_t>(1, (report_screen_image->GetHeight() - 2 * margin) / economy_line_height);
    row_indices[3] = std::max<int64_t>(0, std::min(row_indices[3], line_count - row_counts[3]));

    /* the four number columns are right aligned at the right side, the labels use the space in front of them */
    const char* const headers[4] = {_(d7b2), _(d7b3), _(d7b4), _(d7b5)};
    const int32_t digits_width = Text_GetWidth("99999");
    int32_t column_width[4];
    int32_t columns_total{0};
    int32_t label_width{0};

    for (int32_t i = 0; i < 4; ++i) {
        column_width[i] = std::max(Text_GetWidth(headers[i]), digits_width);
        columns_total += column_width[i];
    }

    for (const EconomyLine& line : economy_lines) {
        if (line.type == EconomyLine::ROW || line.type == EconomyLine::SECTION || line.type == EconomyLine::UNITS) {
            label_width = std::max(label_width, Text_GetWidth(line.text.c_str()));
        }
    }

    const int32_t gap = std::clamp((area_width - 2 * margin - label_width - columns_total) / 4, 2, 16);
    int32_t right[4];

    right[3] = area_x + area_width - margin;

    for (int32_t i = 2; i >= 0; --i) {
        right[i] = right[i + 1] - column_width[i + 1] - gap;
    }

    const int32_t label_x = area_x + margin;
    const int32_t label_clip = (right[0] - column_width[0]) - label_x - gap / 2;

    /* the second column of unit counts starts where the second number column starts, a click right of the split
     * belongs to it */
    const int32_t units_x = right[1] - column_width[1];

    economy_split_x = right[0] + gap / 2;

    int32_t y = area_y + margin;

    for (int64_t i = row_indices[3]; i < std::min(line_count, row_indices[3] + row_counts[3]); ++i) {
        const EconomyLine& line = economy_lines[i];

        switch (line.type) {
            case EconomyLine::HEADER: {
                const int32_t turn_width = Text_GetWidth(line.text2.c_str());

                ReportMenu_DrawTextClipped(window, label_x, y, line.text.c_str(),
                                           area_width - 2 * margin - turn_width - 10, line.color);
                ReportMenu_DrawTextRight(window, area_x + area_width - margin, y, line.text2.c_str(), 0xA2);
            } break;

            case EconomyLine::SECTION: {
                ReportMenu_DrawTextClipped(window, label_x, y, line.text.c_str(), label_clip, COLOR_YELLOW);

                for (int32_t column = 0; column < 4; ++column) {
                    ReportMenu_DrawTextRight(window, right[column], y, headers[column], COLOR_YELLOW);
                }
            } break;

            case EconomyLine::ROW: {
                ReportMenu_DrawTextClipped(window, label_x, y, line.text.c_str(), label_clip, line.color);

                for (int32_t column = 0; column < 4; ++column) {
                    ReportMenu_DrawTextRight(window, right[column], y, std::to_string(line.values[column]).c_str(),
                                             line.colors[column]);
                }
            } break;

            case EconomyLine::UNITS: {
                const int32_t value_left = right[3] - column_width[3];

                ReportMenu_DrawTextClipped(window, label_x, y, line.text.c_str(), label_clip, 0xA2);
                ReportMenu_DrawTextRight(window, right[0], y, std::to_string(line.values[0]).c_str(), 0xA2);

                ReportMenu_DrawTextClipped(window, units_x, y, line.text2.c_str(), value_left - units_x - 4, 0xA2);
                ReportMenu_DrawTextRight(window, right[3], y, std::to_string(line.values[1]).c_str(), 0xA2);
            } break;

            case EconomyLine::NOTE: {
                ReportMenu_DrawTextClipped(window, label_x, y, line.text.c_str(), area_width - 2 * margin, 0xA2);
            } break;

            default: {
            } break;
        }

        y += economy_line_height;
    }

    button_up->Enable(row_indices[3] > 0);
    button_down->Enable(row_indices[3] + row_counts[3] < line_count);
}

void ReportMenu::DrawEconomyChart() {
    WindowInfo window;
    const int32_t row = economy_chart_row;
    const bool is_resource = row < ECONOMY_RESOURCE_ROW_COUNT;
    const int32_t series_count = is_resource ? 4 : 1;
    int32_t metrics[4]{};

    Text_SetFont(GNW_TEXT_FONT_5);

    FillWindowInfo(&window);

    for (int32_t i = 0; i < series_count; ++i) {
        metrics[i] = is_resource ? ReportMenu_EconomyResourceMetrics[row][i]
                                 : ReportMenu_EconomyUnitMetrics[row - ECONOMY_RESOURCE_ROW_COUNT];
    }

    const int32_t area_x = report_screen_image->GetULX();
    const int32_t area_y = report_screen_image->GetULY();
    const int32_t area_width = report_screen_image->GetWidth();
    const int32_t text_height = Text_GetHeight();
    const ColorIndex single_color = ReportMenu_TeamColors[economy_team];

    /* title and the hint how to leave the chart */
    ReportMenu_DrawTextClipped(window, area_x + 6, area_y + 4, ReportMenu_GetEconomyRowLabel(row),
                               area_width - 12 - Text_GetWidth(_(d7c2)) - 10, COLOR_YELLOW);
    ReportMenu_DrawTextRight(window, area_x + area_width - 6, area_y + 4, _(d7c2), 0xA2);

    /* the recorded turns that fit the graph, and the running turn */
    const int32_t first_turn = std::max(1, GameManager_TurnCounter - 49);
    std::vector<EconomyHistoryEntry> points;

    for (const EconomyHistoryEntry& entry : EconomyReport_GetHistory(economy_team)) {
        if (entry.turn >= first_turn && entry.turn < GameManager_TurnCounter) {
            points.push_back(entry);
        }
    }

    /* what the running turn loses is not known before it ends */
    if (row != ECONOMY_ROW_RAW_LOST && row != ECONOMY_ROW_FUEL_LOST) {
        EconomyHistoryEntry now;

        now.turn = GameManager_TurnCounter;
        now.stats = EconomyReport_GetCurrentStats(economy_team);
        points.push_back(now);
    }

    button_up->Enable(false);
    button_down->Enable(false);

    if (points.size() < 2) {
        const char* text = _(d7c3);

        Text_Blit(&window.buffer[(area_x + (area_width - Text_GetWidth(text)) / 2) +
                                 window.width * (area_y + report_screen_image->GetHeight() / 2)],
                  text, Text_GetWidth(text), window.width, 0xA2);

        return;
    }

    /* the legend: a piece of line and the name of each line */
    {
        int32_t legend_x = area_x + 6;
        const int32_t legend_y = area_y + 4 + text_height + 4;

        for (int32_t i = 0; i < series_count; ++i) {
            const char* label =
                is_resource ? ReportMenu_GetEconomySeriesLabel(row, i) : ReportMenu_GetEconomyRowLabel(row);
            const ColorIndex color = is_resource ? ReportMenu_EconomySeriesColors[i] : single_color;
            const int32_t label_width = Text_GetWidth(label);

            if (legend_x + 16 + label_width > area_x + area_width - 6) {
                break;
            }

            draw_line(window.buffer, window.width, legend_x, legend_y + text_height / 2, legend_x + 12,
                      legend_y + text_height / 2, color);
            draw_line(window.buffer, window.width, legend_x, legend_y + text_height / 2 + 1, legend_x + 12,
                      legend_y + text_height / 2 + 1, color);

            Text_Blit(&window.buffer[(legend_x + 16) + window.width * legend_y], label, label_width, window.width,
                      color);

            legend_x += 16 + label_width + 14;
        }
    }

    int32_t max_value{0};

    for (const EconomyHistoryEntry& point : points) {
        for (int32_t i = 0; i < series_count; ++i) {
            max_value = std::max(max_value, point.stats[metrics[i]]);
        }
    }

    max_value = std::max(10, ((max_value + 9) / 10) * 10);

    /* the same axes as the score graph */
    const int32_t x1 = area_x + 38;
    const int32_t y1 = area_y + 60;
    const int32_t x2 = area_x + area_width;
    const int32_t y2 = area_y + report_screen_image->GetHeight() - 22;
    const int32_t width = x2 - x1;
    const int32_t height = y2 - y1;

    ReportMenu_DrawGraphFrame(window, x1, y1, x2, y2, max_value);

    /* the lines of the maximums first, so the lines of what happens now stay on top */
    for (int32_t i = series_count - 1; i >= 0; --i) {
        const ColorIndex color = is_resource ? ReportMenu_EconomySeriesColors[i] : single_color;

        for (size_t k = 1; k < points.size(); ++k) {
            const int32_t ulx = ((points[k - 1].turn - first_turn) * width) / ReportMenu_GraphTurns + x1;
            const int32_t uly = y2 - (height * points[k - 1].stats[metrics[i]]) / max_value;
            const int32_t lrx = ((points[k].turn - first_turn) * width) / ReportMenu_GraphTurns + x1;
            const int32_t lry = y2 - (height * points[k].stats[metrics[i]]) / max_value;

            draw_line(window.buffer, window.width, ulx, uly, lrx, lry, color);
        }
    }
}

void ReportMenu::SelectEconomy(Point point) {
    if (economy_chart) {
        /* a click anywhere in the chart leads back to the table */
        economy_chart = false;

        Draw(true);

        return;
    }

    const int32_t y = point.y - report_screen_image->GetULY() - 6;

    if (y < 0 || economy_line_height <= 0) {
        return;
    }

    const int64_t index = y / economy_line_height + row_indices[3];

    if (index >= static_cast<int64_t>(economy_lines.size())) {
        return;
    }

    const EconomyLine& line = economy_lines[index];

    if (line.type == EconomyLine::HEADER) {
        if (ReportMenu_IsEconomyDebugView()) {
            /* the next team in play */
            for (int32_t i = 1; i < PLAYER_TEAM_MAX - 1; ++i) {
                const uint16_t team = (economy_team + i) % (PLAYER_TEAM_MAX - 1);

                if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE) {
                    economy_team = team;
                    row_indices[3] = 0;

                    Draw(true);

                    break;
                }
            }
        }

    } else if (line.type == EconomyLine::ROW || line.type == EconomyLine::UNITS) {
        const int32_t chart_row =
            line.chart_rows[(line.type == EconomyLine::UNITS && point.x >= economy_split_x) ? 1 : 0];

        if (chart_row >= 0) {
            economy_chart = true;
            economy_chart_row = chart_row;

            Draw(true);
        }
    }
}

int64_t ReportMenu::GetWorkingEcoSphereCount(uint16_t team) {
    int64_t result;

    result = 0;

    if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_ELIMINATED) {
        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == team && (*it).GetUnitType() == GREENHSE && (*it).IsSwitchedOn()) {
                ++result;
            }
        }
    }

    return result;
}

void ReportMenu::UpdateSelectedUnitStatus(UnitInfo* unit, WindowInfo* window, int32_t ulx, int32_t uly, int32_t width,
                                          int32_t height) {
    SmartString string;

    Text_SetFont(GNW_TEXT_FONT_5);

    width -= 40;

    if (unit->GetOrder() == ORDER_BUILD || unit->GetOrder() == ORDER_CLEAR || unit->GetOrder() == ORDER_CANCEL_BUILD ||
        unit->IsBuildSuspended()) {
        if (unit->GetUnitType() == BULLDOZR) {
            string.Sprintf(80, _(138d), unit->build_time);

        } else if (unit->GetOrderState() == ORDER_STATE_UNIT_READY) {
            string = GameManager_GetUnitStatusMessage(unit);

        } else {
            SmartObjectArray<ResourceID> build_list = unit->GetBuildList();

            SDL_assert(build_list.GetCount() > 0);

            if (unit->GetOrder() == ORDER_CANCEL_BUILD || unit->IsBuildSuspended()) {
                string.Sprintf(200, _(abea), ResourceManager_GetUnit(*build_list[0]).GetSingularName().data(),
                               unit->build_time);

            } else {
                int32_t turns_to_build;

                unit->GetTurnsToBuild(*build_list[0], unit->GetBuildRate(), &turns_to_build);

                string.Sprintf(200, _(4262), ResourceManager_GetUnit(*build_list[0]).GetSingularName().data(),
                               turns_to_build);

                ReportStats_DrawListItemIcon(window->buffer, window->width, *build_list[0], GameManager_PlayerTeam,
                                             ulx + width + 20, (height / 2) + uly);
            }
        }

    } else {
        string = GameManager_GetUnitStatusMessage(unit);
    }

    Text_TextBox(window->buffer, window->width, string.GetCStr(), ulx, uly, width, height, 0xA2, false);
}

void ReportMenu::SelectUnit(int64_t index) {
    if (index >= 0 && index < units.GetCount()) {
        if (GameManager_SelectedUnit == units[index]) {
            exit_loop = true;

        } else {
            SmartPointer<UnitInfo> old_unit(GameManager_SelectedUnit);

            GameManager_SelectedUnit = units[index];

            if (old_unit != nullptr) {
                GameManager_MarkRangeIndicatorsDirty(old_unit.Get());

                old_unit->RefreshScreen();
            }
        }

        if (index < row_indices[0]) {
            row_indices[0] = index;
        }

        if (index >= row_counts[0] + row_indices[0]) {
            row_indices[0] = index - row_counts[0] + 1;
        }

        Draw(true);
    }
}

void ReportMenu::SelectUnit(Point point) {
    int64_t index;
    int32_t image_uly;
    int32_t offset;

    offset = report_screen_image->GetHeight() / row_counts[0];

    image_uly = ((offset - 50) / 2) + report_screen_image->GetULY();

    if (point.y >= image_uly) {
        index = (point.y - image_uly) / offset;

        if (index < row_counts[0]) {
            index += row_indices[0];

            if (units.GetCount() > index) {
                SelectUnit(index);
            }
        }
    }
}

void ReportMenu::AddUnits(SmartList<UnitInfo>* unit_list) {
    int64_t index;

    for (auto it = unit_list->Begin(), it_end = unit_list->End(); it != it_end; ++it) {
        if ((*it).team == GameManager_PlayerTeam && active_units[(*it).GetUnitType()] &&
            ((*it).GetOrder() != ORDER_IDLE || (*it).GetOrderState() != ORDER_STATE_BUILDING_READY) &&
            (!ReportMenu_ButtonState_DamagedUnits || (*it).hits < (*it).GetBaseValues()->GetAttribute(ATTRIB_HITS))) {
            for (index = 0; index < units.GetCount(); ++index) {
                if (units[index].GetUnitType() > (*it).GetUnitType()) {
                    break;
                }

                if (units[index].GetUnitType() == (*it).GetUnitType() && units[index].unit_id > (*it).unit_id) {
                    break;
                }
            }

            units.Insert(it->Get(), index);
        }
    }
}

int64_t ReportMenu::GetSelectedUnitIndex() {
    for (int64_t i = static_cast<int64_t>(units.GetCount()) - 1; i >= 0; --i) {
        if (GameManager_SelectedUnit == units[i]) {
            return i;
        }
    }

    return -1;
}

int64_t ReportMenu::GetMessageIndex(MessageLogEntry* message) {
    int64_t index;

    for (index = 0; index < message_lines.GetCount(); ++index) {
        if (message_lines[index].GetMessage() == message) {
            break;
        }
    }

    return index;
}

int64_t ReportMenu::GetNextMessageIndex(MessageLogEntry* message) {
    int64_t index;

    for (index = GetMessageIndex(message); index < message_lines.GetCount(); ++index) {
        if (message_lines[index].GetMessage() != message) {
            break;
        }
    }

    return index;
}

void ReportMenu::SelectMessage(MessageLogEntry* message) {
    int64_t message_index;
    int64_t index;

    if (selected_message == message) {
        exit_loop = true;
    }

    selected_message = message;

    ScrollToMessage(message);

    Draw(true);
}

/* scrolls the list so that the lines of the message are shown */
void ReportMenu::ScrollToMessage(MessageLogEntry* message) {
    int64_t message_index;
    int64_t index;

    message_index = GetMessageIndex(message);

    for (index = message_index; index < message_lines.GetCount(); ++index) {
        if (message_lines[index].GetMessage() != message) {
            break;
        }
    }

    if (index >= row_counts[2] + row_indices[2]) {
        row_indices[2] = index - row_counts[2];
    }

    if (message_index < row_indices[2]) {
        row_indices[2] = message_index;
    }

    if (row_counts[2] + row_indices[2] > message_lines.GetCount()) {
        row_indices[2] = message_lines.GetCount() - row_counts[2];
    }

    if (row_indices[2] < 0) {
        row_indices[2] = 0;
    }
}

void ReportMenu::SelectMessage(Point point) {
    Text_SetFont(GNW_TEXT_FONT_5);

    const int64_t offset = point.y - report_screen_image->GetULY() - 6 - message_bar_height;

    /* the row of switches above the lines has buttons of its own */
    if (message_filter_enabled && offset < 0) {
        return;
    }

    int64_t index = (offset / Text_GetHeight()) + row_indices[2];

    if (message_lines.GetCount() > index) {
        MessageLogEntry* message = message_lines[index].GetMessage();

        if (message) {
            /* two quick clicks on a message with a position close the screen and center the map on it, a slower
             * second click on the selected message selects its unit as it always did
             */
            if (message_filter_enabled && message == message_click_entry && message_click_time != 0 &&
                timer_elapsed_time(message_click_time) <= 500 && message->HasPosition()) {
                goto_on_exit = true;
            }

            message_click_entry = message;
            message_click_time = timer_get();

            SelectMessage(message);
        }
    }
}

/* the label of the switch of a kind, by the number of the kind */
static const char* ReportMenu_GetMessageKindLabel(int32_t kind) {
    const char* const labels[MESSAGE_KIND_COUNT] = {_(de77), _(de78), _(de79), _(de7a), _(e293)};

    return kind >= 0 && kind < MESSAGE_KIND_COUNT ? labels[kind] : "";
}

/* the place of the switch of a kind in the row above the lines, in the coordinates of the window: the switches in the
 * order of MESSAGE_KIND_DISPLAY_ORDER, spread over the width of the report (item 264)
 */
bool ReportMenu::GetMessageFilterRect(int32_t kind, Rect* bounds) {
    const struct ImageSimpleHeader* sprite =
        reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(UNCHKED));

    if (!sprite) {
        return false;
    }

    Text_SetFont(GNW_TEXT_FONT_5);

    int32_t widths[MESSAGE_KIND_COUNT];
    int32_t total = 0;

    for (int32_t slot = 0; slot < MESSAGE_KIND_COUNT; ++slot) {
        widths[slot] = sprite->width + 5 + Text_GetWidth(ReportMenu_GetMessageKindLabel(MESSAGE_KIND_DISPLAY_ORDER[slot]));
        total += widths[slot];
    }

    const int32_t room = report_screen_image->GetWidth() - 16;
    const int32_t gap = std::max(6, (room - total) / (MESSAGE_KIND_COUNT - 1));
    int32_t x = report_screen_image->GetULX() + 8;
    const int32_t y = report_screen_image->GetULY() + 4;

    for (int32_t slot = 0; slot < MESSAGE_KIND_COUNT; ++slot) {
        if (MESSAGE_KIND_DISPLAY_ORDER[slot] == kind) {
            rect_init(bounds, x, y, x + widths[slot], y + std::max<int32_t>(sprite->height, 14));

            return true;
        }

        x += widths[slot] + gap;
    }

    return false;
}

/* the labels of the switches, the switches are buttons of their own, and the line under them */
void ReportMenu::DrawMessageFilter(WindowInfo* window) {
    Text_SetFont(GNW_TEXT_FONT_5);

    for (int32_t kind = 0; kind < MESSAGE_KIND_COUNT; ++kind) {
        Rect bounds;

        if (GetMessageFilterRect(kind, &bounds)) {
            const struct ImageSimpleHeader* sprite =
                reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(UNCHKED));

            Text_Blit(&window->buffer[(bounds.ulx + sprite->width + 5) + (bounds.uly + 2) * window->width],
                      ReportMenu_GetMessageKindLabel(kind), bounds.lrx - bounds.ulx - sprite->width - 5, window->width,
                      0xA2);
        }
    }

    const int32_t line_y = report_screen_image->GetULY() + message_bar_height - 1;

    draw_line(window->buffer, window->width, report_screen_image->GetULX() + 4, line_y,
              report_screen_image->GetULX() + report_screen_image->GetWidth() - 5, line_y, 0xA2);
}

/* a switch was pressed or released: the kind is shown or hidden, the list is built again */
void ReportMenu::SetMessageKind(ButtonID bid, bool shown) {
    for (int32_t kind = 0; kind < MESSAGE_KIND_COUNT; ++kind) {
        if (button_message_kinds[kind] && button_message_kinds[kind]->GetId() == bid) {
            if (shown) {
                message_kind_mask |= 1u << kind;

            } else {
                message_kind_mask &= ~(1u << kind);
            }

            ResourceManager_GetSettings()->SetNumericValue("message_filter_mask", message_kind_mask);
            ResourceManager_GetSettings()->SetNumericValue("message_filter_kinds", MESSAGE_KIND_COUNT);

            InitMessages();
            Draw(true);

            break;
        }
    }
}

/* the switches are shown on the Messages tab and hidden (their disabled image is the background) on the others; Draw()
 * paints the report over them, so the shown ones are painted again
 */
void ReportMenu::UpdateMessageButtons() {
    const bool visible = message_filter_enabled && radio_button_index == REPORT_TYPE_MESSAGES;

    for (auto* kind_button : button_message_kinds) {
        if (kind_button) {
            if (!visible) {
                kind_button->Disable(false);

            } else if (!kind_button->IsEnabled()) {
                kind_button->Enable(true, true);

            } else {
                win_register_button_image(kind_button->GetId(), kind_button->GetUpData(), kind_button->GetDownData(),
                                          nullptr, 1);
            }
        }
    }
}

void ReportMenu::MessageUp() {
    if (message_lines.GetCount()) {
        int64_t index;

        if (selected_message != nullptr) {
            index = GetMessageIndex(&*selected_message);

        } else {
            index = message_lines.GetCount() + 1;
        }

        if (index >= 2) {
            SelectMessage(message_lines[index - 2].GetMessage());
        }
    }
}

void ReportMenu::MessageDown() {
    if (message_lines.GetCount()) {
        int64_t index;

        if (selected_message != nullptr) {
            index = GetNextMessageIndex(&*selected_message);

        } else {
            index = static_cast<int64_t>(message_lines.GetCount()) - 2;
        }

        if (message_lines.GetCount() > index) {
            SelectMessage(message_lines[index + 1].GetMessage());
        }
    }
}

void ReportMenu::Draw(bool draw_to_screen) {
    WindowInfo window;

    FillWindowInfo(&window);

    report_screen_image->Write(&window);

    /* bug report 033: a switch that goes from shown to hidden paints its hidden image (the empty report) once, which
     * has to happen before the report of the new tab is drawn, not over it
     */
    if (!message_filter_enabled || radio_button_index != REPORT_TYPE_MESSAGES) {
        for (auto* kind_button : button_message_kinds) {
            if (kind_button && kind_button->IsEnabled()) {
                kind_button->Disable(false);
            }
        }

        report_screen_image->Write(&window);
    }

    switch (radio_button_index) {
        case REPORT_TYPE_UNITS: {
            DrawUnits();
        } break;

        case REPORT_TYPE_CASUALTIES: {
            DrawCasualties();
        } break;

        case REPORT_TYPE_SCORE: {
            DrawScores();
        } break;

        case REPORT_TYPE_MESSAGES: {
            DrawMessages();
        } break;

        case REPORT_TYPE_ECONOMY: {
            DrawEconomy();
        } break;
    }

    UpdateMessageButtons();

    if (draw_to_screen) {
        win_draw(window.id);
    }
}

void ReportMenu_OnClick_Units(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    if (menu->radio_button_index != REPORT_TYPE_UNITS) {
        menu->radio_button_index = REPORT_TYPE_UNITS;

        menu->Draw(true);
    }
}

void ReportMenu_OnClick_Casualties(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    if (menu->radio_button_index != REPORT_TYPE_CASUALTIES) {
        menu->radio_button_index = REPORT_TYPE_CASUALTIES;

        menu->Draw(true);
    }
}

void ReportMenu_OnClick_Score(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    if (menu->radio_button_index != REPORT_TYPE_SCORE) {
        menu->radio_button_index = REPORT_TYPE_SCORE;

        menu->Draw(true);
    }
}

void ReportMenu_OnClick_Messages(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    if (menu->radio_button_index != REPORT_TYPE_MESSAGES) {
        menu->radio_button_index = REPORT_TYPE_MESSAGES;

        menu->Draw(true);
    }
}

void ReportMenu_OnClick_Economy(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    /* the tab button also leads back from a chart to the table */
    if (menu->radio_button_index != REPORT_TYPE_ECONOMY || menu->economy_chart) {
        menu->radio_button_index = REPORT_TYPE_ECONOMY;
        menu->economy_chart = false;

        menu->Draw(true);
    }
}

void ReportMenu_OnClick_PAirUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_AirUnits = true;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS || menu->radio_button_index == REPORT_TYPE_CASUALTIES) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_RAirUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_AirUnits = false;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS || menu->radio_button_index == REPORT_TYPE_CASUALTIES) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_PLandUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_LandUnits = true;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS || menu->radio_button_index == REPORT_TYPE_CASUALTIES) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_RLandUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_LandUnits = false;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS || menu->radio_button_index == REPORT_TYPE_CASUALTIES) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_PSeaUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_SeaUnits = true;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS || menu->radio_button_index == REPORT_TYPE_CASUALTIES) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_RSeaUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_SeaUnits = false;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS || menu->radio_button_index == REPORT_TYPE_CASUALTIES) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_PStationaryUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_StationaryUnits = true;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS || menu->radio_button_index == REPORT_TYPE_CASUALTIES) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_RStationaryUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_StationaryUnits = false;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS || menu->radio_button_index == REPORT_TYPE_CASUALTIES) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_PProductionUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_ProductionUnits = true;

    menu->button_combat_units->SetRestState(false);
    ReportMenu_ButtonState_CombatUnits = false;

    menu->button_stealthy_units->SetRestState(false);
    ReportMenu_ButtonState_StealthyUnits = false;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS || menu->radio_button_index == REPORT_TYPE_CASUALTIES) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_RProductionUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_ProductionUnits = false;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS || menu->radio_button_index == REPORT_TYPE_CASUALTIES) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_PCombatUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_CombatUnits = true;

    menu->button_production_units->SetRestState(false);
    ReportMenu_ButtonState_ProductionUnits = false;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS || menu->radio_button_index == REPORT_TYPE_CASUALTIES) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_RCombatUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_CombatUnits = false;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS || menu->radio_button_index == REPORT_TYPE_CASUALTIES) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_PDamagedUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_DamagedUnits = true;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_RDamagedUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_DamagedUnits = false;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_PStealthyUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_StealthyUnits = true;

    menu->button_production_units->SetRestState(false);
    ReportMenu_ButtonState_ProductionUnits = false;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS || menu->radio_button_index == REPORT_TYPE_CASUALTIES) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_RStealthyUnits(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    ReportMenu_ButtonState_StealthyUnits = false;

    menu->UpdateStatistics();

    if (menu->radio_button_index == REPORT_TYPE_UNITS || menu->radio_button_index == REPORT_TYPE_CASUALTIES) {
        menu->Draw(true);
    }
}

void ReportMenu_OnClick_Up(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    switch (menu->radio_button_index) {
        case REPORT_TYPE_UNITS: {
            menu->row_indices[0] -= menu->row_counts[0];

            if (menu->row_indices[0] < 0) {
                menu->row_indices[0] = 0;
            }

            menu->Draw(true);
        } break;

        case REPORT_TYPE_CASUALTIES: {
            menu->row_indices[1] -= menu->row_counts[1];

            if (menu->row_indices[1] < 0) {
                menu->row_indices[1] = 0;
            }

            menu->Draw(true);
        } break;

        case REPORT_TYPE_SCORE: {
        } break;

        case REPORT_TYPE_MESSAGES: {
            menu->row_indices[2] -= menu->row_counts[2];

            if (menu->row_indices[2] < 0) {
                menu->row_indices[2] = 0;
            }

            menu->Draw(true);
        } break;

        case REPORT_TYPE_ECONOMY: {
            if (!menu->economy_chart) {
                menu->row_indices[3] -= menu->row_counts[3];

                if (menu->row_indices[3] < 0) {
                    menu->row_indices[3] = 0;
                }

                menu->Draw(true);
            }
        } break;
    }
}

void ReportMenu_OnClick_Down(ButtonID bid, intptr_t value) {
    ReportMenu* menu;

    menu = reinterpret_cast<ReportMenu*>(value);

    switch (menu->radio_button_index) {
        case REPORT_TYPE_UNITS: {
            menu->row_indices[0] += menu->row_counts[0];

            if (menu->row_indices[0] > menu->units.GetCount() - menu->row_counts[0]) {
                menu->row_indices[0] = menu->units.GetCount() - menu->row_counts[0];
            }

            if (menu->row_indices[0] < 0) {
                menu->row_indices[0] = 0;
            }

            menu->Draw(true);
        } break;

        case REPORT_TYPE_CASUALTIES: {
            menu->row_indices[1] += menu->row_counts[1];

            if (menu->row_indices[1] > menu->unit_types.GetCount() - menu->row_counts[1]) {
                menu->row_indices[1] = menu->unit_types.GetCount() - menu->row_counts[1];
            }

            if (menu->row_indices[1] < 0) {
                menu->row_indices[1] = 0;
            }

            menu->Draw(true);
        } break;

        case REPORT_TYPE_SCORE: {
        } break;

        case REPORT_TYPE_MESSAGES: {
            menu->row_indices[2] += menu->row_counts[2];

            if (menu->row_indices[2] > menu->message_lines.GetCount() - menu->row_counts[2]) {
                menu->row_indices[2] = menu->message_lines.GetCount() - menu->row_counts[2];
            }

            if (menu->row_indices[2] < 0) {
                menu->row_indices[2] = 0;
            }

            menu->Draw(true);
        } break;

        case REPORT_TYPE_ECONOMY: {
            /* DrawEconomyTable keeps the index inside the lines */
            if (!menu->economy_chart) {
                menu->row_indices[3] += menu->row_counts[3];

                menu->Draw(true);
            }
        } break;
    }
}

void ReportMenu_OnClick_PMessageKind(ButtonID bid, intptr_t value) {
    reinterpret_cast<ReportMenu*>(value)->SetMessageKind(bid, true);
}

void ReportMenu_OnClick_RMessageKind(ButtonID bid, intptr_t value) {
    reinterpret_cast<ReportMenu*>(value)->SetMessageKind(bid, false);
}

void ReportMenu_OnClick_Help(ButtonID bid, intptr_t value) { HelpMenu_Menu("REPORTS_SETUP", WINDOW_MAIN_WINDOW); }

std::string ReportMenu_SaveState() {
    nlohmann::json j = {
        {"tab", ReportMenu_LastTab},
        {"air", ReportMenu_ButtonState_AirUnits},
        {"land", ReportMenu_ButtonState_LandUnits},
        {"sea", ReportMenu_ButtonState_SeaUnits},
        {"stationary", ReportMenu_ButtonState_StationaryUnits},
        {"production", ReportMenu_ButtonState_ProductionUnits},
        {"combat", ReportMenu_ButtonState_CombatUnits},
        {"damaged", ReportMenu_ButtonState_DamagedUnits},
        {"stealthy", ReportMenu_ButtonState_StealthyUnits},
    };
    return j.dump();
}

void ReportMenu_LoadState(const std::string& data) {
    ReportMenu_ClearState();

    try {
        const nlohmann::json j = nlohmann::json::parse(data);

        if (!j.is_object()) {
            return;
        }

        const int32_t tab = j.value("tab", static_cast<int32_t>(REPORT_TYPE_UNITS));
        ReportMenu_LastTab = (tab >= REPORT_TYPE_UNITS && tab <= REPORT_TYPE_ECONOMY)
                                 ? tab
                                 : static_cast<int32_t>(REPORT_TYPE_UNITS);
        ReportMenu_ButtonState_AirUnits = j.value("air", true);
        ReportMenu_ButtonState_LandUnits = j.value("land", true);
        ReportMenu_ButtonState_SeaUnits = j.value("sea", true);
        ReportMenu_ButtonState_StationaryUnits = j.value("stationary", true);
        ReportMenu_ButtonState_ProductionUnits = j.value("production", false);
        ReportMenu_ButtonState_CombatUnits = j.value("combat", false);
        ReportMenu_ButtonState_DamagedUnits = j.value("damaged", false);
        ReportMenu_ButtonState_StealthyUnits = j.value("stealthy", false);

    } catch (const std::exception&) {
        ReportMenu_ClearState();
    }
}

void ReportMenu_ClearState() {
    ReportMenu_LastTab = REPORT_TYPE_UNITS;
    ReportMenu_ButtonState_AirUnits = true;
    ReportMenu_ButtonState_LandUnits = true;
    ReportMenu_ButtonState_SeaUnits = true;
    ReportMenu_ButtonState_StationaryUnits = true;
    ReportMenu_ButtonState_ProductionUnits = false;
    ReportMenu_ButtonState_CombatUnits = false;
    ReportMenu_ButtonState_DamagedUnits = false;
    ReportMenu_ButtonState_StealthyUnits = false;
}
