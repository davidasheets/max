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

#include "unittypeselector.hpp"

#include <SDL3/SDL.h>

#include <algorithm>

#include "game_manager.hpp"
#include "mousewheel.hpp"
#include "reportstats.hpp"
#include "resource_manager.hpp"
#include "sound_manager.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

EVENTS_REGISTER_EVENT(UnitSelectEvent);

EventUnitSelect::EventUnitSelect(UnitTypeSelector* selector, int16_t value) : selector(selector), value(value) {}
uint16_t EventUnitSelect::GetEventId() const { return EVENTS_GET_EVENT_ID(UnitSelectEvent); }
UnitTypeSelector* EventUnitSelect::GetSelector() const { return selector; }
bool EventUnitSelect::GetValue() const { return value; }

UnitTypeSelector::UnitTypeSelector(Window* window, WindowInfo* window_info, SmartObjectArray<ResourceID> unit_types,
                                   uint16_t team, int32_t key_code, Button* button_scroll_up,
                                   Button* button_scroll_down)
    : window(window),
      window_info(*window_info),
      unit_types(unit_types),
      key_code(key_code),
      button_scroll_up(button_scroll_up),
      button_scroll_down(button_scroll_down),
      team(team),
      page_min_index(0),
      page_max_index(0) {
    int32_t width;
    int32_t height;

    button_scroll_up->SetRValue(this->key_code);
    button_scroll_up->SetPValue(GNW_INPUT_PRESS);
    button_scroll_up->SetSfx(KCARG0);
    button_scroll_up->RegisterButton(this->window_info.id);

    button_scroll_down->SetRValue(this->key_code + 1);
    button_scroll_down->SetPValue(GNW_INPUT_PRESS + 1);
    button_scroll_down->SetSfx(KCARG0);
    button_scroll_down->RegisterButton(this->window_info.id);

    max_item_count = (this->window_info.window.lry - this->window_info.window.uly) / 32;

    width = this->window_info.window.lrx - this->window_info.window.ulx;
    height = max_item_count * 32;

    for (int32_t i = 0; i < max_item_count; ++i) {
        button_group.Add(win_register_button(this->window_info.id, this->window_info.window.ulx,
                                             this->window_info.window.uly + i * 32, width, 32, -1, -1, -1,
                                             this->key_code + 2 + i, nullptr, nullptr, nullptr, 0x00));
    }

    image = reinterpret_cast<struct ImageSimpleHeader*>(SDL_malloc(
        width * height + sizeof(image->width) + sizeof(image->height) + sizeof(image->ulx) + sizeof(image->uly)));

    image->width = width;
    image->height = height;
    image->ulx = 0;
    image->uly = 0;

    buf_to_buf(this->window_info.buffer, width, height, this->window_info.width, &image->transparent_color,
               image->width);
}

UnitTypeSelector::~UnitTypeSelector() { SDL_free(image); }

ResourceID UnitTypeSelector::GetLast() {
    ResourceID unit_type;

    if (unit_types.GetCount()) {
        unit_type = *unit_types[page_max_index];
    } else {
        unit_type = INVALID_ID;
    }

    return unit_type;
}

void UnitTypeSelector::ScrollTo(int64_t index) {
    if (index < page_min_index) {
        page_min_index = index;
    }

    if ((page_min_index + max_item_count) <= index) {
        page_min_index = index - max_item_count + 1;
    }

    if ((page_min_index + max_item_count) > unit_types.GetCount()) {
        page_min_index = unit_types.GetCount() - max_item_count;
    }

    if (page_min_index < 0) {
        page_min_index = 0;
    }
}

void UnitTypeSelector::AddItems(SmartObjectArray<ResourceID> array) {
    ResourceID unit_type;

    unit_type = GetLast();
    page_max_index = (*array).Find(&unit_type);

    if (page_max_index < 0) {
        page_max_index = 0;
    }

    unit_types = array;
    ScrollTo(page_max_index);
    Draw();

    if (!unit_types.GetCount() || GetLast() != unit_type) {
        Select(0);
    }
}

void UnitTypeSelector::Add(ResourceID unit_type, int64_t position) {
    if (unit_types.GetCount() < position) {
        position = unit_types.GetCount();
    }

    page_max_index = position;
    unit_types.Insert(&unit_type, position);
    Select(0);
    ScrollTo(page_max_index);
    Draw();
}

void UnitTypeSelector::RemoveLast() {
    if (unit_types.GetCount()) {
        unit_types.Remove(page_max_index);

        if (unit_types.GetCount() <= page_max_index) {
            page_max_index = static_cast<int64_t>(unit_types.GetCount()) - 1;
        }

        if (page_max_index < 0) {
            page_max_index = 0;
        }

        Select(0);
        ScrollTo(page_max_index);
        Draw();
    }
}

bool UnitTypeSelector::ProcessKeys(int32_t key_press) {
    bool result;

    if ((key_code + 2) <= key_press && (key_code + 2 + max_item_count) > key_press) {
        int64_t position;

        position = key_press + page_min_index - 2 - key_code;

        if (unit_types.GetCount() > position) {
            if (page_max_index == position) {
                Select(1);
            } else {
                page_max_index = position;
                Draw();
                Select(0);
            }
        }

        result = true;
    } else if (key_press == GNW_KB_KEY_UP) {
        if (page_max_index > 0) {
            --page_max_index;

            if (page_max_index < page_min_index) {
                page_min_index = page_max_index;
            }

            Draw();
            Select(0);
        }

        result = true;
    } else if (key_press == GNW_KB_KEY_DOWN) {
        if (page_max_index < static_cast<int64_t>(unit_types.GetCount()) - 1) {
            ++page_max_index;

            if (page_max_index > (page_min_index + max_item_count - 1)) {
                page_min_index = page_max_index - max_item_count + 1;
            }

            Draw();
            Select(0);
        }

        result = true;
    } else if (key_press == GNW_KB_KEY_PAGEDOWN || key_code + 1 == key_press) {
        int32_t time_stamp;

        // The list rows are mapped to unit types as row index + page_min_index at the time the row's key code is
        // consumed, not at the time the row was clicked. Background processing during the scroll animation would
        // otherwise queue row clicks that are resolved against a different page than the one shown under the mouse
        // cursor when the user clicked, selecting (or building) a different unit type than the one clicked on.
        button_group.DisableAll();

        for (int32_t i = 0; i < max_item_count; ++i) {
            time_stamp = timer_get();
            ++page_min_index;

            if ((page_min_index + max_item_count) > unit_types.GetCount()) {
                --page_min_index;
                break;
            }

            Draw();
            process_bk();

            while ((timer_get() - time_stamp) < TIMER_FPS_TO_MS(48)) {
                SDL_Delay(1);
            }
        }

        button_group.EnableAll();

        result = true;
    } else if (key_press == GNW_KB_KEY_PAGEUP || key_code == key_press) {
        int32_t time_stamp;

        // See the page down case above.
        button_group.DisableAll();

        for (int32_t i = 0; i < max_item_count && page_min_index > 0; ++i) {
            time_stamp = timer_get();
            --page_min_index;

            Draw();
            process_bk();

            while ((timer_get() - time_stamp) < TIMER_FPS_TO_MS(48)) {
                SDL_Delay(1);
            }
        }

        button_group.EnableAll();

        result = true;
    } else if (key_press == GNW_INPUT_PRESS || key_press == GNW_INPUT_PRESS + 1) {
        button_scroll_up->PlaySound();
        result = true;

    } else {
        result = false;
    }

    return result;
}

/* The mouse wheel, when the pointer is over the list: one notch does what the arrow button does (a page), wheel up is
 * the up arrow, without its click sound. \return true if the pointer is over the list. */
bool UnitTypeSelector::ProcessWheel(int32_t notches) {
    int32_t x;
    int32_t y;

    window->GetCursorPosition(x, y);

    if (notches == 0 || x < window_info.window.ulx || x >= window_info.window.lrx || y < window_info.window.uly ||
        y >= window_info.window.lry) {
        return false;
    }

    for (int32_t count = std::abs(notches); count > 0; --count) {
        ProcessKeys(notches > 0 ? key_code : key_code + 1);
    }

    /* the pages scroll slowly: turns of the wheel meanwhile are not scrolled afterwards */
    MouseWheel_Reset();

    return true;
}

void UnitTypeSelector::Select(uint8_t value) {
    EventUnitSelect event(this, value);
    ResourceManager_GetSoundManager().PlaySfx(KCARG0);
    window->EventHandler(&event);
}

void UnitTypeSelector::PushBack(ResourceID unit_type) { Add(unit_type, unit_types.GetCount()); }

void UnitTypeSelector::Draw() {
    int32_t width;

    width = window_info.window.lrx - window_info.window.ulx;

    buf_to_buf(&image->transparent_color, image->width, image->height, image->width, window_info.buffer,
               window_info.width);
    Text_SetFont(GNW_TEXT_FONT_5);

    for (int32_t i = 0; i < max_item_count && i + page_min_index < unit_types.GetCount(); ++i) {
        const ResourceID unit_type = *unit_types[page_min_index + i];

        ReportStats_DrawListItem(window_info.buffer, window_info.width, unit_type,
                                 GetItemNameAt(static_cast<uint32_t>(page_min_index + i)).c_str(), 0, i * 32, width,
                                 0xA2);
    }

    if (unit_types.GetCount() && (page_max_index >= page_min_index) &&
        (page_max_index < (page_min_index + max_item_count))) {
        int32_t height;
        uint32_t flags;

        height = (page_max_index - page_min_index) * 32;
        flags = ResourceManager_GetUnit(*unit_types[page_max_index]).GetFlags();

        GameManager_DrawUnitSelector(window_info.buffer, window_info.width, 0, height, 0, height, 32, height + 32,
                                     flags & BUILDING ? 0x40000 : 0x20000, flags & BUILDING);
    }

    if (page_min_index > 0) {
        button_scroll_up->Enable();
    } else {
        button_scroll_up->Disable();
    }

    if ((page_min_index + max_item_count) < unit_types.GetCount()) {
        button_scroll_down->Enable();
    } else {
        button_scroll_down->Disable();
    }

    win_draw_rect(window_info.id, &window_info.window);
}

int64_t UnitTypeSelector::GetPageMaxIndex() const { return page_max_index; }

std::string UnitTypeSelector::GetItemName(ResourceID unit_type) const {
    return std::string(ResourceManager_GetUnit(unit_type).GetSingularName());
}

std::string UnitTypeSelector::GetItemNameAt(uint32_t index) const { return GetItemName(*unit_types[index]); }

/* Marks \p unit_type in the list and scrolls to it, without the selection event. \return false if it is not listed. */
bool UnitTypeSelector::SelectUnitType(ResourceID unit_type) {
    for (uint32_t i = 0; i < unit_types.GetCount(); ++i) {
        if (*unit_types[i] == unit_type) {
            SetPageMaxIndex(i);

            return true;
        }
    }

    return false;
}

void UnitTypeSelector::SetPageMaxIndex(int64_t index) {
    page_max_index = std::clamp<int64_t>(index, 0, std::max<int64_t>(0, static_cast<int64_t>(unit_types.GetCount()) - 1));

    ScrollTo(page_max_index);
}
