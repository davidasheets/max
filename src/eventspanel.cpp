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


#include "eventspanel.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <format>
#include <memory>
#include <string>
#include <vector>

#include "autoplay.hpp"
#include "button.hpp"
#include "color.h"
#include "game_manager.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "sound_manager.hpp"
#include "text.hpp"
#include "turnevents.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"
#include "window_manager.hpp"

namespace {

/* the buttons in the order of their key values: the arrow (or the tab), the check boxes, the arrows of the list, and
 * the lines of the list
 */
enum EventsPanelButton : int32_t {
    EVENTS_PANEL_BUTTON_TOGGLE,
    EVENTS_PANEL_BUTTON_KIND,
    EVENTS_PANEL_BUTTON_UP = EVENTS_PANEL_BUTTON_KIND + TURN_EVENT_KIND_COUNT,
    EVENTS_PANEL_BUTTON_DOWN,
    EVENTS_PANEL_BUTTON_LINE,
};

constexpr int32_t EventsPanel_MaxLines{EVENTS_PANEL_KEY_COUNT - EVENTS_PANEL_BUTTON_LINE};
/* the list has room for this many lines at least, it grows with the events down to the bottom of the map */
constexpr int32_t EventsPanel_MinLines{8};

/* the width and heights at 640 x 480 */
constexpr int32_t EventsPanel_Width{184};
constexpr int32_t EventsPanel_RowHeight{16};
constexpr int32_t EventsPanel_TabWidth{18};
constexpr int32_t EventsPanel_TabHeight{40};

constexpr int32_t EventsPanel_Margin{4};
constexpr int32_t EventsPanel_SignSize{9};

/* the check box, the sign and their margins are left of the name, two margins are right of it */
static_assert(EVENTS_PANEL_KIND_ROOM ==
              EventsPanel_Width - 2 * (EventsPanel_SignSize + 2) - 5 * EventsPanel_Margin);

/* a black that is not see-through, a dark brown for the line picked last and a gray for the line of the turn */
constexpr uint8_t EventsPanel_Black{207};
constexpr uint8_t EventsPanel_Brown{200};
constexpr uint8_t EventsPanel_Gray{211};
constexpr uint8_t EventsPanel_Tan{166};
constexpr uint8_t EventsPanel_White{255};

/* the colors of the signs, in the order of TurnEventKind */
constexpr std::array<uint8_t, TURN_EVENT_KIND_COUNT> EventsPanel_Colors{COLOR_RED, COLOR_CHROME_YELLOW, 48,
                                                                        COLOR_YELLOW, COLOR_GREEN};

/* the signs: the first, second and fourth are those of the "under attack" marks of the minimap */
constexpr std::array<std::array<const char*, EventsPanel_SignSize>, TURN_EVENT_KIND_COUNT> EventsPanel_Signs{{
    {{"##.....##", "###...###", ".###.###.", "..#####..", "...###...", "..#####..", ".###.###.", "###...###",
      "##.....##"}},
    {{"...###...", "...###...", "...###...", "#########", "#########", "#########", "...###...", "...###...",
      "...###..."}},
    {{"..#####..", ".##...##.", "##.....##", "#...#...#", "#..###..#", "#...#...#", "##.....##", ".##...##.",
      "..#####.."}},
    {{"#########", "#########", "##.....##", "##.....##", "##.....##", "##.....##", "##.....##", "#########",
      "#########"}},
    {{"#...#...#", ".#..#..#.", "..#.#.#..", "...###...", "#########", "...###...", "..#.#.#..", ".#..#..#.",
      "#...#...#"}},
}};

/* A picture that is drawn on before it goes into a button. */
struct EventsPanelImage {
    int32_t width;
    int32_t height;
    std::vector<uint8_t> pixels;

    EventsPanelImage(int32_t width, int32_t height, uint8_t color)
        : width(width), height(height), pixels(static_cast<size_t>(width) * height, color) {}

    void Fill(int32_t ulx, int32_t uly, int32_t fill_width, int32_t fill_height, uint8_t color) {
        for (int32_t y = std::max(uly, 0); y < std::min(uly + fill_height, height); ++y) {
            for (int32_t x = std::max(ulx, 0); x < std::min(ulx + fill_width, width); ++x) {
                pixels[static_cast<size_t>(y) * width + x] = color;
            }
        }
    }

    void DrawSign(int32_t kind, int32_t ulx, int32_t uly) {
        for (int32_t y = 0; y < EventsPanel_SignSize; ++y) {
            for (int32_t x = 0; x < EventsPanel_SignSize; ++x) {
                if (EventsPanel_Signs[kind][y][x] == '#') {
                    Fill(ulx + x, uly + y, 1, 1, EventsPanel_Colors[kind]);
                }
            }
        }
    }

    /* a triangle of \p size rows or columns whose point shows in the direction of (\p dx, \p dy) */
    void DrawArrow(int32_t center_x, int32_t center_y, int32_t dx, int32_t dy, int32_t size) {
        for (int32_t step = 0; step < size; ++step) {
            const int32_t offset = step - size / 2;

            if (dx != 0) {
                Fill(center_x - dx * offset, center_y - step, 1, 2 * step + 1, EventsPanel_White);
            } else {
                Fill(center_x - step, center_y - dy * offset, 2 * step + 1, 1, EventsPanel_White);
            }
        }
    }

    void DrawText(const std::string& text, int32_t ulx, int32_t text_width, FontColor color, bool is_centered = false) {
        const int32_t uly = std::max((height - Text_GetHeight()) / 2, 0);

        /* a text is one pixel wider and higher with its shadow */
        if (text.empty() || text_width <= 0 || ulx + text_width >= width || uly + Text_GetHeight() >= height ||
            Text_GetWidth(text.c_str()) > text_width) {
            return;
        }

        WindowInfo window{};

        window.buffer = pixels.data();
        window.width = width;

        Text_TextLine(&window, text.c_str(), ulx, uly, text_width, is_centered, color);
    }
};

struct EventsPanelState {
    /* the buttons by their place in EventsPanelButton, empty while neither the panel nor the tab shows */
    std::vector<std::unique_ptr<Button>> buttons;
    Rect bounds{};
    bool is_open{false};
    /* what the pictures show */
    uint8_t team{0};
    uint32_t version{0};
    int32_t kind_mask{0};
    /* the lines of the list, the first one that shows and how many fit */
    std::vector<int32_t> lines;
    int32_t top_line{0};
    int32_t line_count{0};
    /* the event picked last */
    bool is_picked{false};
    TurnEvent picked;
    bool needs_drawing{false};
};

EventsPanelState EventsPanel_State;

bool EventsPanel_IsHuman(uint16_t team) {
    return team < PLAYER_TEAM_MAX - 1 && UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER;
}

void EventsPanel_Record(uint16_t team, TurnEventKind kind, const UnitInfo* unit, uint16_t owner, Point position) {
    TurnEvent event;

    event.kind = kind;
    event.unit_type = unit->GetUnitType();
    event.unit_id = static_cast<int32_t>(unit->GetId());
    event.number = unit->unit_id;
    event.owner = owner;
    event.grid_x = position.x;
    event.grid_y = position.y;

    if (unit->GetCustomName() != nullptr) {
        event.name = unit->GetCustomName();
    }

    TurnEvents_Add(team, event);
}

/* the units inside \p holder, and those inside them, are lost where it is */
void EventsPanel_RecordCargo(UnitInfo* holder, Point position) {
    for (SmartList<UnitInfo>* units : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            UnitInfo* const unit = it->Get();

            if (unit != holder && unit->GetOrder() == ORDER_IDLE && unit->GetParent() == holder) {
                EventsPanel_Record(unit->team, TURN_EVENT_LOST, unit, unit->team, position);
                EventsPanel_RecordCargo(unit, position);
            }
        }
    }
}

int32_t EventsPanel_GetSetting(const char* key, int32_t default_value) {
    return ResourceManager_GetSettings()->GetNumericValue(key, default_value);
}

void EventsPanel_SetSetting(const char* key, int32_t value) {
    ResourceManager_GetSettings()->SetNumericValue(key, value);
    (void)ResourceManager_GetSettings()->Save();
}

bool EventsPanel_IsWanted() {
    return EventsPanel_GetSetting("events_panel", 1) != 0 && GameManager_DisplayControlsInitialized &&
           GameManager_IsMainMenuEnabled && GameManager_GameState != GAME_STATE_7_SITE_SELECT &&
           GameManager_GameState != GAME_STATE_12_DEPLOYING_UNITS &&
           GameManager_GameState != GAME_STATE_13_SITE_SELECTED && EventsPanel_IsHuman(GameManager_PlayerTeam) &&
           !Autoplay_IsOn();
}

int32_t EventsPanel_GetKindMask() {
    /* the hidden kinds are kept, so that a new kind shows at first */
    return ~EventsPanel_GetSetting("events_panel_hidden", 0) & TURN_EVENT_MASK_ALL;
}

int32_t EventsPanel_Scale(int32_t value) { return static_cast<int32_t>(value * WindowManager_GetScale()); }

int32_t EventsPanel_GetLineHeight() { return Text_GetHeight() + 4; }

/* the text of the event in \p width pixels: a name that is too long is cut, the number of the unit stays */
std::string EventsPanel_GetText(const TurnEvent& event, int32_t width) {
    std::string name = event.name.empty() ? std::string(ResourceManager_GetUnit(event.unit_type).GetSingularName())
                                          : event.name;
    const std::string number = event.name.empty() ? std::format(" {}", event.number) : "";

    if (Text_GetWidth((name + number).c_str()) <= width) {
        return name + number;
    }

    while (!name.empty() && Text_GetWidth((name + "." + number).c_str()) > width) {
        /* all bytes of the last character */
        while (name.size() > 1 && (static_cast<uint8_t>(name.back()) & 0xC0) == 0x80) {
            name.pop_back();
        }

        name.pop_back();

        while (!name.empty() && name.back() == ' ') {
            name.pop_back();
        }
    }

    return name + "." + number;
}

/* a raised plate in the style of the buttons of the top bar */
EventsPanelImage EventsPanel_MakePlate(int32_t width, int32_t height, bool is_down) {
    EventsPanelImage image(width, height, 0);

    GameManager_DrawTopBarImage(image.pixels, width, height, is_down);

    return image;
}

EventsPanelImage EventsPanel_DrawToggle(int32_t width, int32_t height, bool is_down) {
    const FontColor color(0xA0, 0xA2, 0xE6);
    EventsPanelImage image = EventsPanel_MakePlate(width, height, is_down);

    if (EventsPanel_State.is_open) {
        const int32_t arrow_width = height;

        image.DrawText(_(e2fc), arrow_width, width - 2 * arrow_width, color, true);
        image.DrawArrow(width - arrow_width / 2 - 1, height / 2, 1, 0, 5);

    } else {
        const int32_t count = static_cast<int32_t>(std::count_if(
            EventsPanel_State.lines.begin(), EventsPanel_State.lines.end(), [](int32_t line) { return line >= 0; }));
        const std::string text = std::format("{}", count);
        const int32_t text_width = Text_GetWidth(text.c_str()) + 2;
        EventsPanelImage number(width - 4, Text_GetHeight() + 2, EventsPanel_Black);

        number.DrawText(text, std::max((number.width - text_width) / 2, 0), text_width, Fonts_BrightYellowColor);
        image.DrawArrow(width / 2, height / 4 + 1, -1, 0, 5);

        for (int32_t y = 0; y < number.height; ++y) {
            for (int32_t x = 0; x < number.width; ++x) {
                image.Fill(2 + x, height - number.height - 4 + y, 1, 1, number.pixels[y * number.width + x]);
            }
        }
    }

    return image;
}

EventsPanelImage EventsPanel_DrawKind(int32_t kind, int32_t width, int32_t height, bool is_down) {
    const FontColor color(0xA0, 0xA2, 0xE6);
    const bool is_on = (EventsPanel_State.kind_mask & (1 << kind)) != 0;
    const std::string count =
        std::format("{}", TurnEvents_Count(EventsPanel_State.team, static_cast<TurnEventKind>(kind)));
    const int32_t count_width = Text_GetWidth(count.c_str());
    const int32_t box_size = EventsPanel_SignSize + 2;
    const int32_t uly = (height - box_size) / 2;
    const int32_t sign_ulx = EventsPanel_Margin + box_size + EventsPanel_Margin;
    const int32_t text_ulx = sign_ulx + box_size + EventsPanel_Margin;
    EventsPanelImage image = EventsPanel_MakePlate(width, height, is_down);

    /* the box, with a check mark when the kind shows */
    image.Fill(EventsPanel_Margin, uly, box_size, box_size, EventsPanel_Tan);
    image.Fill(EventsPanel_Margin + 1, uly + 1, box_size - 2, box_size - 2, EventsPanel_Black);

    if (is_on) {
        for (int32_t step = 0; step < 7; ++step) {
            const int32_t y = step < 3 ? 5 + step : 9 - step;

            image.Fill(EventsPanel_Margin + 2 + step, uly + y, 1, 2, COLOR_CHROME_YELLOW);
        }
    }

    image.Fill(sign_ulx, uly, box_size, box_size, EventsPanel_Black);
    image.DrawSign(kind, sign_ulx + 1, uly + 1);

    image.DrawText(EventsPanel_GetKindName(kind), text_ulx, width - text_ulx - count_width - 2 * EventsPanel_Margin,
                   color);
    image.DrawText(count, width - EventsPanel_Margin - count_width - 2, count_width + 1, color);

    return image;
}

EventsPanelImage EventsPanel_DrawArrowButton(int32_t direction, int32_t width, int32_t height, bool is_down) {
    EventsPanelImage image = EventsPanel_MakePlate(width, height, is_down);

    image.DrawArrow(width / 2, height / 2, 0, direction, 5);

    return image;
}

EventsPanelImage EventsPanel_DrawLine(int32_t row, int32_t width, int32_t height) {
    const EventsPanelState& state = EventsPanel_State;
    const size_t line = static_cast<size_t>(state.top_line + row);
    const auto& events = TurnEvents_Get(state.team);
    EventsPanelImage image(width, height, EventsPanel_Black);

    if (line < state.lines.size() && state.lines[line] == TURNEVENTS_TURN_LINE) {
        image.Fill(0, 0, width, height, EventsPanel_Gray);
        image.Fill(0, 0, width, 1, EventsPanel_Tan);
        image.Fill(0, height - 1, width, 1, EventsPanel_Tan);

        char text[80];

        SDL_snprintf(text, sizeof(text), _(e301), TurnEvents_GetTurn(state.team));

        image.DrawText(text, EventsPanel_Margin, width - 2 * EventsPanel_Margin, Fonts_BrightYellowColor, true);

    } else if (line < state.lines.size() && state.lines[line] < static_cast<int32_t>(events.size())) {
        const TurnEvent& event = events[state.lines[line]];
        const int32_t uly = (height - EventsPanel_SignSize) / 2;
        const int32_t square_ulx = EventsPanel_Margin + EventsPanel_SignSize + EventsPanel_Margin;
        const int32_t text_ulx = square_ulx + 7 + EventsPanel_Margin;
        int32_t text_width = width - text_ulx - EventsPanel_Margin;

        if (state.is_picked && state.picked.kind == event.kind && state.picked.unit_id == event.unit_id &&
            state.picked.is_in_turn == event.is_in_turn) {
            image.Fill(1, 0, width - 2, height, EventsPanel_Brown);
        }

        image.DrawSign(event.kind, EventsPanel_Margin, uly);

        /* the color of the team of an enemy */
        if (event.kind == TURN_EVENT_SPOTTED || event.kind == TURN_EVENT_ATTACKER ||
            event.kind == TURN_EVENT_DESTROYED) {
            image.Fill(square_ulx, uly + 1, 7, 7, ResourceManager_GetTeamDisplayColor(event.owner));
        }

        if (event.kind == TURN_EVENT_ATTACKED && event.count > 1) {
            const std::string count = std::format("{}x", event.count);
            const int32_t count_width = Text_GetWidth(count.c_str());

            image.DrawText(count, width - EventsPanel_Margin - count_width - 2, count_width + 1,
                           Fonts_BrightYellowColor);
            text_width -= count_width + 2 * EventsPanel_Margin;
        }

        image.DrawText(EventsPanel_GetText(event, text_width), text_ulx, text_width, Fonts_BrightSilverColor);
    }

    image.Fill(0, 0, 1, height, EventsPanel_Tan);
    image.Fill(width - 1, 0, 1, height, EventsPanel_Tan);

    return image;
}

EventsPanelImage EventsPanel_DrawButton(int32_t index, int32_t width, int32_t height, bool is_down) {
    if (index == EVENTS_PANEL_BUTTON_TOGGLE) {
        return EventsPanel_DrawToggle(width, height, is_down);
    }

    if (index < EVENTS_PANEL_BUTTON_UP) {
        return EventsPanel_DrawKind(index - EVENTS_PANEL_BUTTON_KIND, width, height, is_down);
    }

    if (index < EVENTS_PANEL_BUTTON_LINE) {
        return EventsPanel_DrawArrowButton(index == EVENTS_PANEL_BUTTON_UP ? -1 : 1, width, height, is_down);
    }

    return EventsPanel_DrawLine(index - EVENTS_PANEL_BUTTON_LINE, width, height);
}

/* new pictures for the buttons, which keep theirs in the same memory */
void EventsPanel_Draw() {
    EventsPanelState& state = EventsPanel_State;
    const auto font = Text_GetFont();

    Text_SetFont(GNW_TEXT_FONT_5);

    for (int32_t index = 0; index < static_cast<int32_t>(state.buttons.size()); ++index) {
        if (Button* const button = state.buttons[index].get()) {
            const Rect bounds = button->GetBounds();
            const int32_t width = bounds.lrx - bounds.ulx;
            const int32_t height = bounds.lry - bounds.uly;
            const auto up = EventsPanel_DrawButton(index, width, height, false);
            const auto down = EventsPanel_DrawButton(index, width, height, true);

            std::copy(up.pixels.begin(), up.pixels.end(), button->GetUpData());
            std::copy(down.pixels.begin(), down.pixels.end(), button->GetDownData());
        }
    }

    Text_SetFont(font);

    state.needs_drawing = false;

    Rect bounds = state.bounds;

    win_draw_rect(WindowManager_GetWindow(WINDOW_MAIN_MAP)->id, &bounds);
}

void EventsPanel_AddButton(int32_t index, int32_t ulx, int32_t uly, int32_t width, int32_t height) {
    EventsPanelState& state = EventsPanel_State;

    if (static_cast<size_t>(index) >= state.buttons.size()) {
        state.buttons.resize(index + 1);
    }

    std::vector<uint8_t> empty(static_cast<size_t>(width) * height, EventsPanel_Black);
    auto button = std::make_unique<Button>(ulx, uly, width, height);

    button->CopyUp(empty.data());
    button->CopyDown(empty.data());
    button->SetFlags(0x20);
    button->SetRValue(EVENTS_PANEL_KEY + index);
    button->SetPValue(GNW_INPUT_PRESS + EVENTS_PANEL_KEY + index);
    button->RegisterButton(WindowManager_GetWindow(WINDOW_MAIN_MAP)->id);
    button->Enable();

    state.buttons[index] = std::move(button);
}

/* the number of lines the list should have now */
int32_t EventsPanel_GetWantedLines() {
    const WindowInfo* const map = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const int32_t row_height = EventsPanel_Scale(EventsPanel_RowHeight);
    /* the arrow, the check boxes and the arrows of the list */
    const int32_t room = map->window.lry - map->window.uly - 5 - (TURN_EVENT_KIND_COUNT + 2) * row_height;
    const int32_t max_lines = std::clamp(room / EventsPanel_GetLineHeight(), 1, EventsPanel_MaxLines);

    return std::min(std::max(static_cast<int32_t>(EventsPanel_State.lines.size()), EventsPanel_MinLines), max_lines);
}

int32_t EventsPanel_GetTabWidth() {
    /* room for three digits */
    return std::max(EventsPanel_Scale(EventsPanel_TabWidth), Text_GetWidth("999") + 8);
}

void EventsPanel_Show() {
    EventsPanelState& state = EventsPanel_State;
    const WindowInfo* const map = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const int32_t lrx = map->window.lrx - 2;
    int32_t uly = map->window.uly + 6;

    if (!state.is_open) {
        const int32_t width = EventsPanel_GetTabWidth();
        const int32_t height = EventsPanel_Scale(EventsPanel_TabHeight);

        state.bounds = {lrx - width + 1, uly, lrx, uly + height - 1};

        EventsPanel_AddButton(EVENTS_PANEL_BUTTON_TOGGLE, state.bounds.ulx, uly, width, height);

        return;
    }

    const int32_t row_height = EventsPanel_Scale(EventsPanel_RowHeight);
    const int32_t line_height = EventsPanel_GetLineHeight();
    const int32_t width = EventsPanel_Scale(EventsPanel_Width);
    const int32_t ulx = lrx - width + 1;

    state.bounds = {ulx, uly, lrx, uly};
    state.line_count = EventsPanel_GetWantedLines();

    EventsPanel_AddButton(EVENTS_PANEL_BUTTON_TOGGLE, ulx, uly, width, row_height);
    uly += row_height;

    for (int32_t kind = 0; kind < TURN_EVENT_KIND_COUNT; ++kind) {
        EventsPanel_AddButton(EVENTS_PANEL_BUTTON_KIND + kind, ulx, uly, width, row_height);
        uly += row_height;
    }

    for (int32_t row = 0; row < state.line_count; ++row) {
        EventsPanel_AddButton(EVENTS_PANEL_BUTTON_LINE + row, ulx, uly, width, line_height);
        uly += line_height;
    }

    EventsPanel_AddButton(EVENTS_PANEL_BUTTON_UP, ulx, uly, width / 2, row_height);
    EventsPanel_AddButton(EVENTS_PANEL_BUTTON_DOWN, ulx + width / 2, uly, width - width / 2, row_height);

    state.bounds.lry = uly + row_height - 1;
}

void EventsPanel_PickLine(int32_t row) {
    EventsPanelState& state = EventsPanel_State;
    const size_t line = static_cast<size_t>(state.top_line + row);
    const auto& events = TurnEvents_Get(state.team);

    if (row < 0 || row >= state.line_count || line >= state.lines.size() || state.lines[line] < 0 ||
        state.lines[line] >= static_cast<int32_t>(events.size())) {
        return;
    }

    ResourceManager_GetSoundManager().PlaySfx(MBUTT0);

    state.picked = events[state.lines[line]];
    state.is_picked = true;
    state.needs_drawing = true;

    GameManager_UpdateMainMapView(MAP_VIEW_CENTER, state.picked.grid_x, state.picked.grid_y);
}

bool EventsPanel_IsInside(int32_t x, int32_t y) {
    const Rect& bounds = EventsPanel_State.bounds;

    return !EventsPanel_State.buttons.empty() && x >= bounds.ulx && x <= bounds.lrx && y >= bounds.uly &&
           y <= bounds.lry;
}

}  // namespace

void EventsPanel_RecordHit(UnitInfo* target, UnitInfo* attacker, bool is_destroyed) {
    if (!target || !attacker || attacker->team == target->team) {
        return;
    }

    const Point position(target->grid_x, target->grid_y);

    if (is_destroyed && EventsPanel_IsHuman(attacker->team) && target->IsVisibleToTeam(attacker->team)) {
        EventsPanel_Record(attacker->team, TURN_EVENT_DESTROYED, target, target->team, position);
    }

    if (!EventsPanel_IsHuman(target->team)) {
        return;
    }

    if (attacker->IsVisibleToTeam(target->team)) {
        EventsPanel_Record(target->team, TURN_EVENT_ATTACKER, attacker, attacker->team,
                           Point(attacker->grid_x, attacker->grid_y));
    }

    EventsPanel_Record(target->team, TURN_EVENT_ATTACKED, target, target->team, position);

    if (is_destroyed) {
        EventsPanel_RecordCargo(target, position);
        EventsPanel_Record(target->team, TURN_EVENT_LOST, target, target->team, position);
    }
}

void EventsPanel_RecordLost(UnitInfo* unit) {
    if (unit && EventsPanel_IsHuman(unit->team)) {
        const Point position(unit->grid_x, unit->grid_y);

        EventsPanel_RecordCargo(unit, position);
        EventsPanel_Record(unit->team, TURN_EVENT_LOST, unit, unit->team, position);
    }
}

void EventsPanel_RecordDisabled(UnitInfo* unit) {
    if (unit && EventsPanel_IsHuman(unit->team)) {
        EventsPanel_Record(unit->team, TURN_EVENT_ATTACKED, unit, unit->team, Point(unit->grid_x, unit->grid_y));
    }
}

void EventsPanel_RecordSpotted(UnitInfo* unit, uint16_t team) {
    if (unit && unit->team != team && EventsPanel_IsHuman(team)) {
        EventsPanel_Record(team, TURN_EVENT_SPOTTED, unit, unit->team, Point(unit->grid_x, unit->grid_y));
    }
}

void EventsPanel_AfterLoad() {
    TurnEvents_EndLoad();

    if (GameManager_GameState != GAME_STATE_11_TURN_ACTIVE) {
        return;
    }

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (EventsPanel_IsHuman(team) && TurnEvents_GetTurn(team) == 0 && TurnEvents_Get(team).empty() &&
            (GameManager_PlayMode == PLAY_MODE_SIMULTANEOUS_MOVES || GameManager_ActiveTurnTeam == team)) {
            TurnEvents_StartTurn(team, GameManager_TurnCounter);
        }
    }
}

void EventsPanel_Update(bool is_covered) {
    EventsPanelState& state = EventsPanel_State;

    if (!EventsPanel_IsWanted()) {
        EventsPanel_Hide();

        return;
    }

    const bool is_open = EventsPanel_GetSetting("events_panel_open", 0) != 0;
    const int32_t kind_mask = EventsPanel_GetKindMask();
    bool is_new = state.buttons.empty();

    if (is_new || state.version != TurnEvents_GetVersion() || state.team != GameManager_PlayerTeam ||
        state.kind_mask != kind_mask) {
        if (state.team != GameManager_PlayerTeam || TurnEvents_Get(GameManager_PlayerTeam).empty()) {
            state.is_picked = false;
            state.top_line = 0;
        }

        state.team = GameManager_PlayerTeam;
        state.version = TurnEvents_GetVersion();
        state.kind_mask = kind_mask;
        state.lines = TurnEvents_GetLines(state.team, kind_mask);
        state.needs_drawing = true;
    }

    /* buttons that are made now would lie above those of the other panel */
    if (!is_covered) {
        const auto font = Text_GetFont();

        Text_SetFont(GNW_TEXT_FONT_5);

        const bool is_other_size = is_open && EventsPanel_GetWantedLines() != state.line_count;

        if (!is_new && (is_open != state.is_open || is_other_size)) {
            EventsPanel_Hide();

            is_new = true;
        }

        if (is_new) {
            state.is_open = is_open;

            EventsPanel_Show();

            state.needs_drawing = true;
        }

        Text_SetFont(font);
    }

    const int32_t max_top_line = std::max(static_cast<int32_t>(state.lines.size()) - state.line_count, 0);

    if (state.top_line > max_top_line) {
        state.top_line = max_top_line;
        state.needs_drawing = true;
    }

    if (state.needs_drawing && !state.buttons.empty()) {
        EventsPanel_Draw();
    }
}

void EventsPanel_Hide() {
    if (!EventsPanel_State.buttons.empty()) {
        EventsPanel_State.buttons.clear();

        if (GameManager_DisplayControlsInitialized) {
            GameManager_UpdateDrawBounds();
        }
    }
}

void EventsPanel_Toggle() {
    if (EventsPanel_IsWanted()) {
        ResourceManager_GetSoundManager().PlaySfx(MBUTT0);

        EventsPanel_SetSetting("events_panel_open", EventsPanel_GetSetting("events_panel_open", 0) == 0);
    }
}

bool EventsPanel_ProcessKey(int32_t key) {
    const int32_t index = key - EVENTS_PANEL_KEY;

    if (index < 0 || index >= EVENTS_PANEL_KEY_COUNT) {
        return false;
    }

    if (EventsPanel_State.buttons.empty()) {
        return true;
    }

    if (index == EVENTS_PANEL_BUTTON_TOGGLE) {
        EventsPanel_Toggle();

    } else if (index < EVENTS_PANEL_BUTTON_UP) {
        ResourceManager_GetSoundManager().PlaySfx(MBUTT0);
        EventsPanel_SetSetting("events_panel_hidden", EventsPanel_GetSetting("events_panel_hidden", 0) ^
                                                          (1 << (index - EVENTS_PANEL_BUTTON_KIND)));

    } else if (index < EVENTS_PANEL_BUTTON_LINE) {
        /* a page, the last line of the page before stays */
        const int32_t page = std::max(EventsPanel_State.line_count - 1, 1);

        ResourceManager_GetSoundManager().PlaySfx(MBUTT0);
        EventsPanel_Scroll(index == EVENTS_PANEL_BUTTON_UP ? -page : page);

    } else {
        EventsPanel_PickLine(index - EVENTS_PANEL_BUTTON_LINE);
    }

    return true;
}

void EventsPanel_Scroll(int32_t lines) {
    EventsPanelState& state = EventsPanel_State;
    const int32_t max_top_line = std::max(static_cast<int32_t>(state.lines.size()) - state.line_count, 0);
    const int32_t top_line = std::clamp(state.top_line + lines, 0, max_top_line);

    if (top_line != state.top_line) {
        state.top_line = top_line;
        state.needs_drawing = true;
    }
}

int32_t EventsPanel_GetCoveredWidth() {
    if (!EventsPanel_IsWanted()) {
        return 0;
    }

    return EventsPanel_GetSetting("events_panel_open", 0) != 0 ? EventsPanel_Scale(EventsPanel_Width)
                                                               : EventsPanel_GetTabWidth();
}

bool EventsPanel_IsMouseOver(int32_t x, int32_t y) { return EventsPanel_IsInside(x, y); }

bool EventsPanel_IsMouseOverList(int32_t x, int32_t y) {
    return EventsPanel_State.is_open && EventsPanel_IsInside(x, y);
}

const char* EventsPanel_GetKindName(int32_t kind) {
    switch (kind) {
        case TURN_EVENT_LOST:
            return _(e2fd);

        case TURN_EVENT_ATTACKED:
            return _(e2fe);

        case TURN_EVENT_SPOTTED:
            return _(e2ff);

        case TURN_EVENT_ATTACKER:
            return _(e300);

        case TURN_EVENT_DESTROYED:
            return _(e308);

        default:
            return "";
    }
}
