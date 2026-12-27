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

#include "buildingsets.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <climits>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

#include "access.hpp"
#include "autotransfer.hpp"
#include "builder.hpp"
#include "buildmenu.hpp"
#include "button.hpp"
#include "constructorblocks.hpp"
#include "cursor.hpp"
#include "game_manager.hpp"
#include "hash.hpp"
#include "hotkeys.hpp"
#include "input.h"
#include "message_manager.hpp"
#include "mouse.h"
#include "resource_manager.hpp"
#include "text.hpp"
#include "textedit.hpp"
#include "unit.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"
#include "window.hpp"
#include "window_manager.hpp"

using json = nlohmann::json;

namespace {

struct RecordedEntry {
    uint16_t unit_id;
    ResourceID unit_type;
    int32_t x;
    int32_t y;
};

struct PlannedBuild {
    ResourceID unit_type;
    int32_t x;
    int32_t y;
};

struct ActiveJob {
    uint16_t unit_id;
    int32_t build_rate;
    std::vector<PlannedBuild> queue;
    size_t index{0};
    bool waiting_build{false};
    bool is_leaving{false};
    int32_t last_move_turn{-1};
    int32_t last_move_from_x{-1};
    int32_t last_move_from_y{-1};
};

std::vector<BuildingSet> BuildingSets_Saved;
bool BuildingSets_Loaded = false;

bool BuildingSets_Recording = false;
ResourceID BuildingSets_RecordBuilder = INVALID_ID;
std::vector<RecordedEntry> BuildingSets_Recorded;

std::vector<ActiveJob> BuildingSets_Jobs;

std::filesystem::path BuildingSets_GetFilePath() {
    return (ResourceManager_FilePathGamePref / "building_sets.json").lexically_normal();
}

void BuildingSets_EnsureLoaded() {
    if (BuildingSets_Loaded) {
        return;
    }

    BuildingSets_Loaded = true;
    BuildingSets_Saved.clear();

    const auto path = BuildingSets_GetFilePath();
    std::error_code ec;

    if (!std::filesystem::exists(path, ec)) {
        return;
    }

    try {
        std::ifstream file(path);
        const json root = json::parse(file);

        if (!root.is_array()) {
            return;
        }

        for (const auto& entry : root) {
            if (!entry.is_object()) {
                continue;
            }

            BuildingSet set;
            set.name = entry.value("name", "");
            const std::string builder_str = entry.value("builder", "");

            if (builder_str == "ENGINEER") {
                set.builder_type = ENGINEER;
            } else if (builder_str == "CONSTRCT") {
                set.builder_type = CONSTRCT;
            } else {
                continue;
            }

            if (set.name.empty() || !entry.contains("items") || !entry["items"].is_array()) {
                continue;
            }

            for (const auto& item_json : entry["items"]) {
                if (!item_json.is_object()) {
                    continue;
                }

                const int32_t type_id = item_json.value("type", static_cast<int32_t>(INVALID_ID));

                if (type_id < 0 || type_id >= UNIT_END) {
                    continue;
                }

                set.items.push_back(
                    {static_cast<ResourceID>(type_id), item_json.value("dx", 0), item_json.value("dy", 0)});
            }

            if (!set.items.empty()) {
                BuildingSets_Saved.push_back(std::move(set));
            }
        }
    } catch (const std::exception& e) {
        SDL_Log("BuildingSets: failed to load %s (%s).", path.string().c_str(), e.what());
    }
}

void BuildingSets_SaveToDisk() {
    json root = json::array();

    for (const auto& set : BuildingSets_Saved) {
        json entry = json::object();
        entry["name"] = set.name;
        entry["builder"] = (set.builder_type == ENGINEER) ? "ENGINEER" : "CONSTRCT";

        json items = json::array();

        for (const auto& item : set.items) {
            items.push_back({{"type", static_cast<int32_t>(item.unit_type)}, {"dx", item.dx}, {"dy", item.dy}});
        }

        entry["items"] = items;
        root.push_back(entry);
    }

    const auto path = BuildingSets_GetFilePath();
    std::ofstream file(path, std::ios::binary | std::ios::trunc);

    if (file.good()) {
        file << root.dump(2) << '\n';
    }
}

/* Modal text prompt for naming a newly recorded building set. */
class BuildingSetNameDialog : public Window {
    WindowInfo window;
    Button* button_ok;
    Button* button_cancel;
    TextEdit* text_edit;
    char name_buffer[40];
    bool accepted{false};
    bool done{false};

public:
    explicit BuildingSetNameDialog(const char* default_name)
        : Window(HELPFRAM, GameManager_GetDialogWindowCenterMode()),
          button_ok(nullptr),
          button_cancel(nullptr),
          text_edit(nullptr) {
        SDL_strlcpy(name_buffer, default_name, sizeof(name_buffer));

        Cursor_SetCursor(CURSOR_HAND);
        Text_SetFont(GNW_TEXT_FONT_5);
        SetFlags(WINDOW_MODAL);
        Add();
        FillWindowInfo(&window);

        Text_TextBox(window.buffer, window.width, _(df14), 20, 24, 265, 56, 0xA2, true, true);

        text_edit = new (std::nothrow) TextEdit(&window, name_buffer, sizeof(name_buffer) - 1, 30, 98, 245, 22, 0xA2,
                                                GNW_TEXT_FONT_5);
        text_edit->LoadBgImage();
        text_edit->SetMode(TEXTEDIT_MODE_STR);
        text_edit->EnterTextEditField();

        button_ok = new (std::nothrow) Button(HELPOK_U, HELPOK_D, 70, 193);
        button_ok->SetCaption(_(ae0b), 2, 2);
        button_ok->SetRValue(GNW_KB_KEY_RETURN);
        button_ok->SetPValue(GNW_INPUT_PRESS + GNW_KB_KEY_RETURN);
        button_ok->SetSfx(NDONE0);
        button_ok->RegisterButton(window.id);

        button_cancel = new (std::nothrow) Button(HELPOK_U, HELPOK_D, 170, 193);
        button_cancel->SetCaption(_(1976), 2, 2);
        button_cancel->SetRValue(GNW_KB_KEY_ESCAPE);
        button_cancel->SetPValue(GNW_INPUT_PRESS + GNW_KB_KEY_ESCAPE);
        button_cancel->SetSfx(NCANC0);
        button_cancel->RegisterButton(window.id);

        win_draw(window.id);
    }

    ~BuildingSetNameDialog() {
        if (text_edit) {
            text_edit->LeaveTextEditField();
            delete text_edit;
        }

        delete button_ok;
        delete button_cancel;
    }

    bool Run(std::string& out_name) {
        while (!done) {
            const int32_t key = get_input();

            if (key == GNW_KB_KEY_RETURN || key == GNW_KB_KEY_KP_ENTER) {
                accepted = true;
                done = true;

            } else if (key == GNW_KB_KEY_ESCAPE) {
                accepted = false;
                done = true;

            } else if (key > 0 && text_edit) {
                text_edit->ProcessKeyPress(key);
            }
        }

        if (text_edit) {
            text_edit->LeaveTextEditField();
        }

        if (!accepted) {
            return false;
        }

        out_name = name_buffer;

        while (!out_name.empty() && out_name.front() == ' ') {
            out_name.erase(out_name.begin());
        }

        while (!out_name.empty() && out_name.back() == ' ') {
            out_name.pop_back();
        }

        return !out_name.empty();
    }
};

bool BuildingSets_CanBuilderMake(uint16_t team, ResourceID builder_type, ResourceID unit_type) {
    if (Builder_IsBuildable(team, unit_type)) {
        const auto list = Builder_GetBuildableUnits(team, builder_type);

        if (std::find(list.begin(), list.end(), unit_type) != list.end()) {
            return true;
        }

        if (builder_type == CONSTRCT && ConstructorBlocks_IsBlockType(unit_type)) {
            return true;
        }
    }

    return false;
}

ResourceID BuildingSets_InferBuilderForUnit(uint16_t team, ResourceID unit_type) {
    const auto eng_list = Builder_GetBuildableUnits(team, ENGINEER);

    if (std::find(eng_list.begin(), eng_list.end(), unit_type) != eng_list.end()) {
        return ENGINEER;
    }

    const auto con_list = Builder_GetBuildableUnits(team, CONSTRCT);

    if (std::find(con_list.begin(), con_list.end(), unit_type) != con_list.end()) {
        return CONSTRCT;
    }

    return INVALID_ID;
}

UnitInfo* BuildingSets_FindUnit(uint16_t id) {
    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetId() == id) {
            return it->Get();
        }
    }

    return nullptr;
}

bool BuildingSets_IsFinishedBuilding(const UnitInfo* unit) {
    const UnitInfo* const building = unit->GetParent();

    return (unit->GetOrder() == ORDER_BUILD && unit->GetOrderState() == ORDER_STATE_UNIT_READY && !unit->path &&
            building && building->GetOrder() == ORDER_IDLE &&
            building->GetOrderState() == ORDER_STATE_BUILDING_READY) ||
           ConstructorBlocks_IsWaitingInBlock(unit);
}

bool BuildingSets_IsSiteAccessible(UnitInfo* unit, ResourceID type, int32_t x, int32_t y) {
    const bool large = ConstructorBlocks_IsLargeSite(unit, type);

    const MapHashIgnore ignore{unit};

    bool ok = false;

    if (large) {
        ok = UnitsManager_IsBlockAccessible(unit->team, type, x, y);
    } else if (x >= 0 && y >= 0 && x < ResourceManager_MapSize.x && y < ResourceManager_MapSize.y &&
               Access_GetModifiedSurfaceType(x, y) != SURFACE_TYPE_AIR) {
        ok = Access_IsAccessible(type, unit->team, x, y, AccessModifier_SameClassBlocks);
    }

    return ok;
}

bool BuildingSets_IsOnSite(const UnitInfo* unit, ResourceID type, int32_t x, int32_t y) {
    if (ConstructorBlocks_IsLargeSite(unit, type)) {
        return unit->grid_x >= x && unit->grid_x <= x + 1 && unit->grid_y >= y && unit->grid_y <= y + 1;
    }

    return unit->grid_x == x && unit->grid_y == y;
}

bool BuildingSets_PickExitSquare(UnitInfo* unit, int32_t next_x, int32_t next_y, Point& out_exit) {
    const UnitInfo* const parent = unit->GetParent();

    if (!parent) {
        return false;
    }

    const bool is_block = ConstructorBlocks_IsWaitingInBlock(unit);
    const int32_t size = (is_block || (parent->flags & BUILDING)) ? 2 : 1;
    bool found = false;
    int32_t best_dist = INT_MAX;

    for (int32_t y = parent->grid_y - 1; y <= parent->grid_y + size; ++y) {
        for (int32_t x = parent->grid_x - 1; x <= parent->grid_x + size; ++x) {
            if (x < 0 || y < 0 || x >= ResourceManager_MapSize.x || y >= ResourceManager_MapSize.y) {
                continue;
            }

            const bool inside = x >= parent->grid_x && x < parent->grid_x + size && y >= parent->grid_y &&
                                y < parent->grid_y + size;

            if (inside && !is_block) {
                continue;
            }

            const bool can_leave = is_block ? ConstructorBlocks_CanLeaveTo(unit, x, y)
                                            : Access_IsAccessible(unit->GetUnitType(), unit->team, x, y,
                                                                  AccessModifier_SameClassBlocks);

            if (!can_leave) {
                continue;
            }

            const int32_t dx = x - next_x;
            const int32_t dy = y - next_y;
            const int32_t dist = dx * dx + dy * dy;

            if (!found || dist < best_dist) {
                found = true;
                best_dist = dist;
                out_exit = Point(x, y);
            }
        }
    }

    return found;
}

bool BuildingSets_Step(ActiveJob& job, UnitInfo* unit) {
    /* a disabled builder takes no order: the set goes on when it recovers */
    if (unit->IsDisabled()) {
        return true;
    }

    /* Leaving a finished building/block */
    if (job.is_leaving) {
        if (unit->GetOrder() != ORDER_AWAIT || unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER) {
            return unit->GetOrder() == ORDER_ACTIVATE || unit->GetOrder() == ORDER_AWAIT_TAPE_POSITIONING ||
                   unit->GetOrder() == ORDER_MOVE;
        }

        job.is_leaving = false;
    }

    /* Waiting for current build to finish */
    if (job.waiting_build) {
        if (BuildingSets_IsFinishedBuilding(unit)) {
            job.waiting_build = false;

            if (job.index >= job.queue.size()) {
                return false;
            }

            const auto& next = job.queue[job.index];
            Point exit_sq;

            if (!BuildingSets_PickExitSquare(unit, next.x, next.y, exit_sq)) {
                return false;
            }

            job.is_leaving = true;

            UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_ACTIVATE, ORDER_STATE_IN_TRANSITION,
                                     {.move_to = exit_sq});

            return true;
        }

        /* Engineer ground-cover builds return directly to ORDER_AWAIT when finished */
        if (unit->GetOrder() == ORDER_AWAIT && unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER) {
            job.waiting_build = false;
        } else {
            return unit->GetOrder() == ORDER_BUILD || unit->GetOrder() == ORDER_AWAIT_TAPE_POSITIONING ||
                   unit->GetOrder() == ORDER_ACTIVATE;
        }
    }

    /* While moving or transferring, let it finish */
    if (unit->GetOrder() == ORDER_MOVE || unit->GetOrder() == ORDER_TRANSFER) {
        return true;
    }

    if (unit->GetOrder() != ORDER_AWAIT || unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER) {
        return false;
    }

    /* Advance through queue, skipping any blocked items */
    while (job.index < job.queue.size()) {
        const auto& item = job.queue[job.index];

        if (!BuildingSets_IsSiteAccessible(unit, item.unit_type, item.x, item.y)) {
            ++job.index;
            continue;
        }

        /* Not yet standing on target site: drive there */
        if (!BuildingSets_IsOnSite(unit, item.unit_type, item.x, item.y)) {
            if (unit->speed <= 0) {
                return true;
            }

            /* Pick closest accessible square on the target site */
            Point dest(item.x, item.y);
            const int32_t size = ConstructorBlocks_IsLargeSite(unit, item.unit_type) ? 2 : 1;
            bool found_dest = false;
            int32_t best_dist = INT_MAX;

            for (int32_t oy = 0; oy < size; ++oy) {
                for (int32_t ox = 0; ox < size; ++ox) {
                    const int32_t tx = item.x + ox;
                    const int32_t ty = item.y + oy;

                    if (Access_IsAccessible(unit->GetUnitType(), unit->team, tx, ty, AccessModifier_SameClassBlocks)) {
                        const int32_t dx = tx - unit->grid_x;
                        const int32_t dy = ty - unit->grid_y;
                        const int32_t dist = dx * dx + dy * dy;

                        if (!found_dest || dist < best_dist) {
                            found_dest = true;
                            best_dist = dist;
                            dest = Point(tx, ty);
                        }
                    }
                }
            }

            if (!found_dest || (job.last_move_turn == GameManager_TurnCounter && job.last_move_from_x == unit->grid_x &&
                                job.last_move_from_y == unit->grid_y)) {
                /* Cannot reach this site this turn: skip it and continue the rest of the set */
                ++job.index;
                continue;
            }

            job.last_move_turn = GameManager_TurnCounter;
            job.last_move_from_x = unit->grid_x;
            job.last_move_from_y = unit->grid_y;

            UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_MOVE, ORDER_STATE_INIT, {.move_to = dest});

            return true;
        }

        /* Standing on site: check material & start building */
        const int32_t turns = BuildMenu_GetTurnsToBuild(item.unit_type, unit->team, unit->GetUnitType());
        int32_t rate = job.build_rate;
        const int32_t max_rate = BuildMenu_GetMaxPossibleBuildRate(unit->GetUnitType(), turns, unit->storage);

        if (rate > max_rate) {
            rate = std::max(1, max_rate);
        }

        const int32_t cost = AutoTransfer_GetItemCost(unit, item.unit_type);

        if (unit->storage < cost && AutoTransfer_IsEnabledFor(unit)) {
            /* from any complex next to the site, not only next to the square the constructor stands on (item 230) */
            const Footprint site{item.x, item.y, ConstructorBlocks_IsLargeSite(unit, item.unit_type) ? 2 : 1};

            if (AutoTransfer_Request(unit, cost, &site) == AUTO_TRANSFER_PENDING) {
                return true;
            }
        }

        const int32_t min_cost = Cargo_GetRawConsumptionRate(unit->GetUnitType(), 1) * turns;

        if (unit->storage < min_cost) {
            MessageManager_DrawMessage(_(c529), MESSAGE_BOX_WARNING, MESSAGE_BOX_MODELESS);

            return false;
        }

        ResourceID type_copy = item.unit_type;
        unit->GetBuildList().Clear();
        unit->GetBuildList().PushBack(&type_copy);
        unit->SetBuildRate(rate);
        unit->path = nullptr;
        unit->BuildOrder(ORDER_REQUEST_COMMAND, {.move_to = Point(item.x, item.y)});

        ++job.index;
        job.waiting_build = true;
        job.last_move_turn = -1;

        return true;
    }

    return false;
}

}  // namespace

std::vector<BuildingSet> BuildingSets_GetForBuilder(ResourceID builder_type) {
    BuildingSets_EnsureLoaded();

    std::vector<BuildingSet> result;

    for (const auto& set : BuildingSets_Saved) {
        if (set.builder_type == builder_type) {
            result.push_back(set);
        }
    }

    return result;
}

bool BuildingSets_IsRecording() { return BuildingSets_Recording; }

void BuildingSets_CancelRecording() {
    BuildingSets_Recording = false;
    BuildingSets_RecordBuilder = INVALID_ID;
    BuildingSets_Recorded.clear();
}

void BuildingSets_OnUnitSelected(UnitInfo* unit) {
    if (!BuildingSets_Recording || !unit || unit->hits <= 0 || unit->team != GameManager_PlayerTeam) {
        return;
    }

    if (!(unit->flags & STATIONARY)) {
        return;
    }

    for (const auto& existing : BuildingSets_Recorded) {
        if (existing.unit_id == unit->GetId()) {
            return;
        }
    }

    const ResourceID type = unit->GetUnitType();

    if (BuildingSets_RecordBuilder == INVALID_ID) {
        BuildingSets_RecordBuilder = BuildingSets_InferBuilderForUnit(unit->team, type);

        if (BuildingSets_RecordBuilder == INVALID_ID) {
            return;
        }
    } else if (!BuildingSets_CanBuilderMake(unit->team, BuildingSets_RecordBuilder, type)) {
        return;
    }

    BuildingSets_Recorded.push_back({static_cast<uint16_t>(unit->GetId()), type, unit->grid_x, unit->grid_y});

    char msg[160];
    SDL_snprintf(msg, sizeof(msg), _(df11), ResourceManager_GetUnit(type).GetSingularName().data(),
                 static_cast<int32_t>(BuildingSets_Recorded.size()));
    MessageManager_DrawMessage(msg, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
}

void BuildingSets_ToggleRecording(UnitInfo* selected_unit) {
    BuildingSets_EnsureLoaded();

    if (!BuildingSets_Recording) {
        BuildingSets_Recording = true;
        BuildingSets_RecordBuilder = INVALID_ID;
        BuildingSets_Recorded.clear();

        char msg[200];
        const std::string key_name = Hotkeys_GetKeyName(Hotkeys_GetKey(HOTKEY_BUILDING_SET));
        SDL_snprintf(msg, sizeof(msg), _(df10), key_name.c_str());
        MessageManager_DrawMessage(msg, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

        if (selected_unit) {
            BuildingSets_OnUnitSelected(selected_unit);
        }

        return;
    }

    BuildingSets_Recording = false;

    if (BuildingSets_Recorded.empty() || BuildingSets_RecordBuilder == INVALID_ID) {
        BuildingSets_CancelRecording();
        MessageManager_DrawMessage(_(df12), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

        return;
    }

    char default_name[32];
    SDL_snprintf(default_name, sizeof(default_name), "Set %d", static_cast<int32_t>(BuildingSets_Saved.size() + 1));

    GameManager_DisableMainMenu();

    std::string chosen_name;
    bool ok = false;
    {
        BuildingSetNameDialog dialog(default_name);
        ok = dialog.Run(chosen_name);
    }

    GameManager_EnableMainMenu(selected_unit);

    if (!ok) {
        BuildingSets_CancelRecording();
        MessageManager_DrawMessage(_(df12), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

        return;
    }

    BuildingSet set;
    set.name = chosen_name;
    set.builder_type = BuildingSets_RecordBuilder;

    const int32_t x0 = BuildingSets_Recorded[0].x;
    const int32_t y0 = BuildingSets_Recorded[0].y;

    for (const auto& rec : BuildingSets_Recorded) {
        set.items.push_back({rec.unit_type, rec.x - x0, rec.y - y0});
    }

    /* Replace any existing set with the same name and builder type */
    std::erase_if(BuildingSets_Saved, [&set](const BuildingSet& existing) {
        return existing.builder_type == set.builder_type && existing.name == set.name;
    });
    BuildingSets_Saved.push_back(set);
    BuildingSets_SaveToDisk();

    char msg[200];
    SDL_snprintf(msg, sizeof(msg), _(df13), set.name.c_str(), static_cast<int32_t>(set.items.size()));
    MessageManager_DrawMessage(msg, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

    BuildingSets_CancelRecording();
}

bool BuildingSets_Begin(UnitInfo* unit, const BuildingSet& set, int32_t build_rate, int32_t build_mode) {
    if (!unit || set.items.empty()) {
        return false;
    }

    BuildingSets_End(unit);
    AutoRoadBridge_SetActive(unit, false);

    ActiveJob job;
    job.unit_id = unit->GetId();
    job.build_rate = std::max(1, build_rate);

    const int32_t ox = unit->grid_x;
    const int32_t oy = unit->grid_y;

    const auto append_stamp = [&](int32_t base_x, int32_t base_y) {
        for (const auto& item : set.items) {
            if (BuildingSets_CanBuilderMake(unit->team, unit->GetUnitType(), item.unit_type)) {
                job.queue.push_back({item.unit_type, base_x + item.dx, base_y + item.dy});
            }
        }
    };

    append_stamp(ox, oy);

    /* Square mode (build_mode == 2): tile a 2x2 grid of the set using its bounding box if it fits on the map */
    if (build_mode == 2 && !set.items.empty()) {
        int32_t min_x = 0, max_x = 0, min_y = 0, max_y = 0;

        for (const auto& item : set.items) {
            const int32_t sz = ConstructorBlocks_IsLargeSite(unit, item.unit_type) ? 2 : 1;
            min_x = std::min(min_x, item.dx);
            min_y = std::min(min_y, item.dy);
            max_x = std::max(max_x, item.dx + sz);
            max_y = std::max(max_y, item.dy + sz);
        }

        const int32_t span_x = std::max(1, max_x - min_x);
        const int32_t span_y = std::max(1, max_y - min_y);

        append_stamp(ox + span_x, oy);
        append_stamp(ox + span_x, oy + span_y);
        append_stamp(ox, oy + span_y);
    }

    if (job.queue.empty()) {
        return false;
    }

    BuildingSets_Jobs.push_back(std::move(job));

    /* the rest of a move that ran out of movement ends, the set would wait for it */
    if (unit->HasMoveOrder() && !unit->IsMoveUnderWay()) {
        unit->path = nullptr;

        UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);
    }

    /* Kick off the first building immediately */
    if (!BuildingSets_Step(BuildingSets_Jobs.back(), unit)) {
        BuildingSets_Jobs.pop_back();

        return false;
    }

    return true;
}

void BuildingSets_End(const UnitInfo* unit) {
    if (!unit) {
        return;
    }

    std::erase_if(BuildingSets_Jobs, [unit](const ActiveJob& job) { return job.unit_id == unit->GetId(); });
}

bool BuildingSets_IsActive(const UnitInfo* unit) {
    if (!unit) {
        return false;
    }

    return std::any_of(BuildingSets_Jobs.begin(), BuildingSets_Jobs.end(),
                       [unit](const ActiveJob& job) { return job.unit_id == unit->GetId(); });
}

std::vector<BuildingSetSite> BuildingSets_GetRemainingSites(const UnitInfo* unit) {
    std::vector<BuildingSetSite> sites;

    if (!unit) {
        return sites;
    }

    for (const ActiveJob& job : BuildingSets_Jobs) {
        if (job.unit_id == unit->GetId()) {
            for (size_t i = job.index; i < job.queue.size(); ++i) {
                const PlannedBuild& item = job.queue[i];
                const int32_t size = (ResourceManager_GetUnit(item.unit_type).GetFlags() & BUILDING) ? 2 : 1;

                sites.push_back({item.x, item.y, size});
            }
        }
    }

    return sites;
}

void BuildingSets_Tick() {
    if (GameManager_GameState == GAME_STATE_9_END_TURN) {
        return;
    }

    for (auto it = BuildingSets_Jobs.begin(); it != BuildingSets_Jobs.end();) {
        UnitInfo* const unit = BuildingSets_FindUnit(it->unit_id);

        if (!unit || unit->hits <= 0 || UnitsManager_TeamInfo[unit->team].team_type != TEAM_TYPE_PLAYER) {
            it = BuildingSets_Jobs.erase(it);
            continue;
        }

        if (!BuildingSets_Step(*it, unit)) {
            it = BuildingSets_Jobs.erase(it);
        } else {
            ++it;
        }
    }
}

void BuildingSets_ClearActive() {
    BuildingSets_Jobs.clear();
    BuildingSets_CancelRecording();
}

std::string BuildingSets_SaveState() {
    json arr = json::array();

    for (const auto& job : BuildingSets_Jobs) {
        json entry = json::object();
        entry["unit"] = job.unit_id;
        entry["rate"] = job.build_rate;
        entry["index"] = job.index;
        entry["waiting"] = job.waiting_build;
        entry["leaving"] = job.is_leaving;

        json q = json::array();

        for (const auto& item : job.queue) {
            q.push_back({{"t", static_cast<int32_t>(item.unit_type)}, {"x", item.x}, {"y", item.y}});
        }

        entry["queue"] = q;
        arr.push_back(entry);
    }

    return arr.dump();
}

bool BuildingSets_LoadState(const std::string& text) {
    BuildingSets_ClearActive();

    try {
        const json arr = json::parse(text);

        if (!arr.is_array()) {
            return false;
        }

        for (const auto& entry : arr) {
            if (!entry.is_object() || !entry.contains("queue") || !entry["queue"].is_array()) {
                continue;
            }

            ActiveJob job;
            job.unit_id = static_cast<uint16_t>(entry.value("unit", 0));
            job.build_rate = entry.value("rate", 1);
            job.index = entry.value("index", static_cast<size_t>(0));
            job.waiting_build = entry.value("waiting", false);
            job.is_leaving = entry.value("leaving", false);

            for (const auto& qitem : entry["queue"]) {
                const int32_t tid = qitem.value("t", static_cast<int32_t>(INVALID_ID));

                if (tid >= 0 && tid < UNIT_END) {
                    job.queue.push_back({static_cast<ResourceID>(tid), qitem.value("x", 0), qitem.value("y", 0)});
                }
            }

            if (job.unit_id != 0 && !job.queue.empty() && job.index <= job.queue.size()) {
                BuildingSets_Jobs.push_back(std::move(job));
            }
        }
    } catch (...) {
        return false;
    }

    return true;
}
