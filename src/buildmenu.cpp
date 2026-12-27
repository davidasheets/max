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

#include "buildmenu.hpp"

#include <algorithm>
#include <cstdlib>
#include <array>
#include <vector>

#include "abstractmenu.hpp"
#include "aidifficulty.hpp"
#include "autotransfer.hpp"
#include "builder.hpp"
#include "buildhotkeys.hpp"
#include "buildingsetlayout.hpp"
#include "buildingsets.hpp"
#include "cargo.hpp"
#include "constructorblocks.hpp"
#include "constructorseries.hpp"
#include "hash.hpp"
#include "cursor.hpp"
#include "game_manager.hpp"
#include "gfx.hpp"
#include "grbuf.h"
#include "helpmenu.hpp"
#include "menu.hpp"
#include "message_manager.hpp"
#include "missionmanager.hpp"
#include "mousewheel.hpp"
#include "order_gate.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "reportstats.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "sound_manager.hpp"
#include "text.hpp"
#include "unit.hpp"
#include "units_manager.hpp"
#include "unitstats.hpp"
#include "unittypeselector.hpp"
#include "window_manager.hpp"

class BuildUnitTypeSelector : public UnitTypeSelector {
    uint8_t* sprite;
    UnitInfo* unit;
    int32_t road_bridge_index{-1};
    std::vector<std::string> custom_names;

public:
    BuildUnitTypeSelector(Window* window, WindowInfo* window_info, SmartObjectArray<ResourceID> unit_types,
                          UnitInfo* unit, int32_t key_code, Button* button_scroll_up, Button* button_scroll_down);
    ~BuildUnitTypeSelector();

    void Draw();
    void DrawRoadBridgeIcon();
    /* item 187: the blocks of a constructor are "Road (2x2)", "Bridge (2x2)" and "Water Platform (2x2)" */
    [[nodiscard]] std::string GetItemName(ResourceID unit_type) const override;
    /* item 186/187/191: virtual "Road/Bridge" / "Road/Bridge (2x2)" entry and custom building set names */
    [[nodiscard]] std::string GetItemNameAt(uint32_t index) const override;
    void SetRoadBridgeIndex(int32_t index) { road_bridge_index = index; }
    void SetCustomNames(std::vector<std::string> names) { custom_names = std::move(names); }
    [[nodiscard]] bool IsRoadBridgeSelected() const {
        return custom_names.empty() && road_bridge_index >= 0 && GetPageMaxIndex() == road_bridge_index;
    }
};

/* the speeds of the three Build buttons */
static constexpr int32_t BuildMenu_BuildRates[3] = {1, 2, 4};

/* the checkboxes next to the build buttons are on (setting "build_rate_checkboxes") */
static bool BuildMenu_AreRateCheckboxesOn() {
    return ResourceManager_GetSettings()->GetNumericValue("build_rate_checkboxes", 1) != 0;
}

/* item 198: the T boxes beside the costs of the builder's build menu (setting "build_exact_transfer") */
static bool BuildMenu_IsExactTransferOn() {
    return ResourceManager_GetSettings()->GetNumericValue("build_exact_transfer", 1) != 0;
}

/* Item 198: the material the builder takes from the complex next to it (amount > 0) or gives back to it (amount < 0) to
 * hold exactly \p cost; false when it cannot (no complex next to it, too little material, the cost is more than the
 * builder holds, it holds the cost already). What goes back is cut to the free room of the complex, nothing is lost.
 */
static bool BuildMenu_GetExactTransfer(UnitInfo* unit, int32_t cost, UnitInfo** storage, int32_t* amount) {
    const int32_t capacity = unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE);
    const int32_t change = cost - unit->storage;

    if (cost <= 0 || cost > capacity || change == 0) {
        return false;
    }

    int32_t available;
    UnitInfo* const source = GameManager_GetFillEmptyStorage(unit, change > 0, available);

    if (!source || available <= 0 || (change > 0 && available < change)) {
        return false;
    }

    *storage = source;
    *amount = change > 0 ? change : -std::min(-change, available);

    return true;
}

/* item 198: moves raw material between a builder and a storage building of its complex as the transfer order does
 * (UnitInfo::ProcessTransfer), at once
 */
static void BuildMenu_MoveRaw(UnitInfo* source, UnitInfo* target, int32_t amount) {
    target->TransferRaw(amount);

    if (source->GetComplex()) {
        source->GetComplex()->material -= amount;
    }

    if (source->storage >= amount) {
        source->storage -= amount;

    } else {
        amount -= source->storage;
        source->storage = 0;

        source->GetComplex()->Transfer(-amount, 0, 0);
        source->GetComplex()->material += amount;
    }
}

/* constructors and engineers have a default of their own, factories another */
static const char* BuildMenu_GetDefaultSetting(const UnitInfo* unit) {
    return (unit->flags & STATIONARY) ? "default_build_rate_factory" : "default_build_rate_builder";
}

/* the speed the menu of \p unit starts with, 0 for the speed the unit had last (no default, or the checkboxes are
 * off); a training hall has the normal speed only
 */
static int32_t BuildMenu_GetDefaultBuildRate(const UnitInfo* unit) {
    if (!BuildMenu_AreRateCheckboxesOn()) {
        return 0;
    }

    const int32_t rate = ResourceManager_GetSettings()->GetNumericValue(BuildMenu_GetDefaultSetting(unit), 0);

    if (rate != 1 && rate != 2 && rate != 4) {
        return 0;
    }

    return (rate > 1 && unit->GetUnitType() == TRAINHAL) ? 0 : rate;
}

/* what the builder offers: the units of the game's rules and, for a constructor, the blocks of four roads or platforms
 * of the rules of items 152 and 153
 */
static std::vector<ResourceID> BuildMenu_GetBuildableUnits(UnitInfo* unit) {
    std::vector<ResourceID> result = Builder_GetBuildableUnits(unit->team, unit->GetUnitType());

    if (unit->GetUnitType() == CONSTRCT && UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER) {
        for (const ResourceID block : {ROAD, BRIDGE, WTRPLTFM}) {
            if (ConstructorBlocks_IsBlockType(block) && Builder_IsBuildable(unit->team, block) &&
                std::find(result.begin(), result.end(), block) == result.end()) {
                result.push_back(block);
            }
        }
    }

    return result;
}

class AbstractBuildMenu : public AbstractMenu {
protected:
    WindowInfo window;
    UnitInfo* unit;

    bool event_success;
    bool event_click_cancel;
    bool event_click_path_build;
    bool event_click_square_build;
    bool event_release;

    uint16_t build_rate;

    /* the unit type whose picture and costs are shown, redrawn when the build rate changes */
    ResourceID shown_unit_type;

    SmartObjectArray<ResourceID> unit_types;
    int32_t road_bridge_index{-1};
    BuildUnitTypeSelector* selector;

    Button* button_up_arrow;
    Button* button_down_arrow;
    Button* button_description;
    Button* button_done;
    Button* button_help;
    Button* button_cancel;
    Button* button_path_build;
    Button* button_square_build;
    Button* button_auto_transfer;
    Button* button_sets;

    bool sets_mode{false};
    std::vector<BuildingSet> saved_sets;

    /* item 337: the picked set as it will be placed, turned and mirrored with the buttons under its plan */
    BuildingSet placed_set;
    int64_t placed_set_index{-1};
    Button* button_turn{nullptr};
    Button* button_mirror{nullptr};
    Image* plan_background{nullptr};
    Image* plan_buttons_background{nullptr};

    [[nodiscard]] int64_t GetPickedSet() const;
    void UpdatePlacedSet();
    void ChangePlacedSet(bool mirror);
    void ShowPlan();
    void HidePlan();
    void DrawPlan();

    /* item 243: the Hotkey button; down, the next Done, Path or Square picks the build a key is set for, then the
     * next key press is that key
     */
    Button* button_hotkey{nullptr};
    bool hotkey_armed{false};
    bool hotkey_capture{false};
    BuildHotkey hotkey_pending;
    /* what the picture shows instead of the description, for the type hotkey_info_type */
    std::string hotkey_info;
    ResourceID hotkey_info_type{INVALID_ID};

    void SetHotkeyArmed(bool armed);
    void BeginHotkeyCapture(ResourceID unit_type, bool road_bridge, int32_t build_mode);
    bool ProcessHotkeyCapture(int32_t key);
    [[nodiscard]] std::string GetHotkeyText(ResourceID unit_type);

    Button* build_rate_x1;
    Button* build_rate_x2;
    Button* build_rate_x4;

    /* checkboxes beside the three build buttons, the checked one is the speed the menu starts with (item 44) */
    Button* build_rate_check[3];

    /* item 198: the T boxes right of the costs, and what is under them */
    Button* button_exact[3]{};
    Image* exact_background[3]{};

    int32_t GetCost(ResourceID unit_type, int32_t rate);
    void DrawExactTransfer(ResourceID unit_type);
    void DrawSpeedPrice(ResourceID unit_type, int32_t max_build_rate);
    bool DrawRoadBridgePortrait(WindowInfo* local_window);
    void ExactTransfer(int32_t index);

    Image* stats_background;
    Image* turns_background_x1;
    Image* cost_background_x1;
    Image* turns_background_x2;
    Image* cost_background_x2;
    Image* turns_background_x4;
    Image* cost_background_x4;

public:
    AbstractBuildMenu(ResourceID resource_id, UnitInfo* unit);
    ~AbstractBuildMenu();

    bool EventHandler(Event* event);

    virtual bool ProcessKey(int32_t key);
    virtual void ProcessWheel(int32_t notches);
    virtual void InitControls();
    virtual int32_t GetTurnsToBuild(ResourceID unit_type);
    virtual void Build() = 0;
    virtual bool Select(UnitTypeSelector* type_selector, bool mode);

    void Draw(ResourceID unit_type);
    bool Run();

protected:
    void CreateBuildRateCheckboxes(int32_t uly_x1, int32_t uly_x2, int32_t uly_x4);
    void SelectBuildRate(int32_t rate);
    void SetDefaultBuildRate(int32_t rate);
};

int32_t BuildMenu_GetUsualBuildRate(UnitInfo* unit) {
    const int32_t rate = BuildMenu_GetDefaultBuildRate(unit);

    /* the default speed of the checkboxes wins over the speed the builder used last */
    return rate != 0 ? rate : std::max<int32_t>(1, unit->GetBuildRate());
}

class MobileBuildMenu : public AbstractBuildMenu {
public:
    MobileBuildMenu(UnitInfo* unit);
    ~MobileBuildMenu();

    void Build();
};

class FactoryBuildMenu : public AbstractBuildMenu {
    SmartObjectArray<ResourceID> build_queue;
    ResourceID building_id;
    UnitTypeSelector* cargo_selector;
    UnitTypeSelector* active_selector;

    Button* button_build_queue_up_arrow;
    Button* button_build_queue_down_arrow;
    Button* button_build_queue_delete;
    Button* button_build_queue_build;
    Button* button_build_queue_repeat;

    void AddSelection();
    void RemoveSelection();

public:
    FactoryBuildMenu(UnitInfo* unit);
    ~FactoryBuildMenu();

    bool ProcessKey(int32_t key);
    void ProcessWheel(int32_t notches);
    void InitControls();
    int32_t GetTurnsToBuild(ResourceID unit_type);
    void Build();
    bool Select(UnitTypeSelector* type_selector, bool mode);
};

BuildUnitTypeSelector::BuildUnitTypeSelector(Window* window, WindowInfo* window_info,
                                             SmartObjectArray<ResourceID> unit_types, UnitInfo* unit, int32_t key_code,
                                             Button* button_scroll_up, Button* button_scroll_down)
    : UnitTypeSelector(window, window_info, unit_types, unit->team, key_code, button_scroll_up, button_scroll_down),
      unit(unit) {
    struct ImageSimpleHeader* local_image;
    int32_t width;
    int32_t height;

    width = 20;
    height = max_item_count * 32;

    sprite = new (std::nothrow) uint8_t[4 * sizeof(uint16_t) + width * height];
    local_image = reinterpret_cast<struct ImageSimpleHeader*>(sprite);

    local_image->width = width;
    local_image->height = height;

    buf_to_buf(&window_info->buffer[115], width, height, window_info->width, &local_image->transparent_color, width);
}

BuildUnitTypeSelector::~BuildUnitTypeSelector() { delete[] sprite; }

std::string BuildUnitTypeSelector::GetItemName(ResourceID unit_type) const {
    std::string name = UnitTypeSelector::GetItemName(unit_type);

    if (ConstructorBlocks_IsBlock(unit, unit_type)) {
        name += " (2x2)";
    }

    return name;
}

std::string BuildUnitTypeSelector::GetItemNameAt(uint32_t index) const {
    if (!custom_names.empty() && index < custom_names.size()) {
        return custom_names[index];
    }

    if (road_bridge_index >= 0 && static_cast<int32_t>(index) == road_bridge_index) {
        return unit->GetUnitType() == CONSTRCT ? _(df0e) : _(df0d);
    }

    return GetItemName(*unit_types[index]);
}

/* Item 274: the icon of the Road/Bridge entry is half road, half bridge, split by the diagonal from the upper right to
 * the lower left corner: the road above it (as drawn by the list), the bridge below it
 */
void BuildUnitTypeSelector::DrawRoadBridgeIcon() {
    if (!custom_names.empty() || road_bridge_index < page_min_index ||
        road_bridge_index >= page_min_index + max_item_count || !image) {
        return;
    }

    constexpr int32_t size = 32;
    const int32_t row_y = static_cast<int32_t>(road_bridge_index - page_min_index) * size;
    std::array<uint8_t, size * size> bridge{};

    if (row_y + size > image->height || size > image->width) {
        return;
    }

    /* the bridge's icon on the list's own background */
    for (int32_t y = 0; y < size; ++y) {
        for (int32_t x = 0; x < size; ++x) {
            bridge[x + y * size] = (&image->transparent_color)[x + (row_y + y) * image->width];
        }
    }

    ReportStats_DrawListItemIcon(bridge.data(), size, BRIDGE, GameManager_PlayerTeam, 16, 16);

    for (int32_t y = 0; y < size; ++y) {
        for (int32_t x = size - 1 - y; x < size; ++x) {
            window_info.buffer[x + (row_y + y) * window_info.width] = bridge[x + y * size];
        }
    }

    /* the frame of the picked entry is drawn again over the bridge half */
    if (page_max_index == road_bridge_index) {
        const uint32_t flags = ResourceManager_GetUnit(ROAD).GetFlags();

        GameManager_DrawUnitSelector(window_info.buffer, window_info.width, 0, row_y, 0, row_y, 32, row_y + 32,
                                     flags & BUILDING ? 0x40000 : 0x20000, flags & BUILDING);
    }

    Rect bounds{window_info.window.ulx, window_info.window.uly + row_y, window_info.window.ulx + size,
                window_info.window.uly + row_y + size};

    win_draw_rect(window_info.id, &bounds);
}

void BuildUnitTypeSelector::Draw() {
    struct ImageSimpleHeader* local_image;
    int32_t consumption_rate;
    Rect bounds;
    int32_t turns;
    ColorIndex color;

    local_image = reinterpret_cast<struct ImageSimpleHeader*>(sprite);

    UnitTypeSelector::Draw();

    DrawRoadBridgeIcon();

    buf_to_buf(&local_image->transparent_color, local_image->width, local_image->height, local_image->width,
               &window_info.buffer[115], window_info.width);

    Text_SetFont(GNW_TEXT_FONT_5);

    consumption_rate = Cargo_GetRawConsumptionRate(unit->GetUnitType(), 1);

    for (uint32_t i = 0; i < max_item_count && i < unit_types.GetCount(); ++i) {
        turns = UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[unit->team], *unit_types[i + page_min_index])
                    ->GetAttribute(ATTRIB_TURNS) *
                ConstructorBlocks_GetTurnsFactor(unit->GetUnitType(), *unit_types[i + page_min_index], unit->team);

        if ((unit->flags & STATIONARY) || unit->storage >= turns * consumption_rate) {
            color = 0xA2;

        } else {
            color = COLOR_RED;
        }

        ReportStats_DrawNumber(&window_info.buffer[(i * 32 + 16 - Text_GetHeight() / 2) * window_info.width + 135],
                               turns, 20, window_info.width, color);
    }

    bounds.ulx = window_info.window.ulx + 115;
    bounds.uly = window_info.window.uly;
    bounds.lrx = bounds.ulx + 20;
    bounds.lry = bounds.uly + local_image->height;

    win_draw_rect(window_info.id, &bounds);
}

AbstractBuildMenu::AbstractBuildMenu(ResourceID resource_id, UnitInfo* unit)
    : AbstractMenu(resource_id, GameManager_GetDialogWindowCenterMode()), unit(unit) {
    event_success = false;
    event_click_cancel = false;
    event_click_path_build = false;
    event_click_square_build = false;
    event_release = false;

    button_up_arrow = nullptr;
    button_down_arrow = nullptr;
    button_description = nullptr;
    button_done = nullptr;
    button_help = nullptr;
    button_cancel = nullptr;
    button_path_build = nullptr;
    button_square_build = nullptr;
    button_auto_transfer = nullptr;
    button_sets = nullptr;

    build_rate_x1 = nullptr;
    build_rate_x2 = nullptr;
    build_rate_x4 = nullptr;

    build_rate_check[0] = nullptr;
    build_rate_check[1] = nullptr;
    build_rate_check[2] = nullptr;

    stats_background = nullptr;
    turns_background_x1 = nullptr;
    cost_background_x1 = nullptr;
    turns_background_x2 = nullptr;
    cost_background_x2 = nullptr;
    turns_background_x4 = nullptr;
    cost_background_x4 = nullptr;

    selector = nullptr;

    build_rate = BuildMenu_GetUsualBuildRate(unit);

    shown_unit_type = INVALID_ID;

    for (const auto buildable_unit : BuildMenu_GetBuildableUnits(unit)) {
        unit_types.PushBack(&buildable_unit);
    }

    if (AutoRoadBridge_IsAvailable(unit)) {
        road_bridge_index = static_cast<int32_t>(unit_types.GetCount());
        ResourceID rb_type = ROAD;
        unit_types.PushBack(&rb_type);
    }

    Add(true);

    Cursor_SetCursor(CURSOR_HAND);

    GameManager_DisableMainMenu();

    FillWindowInfo(&window);
}

AbstractBuildMenu::~AbstractBuildMenu() {
    delete button_hotkey;
    delete selector;
    delete button_up_arrow;
    delete button_down_arrow;
    delete button_description;
    delete button_done;
    delete button_help;
    delete button_cancel;
    delete build_rate_x1;
    delete build_rate_x2;
    delete build_rate_x4;
    delete build_rate_check[0];
    delete build_rate_check[1];
    delete build_rate_check[2];

    for (int32_t i = 0; i < 3; ++i) {
        delete button_exact[i];
        delete exact_background[i];
    }
    delete button_path_build;
    delete button_square_build;
    delete button_auto_transfer;
    delete button_sets;
    delete button_turn;
    delete button_mirror;
    delete plan_background;
    delete plan_buttons_background;

    delete stats_background;
    delete turns_background_x1;
    delete cost_background_x1;
    delete turns_background_x2;
    delete cost_background_x2;
    delete turns_background_x4;
    delete cost_background_x4;
}

bool AbstractBuildMenu::EventHandler(Event* event) {
    bool result;

    if (event->GetEventId() == EVENTS_GET_EVENT_ID(UnitSelectEvent)) {
        EventUnitSelect* select = dynamic_cast<EventUnitSelect*>(event);

        result = Select(select->GetSelector(), select->GetValue());
    } else {
        result = false;
    }

    return result;
}

bool AbstractBuildMenu::ProcessKey(int32_t key) {
    bool result;

    result = true;

    if (hotkey_capture && key > 0 && ProcessHotkeyCapture(key)) {
        return true;
    }

    if (key > 0 && key < GNW_INPUT_PRESS) {
        event_release = false;
    }

    switch (key) {
        case 1140:
        case 1141: {
            /* the latching button gives 1140 when it goes down, 1141 when it comes up */
            if (button_hotkey) {
                button_hotkey->PlaySound();
                SetHotkeyArmed(key == 1140);
            }
        } break;

        case GNW_KB_KEY_LALT_P: {
            PauseMenu_Menu();
        } break;

        case GNW_KB_KEY_SHIFT_DIVIDE:
        case 1100: {
            HelpMenu_Menu("CONSTRUCTOR_BUILD_SETUP", WINDOW_MAIN_WINDOW);
        } break;

        case GNW_KB_KEY_ESCAPE: {
            event_click_cancel = true;
        } break;

        case GNW_KB_KEY_KP_ENTER: {
            Build();
        } break;

        case 1101: {
            build_rate = 1;
            build_rate_x1->PlaySound();
            Draw(shown_unit_type);
        } break;

        case 1102: {
            build_rate = 2;
            build_rate_x2->PlaySound();
            Draw(shown_unit_type);
        } break;

        case 1103: {
            build_rate = 4;
            build_rate_x4->PlaySound();
            Draw(shown_unit_type);
        } break;

        case 1110:
        case 1111:
        case 1112: {
            /* a checkbox was checked: its speed is the default and the speed of the menu now */
            SetDefaultBuildRate(BuildMenu_BuildRates[key - 1110]);
        } break;

        case 1120:
        case 1121:
        case 1122: {
            /* the checked checkbox was unchecked: no default speed */
            SetDefaultBuildRate(0);
        } break;

        case 1130:
        case 1131:
        case 1132: {
            ExactTransfer(key - 1130);
        } break;

        case 1104: {
            button_description->PlaySound();
            button_description_rest_state = true;
            Draw(shown_unit_type);
        } break;

        case 1105: {
            button_description->PlaySound();
            button_description_rest_state = false;
            Draw(shown_unit_type);
        } break;

        case 1106: {
            event_click_path_build = true;
            Build();
        } break;

        case 1107: {
            event_click_square_build = true;
            Build();
        } break;

        case 1108: {
            /* item 149a: the Auto button of the unit switches its Auto transfer */
            if (button_auto_transfer) {
                const bool on = !AutoTransfer_GetUnitSwitch(unit);

                button_auto_transfer->PlaySound();
                AutoTransfer_SetUnitSwitch(unit, on);
                button_auto_transfer->SetRestState(on);
            }
        } break;

        case 1109: {
            /* item 191: toggle between normal buildable units and saved custom building sets */
            if (button_sets) {
                button_sets->PlaySound();
                sets_mode = !sets_mode;
                button_sets->SetRestState(sets_mode);

                placed_set_index = -1;

                if (sets_mode) {
                    saved_sets = BuildingSets_GetForBuilder(unit->GetUnitType());
                    SmartObjectArray<ResourceID> set_icons;
                    std::vector<std::string> names;

                    for (const auto& set : saved_sets) {
                        if (!set.items.empty()) {
                            ResourceID icon = set.items[0].unit_type;
                            set_icons.PushBack(&icon);
                            names.push_back(set.name);
                        }
                    }

                    selector->SetCustomNames(std::move(names));
                    selector->AddItems(set_icons);
                } else {
                    selector->SetCustomNames({});
                    selector->AddItems(unit_types);
                }

                selector->Draw();
                Draw(selector->GetLast());
            }
        } break;

        case 1142:
        case 'r':
        case 'R': {
            ChangePlacedSet(false);
        } break;

        case 1143:
        case 'm':
        case 'M': {
            ChangePlacedSet(true);
        } break;

        default: {
            if (key < GNW_INPUT_PRESS) {
                result = selector->ProcessKeys(key);

            } else {
                if (event_release == false) {
                    key -= GNW_INPUT_PRESS;

                    switch (key) {
                        case GNW_KB_KEY_KP_ENTER: {
                            button_done->PlaySound();
                        } break;

                        case 1100: {
                            button_help->PlaySound();
                        } break;

                        case GNW_KB_KEY_ESCAPE: {
                            button_cancel->PlaySound();
                        } break;

                        case 1106: {
                            button_path_build->PlaySound();
                        } break;

                        case 1107: {
                            if (button_square_build) {
                                button_square_build->PlaySound();
                            }
                        } break;

                        case 1142: {
                            if (button_turn) {
                                button_turn->PlaySound();
                            }
                        } break;

                        case 1143: {
                            if (button_mirror) {
                                button_mirror->PlaySound();
                            }
                        } break;

                        default: {
                            selector->ProcessKeys(key + GNW_INPUT_PRESS);
                        } break;
                    }
                }

                event_release = true;
            }
        } break;
    }

    return result;
}

void AbstractBuildMenu::InitControls() {
    ButtonID button_list[3];

    button_up_arrow->CopyUpDisabled(BLDUP__X);
    button_down_arrow->CopyUpDisabled(BLDDWN_X);

    button_done->SetCaption(_(11a6));
    button_cancel->SetCaption(_(1976));

    build_rate_x1->SetCaption(_(6b67));
    build_rate_x2->SetCaption(_(68dc));
    build_rate_x4->SetCaption(_(8433));

    button_description->SetPValue(1104);
    button_description->SetRValue(1105);
    button_description->SetFlags(0x01);

    button_done->SetRValue(GNW_KB_KEY_RETURN);
    button_help->SetRValue(1100);
    button_cancel->SetRValue(GNW_KB_KEY_ESCAPE);

    button_done->SetPValue(GNW_KB_KEY_RETURN + GNW_INPUT_PRESS);
    button_help->SetPValue(1100 + GNW_INPUT_PRESS);
    button_cancel->SetPValue(GNW_KB_KEY_ESCAPE + GNW_INPUT_PRESS);

    build_rate_x1->SetPValue(1101);
    build_rate_x2->SetPValue(1102);
    build_rate_x4->SetPValue(1103);

    build_rate_x1->SetFlags(0x05);
    build_rate_x2->SetFlags(0x05);
    build_rate_x4->SetFlags(0x05);

    build_rate_x1->SetSfx(MBUTT0);
    build_rate_x2->SetSfx(MBUTT0);
    build_rate_x4->SetSfx(MBUTT0);

    button_description->SetSfx(KCARG0);
    button_done->SetSfx(NDONE0);
    button_help->SetSfx(NHELP0);
    button_cancel->SetSfx(NCANC0);

    if (button_path_build) {
        button_path_build->SetPValue(1106 + GNW_INPUT_PRESS);
        button_path_build->SetRValue(1106);
        button_path_build->SetSfx(NDONE0);
    }

    if (button_square_build) {
        button_square_build->SetPValue(1107 + GNW_INPUT_PRESS);
        button_square_build->SetRValue(1107);
        button_square_build->SetSfx(NDONE0);
    }

    if (button_auto_transfer) {
        /* a latching button gives one code when it goes down and the other when it comes up: both are the click */
        button_auto_transfer->SetPValue(1108);
        button_auto_transfer->SetRValue(1108);
        button_auto_transfer->SetFlags(0x01);
        button_auto_transfer->SetSfx(NDONE0);
    }

    if (button_sets) {
        button_sets->SetPValue(1109);
        button_sets->SetRValue(1109);
        button_sets->SetFlags(0x01);
        button_sets->SetSfx(NDONE0);
    }

    if (button_hotkey) {
        button_hotkey->SetPValue(1140);
        button_hotkey->SetRValue(1141);
        button_hotkey->SetFlags(0x01);
        button_hotkey->SetSfx(NDONE0);
        button_hotkey->RegisterButton(window.id);
    }

    button_description->RegisterButton(window.id);
    button_done->RegisterButton(window.id);
    button_help->RegisterButton(window.id);
    button_cancel->RegisterButton(window.id);
    build_rate_x1->RegisterButton(window.id);
    build_rate_x2->RegisterButton(window.id);
    build_rate_x4->RegisterButton(window.id);

    for (int32_t i = 0; i < 3; ++i) {
        if (button_exact[i]) {
            button_exact[i]->SetPValue(1130 + i);
            button_exact[i]->RegisterButton(window.id);
        }
    }

    for (int32_t i = 0; i < 3; ++i) {
        if (build_rate_check[i]) {
            build_rate_check[i]->SetFlags(0x01);
            build_rate_check[i]->SetPValue(1110 + i);
            build_rate_check[i]->SetRValue(1120 + i);
            build_rate_check[i]->SetSfx(KCARG0);
            build_rate_check[i]->RegisterButton(window.id);

            if (BuildMenu_GetDefaultBuildRate(unit) == BuildMenu_BuildRates[i]) {
                build_rate_check[i]->SetRestState(true);
            }

            /* a training hall builds at the normal speed only */
            if (i > 0 && unit->GetUnitType() == TRAINHAL) {
                build_rate_check[i]->Disable();
            }
        }
    }

    if (button_path_build) {
        button_path_build->RegisterButton(window.id);
    }

    if (button_square_build) {
        button_square_build->RegisterButton(window.id);
    }

    if (button_auto_transfer) {
        button_auto_transfer->RegisterButton(window.id);
        button_auto_transfer->SetRestState(AutoTransfer_GetUnitSwitch(unit));
    }

    if (button_sets) {
        button_sets->RegisterButton(window.id);
        button_sets->SetRestState(sets_mode);
    }

    button_list[0] = build_rate_x1->GetId();
    button_list[1] = build_rate_x2->GetId();
    button_list[2] = build_rate_x4->GetId();

    win_group_radio_buttons(3, button_list);

    switch (build_rate) {
        case 1: {
            build_rate_x1->SetRestState(true);
        } break;

        case 2: {
            build_rate_x2->SetRestState(true);
        } break;

        case 4: {
            build_rate_x4->SetRestState(true);
        } break;
    }

    button_description->SetRestState(button_description_rest_state);

    stats_background->Copy(&window);
    turns_background_x1->Copy(&window);
    cost_background_x1->Copy(&window);
    turns_background_x2->Copy(&window);
    cost_background_x2->Copy(&window);
    turns_background_x4->Copy(&window);
    cost_background_x4->Copy(&window);

    for (Image* image : exact_background) {
        if (image) {
            image->Copy(&window);
        }
    }

    selector->Draw();

    Draw(selector->GetLast());

    // Ensure window is drawn to screen even when no buildable units are available
    win_draw(window.id);
}

/* the material a build of the unit type at the speed costs in all, with material for all of it (as AutoTransfer) */
int32_t AbstractBuildMenu::GetCost(ResourceID unit_type, int32_t rate) {
    int32_t turns;

    return unit->GetTurnsToBuild(unit_type, rate, &turns, INT16_MAX);
}

/* item 198: a T box beside each cost, light when a click leaves the builder with exactly that cost */
void AbstractBuildMenu::DrawExactTransfer(ResourceID unit_type) {
    for (int32_t i = 0; i < 3; ++i) {
        if (!button_exact[i] || !exact_background[i]) {
            continue;
        }

        UnitInfo* storage;
        int32_t amount;
        /* a speed the build cannot use (too few turns for it) has no cost of its own */
        const bool is_possible =
            BuildMenu_GetMaxPossibleBuildRate(unit->GetUnitType(), GetTurnsToBuild(unit_type), INT16_MAX) >=
                BuildMenu_BuildRates[i] &&
            BuildMenu_GetExactTransfer(unit, GetCost(unit_type, BuildMenu_BuildRates[i]), &storage, &amount);
        const int32_t ulx = exact_background[i]->GetULX();
        const int32_t uly = exact_background[i]->GetULY();
        const int32_t color = is_possible ? COLOR_GREEN : COLOR_ROMAN_SILVER;

        exact_background[i]->Write(&window);

        draw_box(window.buffer, window.width, ulx, uly, ulx + exact_background[i]->GetWidth() - 1,
                 uly + exact_background[i]->GetHeight() - 1, color);

        Text_SetFont(GNW_TEXT_FONT_5);
        Text_TextBox(window.buffer, window.width, "T", ulx, uly + 1, exact_background[i]->GetWidth(),
                     exact_background[i]->GetHeight() - 1, color, true);

        button_exact[i]->Enable(is_possible);
    }
}

/* item 335: what Build X2 and X4 save and cost against X1, at the foot of the picture; the same turns and costs as in
 * the rows of the buttons
 */
void AbstractBuildMenu::DrawSpeedPrice(ResourceID unit_type, int32_t max_build_rate) {
    if (sets_mode || hotkey_capture || unit->GetUnitType() == TRAINHAL ||
        !ResourceManager_GetSettings()->GetNumericValue("build_speed_price")) {
        return;
    }

    constexpr int32_t ulx{16};
    constexpr int32_t width{290};
    const int32_t turns_x1 = GetTurnsToBuild(unit_type);
    const int32_t cost_x1 = turns_x1 * Cargo_GetRawConsumptionRate(unit->GetUnitType(), 1);
    int32_t uly = 254;

    Text_SetFont(GNW_TEXT_FONT_5);

    const int32_t row_height = Text_GetHeight() + 1;

    for (const int32_t rate : {4, 2}) {
        int32_t turns;

        if (rate > max_build_rate) {
            continue;
        }

        const int32_t cost = unit->GetTurnsToBuild(unit_type, rate, &turns) - cost_x1;
        const int32_t saved = turns_x1 - turns;

        if (saved <= 0) {
            continue;
        }

        /* the price of one turn with one digit after the point, rounded */
        const int32_t price = (cost * 20 + saved) / (saved * 2);
        char text[200];

        SDL_snprintf(text, sizeof(text), _(df79), rate, saved, cost, price / 10, price % 10);

        const int32_t rows = Text_GetWidth(text) > width ? 2 : 1;

        uly -= rows * row_height;

        Text_TextBox(window.buffer, window.width, text, ulx, uly, width, rows * row_height,
                     GNW_TEXT_OUTLINE | (rate == build_rate ? COLOR_GREEN : 0xA2), false, false);
    }
}

/* the position of the picked set in the list, -1 without one */
int64_t AbstractBuildMenu::GetPickedSet() const {
    const int64_t index = sets_mode ? selector->GetPageMaxIndex() : -1;

    return index >= 0 && static_cast<size_t>(index) < saved_sets.size() ? index : -1;
}

/* another set in the list starts as it was recorded */
void AbstractBuildMenu::UpdatePlacedSet() {
    const int64_t index = GetPickedSet();

    if (index != placed_set_index) {
        placed_set_index = index;
        placed_set = index >= 0 ? saved_sets[static_cast<size_t>(index)] : BuildingSet();
    }
}

static std::vector<BuildingSetPiece> BuildMenu_GetSetPieces(const UnitInfo* unit, const BuildingSet& set) {
    std::vector<BuildingSetPiece> pieces;

    for (const BuildingSetItem& item : set.items) {
        pieces.push_back({item.dx, item.dy, ConstructorBlocks_IsLargeSite(unit, item.unit_type) ? 2 : 1});
    }

    return pieces;
}

void AbstractBuildMenu::ChangePlacedSet(bool mirror) {
    if (!button_turn || placed_set_index < 0) {
        return;
    }

    std::vector<BuildingSetPiece> pieces = BuildMenu_GetSetPieces(unit, placed_set);

    if (mirror) {
        BuildingSetLayout_Mirror(pieces);

    } else {
        BuildingSetLayout_Turn(pieces);
    }

    for (size_t i = 0; i < pieces.size(); ++i) {
        placed_set.items[i].dx = pieces[i].dx;
        placed_set.items[i].dy = pieces[i].dy;
    }

    Draw(shown_unit_type);
}

void AbstractBuildMenu::ShowPlan() {
    if (plan_background) {
        return;
    }

    plan_background = new (std::nothrow) Image(326, 44, 138, 180);
    plan_background->Copy(&window);
    plan_buttons_background = new (std::nothrow) Image(326, 228, 138, 30);
    plan_buttons_background->Copy(&window);

    Text_SetFont(GNW_TEXT_FONT_5);

    button_turn = new (std::nothrow) Button(BLDPTH_U, BLDPTH_D, 331, 230);
    button_turn->SetCaption(_(df7a));
    button_turn->SetPValue(1142 + GNW_INPUT_PRESS);
    button_turn->SetRValue(1142);
    button_turn->SetSfx(KCARG0);
    button_turn->RegisterButton(window.id);

    button_mirror = new (std::nothrow) Button(BLDPTH_U, BLDPTH_D, 398, 230);
    button_mirror->SetCaption(_(df7b));
    button_mirror->SetPValue(1143 + GNW_INPUT_PRESS);
    button_mirror->SetRValue(1143);
    button_mirror->SetSfx(KCARG0);
    button_mirror->RegisterButton(window.id);
}

void AbstractBuildMenu::HidePlan() {
    if (!plan_background) {
        return;
    }

    delete button_turn;
    delete button_mirror;

    button_turn = nullptr;
    button_mirror = nullptr;

    plan_background->Write(&window);
    plan_buttons_background->Write(&window);

    delete plan_background;
    delete plan_buttons_background;

    plan_background = nullptr;
    plan_buttons_background = nullptr;
}

/* item 337: the plan of the picked set, the buildings numbered in the order they are built; the builder stands on the
 * upper left square of the first one
 */
void AbstractBuildMenu::DrawPlan() {
    UpdatePlacedSet();

    if (placed_set_index < 0 || !ResourceManager_GetSettings()->GetNumericValue("set_turn_mirror")) {
        HidePlan();

        return;
    }

    ShowPlan();
    plan_background->Write(&window);

    const std::vector<BuildingSetPiece> pieces = BuildMenu_GetSetPieces(unit, placed_set);
    const BuildingSetBounds bounds = BuildingSetLayout_GetBounds(pieces);
    const int32_t width = plan_background->GetWidth();
    const int32_t height = plan_background->GetHeight() - 14;
    const int32_t square = std::clamp(std::min((width - 2) / bounds.width, (height - 2) / bounds.height), 2, 22);
    const int32_t ulx = plan_background->GetULX() + std::max(0, (width - square * bounds.width) / 2);
    const int32_t uly = plan_background->GetULY() + std::max(0, (height - square * bounds.height) / 2);
    const int32_t limit_x = plan_background->GetULX() + width - 1;
    const int32_t limit_y = plan_background->GetULY() + height - 1;
    char text[40];

    Text_SetFont(GNW_TEXT_FONT_5);

    const int32_t text_height = Text_GetHeight();

    for (size_t i = 0; i < pieces.size(); ++i) {
        const int32_t x = ulx + (pieces[i].dx - bounds.ulx) * square;
        const int32_t y = uly + (pieces[i].dy - bounds.uly) * square;
        const int32_t size = pieces[i].size * square - 1;

        if (x + size > limit_x || y + size > limit_y) {
            /* a set recorded across half the map */
            continue;
        }

        const int32_t color = i == 0 ? COLOR_YELLOW : COLOR_GREEN;

        buf_fill(&window.buffer[y * window.width + x], size, size, window.width, COLOR_BLACK);
        draw_box(window.buffer, window.width, x, y, x + size - 1, y + size - 1, color);

        SDL_snprintf(text, sizeof(text), "%d", static_cast<int32_t>(i) + 1);

        if (Text_GetWidth(text) <= size - 2 && text_height <= size - 2) {
            Text_TextBox(window.buffer, window.width, text, x + 1, y + 1, size - 2, size - 2, color, true, true);
        }
    }

    SDL_snprintf(text, sizeof(text), "%d x %d", bounds.width, bounds.height);

    Text_TextBox(window.buffer, window.width, text, plan_background->GetULX(), limit_y + 2, width, text_height + 1,
                 GNW_TEXT_OUTLINE | 0xA2, true, false);
}

/* item 198: the builder takes or gives back material so that it holds the cost of the speed of the row exactly */
void AbstractBuildMenu::ExactTransfer(int32_t index) {
    UnitInfo* storage;
    int32_t amount;

    if (index < 0 || index >= 3 || shown_unit_type == INVALID_ID ||
        !BuildMenu_GetExactTransfer(unit, GetCost(shown_unit_type, BuildMenu_BuildRates[index]), &storage, &amount)) {
        ResourceManager_GetSoundManager().PlaySfx(NCANC0);

        return;
    }

    if (amount > 0) {
        BuildMenu_MoveRaw(storage, unit, amount);

    } else {
        BuildMenu_MoveRaw(unit, storage, -amount);
    }

    ResourceManager_GetSoundManager().PlaySfx(KCARG0);

    /* the speed of the row is the one the material allows now */
    build_rate = BuildMenu_BuildRates[index];

    Draw(shown_unit_type);
}

int32_t AbstractBuildMenu::GetTurnsToBuild(ResourceID unit_type) {
    return BuildMenu_GetTurnsToBuild(unit_type, unit->team, unit->GetUnitType());
}

bool AbstractBuildMenu::Select(UnitTypeSelector* type_selector, bool mode) {
    bool result;

    if (selector == type_selector) {
        if (mode) {
            Build();

        } else {
            Draw(selector->GetLast());
        }

        result = true;

    } else {
        result = false;
    }

    return result;
}

/* Creates the checkboxes left of the Build x1, x2 and x4 buttons (those start at \p uly_x1, \p uly_x2 and \p uly_x4).
 * The pictures of the Description checkbox are 17 pixels wide and high, the buttons 23 pixels high and the room between
 * the statistics panel (ends at about x 272) and the buttons (x 292) 19 pixels.
 */
void AbstractBuildMenu::CreateBuildRateCheckboxes(int32_t uly_x1, int32_t uly_x2, int32_t uly_x4) {
    if (!BuildMenu_AreRateCheckboxesOn()) {
        return;
    }

    const int32_t uly[3] = {uly_x1, uly_x2, uly_x4};

    for (int32_t i = 0; i < 3; ++i) {
        build_rate_check[i] = new (std::nothrow) Button(BLDDES_U, BLDDES_D, 274, uly[i] + 3);
    }
}

/* chooses the speed in the menu as a click on its Build button does, a speed the material does not allow is lowered by
 * Draw
 */
void AbstractBuildMenu::SelectBuildRate(int32_t rate) {
    Button* const rate_buttons[3] = {build_rate_x1, build_rate_x2, build_rate_x4};

    for (int32_t i = 0; i < 3; ++i) {
        if (BuildMenu_BuildRates[i] != rate) {
            rate_buttons[i]->SetRestState(false);
        }
    }

    for (int32_t i = 0; i < 3; ++i) {
        if (BuildMenu_BuildRates[i] == rate) {
            rate_buttons[i]->SetRestState(true);
        }
    }

    build_rate = rate;

    Draw(shown_unit_type);
}

/* \p rate is the checked speed (1, 2 or 4), 0 when the checkbox was unchecked: the other checkboxes are unchecked, the
 * speed is stored as the default of this kind of menu and, if it is one, becomes the speed of the menu
 */
void AbstractBuildMenu::SetDefaultBuildRate(int32_t rate) {
    const auto settings = ResourceManager_GetSettings();

    settings->SetNumericValue(BuildMenu_GetDefaultSetting(unit), rate);
    (void)settings->Save();

    for (int32_t i = 0; i < 3; ++i) {
        if (build_rate_check[i] && BuildMenu_BuildRates[i] != rate) {
            build_rate_check[i]->SetRestState(false);
        }
    }

    if (rate != 0) {
        Button* const rate_buttons[3] = {build_rate_x1, build_rate_x2, build_rate_x4};

        for (int32_t i = 0; i < 3; ++i) {
            if (BuildMenu_BuildRates[i] == rate && rate_buttons[i]->IsEnabled()) {
                SelectBuildRate(rate);
            }
        }
    }
}

/* Item 274: the picture of the Road/Bridge entry: the road's picture above the diagonal from the upper right to the
 * lower left corner, the bridge's below it. False when a picture is missing (the usual picture is drawn then).
 */
bool AbstractBuildMenu::DrawRoadBridgePortrait(WindowInfo* local_window) {
    constexpr int32_t width = 300;
    constexpr int32_t height = 240;
    std::vector<uint8_t> bridge(static_cast<size_t>(width) * height);

    if (!WindowManager_LoadBigImage(ResourceManager_GetUnit(BRIDGE).GetPortrait(), local_window, window.width, false,
                                    false, -1, -1, false)) {
        return false;
    }

    for (int32_t y = 0; y < height; ++y) {
        for (int32_t x = 0; x < width; ++x) {
            bridge[x + y * width] = local_window->buffer[x + y * window.width];
        }
    }

    if (!WindowManager_LoadBigImage(ResourceManager_GetUnit(ROAD).GetPortrait(), local_window, window.width, false,
                                    false, -1, -1, false)) {
        return false;
    }

    for (int32_t y = 0; y < height; ++y) {
        /* x / width + y / height >= 1: the lower right half */
        for (int32_t x = (width * (height - y) + height - 1) / height; x < width; ++x) {
            local_window->buffer[x + y * window.width] = bridge[x + y * width];
        }
    }

    win_draw(window.id);

    return true;
}

/* item 243: the Hotkey button is pressed (armed) or released */
void AbstractBuildMenu::SetHotkeyArmed(bool armed) {
    hotkey_armed = armed;
    hotkey_capture = false;
    hotkey_info.clear();

    if (button_hotkey) {
        button_hotkey->SetRestState(armed);
    }

    Draw(shown_unit_type);
}

/* item 243: Done, Path or Square was clicked with the Hotkey button down: the next key is the key of that build */
void AbstractBuildMenu::BeginHotkeyCapture(ResourceID unit_type, bool road_bridge, int32_t build_mode) {
    char text[300];

    hotkey_pending = {};
    hotkey_pending.unit_type = road_bridge ? ROAD : unit_type;
    hotkey_pending.road_bridge = road_bridge;
    hotkey_pending.build_mode = build_mode;
    hotkey_pending.build_rate = build_rate;
    hotkey_capture = true;

    SDL_snprintf(text, sizeof(text), _(e249), BuildHotkeys_GetBuildName(hotkey_pending).c_str());

    hotkey_info = text;
    hotkey_info_type = unit_type;

    Draw(shown_unit_type);
}

/* item 243: a key while the key of a build is waited for: a letter or Alt + letter sets it (or is refused and the wait
 * goes on), Del or Backspace takes the build's keys away, Esc ends; a click is handled as usual
 */
bool AbstractBuildMenu::ProcessHotkeyCapture(int32_t key) {
    if (key >= 1000) {
        return false;
    }

    char text[300];

    if (key == GNW_KB_KEY_ESCAPE) {
        SetHotkeyArmed(false);

        return true;
    }

    if (key == GNW_KB_KEY_DELETE || key == GNW_KB_KEY_BACKSPACE) {
        const int32_t count = BuildHotkeys_Remove(hotkey_pending.unit_type, hotkey_pending.road_bridge,
                                                  hotkey_pending.build_mode, hotkey_pending.build_rate);
        const ResourceID info_type = hotkey_info_type;

        SDL_snprintf(text, sizeof(text), count > 0 ? _(e24d) : _(e24e),
                     BuildHotkeys_GetBuildName(hotkey_pending).c_str());

        SetHotkeyArmed(false);

        hotkey_info = text;
        hotkey_info_type = info_type;

        Draw(shown_unit_type);

        return true;
    }

    const int32_t hotkey = BuildHotkeys_NormalizeKey(key);

    if (hotkey == 0) {
        /* the release of Done (Return) and other keys: still waiting */
        return key < 1000;
    }

    const std::string reason = BuildHotkeys_CheckKey(hotkey);

    if (!reason.empty()) {
        SDL_snprintf(text, sizeof(text), _(e249), BuildHotkeys_GetBuildName(hotkey_pending).c_str());

        hotkey_info = reason + " " + text;

        Draw(shown_unit_type);

        return true;
    }

    hotkey_pending.key = hotkey;

    BuildHotkeys_Assign(hotkey_pending);

    SDL_snprintf(text, sizeof(text), _(e24a), BuildHotkeys_GetKeyName(hotkey).c_str(),
                 BuildHotkeys_GetBuildName(hotkey_pending).c_str());

    const ResourceID info_type = hotkey_info_type;

    SetHotkeyArmed(false);

    hotkey_info = text;
    hotkey_info_type = info_type;

    ResourceManager_GetSoundManager().PlaySfx(KCARG0);

    Draw(shown_unit_type);

    return true;
}

/* item 243: the text over the picture for the Hotkey button, empty for the usual picture */
std::string AbstractBuildMenu::GetHotkeyText(ResourceID unit_type) {
    if (!hotkey_info.empty()) {
        if (hotkey_capture || unit_type == hotkey_info_type) {
            return hotkey_info;
        }

        hotkey_info.clear();
    }

    if (!hotkey_armed) {
        return {};
    }

    std::string text = _(e248);
    const bool road_bridge = selector && selector->IsRoadBridgeSelected();
    const std::string keys = BuildHotkeys_DescribeKeysOf(road_bridge ? ROAD : unit_type, road_bridge);

    if (!keys.empty()) {
        char line[300];

        SDL_snprintf(line, sizeof(line), _(e24c), keys.c_str());

        text += " ";
        text += line;
    }

    return text;
}

void AbstractBuildMenu::Draw(ResourceID unit_type) {
    WindowInfo local_window;
    int32_t turns;
    int32_t max_build_rate;
    int32_t consumption_rate;
    ColorIndex color;

    if (unit_type == INVALID_ID) {
        return;
    }

    /* item 58: a checked default speed applies again whenever another unit is picked; a speed clicked in the menu
     * stays only for the current pick */
    if (unit_type != shown_unit_type && BuildMenu_GetDefaultBuildRate(unit) != 0) {
        build_rate = BuildMenu_GetDefaultBuildRate(unit);
    }

    shown_unit_type = unit_type;

    const auto& base_unit = ResourceManager_GetUnit(unit_type);

    local_window = window;

    local_window.buffer = &window.buffer[11 + window.width * 13];

    if (selector && selector->IsRoadBridgeSelected() && DrawRoadBridgePortrait(&local_window)) {
        /* item 274: half road, half bridge */

    } else if (!WindowManager_LoadBigImage(base_unit.GetPortrait(), &local_window, window.width, false, true, -1, -1,
                                           false)) {
        buf_fill(local_window.buffer, 300, 240, window.width, COLOR_BLACK);
        flicsmgr_construct(base_unit.GetFlicsAnimation(), &local_window, window.width, 16, 17, false, false);
    }

    stats_background->Write(&window);

    UnitStats_DrawStats(&window.buffer[stats_background->GetULX() + window.width * stats_background->GetULY()],
                        window.width, unit_type, unit->team,
                        *UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[unit->team], unit_type),
                        stats_background->GetWidth(), I_RAW, I_RAWE);

    if (const std::string hotkey_text = GetHotkeyText(unit_type); !hotkey_text.empty()) {
        Text_SetFont(GNW_TEXT_FONT_5);

        Text_TextBox(window.buffer, window.width, hotkey_text.c_str(), 16, 17, 290, 230, GNW_TEXT_OUTLINE | 0xA2,
                     false, false);

    } else if (button_description_rest_state) {
        Text_SetFont(GNW_TEXT_FONT_5);

        Text_TextBox(window.buffer, window.width, base_unit.GetDescription().data(), 16, 17, 290, 230,
                     GNW_TEXT_OUTLINE | 0xA2, false, false);
    }

    turns = GetTurnsToBuild(unit_type);

    turns_background_x1->Write(&window);
    cost_background_x1->Write(&window);
    turns_background_x2->Write(&window);
    cost_background_x2->Write(&window);
    turns_background_x4->Write(&window);
    cost_background_x4->Write(&window);

    max_build_rate = BuildMenu_GetMaxPossibleBuildRate(unit->GetUnitType(), turns, unit->storage);

    if (build_rate > max_build_rate) {
        build_rate = max_build_rate;
    }

    /* the Build x1/x2/x4 buttons follow the speed (the reset default or the material cap can have changed it) */
    {
        Button* const rate_buttons[3] = {build_rate_x1, build_rate_x2, build_rate_x4};

        for (int32_t i = 0; i < 3; ++i) {
            rate_buttons[i]->SetRestState(BuildMenu_BuildRates[i] == build_rate);
        }
    }

    if (build_rate == 1) {
        color = COLOR_GREEN;

    } else {
        color = 0xA2;
    }

    ReportStats_DrawNumber(&window.buffer[turns_background_x1->GetULX() + turns_background_x1->GetWidth() +
                                          window.width * turns_background_x1->GetULY() - 1],
                           turns, turns_background_x1->GetWidth(), window.width, color);

    if (build_rate == 1) {
        color = COLOR_GREEN;

    } else {
        color = 0xA2;
    }

    ReportStats_DrawNumber(&window.buffer[cost_background_x1->GetULX() + cost_background_x1->GetWidth() +
                                          window.width * cost_background_x1->GetULY() - 1],
                           turns * Cargo_GetRawConsumptionRate(unit->GetUnitType(), 1), cost_background_x1->GetWidth(),
                           window.width, color);

    if (unit->GetUnitType() == TRAINHAL) {
        build_rate_x2->Enable(false);
        build_rate_x4->Enable(false);

    } else {
        if (max_build_rate >= 2) {
            build_rate_x2->Enable(true);
            consumption_rate = unit->GetTurnsToBuild(unit_type, 2, &turns);

            if (build_rate == 2) {
                color = COLOR_GREEN;

            } else {
                color = 0xA2;
            }

            ReportStats_DrawNumber(&window.buffer[turns_background_x2->GetULX() + turns_background_x2->GetWidth() +
                                                  window.width * turns_background_x2->GetULY() - 1],
                                   turns, turns_background_x1->GetWidth(), window.width, color);

            if (build_rate == 2) {
                color = COLOR_GREEN;

            } else {
                color = 0xA2;
            }

            ReportStats_DrawNumber(&window.buffer[cost_background_x2->GetULX() + cost_background_x2->GetWidth() +
                                                  window.width * cost_background_x2->GetULY() - 1],
                                   consumption_rate, cost_background_x2->GetWidth(), window.width, color);

        } else {
            build_rate_x2->Enable(false);
        }

        if (max_build_rate >= 4) {
            build_rate_x4->Enable(true);
            consumption_rate = unit->GetTurnsToBuild(unit_type, 4, &turns);

            if (build_rate == 4) {
                color = COLOR_GREEN;

            } else {
                color = 0xA2;
            }

            ReportStats_DrawNumber(&window.buffer[turns_background_x4->GetULX() + turns_background_x4->GetWidth() +
                                                  window.width * turns_background_x4->GetULY() - 1],
                                   turns, turns_background_x1->GetWidth(), window.width, color);

            if (build_rate == 4) {
                color = COLOR_GREEN;

            } else {
                color = 0xA2;
            }

            ReportStats_DrawNumber(&window.buffer[cost_background_x4->GetULX() + cost_background_x4->GetWidth() +
                                                  window.width * cost_background_x4->GetULY() - 1],
                                   consumption_rate, cost_background_x4->GetWidth(), window.width, color);

        } else {
            build_rate_x4->Enable(false);
        }
    }

    DrawExactTransfer(unit_type);
    DrawSpeedPrice(unit_type, max_build_rate);
    DrawPlan();

    win_draw(window.id);
}

bool BuildMenu_Menu(UnitInfo* unit) {
    bool result;

    if (unit->flags & STATIONARY) {
        FactoryBuildMenu build_menu(unit);

        build_menu.InitControls();
        result = build_menu.Run();

    } else {
        MobileBuildMenu build_menu(unit);

        build_menu.InitControls();
        result = build_menu.Run();
    }

    return result;
}

int32_t BuildMenu_GetTurnsToBuild(ResourceID unit_type, uint16_t team, ResourceID builder_type) {
    int32_t result;

    if (ResourceManager_GetSettings()->GetNumericValue("quick_build")) {
        result = 1;

    } else {
        CTInfo* team_info;
        int32_t turns_to_build;

        team_info = &UnitsManager_TeamInfo[team];

        turns_to_build = UnitsManager_GetCurrentUnitValues(team_info, unit_type)->GetAttribute(ATTRIB_TURNS);

        if (team_info->team_type == TEAM_TYPE_COMPUTER) {
            switch (AiDifficulty_GetLevel(team)) {
                case OPPONENT_TYPE_MASTER: {
                    result = (turns_to_build * 4 + 2) / 5;
                } break;

                case OPPONENT_TYPE_GOD: {
                    result = (turns_to_build * 2 + 1) / 3;
                } break;

                case OPPONENT_TYPE_CLUELESS: {
                    result = (turns_to_build * 5) / 4;
                } break;

                default: {
                    result = turns_to_build;
                } break;
            }

        } else {
            result = turns_to_build * ConstructorBlocks_GetTurnsFactor(builder_type, unit_type, team);
        }
    }

    return result;
}

int32_t BuildMenu_GetMaxPossibleBuildRate(ResourceID unit_type, int32_t build_time, int32_t storage) {
    constexpr int32_t rate_1x = 1;
    constexpr int32_t rate_2x = 2;
    constexpr int32_t rate_4x = 4;

    int32_t result;

    if (build_time > rate_1x) {
        int32_t build_speed_multiplier;

        if (build_time > rate_2x) {
            build_speed_multiplier = rate_4x;

        } else {
            build_speed_multiplier = rate_2x;
        }

        if (ResourceManager_GetUnit(unit_type).GetFlags() & MOBILE_LAND_UNIT) {
            const int32_t cost_1x = Cargo_GetRawConsumptionRate(unit_type, 1);
            const int32_t cost_2x = Cargo_GetRawConsumptionRate(unit_type, 2);
            const int32_t cost_4x = Cargo_GetRawConsumptionRate(unit_type, 4);
            int32_t turns_1x{build_time / rate_1x};
            int32_t turns_2x{0};
            int32_t turns_4x{0};

            const int32_t const_change_2x = cost_2x - cost_1x * (rate_2x / rate_1x);

            for (int32_t cost{turns_1x * cost_1x + const_change_2x}; cost <= storage;) {
                if (turns_1x >= rate_2x / rate_1x) {
                    ++turns_2x;
                    turns_1x -= rate_2x / rate_1x;
                    cost += const_change_2x;

                } else {
                    break;
                }
            }

            const int32_t const_change_4x = cost_4x - cost_2x * (rate_4x / rate_2x);

            for (int32_t cost{turns_1x * cost_1x + turns_2x * cost_2x + const_change_4x}; cost <= storage;) {
                if (turns_2x >= rate_4x / rate_2x) {
                    ++turns_4x;
                    turns_2x -= rate_4x / rate_2x;
                    cost += const_change_4x;

                } else {
                    /* the last x2 turn and the last x1 turn done as one x4 turn: the cost of the turns left with that
                     * x4 turn instead of the two (the original compared with the rates 1, 2 and 4 instead of their
                     * costs, which let a builder start an x4 turn its storage could not pay, ending with negative
                     * material)
                     */
                    const int32_t plan_cost = cost - const_change_4x;

                    if (turns_2x > 0 and turns_1x == 1 and plan_cost - cost_2x - cost_1x + cost_4x <= storage) {
                        ++turns_4x;
                    }

                    break;
                }
            }

            build_speed_multiplier = turns_4x ? rate_4x : turns_2x ? rate_2x : rate_1x;
        }

        result = build_speed_multiplier;

    } else {
        result = rate_1x;
    }

    return result;
}

int32_t BuildMenu_GetBuildCost(ResourceID builder_type, int32_t build_time, int32_t build_rate, int32_t storage,
                               int32_t* turns_to_build) {
    int32_t result = 0;

    *turns_to_build = 0;

    while (build_time > 0) {
        build_rate = std::min(build_rate, BuildMenu_GetMaxPossibleBuildRate(builder_type, build_time, storage));

        result += Cargo_GetRawConsumptionRate(builder_type, build_rate);

        ++*turns_to_build;

        storage -= Cargo_GetRawConsumptionRate(builder_type, build_rate);

        build_time -= build_rate;
    }

    return result;
}

bool AbstractBuildMenu::Run() {
    event_click_cancel = false;
    event_success = false;
    event_click_path_build = false;
    event_click_square_build = false;

    MouseWheel_Reset();

    while (!event_click_cancel) {
        int32_t key = get_input();

        {
            const int32_t notches = MouseWheel_TakeNotches();

            if (notches != 0) {
                ProcessWheel(notches);
            }
        }

        if (GameManager_RequestMenuExit || unit->IsDisabled() || unit->team != GameManager_PlayerTeam) {
            key = GNW_KB_KEY_ESCAPE;
        }

        if (key > 0) {
            ProcessKey(key);
        }

        GameManager_ProcessState(false);
    }

    MouseWheel_Reset();

    GameManager_EnableMainMenu(unit);
    GameManager_ProcessTick(true);

    return event_success;
}

/* the wheel scrolls the list under the pointer like its arrow buttons */
void AbstractBuildMenu::ProcessWheel(int32_t notches) { selector->ProcessWheel(notches); }

void FactoryBuildMenu::ProcessWheel(int32_t notches) {
    if (!selector->ProcessWheel(notches)) {
        cargo_selector->ProcessWheel(notches);
    }
}

MobileBuildMenu::MobileBuildMenu(UnitInfo* unit) : AbstractBuildMenu(CONBUILD, unit) {
    WindowInfo window_info;

    Text_SetFont(GNW_TEXT_FONT_5);

    button_up_arrow = new (std::nothrow) Button(BLDUP__U, BLDUP__D, 471, 441);
    button_down_arrow = new (std::nothrow) Button(BLDDWN_U, BLDDWN_D, 491, 441);
    button_description = new (std::nothrow) Button(BLDDES_U, BLDDES_D, 292, 264);
    button_done = new (std::nothrow) Button(BLDONE_U, BLDONE_D, 397, 452);
    button_help = new (std::nothrow) Button(BLDHLP_U, BLDHLP_D, 370, 452);
    button_cancel = new (std::nothrow) Button(BLDCAN_U, BLDCAN_D, 307, 452);
    build_rate_x1 = new (std::nothrow) Button(BLDBLD_U, BLDBLD_D, 292, 345);
    build_rate_x2 = new (std::nothrow) Button(BLD2X_U, BLD2X_D, 292, 369);
    build_rate_x4 = new (std::nothrow) Button(BLD4X_U, BLD4X_D, 292, 394);

    CreateBuildRateCheckboxes(345, 369, 394);

    if (unit->GetUnitType() == ENGINEER || ConstructorSeries_IsAvailable(unit)) {
        /* without the Square button Path keeps the place it has in the original game */
        const bool square_button = ResourceManager_GetSettings()->GetNumericValue("square_build_button") != 0;

        button_path_build = new (std::nothrow) Button(BLDPTH_U, BLDPTH_D, square_button ? 312 : 347, 427);

        button_path_build->SetCaption(_(62fa));

        if (square_button) {
            button_square_build = new (std::nothrow) Button(BLDPTH_U, BLDPTH_D, 379, 427);

            button_square_build->SetCaption(_(d7a9));
        }
    }

    if ((unit->GetUnitType() == ENGINEER || unit->GetUnitType() == CONSTRCT) && AutoTransferButton_IsOn()) {
        /* item 149a: a latching button, down while Auto transfer is on for this unit */
        button_auto_transfer = new (std::nothrow) Button(BLDPTH_U, BLDPTH_D, 292, 306);

        button_auto_transfer->SetCaption(_(debd));
    }

    if ((unit->GetUnitType() == ENGINEER || unit->GetUnitType() == CONSTRCT) && BuildHotkeys_IsOn() &&
        UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER) {
        /* item 243: right of the Auto transfer button, above the Turns and Cost titles */
        button_hotkey = new (std::nothrow) Button(BLDPTH_U, BLDPTH_D, 379, 306);
        button_hotkey->SetCaption(_(e247));
    }

    if (unit->GetUnitType() == ENGINEER || unit->GetUnitType() == CONSTRCT) {
        /* item 191: "Sets" button to the right of the up/down arrows toggling between normal buildings and saved sets */
        button_sets = new (std::nothrow) Button(BLDPTH_U, BLDPTH_D, 515, 439);
        button_sets->SetCaption(_(df0f));
    }

    window_info = window;

    window_info.window.ulx = 483;
    window_info.window.uly = 60;
    window_info.window.lrx = 598;
    window_info.window.lry = 429;
    window_info.buffer = &window.buffer[window_info.window.ulx + window_info.window.uly * window.width];

    selector = new (std::nothrow)
        BuildUnitTypeSelector(this, &window_info, unit_types, this->unit, 2000, button_up_arrow, button_down_arrow);
    selector->SetRoadBridgeIndex(road_bridge_index);

    stats_background = new (std::nothrow) Image(11, 293, 250, 174);
    turns_background_x1 = new (std::nothrow) Image(378, 349, 20, 11);
    cost_background_x1 = new (std::nothrow) Image(414, 349, 30, 11);
    turns_background_x2 = new (std::nothrow) Image(378, 374, 20, 11);
    cost_background_x2 = new (std::nothrow) Image(414, 374, 30, 11);
    turns_background_x4 = new (std::nothrow) Image(378, 399, 20, 11);
    cost_background_x4 = new (std::nothrow) Image(414, 399, 30, 11);

    if ((unit->GetUnitType() == ENGINEER || unit->GetUnitType() == CONSTRCT) && BuildMenu_IsExactTransferOn() &&
        !Remote_IsNetworkGame && UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER) {
        const int32_t uly[3] = {348, 373, 398};

        for (int32_t i = 0; i < 3; ++i) {
            button_exact[i] = new (std::nothrow) Button(448, uly[i], 14, 13);
            exact_background[i] = new (std::nothrow) Image(448, uly[i], 14, 13);
        }
    }

    Text_TextBox(window.buffer, window.width, _(3a76), 327, 7, 158, 18, COLOR_GREEN, true);

    Text_SetFont(GNW_TEXT_FONT_5);

    Text_TextBox(&window, _(526e), 209, 264, 80, 17, true, true);
    Text_TextBox(&window, _(53cf), 368, 330, 41, 13, true, true);
    Text_TextBox(&window, _(204a), 409, 330, 41, 13, true, true);
}

MobileBuildMenu::~MobileBuildMenu() {}

/* how the site of a build is chosen: one site, a line of squares by the engineer, or a 2x2 square of the engineer */
enum BuildMode : uint8_t { BUILD_MODE_NORMAL, BUILD_MODE_PATH, BUILD_MODE_SQUARE };

/* the last building type, build speed and build mode chosen per team, for constructors (0) and engineers (1) */
static struct {
    ResourceID unit_type{INVALID_ID};
    uint16_t build_rate{1};
    BuildMode build_mode{BUILD_MODE_NORMAL};
    bool auto_road_bridge{false};
} BuildMenu_LastBuilds[PLAYER_TEAM_MAX][2];

static int32_t BuildMenu_GetBuilderKind(UnitInfo* unit) { return unit->GetUnitType() == ENGINEER ? 1 : 0; }

/* Item 244: a Path or Square that starts where the builder stands on the item already (an engineer on a road, a
 * constructor on a 2x2 road): the builder's square (or a 2x2 site with it) is taken as the start, it is passed over
 */
static bool BuildMenu_CanStartOnCovered(UnitInfo* unit, ResourceID unit_type, bool auto_road_bridge,
                                        BuildMode build_mode, int16_t* grid_x, int16_t* grid_y) {
    if (build_mode == BUILD_MODE_NORMAL || (unit->flags & STATIONARY)) {
        return false;
    }

    const int16_t x = unit->grid_x;
    const int16_t y = unit->grid_y;
    bool result = false;

    if (ConstructorBlocks_IsLargeSite(unit, unit_type)) {
        if (!ConstructorSeries_IsAvailable(unit) ||
            (!auto_road_bridge && !ConstructorBlocks_IsBlock(unit, unit_type))) {
            return false;
        }

        const Point sites[] = {{x, y}, {x, y - 1}, {x - 1, y - 1}, {x - 1, y}};

        const MapHashIgnore ignore{unit};

        for (const Point& site : sites) {
            if (!result && ConstructorBlocks_IsSiteCovered(unit->team, unit_type, auto_road_bridge, site.x, site.y,
                                                           AccessModifier_SameClassBlocks)) {
                *grid_x = static_cast<int16_t>(site.x);
                *grid_y = static_cast<int16_t>(site.y);
                result = true;
            }
        }

    } else if (auto_road_bridge || TerrainSkip_IsLineType(unit_type)) {
        result = TerrainSkip_IsSkippable(unit->team, unit_type, auto_road_bridge, x, y);

        if (result) {
            *grid_x = x;
            *grid_y = y;
        }
    }

    return result;
}

bool BuildMenu_IsBuilderMoving(const UnitInfo* unit) {
    return !(unit->flags & STATIONARY) && (unit->IsMoveUnderWay() || unit->in_transit ||
                                           std::abs(unit->x % GFX_MAP_TILE_SIZE - GFX_MAP_TILE_SIZE / 2) > 2 ||
                                           std::abs(unit->y % GFX_MAP_TILE_SIZE - GFX_MAP_TILE_SIZE / 2) > 2);
}

/* bug report 062: a builder that is still on its way (the build menu or a key while it moves) is stopped first; a build
 * that took over in the middle of a step left the builder between two squares, in the map hash on both, and with the
 * move order and no path once the site pick was cancelled. Bug report 067: a unit on water bobs a pixel off the centre
 * of its square (UnitInfo::ShakeWater), so only a builder more than 2 pixels off counts as moving. A builder that ran
 * out of movement on its way keeps the move order for the next turn, but it stands still: the build takes the place of
 * the rest of the move.
 */
static bool BuildMenu_StopsMovingBuilder(UnitInfo* unit) {
    if (!BuildMenu_IsBuilderMoving(unit)) {
        return false;
    }

    SmartString string;

    UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_AWAIT, ORDER_STATE_CLEAR_PATH);

    string.Sprintf(200, _(e29a), ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data());

    MessageManager_DrawMessage(string.GetCStr(), MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);

    return true;
}

static bool BuildMenu_StartBuild(UnitInfo* unit, ResourceID unit_type, uint16_t build_rate, BuildMode build_mode,
                                 bool auto_road_bridge = false) {
    const auto mission_category = ResourceManager_GetMissionManager()->GetMission()->GetCategory();
    const char* const BuildMenu_EventStrings_InvalidSquare[] = {_(1031), _(05fa), _(ff73)};
    const char* const BuildMenu_EventStrings_Available1[] = {_(fa62), _(9eb5), _(01fa)};
    const uint16_t requested_build_rate = build_rate;
    bool result = false;
    int16_t grid_x;
    int16_t grid_y;

    grid_x = unit->grid_x;
    grid_y = unit->grid_y;

    if (BuildMenu_StopsMovingBuilder(unit)) {
        return false;
    }

    AutoRoadBridge_SetActive(unit, auto_road_bridge);

    if (auto_road_bridge) {
        unit_type = unit->GetUnitType() == ENGINEER ? AutoRoadBridge_GetTypeForSquare(grid_x, grid_y) : ROAD;
    }

    if (UnitsManager_IssueBuildOrder(unit, &grid_x, &grid_y, unit_type) ||
        BuildMenu_CanStartOnCovered(unit, unit_type, auto_road_bridge, build_mode, &grid_x, &grid_y)) {
        int32_t turns_to_build;
        int32_t max_build_rate;

        const auto& base_unit = ResourceManager_GetUnit(unit_type);
        /* a building, or a block of four roads or platforms of a constructor (items 152, 153), has a 2x2 site */
        const bool is_large_site = ConstructorBlocks_IsLargeSite(unit, unit_type);
        const bool is_constructor = unit->GetUnitType() == CONSTRCT;

        /* a building has a square of its own, and a last build in square mode is a normal one without the button */
        if (build_mode == BUILD_MODE_SQUARE &&
            ((is_constructor && is_large_site) ? !ConstructorSeries_IsAvailable(unit)
                                               : (is_large_site || !ResourceManager_GetSettings()->GetNumericValue(
                                                                       "square_build_button")))) {
            build_mode = BUILD_MODE_NORMAL;
        }

        /* a constructor builds its series of buildings (item 150) only where Auto transfer lets it get the material */
        if (is_constructor && is_large_site && build_mode == BUILD_MODE_PATH && !ConstructorSeries_IsAvailable(unit)) {
            build_mode = BUILD_MODE_NORMAL;
        }

        turns_to_build = BuildMenu_GetTurnsToBuild(unit_type, unit->team, unit->GetUnitType());

        max_build_rate = BuildMenu_GetMaxPossibleBuildRate(unit->GetUnitType(), turns_to_build, unit->storage);

        if (build_rate > max_build_rate) {
            build_rate = max_build_rate;
        }

        /* A building on the engineer's own square has no site to choose, where the trapped builder warnings come
         * (GameManager_PathBuild), so they come here. Ground covers and mines leave the square free.
         */
        const bool builds_in_place = !is_large_site && build_mode == BUILD_MODE_NORMAL;
        const bool is_blocking = unit_type != ROAD && unit_type != BRIDGE && unit_type != WTRPLTFM &&
                                 unit_type != CNCT_4W && unit_type != LANDMINE && unit_type != SEAMINE &&
                                 !(base_unit.GetFlags() & (GROUND_COVER | CONNECTOR_UNIT));

        if (build_rate == 1 && unit->storage < Cargo_GetRawConsumptionRate(unit->GetUnitType(), 1) * turns_to_build) {
            MessageManager_DrawMessage(_(c529), MESSAGE_BOX_WARNING, MESSAGE_BOX_MODELESS);

        } else if (builds_in_place && is_blocking &&
                   !GameManager_ConfirmTrappedBuilders(unit, grid_x, grid_y, unit_type, nullptr)) {
            /* the player cancelled, nothing is started */

        } else if (OrderGate_AdmitRequest(unit, ORDER_REQUEST_COMMAND, ORDER_BUILD,
                                          builds_in_place ? ORDER_STATE_INIT : ORDER_STATE_SELECT_SITE)) {
            // the list, the rate and the way change only for a build that the builder takes
            unit->GetBuildList().Clear();
            unit->GetBuildList().PushBack(&unit_type);

            unit->SetBuildRate(build_rate);

            result = true;

            BuildMenu_LastBuilds[unit->team][BuildMenu_GetBuilderKind(unit)] = {unit_type, requested_build_rate,
                                                                                build_mode, auto_road_bridge};

            unit->path = nullptr;

            if (Remote_IsNetworkGame) {
                Remote_SendNetPacket_38(unit);
            }

            if (is_large_site || build_mode != BUILD_MODE_NORMAL) {
                const bool large_tape = is_large_site || build_mode == BUILD_MODE_SQUARE;

                UnitsManager_SetNewOrderInt(unit, ORDER_REQUEST_COMMAND, ORDER_BUILD, ORDER_STATE_SELECT_SITE);

                GameManager_SetSquareBuild(!is_large_site && build_mode == BUILD_MODE_SQUARE);
                GameManager_SetSeriesMode(is_constructor && is_large_site ? static_cast<int32_t>(build_mode) : 0);

                GameManager_TempTape = UnitsManager_SpawnUnit(large_tape ? LRGTAPE : SMLTAPE, GameManager_PlayerTeam,
                                                              grid_x, grid_y, unit);

                MessageManager_DrawMessage(_(06cb), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

                if (mission_category == MISSION_CATEGORY_TRAINING) {
                    ResourceManager_GetSoundManager().PlayVoice(V_M049, V_F050);
                }

            } else {
                SmartString string;
                Point point;

                unit->BuildOrder(ORDER_REQUEST_COMMAND, {.move_to = Point(grid_x, grid_y)});

                unit->GetTurnsToBuild(unit_type, build_rate, &turns_to_build);

                string.Sprintf(250, BuildMenu_EventStrings_Available1[base_unit.GetGender()],
                               base_unit.GetSingularName().data(),
                               UnitsManager_TeamInfo[unit->team].unit_counters[unit_type], turns_to_build);

                if (ResourceManager_GetMissionManager()->GetMission()->IdentifyMission(
                        "24c19a1201ad24cfdc0c4cfc158596a505284992e57b34d65f2ddc2b243ce549")) {
                    string += _(6682);
                }

                point.x = unit->grid_x;
                point.y = unit->grid_y;

                MessageManager_DrawMessage(string.GetCStr(), MESSAGE_BOX_INFO, unit, point, MESSAGE_KIND_PRODUCTION);
            }
        }

    } else {
        AutoRoadBridge_SetActive(unit, false);

        SmartString string;

        string.Sprintf(150,
                       BuildMenu_EventStrings_InvalidSquare[ResourceManager_GetUnit(unit->GetUnitType()).GetGender()],
                       ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data());

        MessageManager_DrawMessage(string.GetCStr(), MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);
    }

    return result;
}

bool BuildMenu_StartHotkeyBuild(UnitInfo* unit, const BuildHotkey& hotkey) {
    BuildMode build_mode = static_cast<BuildMode>(std::clamp(hotkey.build_mode, 0, 2));
    bool is_buildable = false;

    if (hotkey.road_bridge) {
        is_buildable = AutoRoadBridge_IsAvailable(unit);

    } else if (Builder_IsBuildable(unit->team, hotkey.unit_type)) {
        for (const auto buildable_unit : BuildMenu_GetBuildableUnits(unit)) {
            is_buildable = is_buildable || buildable_unit == hotkey.unit_type;
        }
    }

    if (!is_buildable) {
        char text[200];

        SDL_snprintf(text, sizeof(text), _(e250), ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(),
                     /* the clone key (item 352) has no key, and no way to build of its own */
                     (hotkey.key == 0 ? BuildHotkeys_GetUnitName(hotkey) : BuildHotkeys_GetBuildName(hotkey)).c_str());

        MessageManager_DrawMessage(text, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

        return false;
    }

    /* a key set on an engineer for a Path or Square: a constructor without series builds one block */
    if (unit->GetUnitType() == CONSTRCT && build_mode != BUILD_MODE_NORMAL && !ConstructorSeries_IsAvailable(unit)) {
        build_mode = BUILD_MODE_NORMAL;
    }

    return BuildMenu_StartBuild(unit, hotkey.road_bridge ? ROAD : hotkey.unit_type,
                                static_cast<uint16_t>(hotkey.build_rate), build_mode, hotkey.road_bridge);
}

bool BuildMenu_RepeatLastBuild(UnitInfo* unit) {
    const auto& last_build = BuildMenu_LastBuilds[unit->team][BuildMenu_GetBuilderKind(unit)];
    bool result = false;

    if (last_build.auto_road_bridge && AutoRoadBridge_IsAvailable(unit)) {
        return BuildMenu_StartBuild(unit, ROAD, last_build.build_rate, last_build.build_mode, true);
    }

    if (last_build.unit_type != INVALID_ID && Builder_IsBuildable(unit->team, last_build.unit_type)) {
        for (const auto buildable_unit : BuildMenu_GetBuildableUnits(unit)) {
            if (buildable_unit == last_build.unit_type) {
                result = BuildMenu_StartBuild(unit, last_build.unit_type, last_build.build_rate, last_build.build_mode);

                return result;
            }
        }
    }

    MessageManager_DrawMessage(_(d77a), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

    return result;
}

void MobileBuildMenu::Build() {
    if (hotkey_armed) {
        /* item 243: the click picks the build of a key instead of building */
        const int32_t build_mode = event_click_square_build ? BUILD_MODE_SQUARE
                                   : event_click_path_build ? BUILD_MODE_PATH
                                                            : BUILD_MODE_NORMAL;

        event_click_path_build = false;
        event_click_square_build = false;

        if (!sets_mode && Builder_IsBuildable(unit->team, selector->GetLast())) {
            BeginHotkeyCapture(selector->GetLast(), selector->IsRoadBridgeSelected(), build_mode);
        }

        return;
    }

    if (sets_mode) {
        UpdatePlacedSet();

        if (placed_set_index >= 0) {
            event_click_cancel = true;

            if (BuildMenu_StopsMovingBuilder(unit)) {
                return;
            }

            const BuildMode build_mode = event_click_square_build ? BUILD_MODE_SQUARE
                                         : event_click_path_build ? BUILD_MODE_PATH
                                                                  : BUILD_MODE_NORMAL;

            if (BuildingSets_Begin(unit, placed_set, build_rate, static_cast<int32_t>(build_mode))) {
                event_success = true;
            }
        }

        return;
    }

    ResourceID unit_type;
    const bool auto_road_bridge = selector->IsRoadBridgeSelected();

    unit_type = selector->GetLast();

    if (Builder_IsBuildable(unit->team, unit_type)) {
        event_click_cancel = true;

        const BuildMode build_mode = event_click_square_build ? BUILD_MODE_SQUARE
                                     : event_click_path_build ? BUILD_MODE_PATH
                                                              : BUILD_MODE_NORMAL;

        if (BuildMenu_StartBuild(unit, unit_type, build_rate, build_mode, auto_road_bridge)) {
            event_success = true;
        }

    } else {
        unit->GetBuildList().Clear();
    }
}

FactoryBuildMenu::FactoryBuildMenu(UnitInfo* unit)
    : AbstractBuildMenu(FACBUILD, unit), build_queue(unit->GetBuildList(), true) {
    WindowInfo window_info;

    if (unit->GetBuildList()->GetCount()) {
        building_id = unit->GetConstructedUnitType();

    } else {
        building_id = INVALID_ID;
    }

    button_up_arrow = new (std::nothrow) Button(BLDUP__U, BLDUP__D, 471, 441);
    button_down_arrow = new (std::nothrow) Button(BLDDWN_U, BLDDWN_D, 491, 441);
    button_description = new (std::nothrow) Button(BLDDES_U, BLDDES_D, 292, 264);
    button_done = new (std::nothrow) Button(BLDONE_U, BLDONE_D, 397, 452);
    button_help = new (std::nothrow) Button(BLDHLP_U, BLDHLP_D, 370, 452);
    button_cancel = new (std::nothrow) Button(BLDCAN_U, BLDCAN_D, 307, 452);
    button_build_queue_up_arrow = new (std::nothrow) Button(BLDUP__U, BLDUP__D, 327, 293);
    button_build_queue_down_arrow = new (std::nothrow) Button(BLDDWN_U, BLDDWN_D, 347, 293);
    build_rate_x1 = new (std::nothrow) Button(BLDBLD_U, BLDBLD_D, 292, 371);
    build_rate_x2 = new (std::nothrow) Button(BLD2X_U, BLD2X_D, 292, 396);
    build_rate_x4 = new (std::nothrow) Button(BLD4X_U, BLD4X_D, 292, 421);

    CreateBuildRateCheckboxes(371, 396, 421);
    button_build_queue_delete = new (std::nothrow) Button(BLDDEL_U, BLDDEL_D, 412, 293);
    button_build_queue_repeat = new (std::nothrow) Button(BLDREP_U, BLDREP_D, 447, 322);
    button_build_queue_build = new (std::nothrow) Button(BLDBLD_U, BLDBLD_D, 548, 441);

    Text_SetFont(GNW_TEXT_FONT_5);

    button_build_queue_delete->SetCaption(_(e2d0));
    button_build_queue_build->SetCaption(_(bdd2));

    if (unit->GetUnitType() == ENGINEER || unit->GetUnitType() == CONSTRCT) {
        /* item 191: "Sets" button to the right of the up/down arrows toggling between normal buildings and saved sets */
        button_sets = new (std::nothrow) Button(BLDPTH_U, BLDPTH_D, 515, 439);
        button_sets->SetCaption(_(df0f));
    }

    window_info = window;

    window_info.window.ulx = 483;
    window_info.window.uly = 60;
    window_info.window.lrx = 598;
    window_info.window.lry = 429;

    window_info.buffer = &window.buffer[window_info.window.ulx + window.width * window_info.window.uly];

    selector = new (std::nothrow)
        BuildUnitTypeSelector(this, &window_info, unit_types, unit, 2000, button_up_arrow, button_down_arrow);

    active_selector = selector;

    window_info.window.ulx = 337;
    window_info.window.uly = 60;
    window_info.window.lrx = 453;
    window_info.window.lry = 280;

    window_info.buffer = &window.buffer[window_info.window.ulx + window.width * window_info.window.uly];

    cargo_selector = new (std::nothrow) UnitTypeSelector(this, &window_info, build_queue, unit->team, 3000,
                                                         button_build_queue_up_arrow, button_build_queue_down_arrow);

    stats_background = new (std::nothrow) Image(11, 293, 250, 174);
    turns_background_x1 = new (std::nothrow) Image(378, 376, 20, 11);
    cost_background_x1 = new (std::nothrow) Image(414, 376, 30, 11);
    turns_background_x2 = new (std::nothrow) Image(378, 401, 20, 11);
    cost_background_x2 = new (std::nothrow) Image(414, 401, 30, 11);
    turns_background_x4 = new (std::nothrow) Image(378, 426, 20, 11);
    cost_background_x4 = new (std::nothrow) Image(414, 426, 30, 11);

    Text_SetFont(GNW_TEXT_FONT_5);

    Text_TextBox(window.buffer, window.width, _(faaf), 327, 7, 158, 18, COLOR_GREEN, true);
    Text_TextBox(&window, _(207f), 209, 264, 80, 17, true, true);
    Text_TextBox(&window, _(2180), 368, 357, 41, 13, true, true);
    Text_TextBox(&window, _(064b), 409, 357, 41, 13, true, true);
    Text_TextBox(&window, _(b6b7), 395, 322, 50, 17, true, true);
}

FactoryBuildMenu::~FactoryBuildMenu() {
    delete cargo_selector;
    delete button_build_queue_delete;
    delete button_build_queue_build;
    delete button_build_queue_repeat;
    delete button_build_queue_up_arrow;
    delete button_build_queue_down_arrow;
}

bool FactoryBuildMenu::ProcessKey(int32_t key) {
    bool result;

    result = true;

    if (key > 0 && key < GNW_INPUT_PRESS) {
        event_release = false;
    }

    switch (key) {
        case GNW_KB_KEY_LALT_P: {
            PauseMenu_Menu();
        } break;

        case 1000: {
            AddSelection();
        } break;

        case 1001: {
            RemoveSelection();
        } break;

        case 1002: {
            button_build_queue_repeat->PlaySound();
            unit->SetRepeatBuildState(true);
        } break;

        case 1003: {
            button_build_queue_repeat->PlaySound();
            unit->SetRepeatBuildState(false);
        } break;

        case GNW_KB_KEY_SHIFT_DIVIDE:
        case 1100: {
            HelpMenu_Menu("FACTORY_BUILD_SETUP", WINDOW_MAIN_WINDOW);
        } break;

        default: {
            if (key < GNW_INPUT_PRESS) {
                if (active_selector->ProcessKeys(key) || cargo_selector->ProcessKeys(key)) {
                    result = true;

                } else {
                    result = AbstractBuildMenu::ProcessKey(key);
                }

            } else {
                if (event_release == false) {
                    key -= GNW_INPUT_PRESS;

                    switch (key) {
                        case 1000: {
                            button_build_queue_build->PlaySound();
                        } break;

                        case 1001: {
                            button_build_queue_delete->PlaySound();
                        } break;

                        default: {
                            AbstractBuildMenu::ProcessKey(key + GNW_INPUT_PRESS);
                        } break;
                    }
                }

                event_release = true;
            }
        } break;
    }

    return result;
}

void FactoryBuildMenu::InitControls() {
    button_build_queue_build->SetRValue(1000);
    button_build_queue_build->SetPValue(1000 + GNW_INPUT_PRESS);
    button_build_queue_delete->SetRValue(1001);
    button_build_queue_delete->SetPValue(1001 + GNW_INPUT_PRESS);
    button_build_queue_repeat->SetPValue(1002);
    button_build_queue_repeat->SetRValue(1003);
    button_build_queue_repeat->SetFlags(0x01);
    button_build_queue_build->SetSfx(MBUTT0);
    button_build_queue_delete->SetSfx(MBUTT0);
    button_build_queue_repeat->SetSfx(KCARG0);
    button_build_queue_up_arrow->CopyUpDisabled(BLDUP__X);
    button_build_queue_down_arrow->CopyUpDisabled(BLDDWN_X);
    button_build_queue_up_arrow->SetSfx(KCARG0);
    button_build_queue_down_arrow->SetSfx(KCARG0);
    button_build_queue_delete->RegisterButton(window.id);
    button_build_queue_build->RegisterButton(window.id);
    button_build_queue_repeat->RegisterButton(window.id);
    button_build_queue_repeat->SetRestState(unit->GetRepeatBuildState());

    /* a factory at work opens with the unit it is building selected in both lists */
    if (building_id != INVALID_ID && build_queue->GetCount() > 0 && *build_queue[0] == building_id) {
        cargo_selector->SetPageMaxIndex(0);
        selector->SelectUnitType(building_id);
    }

    cargo_selector->Draw();

    AbstractBuildMenu::InitControls();

    if (build_queue->GetCount() > 0) {
        Draw(cargo_selector->GetLast());
    }
}

int32_t FactoryBuildMenu::GetTurnsToBuild(ResourceID unit_type) {
    int32_t result;

    if (unit_type == building_id) {
        result = unit->build_time;

    } else {
        result = BuildMenu_GetTurnsToBuild(unit_type, unit->team);
    }

    return result;
}

void FactoryBuildMenu::Build() {
    const char* const BuildMenu_EventStrings_Available2[] = {_(c4e7), _(803c), _(3346)};

    event_click_cancel = true;

    if (build_queue->GetCount() == 0) {
        UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_CANCEL_BUILD, ORDER_STATE_BUILD_CANCEL);

    } else if (OrderGate_AdmitRequest(unit, ORDER_REQUEST_COMMAND, ORDER_BUILD, ORDER_STATE_INIT)) {
        SmartString string;
        const ResourceID unit_type = *build_queue[0];
        const auto& base_unit = ResourceManager_GetUnit(unit_type);

        // the list and the rate change only for a build that the factory takes
        unit->SetBuildList(build_queue);
        unit->SetBuildRate(build_rate);
        unit->BuildOrder(ORDER_REQUEST_COMMAND, {});

        event_success = true;

        string.Sprintf(250, BuildMenu_EventStrings_Available2[base_unit.GetGender()],
                       base_unit.GetSingularName().data(), UnitsManager_TeamInfo[unit->team].unit_counters[unit_type],
                       (unit->build_time + build_rate - 1) / build_rate);

        MessageManager_DrawMessage(string.GetCStr(), MESSAGE_BOX_NOTICE, unit, Point(unit->grid_x, unit->grid_y),
                                   MESSAGE_KIND_PRODUCTION);
    }
}

bool FactoryBuildMenu::Select(UnitTypeSelector* type_selector, bool mode) {
    bool result;

    active_selector = type_selector;

    if (type_selector == selector) {
        if (mode) {
            AddSelection();

        } else {
            Draw(type_selector->GetLast());
        }

        result = true;

    } else if (type_selector == cargo_selector) {
        if (mode) {
            RemoveSelection();

        } else {
            Draw(type_selector->GetLast());
        }

        result = true;

    } else {
        result = false;
    }

    return result;
}

void FactoryBuildMenu::AddSelection() {
    ResourceID unit_type;

    unit_type = selector->GetLast();

    if (Builder_IsBuildable(unit->team, unit_type)) {
        cargo_selector->Add(unit_type, cargo_selector->GetPageMaxIndex() + 1);
    }
}

void FactoryBuildMenu::RemoveSelection() {
    cargo_selector->RemoveLast();

    if (!build_queue->GetCount()) {
        active_selector = selector;
    }
}
