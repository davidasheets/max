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

#ifndef UNITTYPESELECTOR_HPP
#define UNITTYPESELECTOR_HPP

#include <string>

#include "button.hpp"
#include "buttonmanager.hpp"
#include "events.hpp"
#include "smartobjectarray.hpp"
#include "window.hpp"

class UnitTypeSelector;

class EventUnitSelect : public Event {
    UnitTypeSelector* selector;
    uint8_t value;

public:
    EventUnitSelect(UnitTypeSelector* selector, int16_t value);
    uint16_t GetEventId() const;
    UnitTypeSelector* GetSelector() const;
    bool GetValue() const;
};

EVENTS_DECLARE_EVENT_ID(UnitSelectEvent);

class UnitTypeSelector {
protected:
    Window* window;
    WindowInfo window_info;
    SmartObjectArray<ResourceID> unit_types;
    uint16_t team;
    int64_t page_min_index;
    int64_t page_max_index;
    int64_t max_item_count;
    struct ImageSimpleHeader* image;
    int32_t key_code;
    ButtonManager button_group;
    Button* button_scroll_up;
    Button* button_scroll_down;

public:
    UnitTypeSelector(Window* window, WindowInfo* window_info, SmartObjectArray<ResourceID> unit_types, uint16_t team,
                     int32_t key_code, Button* button_scroll_up, Button* button_scroll_down);
    virtual ~UnitTypeSelector();

    ResourceID GetLast();
    void ScrollTo(int64_t index);
    void AddItems(SmartObjectArray<ResourceID> unit_types);
    void Select(uint8_t value);
    void PushBack(ResourceID unit_type);
    int64_t GetPageMaxIndex() const;
    void SetPageMaxIndex(int64_t index);
    bool SelectUnitType(ResourceID unit_type);

    virtual void Add(ResourceID unit_type, int64_t position);
    virtual void RemoveLast();
    virtual bool ProcessKeys(int32_t key_press);
    bool ProcessWheel(int32_t notches);
    virtual void Draw();
    /* the name of a unit type in the list, its singular name unless a selector shows another */
    [[nodiscard]] virtual std::string GetItemName(ResourceID unit_type) const;
    [[nodiscard]] virtual std::string GetItemNameAt(uint32_t index) const;
};

#endif /* UNITTYPESELECTOR_HPP */
