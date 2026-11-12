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

#include "mapeditormenu.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

#include "button.hpp"
#include "color.h"
#include "custommapmenu.hpp"
#include "custommaps.hpp"
#include "grbuf.h"
#include "helpmenu.hpp"
#include "menu.hpp"
#include "mouse.h"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "text.h"
#include "text.hpp"
#include "window_manager.hpp"

/* Coordinates in the 640 x 480 menu space. The planet selection background is covered with stone texture, the map
 * view takes the right side, the minimap and the tools the left column.
 */
static constexpr Rect MapEditorMenu_CoverTop{178, 30, 636, 280};
static constexpr Rect MapEditorMenu_CoverBottom{8, 280, 636, 434};
static constexpr Rect MapEditorMenu_StonePatch{4, 420, 124, 476};
static constexpr Rect MapEditorMenu_View{186, 36, 626, 414};
static constexpr Rect MapEditorMenu_Strip{186, 342, 626, 414};
static constexpr Rect MapEditorMenu_Status{186, 419, 626, 431};
static constexpr Rect MapEditorMenu_Minimap{16, 88, 164, 235};
static constexpr Rect MapEditorMenu_Tools{16, 284, 165, 414};
static constexpr int32_t MapEditorMenu_ToolsTop{289};
static constexpr int32_t MapEditorMenu_ToolsRowHeight{25};
static constexpr int32_t MapEditorMenu_ToolsLabelX{20};
static constexpr int32_t MapEditorMenu_ToolsLabelWidth{44};
static constexpr int32_t MapEditorMenu_ToolsValueX{64};
static constexpr int32_t MapEditorMenu_ToolsValueWidth{99};
static constexpr int32_t MapEditorMenu_ThumbSize{64};
static constexpr int32_t MapEditorMenu_ThumbCount{6};
static constexpr int32_t MapEditorMenu_ThumbLeft{200};
static constexpr int32_t MapEditorMenu_ThumbStep{70};
static constexpr int32_t MapEditorMenu_ThumbTop{346};
static constexpr int32_t MapEditorMenu_PanelColor{COLOR_BLACK};
static constexpr int32_t MapEditorMenu_FrameColor{0x5E};
static constexpr int32_t MapEditorMenu_DisabledColor{0x5E};
static constexpr int32_t MapEditorMenu_Zooms[] = {8, 16, 32, 64};

enum : int32_t { MAP_EDITOR_BRUSH_LAND, MAP_EDITOR_BRUSH_WATER, MAP_EDITOR_BRUSH_ROCKS, MAP_EDITOR_BRUSH_COUNT };
enum : int32_t { MAP_EDITOR_TOOL_PENCIL, MAP_EDITOR_TOOL_BOX, MAP_EDITOR_TOOL_FILL, MAP_EDITOR_TOOL_COUNT };

enum : int32_t {
    MAP_EDITOR_ROW_BRUSH,
    MAP_EDITOR_ROW_TOOL,
    MAP_EDITOR_ROW_SIZE,
    MAP_EDITOR_ROW_COAST,
    MAP_EDITOR_ROW_RANDOM,
    MAP_EDITOR_ROW_COUNT
};

enum : int32_t {
    MAP_EDITOR_BUTTON_ZOOM_OUT,
    MAP_EDITOR_BUTTON_ZOOM_IN,
    MAP_EDITOR_BUTTON_UNDO,
    MAP_EDITOR_BUTTON_REDO,
    MAP_EDITOR_BUTTON_CANCEL,
    MAP_EDITOR_BUTTON_HELP,
    MAP_EDITOR_BUTTON_DONE,
    MAP_EDITOR_BUTTON_STRIP_PREVIOUS,
    MAP_EDITOR_BUTTON_STRIP_NEXT,
    MAP_EDITOR_BUTTON_ROW_0,
    MAP_EDITOR_BUTTON_THUMB_0 = MAP_EDITOR_BUTTON_ROW_0 + MAP_EDITOR_ROW_COUNT,
    MAP_EDITOR_BUTTON_COUNT = MAP_EDITOR_BUTTON_THUMB_0 + MapEditorMenu_ThumbCount
};

class MapEditorMenu {
    struct Word {
        int32_t ulx;
        int32_t lrx;
    };

    WindowInfo* m_window{nullptr};
    RandomMap::Editor& m_editor;
    const RandomMap::TileSet& m_set;
    std::string m_title;
    Button* m_buttons[MAP_EDITOR_BUTTON_COUNT]{};
    std::unique_ptr<uint8_t[]> m_stone;
    MenuTitleItem m_screen_title{{230, 6, 410, 26}, _(dd37)};
    MenuTitleItem m_name{{16, 61, 165, 80}, ""};

    uint8_t m_color_map[PALETTE_SIZE]{};
    std::unordered_map<int32_t, std::vector<uint8_t>> m_scaled;
    std::unordered_map<size_t, std::vector<uint8_t>> m_thumbs;
    RandomMap::Wrl m_preview;
    Rect m_minimap_area{};

    int32_t m_zoom{1};
    int32_t m_scroll_x{0};
    int32_t m_scroll_y{0};
    int32_t m_brush{MAP_EDITOR_BRUSH_LAND};
    int32_t m_tool{MAP_EDITOR_TOOL_PENCIL};
    int32_t m_size{1};
    bool m_coast{true};
    int32_t m_filter{RandomMap::STAMP_ALL};
    bool m_random{true};
    std::vector<size_t> m_filtered;
    int32_t m_stamp{0}; /* position in m_filtered */
    int32_t m_strip_first{0};
    std::vector<Word> m_words[MAP_EDITOR_ROW_COUNT];

    int32_t m_hover_x{-1};
    int32_t m_hover_y{-1};
    bool m_painting{false};
    bool m_wait_release{false};
    bool m_panning{false};
    bool m_minimap_drag{false};
    int32_t m_last_x{-1};
    int32_t m_last_y{-1};
    int32_t m_box_x{0};
    int32_t m_box_y{0};
    int32_t m_pan_mouse_x{0};
    int32_t m_pan_mouse_y{0};
    int32_t m_pan_scroll_x{0};
    int32_t m_pan_scroll_y{0};
    std::string m_message;
    bool m_done{false};
    bool m_cancel{false};

    [[nodiscard]] int32_t ScaleX(int32_t x) const { return WindowManager_ScaleUlx(m_window, x); }
    [[nodiscard]] int32_t ScaleY(int32_t y) const { return WindowManager_ScaleUly(m_window, y); }
    [[nodiscard]] uint8_t* BufferAt(int32_t x, int32_t y) const {
        return &m_window->buffer[WindowManager_ScaleOffset(m_window, x, y)];
    }
    [[nodiscard]] int32_t Zoom() const { return MapEditorMenu_Zooms[m_zoom]; }
    [[nodiscard]] Rect ViewArea() const {
        Rect view = MapEditorMenu_View;

        if (m_brush == MAP_EDITOR_BRUSH_ROCKS) {
            view.lry = MapEditorMenu_Strip.uly - 8;
        }

        return view;
    }
    [[nodiscard]] bool RowEnabled(int32_t row) const;
    [[nodiscard]] const RandomMap::Stamp* CurrentStamp() const {
        return m_filtered.empty() ? nullptr : &m_set.Stamps()[m_filtered[m_stamp]];
    }

    void CreateButton(int32_t index, ResourceID image, int32_t ulx, int32_t uly, int32_t width, int32_t height,
                      const char* caption, ResourceID sfx);
    void LoadSettings();
    void SaveSettings() const;
    void Cover(const Rect& area);
    void DrawPanel(const Rect& bounds);
    void UpdatePreview();
    void ClampScroll();
    void CenterOn(int32_t x, int32_t y);
    const std::vector<uint8_t>& ScaledTile(int32_t ref);
    const std::vector<uint8_t>& Thumbnail(size_t stamp);
    void FillRect(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry, int32_t color, const Rect& clip);
    void Outline(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry, int32_t color, const Rect& clip);
    void DrawView();
    void DrawMinimap();
    void DrawTools();
    void DrawStrip();
    void DrawStatus();
    void DrawName();
    void Redraw();
    void UpdateButtons();
    void SetZoom(int32_t zoom, int32_t anchor_x, int32_t anchor_y);
    void SetBrush(int32_t brush);
    void UpdateFilter();
    void PickRandomStamp();
    void SelectStamp(int32_t position);
    void PageStrip(int32_t pages);
    void ClickRow(int32_t row, int32_t mouse_x);
    void StepRow(int32_t row, int32_t step);
    void Finish(int32_t painted, int32_t coast);
    void Undo();
    void Redo();
    void MouseInMenu(int32_t& x, int32_t& y) const;
    bool MouseCell(int32_t mouse_x, int32_t mouse_y, int32_t& x, int32_t& y) const;
    void PollMouse();
    [[nodiscard]] bool ConfirmCancel();

public:
    MapEditorMenu(RandomMap::Editor& editor, const std::string& title);
    ~MapEditorMenu();

    [[nodiscard]] bool Run();
};

MapEditorMenu::MapEditorMenu(RandomMap::Editor& editor, const std::string& title)
    : m_editor(editor), m_set(editor.GetTileSet()), m_title(title) {
    m_window = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);

    LoadSettings();

    /* tiles are drawn with the closest colors of the menu palette, like the map previews */
    const auto& palette = m_set.GetPalette();

    WindowManager_ColorPalette = Color_GetColorPalette();

    for (int32_t i = 0; i < PALETTE_SIZE; ++i) {
        m_color_map[i] = Color_MapColor(WindowManager_ColorPalette, palette[i * PALETTE_STRIDE] / 4,
                                        palette[i * PALETTE_STRIDE + 1] / 4, palette[i * PALETTE_STRIDE + 2] / 4, true);
    }

    mouse_hide();

    WindowManager_LoadBigImage(PLANETSE, m_window, m_window->width, false, false, -1, -1, true);

    const int32_t patch_width = MapEditorMenu_StonePatch.lrx - MapEditorMenu_StonePatch.ulx;
    const int32_t patch_height = MapEditorMenu_StonePatch.lry - MapEditorMenu_StonePatch.uly;

    m_stone = std::make_unique<uint8_t[]>(patch_width * patch_height);

    buf_to_buf(BufferAt(MapEditorMenu_StonePatch.ulx, MapEditorMenu_StonePatch.uly), patch_width, patch_height,
               m_window->width, m_stone.get(), patch_width);

    Cover(MapEditorMenu_CoverTop);
    Cover(MapEditorMenu_CoverBottom);

    DrawPanel(MapEditorMenu_View);
    DrawPanel(MapEditorMenu_Status);
    DrawPanel(MapEditorMenu_Minimap);
    DrawPanel(MapEditorMenu_Tools);

    CreateButton(MAP_EDITOR_BUTTON_ZOOM_OUT, MNULAROU, 60, 248, 0, 0, nullptr, PSELW0);
    CreateButton(MAP_EDITOR_BUTTON_ZOOM_IN, MNURAROU, 92, 248, 0, 0, nullptr, PSELW0);
    CreateButton(MAP_EDITOR_BUTTON_UNDO, MNUBTN4U, 132, 438, 0, 0, _(dd3a), PSELW0);
    CreateButton(MAP_EDITOR_BUTTON_REDO, MNUBTN4U, 243, 438, 0, 0, _(dd3b), PSELW0);
    CreateButton(MAP_EDITOR_BUTTON_CANCEL, MNUBTN4U, 354, 438, 0, 0, _(9d35), PCANC0);
    CreateButton(MAP_EDITOR_BUTTON_HELP, MNUBTN5U, 465, 438, 0, 0, _(8a8d), PHELP0);
    CreateButton(MAP_EDITOR_BUTTON_DONE, MNUBTN6U, 514, 438, 0, 0, _(bf2c), PDONE0);
    CreateButton(MAP_EDITOR_BUTTON_STRIP_PREVIOUS, INVALID_ID, MapEditorMenu_Strip.ulx, MapEditorMenu_Strip.uly,
                 MapEditorMenu_ThumbLeft - MapEditorMenu_Strip.ulx - 2,
                 MapEditorMenu_Strip.lry - MapEditorMenu_Strip.uly, nullptr, PSELM0);
    CreateButton(
        MAP_EDITOR_BUTTON_STRIP_NEXT, INVALID_ID,
        MapEditorMenu_ThumbLeft + MapEditorMenu_ThumbCount * MapEditorMenu_ThumbStep - 4, MapEditorMenu_Strip.uly,
        MapEditorMenu_Strip.lrx - (MapEditorMenu_ThumbLeft + MapEditorMenu_ThumbCount * MapEditorMenu_ThumbStep - 4),
        MapEditorMenu_Strip.lry - MapEditorMenu_Strip.uly, nullptr, PSELM0);

    for (int32_t row = 0; row < MAP_EDITOR_ROW_COUNT; ++row) {
        CreateButton(MAP_EDITOR_BUTTON_ROW_0 + row, INVALID_ID, MapEditorMenu_Tools.ulx + 2,
                     MapEditorMenu_ToolsTop + row * MapEditorMenu_ToolsRowHeight - 2,
                     MapEditorMenu_Tools.lrx - MapEditorMenu_Tools.ulx - 4, MapEditorMenu_ToolsRowHeight - 2, nullptr,
                     PSELM0);
    }

    for (int32_t i = 0; i < MapEditorMenu_ThumbCount; ++i) {
        CreateButton(MAP_EDITOR_BUTTON_THUMB_0 + i, INVALID_ID, MapEditorMenu_ThumbLeft + i * MapEditorMenu_ThumbStep,
                     MapEditorMenu_ThumbTop, MapEditorMenu_ThumbSize, MapEditorMenu_ThumbSize, nullptr, PSELM0);
    }

    Text_SetFont(GNW_TEXT_FONT_5);
    menu_draw_menu_title(m_window, &m_screen_title, COLOR_GREEN, true);

    UpdateFilter();
    UpdatePreview();
    CenterOn(m_editor.Width() / 2, m_editor.Height() / 2);
    Redraw();

    mouse_show();
}

MapEditorMenu::~MapEditorMenu() {
    for (auto& button : m_buttons) {
        delete button;
    }
}

void MapEditorMenu::CreateButton(int32_t index, ResourceID image, int32_t ulx, int32_t uly, int32_t width,
                                 int32_t height, const char* caption, ResourceID sfx) {
    Button* button;

    Text_SetFont(GNW_TEXT_FONT_1);

    if (image == INVALID_ID) {
        button = new (std::nothrow) Button(ScaleX(ulx), ScaleY(uly), width, height);

    } else {
        button = new (std::nothrow) Button(image, static_cast<ResourceID>(image + 1), ScaleX(ulx), ScaleY(uly));

        if (caption) {
            button->SetCaption(caption);
        }
    }

    button->SetFlags(0);
    button->SetRValue(1000 + index);
    button->SetPValue(GNW_INPUT_PRESS + index);
    button->SetSfx(sfx);
    button->RegisterButton(m_window->id);
    button->Enable();

    m_buttons[index] = button;
}

void MapEditorMenu::LoadSettings() {
    const auto settings = ResourceManager_GetSettings();
    const int32_t zoom = settings->GetNumericValue("map_editor_zoom", 16);

    m_zoom = 1;

    for (int32_t i = 0; i < static_cast<int32_t>(std::size(MapEditorMenu_Zooms)); ++i) {
        if (MapEditorMenu_Zooms[i] == zoom) {
            m_zoom = i;
        }
    }

    m_brush = std::clamp(settings->GetNumericValue("map_editor_brush", 0), 0, MAP_EDITOR_BRUSH_COUNT - 1);
    m_tool = std::clamp(settings->GetNumericValue("map_editor_tool", 0), 0, MAP_EDITOR_TOOL_COUNT - 1);
    m_size = std::clamp(settings->GetNumericValue("map_editor_size", 1), 1, 6);
    m_coast = settings->GetNumericValue("map_editor_coast", 1) != 0;
    m_filter =
        std::clamp(settings->GetNumericValue("map_editor_stamp_filter", 0), 0, RandomMap::STAMP_CATEGORY_COUNT - 1);
    m_random = settings->GetNumericValue("map_editor_stamp_random", 1) != 0;

    if (m_set.Stamps().empty() && m_brush == MAP_EDITOR_BRUSH_ROCKS) {
        m_brush = MAP_EDITOR_BRUSH_LAND;
    }
}

void MapEditorMenu::SaveSettings() const {
    const auto settings = ResourceManager_GetSettings();

    settings->SetNumericValue("map_editor_zoom", Zoom());
    settings->SetNumericValue("map_editor_brush", m_brush);
    settings->SetNumericValue("map_editor_tool", m_tool);
    settings->SetNumericValue("map_editor_size", m_size);
    settings->SetNumericValue("map_editor_coast", m_coast);
    settings->SetNumericValue("map_editor_stamp_filter", m_filter);
    settings->SetNumericValue("map_editor_stamp_random", m_random);

    (void)settings->Save();
}

void MapEditorMenu::Cover(const Rect& area) {
    const int32_t patch_width = MapEditorMenu_StonePatch.lrx - MapEditorMenu_StonePatch.ulx;
    const int32_t patch_height = MapEditorMenu_StonePatch.lry - MapEditorMenu_StonePatch.uly;

    for (int32_t y = area.uly; y < area.lry; y += patch_height) {
        for (int32_t x = area.ulx; x < area.lrx; x += patch_width) {
            const int32_t width = std::min(patch_width, area.lrx - x);
            const int32_t height = std::min(patch_height, area.lry - y);

            buf_to_buf(m_stone.get(), width, height, patch_width, BufferAt(x, y), m_window->width);
        }
    }
}

void MapEditorMenu::DrawPanel(const Rect& bounds) {
    buf_fill(BufferAt(bounds.ulx, bounds.uly), bounds.lrx - bounds.ulx + 1, bounds.lry - bounds.uly + 1,
             m_window->width, MapEditorMenu_PanelColor);

    draw_box(m_window->buffer, m_window->width, ScaleX(bounds.ulx - 1), ScaleY(bounds.uly - 1), ScaleX(bounds.lrx + 1),
             ScaleY(bounds.lry + 1), MapEditorMenu_FrameColor);
}

bool MapEditorMenu::RowEnabled(int32_t row) const {
    switch (row) {
        case MAP_EDITOR_ROW_TOOL:
        case MAP_EDITOR_ROW_COAST:
            return m_brush != MAP_EDITOR_BRUSH_ROCKS;

        case MAP_EDITOR_ROW_RANDOM:
            return m_brush == MAP_EDITOR_BRUSH_ROCKS;

        case MAP_EDITOR_ROW_SIZE:
            return m_brush == MAP_EDITOR_BRUSH_ROCKS || m_tool == MAP_EDITOR_TOOL_PENCIL;

        default:
            return true;
    }
}

void MapEditorMenu::UpdatePreview() { m_preview = m_editor.Build(); }

void MapEditorMenu::ClampScroll() {
    const Rect view = ViewArea();
    const int32_t columns = (view.lrx - view.ulx + 1) / Zoom();
    const int32_t rows = (view.lry - view.uly + 1) / Zoom();

    m_scroll_x = std::clamp(m_scroll_x, 0, std::max(0, m_editor.Width() - columns));
    m_scroll_y = std::clamp(m_scroll_y, 0, std::max(0, m_editor.Height() - rows));
}

void MapEditorMenu::CenterOn(int32_t x, int32_t y) {
    const Rect view = ViewArea();

    m_scroll_x = x - (view.lrx - view.ulx + 1) / Zoom() / 2;
    m_scroll_y = y - (view.lry - view.uly + 1) / Zoom() / 2;

    ClampScroll();
}

const std::vector<uint8_t>& MapEditorMenu::ScaledTile(int32_t ref) {
    auto it = m_scaled.find(ref);

    if (it != m_scaled.end()) {
        return it->second;
    }

    const int32_t zoom = Zoom();
    const uint8_t* pixels = m_editor.TilePixels(ref);
    std::vector<uint8_t> image(static_cast<size_t>(zoom) * zoom);

    for (int32_t y = 0; y < zoom; ++y) {
        for (int32_t x = 0; x < zoom; ++x) {
            image[y * zoom + x] = m_color_map[pixels[(y * RandomMap::TileSize / zoom) * RandomMap::TileSize +
                                                     x * RandomMap::TileSize / zoom]];
        }
    }

    return m_scaled.emplace(ref, std::move(image)).first->second;
}

const std::vector<uint8_t>& MapEditorMenu::Thumbnail(size_t stamp_index) {
    auto it = m_thumbs.find(stamp_index);

    if (it != m_thumbs.end()) {
        return it->second;
    }

    const auto& stamp = m_set.Stamps()[stamp_index];
    const int32_t size = MapEditorMenu_ThumbSize;
    const int32_t tile = std::min(32, size / std::max(stamp.width, stamp.height));
    const int32_t off_x = (size - stamp.width * tile) / 2;
    const int32_t off_y = (size - stamp.height * tile) / 2;
    std::vector<uint8_t> image(static_cast<size_t>(size) * size, MapEditorMenu_PanelColor);

    for (const auto& cell : stamp.cells) {
        const uint8_t* pixels = m_set.Pixels(m_set.MajorityIndex(cell.tile));

        for (int32_t y = 0; y < tile; ++y) {
            for (int32_t x = 0; x < tile; ++x) {
                image[(off_y + cell.dy * tile + y) * size + off_x + cell.dx * tile + x] =
                    m_color_map[pixels[(y * RandomMap::TileSize / tile) * RandomMap::TileSize +
                                       x * RandomMap::TileSize / tile]];
            }
        }
    }

    return m_thumbs.emplace(stamp_index, std::move(image)).first->second;
}

void MapEditorMenu::FillRect(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry, int32_t color, const Rect& clip) {
    ulx = std::max(ulx, clip.ulx);
    uly = std::max(uly, clip.uly);
    lrx = std::min(lrx, clip.lrx);
    lry = std::min(lry, clip.lry);

    if (ulx <= lrx && uly <= lry) {
        buf_fill(BufferAt(ulx, uly), lrx - ulx + 1, lry - uly + 1, m_window->width, color);
    }
}

void MapEditorMenu::Outline(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry, int32_t color, const Rect& clip) {
    FillRect(ulx, uly, lrx, uly, color, clip);
    FillRect(ulx, lry, lrx, lry, color, clip);
    FillRect(ulx, uly, ulx, lry, color, clip);
    FillRect(lrx, uly, lrx, lry, color, clip);
}

void MapEditorMenu::DrawView() {
    const Rect view = ViewArea();
    const int32_t zoom = Zoom();
    const int32_t columns = (view.lrx - view.ulx + 1 + zoom - 1) / zoom;
    const int32_t rows = (view.lry - view.uly + 1 + zoom - 1) / zoom;

    buf_fill(BufferAt(view.ulx, view.uly), view.lrx - view.ulx + 1, view.lry - view.uly + 1, m_window->width,
             MapEditorMenu_PanelColor);

    for (int32_t row = 0; row < rows; ++row) {
        const int32_t y = m_scroll_y + row;

        if (y >= m_editor.Height()) {
            break;
        }

        const int32_t uly = view.uly + row * zoom;
        const int32_t height = std::min(zoom, view.lry - uly + 1);

        for (int32_t column = 0; column < columns; ++column) {
            const int32_t x = m_scroll_x + column;

            if (x >= m_editor.Width()) {
                break;
            }

            const int32_t ulx = view.ulx + column * zoom;
            const int32_t width = std::min(zoom, view.lrx - ulx + 1);
            const auto& image = ScaledTile(m_editor.TileAt(x, y));
            uint8_t* destination = BufferAt(ulx, uly);

            for (int32_t line = 0; line < height; ++line) {
                memcpy(&destination[line * m_window->width], &image[line * zoom], width);
            }
        }
    }

    const auto cell_ulx = [&](int32_t x) { return view.ulx + (x - m_scroll_x) * zoom; };
    const auto cell_uly = [&](int32_t y) { return view.uly + (y - m_scroll_y) * zoom; };

    /* what the next click paints */
    if (m_painting && m_tool == MAP_EDITOR_TOOL_BOX && m_brush != MAP_EDITOR_BRUSH_ROCKS) {
        const int32_t x0 = std::min(m_box_x, m_last_x);
        const int32_t x1 = std::max(m_box_x, m_last_x);
        const int32_t y0 = std::min(m_box_y, m_last_y);
        const int32_t y1 = std::max(m_box_y, m_last_y);

        Outline(cell_ulx(x0), cell_uly(y0), cell_ulx(x1 + 1) - 1, cell_uly(y1 + 1) - 1, COLOR_YELLOW, view);

    } else if (m_hover_x >= 0) {
        if (m_brush == MAP_EDITOR_BRUSH_ROCKS) {
            if (const auto stamp = CurrentStamp()) {
                const int32_t ox = m_hover_x - (stamp->width - 1) / 2;
                const int32_t oy = m_hover_y - (stamp->height - 1) / 2;
                const int32_t color = m_editor.CanPlaceStamp(*stamp, ox, oy) ? COLOR_YELLOW : COLOR_RED;

                const auto inside = [stamp](int32_t dx, int32_t dy) {
                    return std::any_of(stamp->cells.begin(), stamp->cells.end(),
                                       [dx, dy](const auto& cell) { return cell.dx == dx && cell.dy == dy; });
                };

                /* the exact outline of the group's cells */
                for (const auto& cell : stamp->cells) {
                    const int32_t ulx = cell_ulx(ox + cell.dx);
                    const int32_t uly = cell_uly(oy + cell.dy);
                    const int32_t lrx = ulx + zoom - 1;
                    const int32_t lry = uly + zoom - 1;

                    if (!inside(cell.dx, cell.dy - 1)) {
                        FillRect(ulx, uly, lrx, uly, color, view);
                    }

                    if (!inside(cell.dx, cell.dy + 1)) {
                        FillRect(ulx, lry, lrx, lry, color, view);
                    }

                    if (!inside(cell.dx - 1, cell.dy)) {
                        FillRect(ulx, uly, ulx, lry, color, view);
                    }

                    if (!inside(cell.dx + 1, cell.dy)) {
                        FillRect(lrx, uly, lrx, lry, color, view);
                    }
                }
            }

        } else {
            const int32_t size = m_tool == MAP_EDITOR_TOOL_PENCIL ? m_size : 1;
            const int32_t x0 = m_hover_x - (size - 1) / 2;
            const int32_t y0 = m_hover_y - (size - 1) / 2;

            Outline(cell_ulx(x0), cell_uly(y0), cell_ulx(x0 + size) - 1, cell_uly(y0 + size) - 1, COLOR_YELLOW, view);
        }
    }
}

void MapEditorMenu::DrawMinimap() {
    const Rect& panel = MapEditorMenu_Minimap;
    const int32_t inset = 2;
    const int32_t slot_width = panel.lrx - panel.ulx + 1 - 2 * inset;
    const int32_t slot_height = panel.lry - panel.uly + 1 - 2 * inset;

    buf_fill(BufferAt(panel.ulx, panel.uly), panel.lrx - panel.ulx + 1, panel.lry - panel.uly + 1, m_window->width,
             MapEditorMenu_PanelColor);

    CustomMaps_DrawMinimapData(m_preview.width, m_preview.height, m_preview.minimap.data(), m_preview.palette.data(),
                               BufferAt(panel.ulx + inset, panel.uly + inset), m_window->width, slot_width,
                               slot_height);

    /* the same fit as CustomMaps_DrawMinimapData, to map clicks and show the visible part */
    int32_t draw_width = slot_width;
    int32_t draw_height = slot_height;

    if (m_editor.Width() * slot_height > m_editor.Height() * slot_width) {
        draw_height = std::max(1, m_editor.Height() * slot_width / m_editor.Width());

    } else {
        draw_width = std::max(1, m_editor.Width() * slot_height / m_editor.Height());
    }

    m_minimap_area.ulx = panel.ulx + inset + (slot_width - draw_width) / 2;
    m_minimap_area.uly = panel.uly + inset + (slot_height - draw_height) / 2;
    m_minimap_area.lrx = m_minimap_area.ulx + draw_width - 1;
    m_minimap_area.lry = m_minimap_area.uly + draw_height - 1;

    const Rect view = ViewArea();
    const int32_t columns = (view.lrx - view.ulx + 1) / Zoom();
    const int32_t rows = (view.lry - view.uly + 1) / Zoom();
    const int32_t ulx = m_minimap_area.ulx + m_scroll_x * draw_width / m_editor.Width();
    const int32_t uly = m_minimap_area.uly + m_scroll_y * draw_height / m_editor.Height();
    const int32_t lrx =
        m_minimap_area.ulx + std::min(m_editor.Width(), m_scroll_x + columns) * draw_width / m_editor.Width() - 1;
    const int32_t lry =
        m_minimap_area.uly + std::min(m_editor.Height(), m_scroll_y + rows) * draw_height / m_editor.Height() - 1;

    Outline(ulx, uly, std::max(ulx, lrx), std::max(uly, lry), COLOR_YELLOW, panel);
}

void MapEditorMenu::DrawTools() {
    const Rect& panel = MapEditorMenu_Tools;
    const char* labels[MAP_EDITOR_ROW_COUNT] = {_(dd3c), _(dd3d), _(dd3e), _(dd3f), _(dd40)};

    if (m_brush == MAP_EDITOR_BRUSH_ROCKS) {
        labels[MAP_EDITOR_ROW_SIZE] = _(dd46);
    }

    buf_fill(BufferAt(panel.ulx, panel.uly), panel.lrx - panel.ulx + 1, panel.lry - panel.uly + 1, m_window->width,
             MapEditorMenu_PanelColor);

    Text_SetFont(GNW_TEXT_FONT_2);

    char size_text[20];
    const char* filters[RandomMap::STAMP_CATEGORY_COUNT] = {_(dd47), "1x1", "1x2", "2x2", "1x3", "2x3", "3x3", _(dd48)};

    if (m_brush == MAP_EDITOR_BRUSH_ROCKS) {
        snprintf(size_text, sizeof(size_text), "%s", filters[m_filter]);

    } else {
        snprintf(size_text, sizeof(size_text), "%i", m_size);
    }

    for (int32_t row = 0; row < MAP_EDITOR_ROW_COUNT; ++row) {
        const int32_t uly = MapEditorMenu_ToolsTop + row * MapEditorMenu_ToolsRowHeight;
        const int32_t height = MapEditorMenu_ToolsRowHeight - 6;
        const bool enabled = RowEnabled(row);
        const int32_t color = enabled ? COLOR_GREEN : MapEditorMenu_DisabledColor;
        std::vector<std::string> words;
        int32_t selected = -1;

        switch (row) {
            case MAP_EDITOR_ROW_BRUSH: {
                words = {_(dd08), _(dd17), _(dd0c)};
                selected = m_brush;
            } break;

            case MAP_EDITOR_ROW_TOOL: {
                words = {_(dd41), _(dd42), _(dd43)};
                selected = m_tool;
            } break;

            case MAP_EDITOR_ROW_SIZE: {
                words = {"<", size_text, ">"};
                selected = 1;
            } break;

            case MAP_EDITOR_ROW_COAST: {
                words = {_(dd44), _(dd45)};
                selected = m_coast ? 0 : 1;
            } break;

            case MAP_EDITOR_ROW_RANDOM: {
                words = {_(dd44), _(dd45)};
                selected = m_random ? 0 : 1;
            } break;
        }

        const std::string label = CustomMapMenu_FitText(labels[row], MapEditorMenu_ToolsLabelWidth);

        Text_TextBox(m_window->buffer, m_window->width, label.c_str(), ScaleX(MapEditorMenu_ToolsLabelX), ScaleY(uly),
                     MapEditorMenu_ToolsLabelWidth, height, color, false, true);

        /* words spread over the value column; each word's slot is remembered for clicks */
        int32_t total = 0;

        for (const auto& word : words) {
            total += Text_GetWidth(word.c_str());
        }

        const int32_t gap = std::max(2, (MapEditorMenu_ToolsValueWidth - total) / std::max<int32_t>(1, words.size()));
        int32_t x = MapEditorMenu_ToolsValueX + gap / 2;

        m_words[row].clear();

        for (size_t i = 0; i < words.size(); ++i) {
            const int32_t width = Text_GetWidth(words[i].c_str());
            const bool is_selected = static_cast<int32_t>(i) == selected && row != MAP_EDITOR_ROW_SIZE;

            if (is_selected && enabled) {
                draw_box(m_window->buffer, m_window->width, ScaleX(x - 2), ScaleY(uly - 1), ScaleX(x + width + 1),
                         ScaleY(uly + height), COLOR_GREEN);
            }

            Text_TextBox(m_window->buffer, m_window->width, words[i].c_str(), ScaleX(x), ScaleY(uly), width + 1, height,
                         (is_selected && enabled) ? COLOR_YELLOW : color, false, true);

            m_words[row].push_back({x - gap / 2, x + width + gap / 2});

            x += width + gap;
        }
    }
}

void MapEditorMenu::DrawStrip() {
    if (m_brush != MAP_EDITOR_BRUSH_ROCKS) {
        return;
    }

    const Rect& strip = MapEditorMenu_Strip;

    buf_fill(BufferAt(strip.ulx, strip.uly - 7), strip.lrx - strip.ulx + 1, strip.lry - strip.uly + 8, m_window->width,
             MapEditorMenu_PanelColor);
    FillRect(strip.ulx, strip.uly - 5, strip.lrx, strip.uly - 5, MapEditorMenu_FrameColor, MapEditorMenu_View);

    Text_SetFont(GNW_TEXT_FONT_5);

    const int32_t count = static_cast<int32_t>(m_filtered.size());
    const int32_t color_previous = m_strip_first > 0 ? COLOR_GREEN : MapEditorMenu_DisabledColor;
    const int32_t color_next =
        m_strip_first + MapEditorMenu_ThumbCount < count ? COLOR_GREEN : MapEditorMenu_DisabledColor;
    const int32_t arrow_uly = MapEditorMenu_ThumbTop + MapEditorMenu_ThumbSize / 2 - 6;

    Text_TextBox(m_window->buffer, m_window->width, "<", ScaleX(strip.ulx), ScaleY(arrow_uly),
                 MapEditorMenu_ThumbLeft - strip.ulx, 12, color_previous, true, true);
    Text_TextBox(m_window->buffer, m_window->width, ">",
                 ScaleX(MapEditorMenu_ThumbLeft + MapEditorMenu_ThumbCount * MapEditorMenu_ThumbStep - 4),
                 ScaleY(arrow_uly),
                 strip.lrx - (MapEditorMenu_ThumbLeft + MapEditorMenu_ThumbCount * MapEditorMenu_ThumbStep - 4), 12,
                 color_next, true, true);

    for (int32_t i = 0; i < MapEditorMenu_ThumbCount; ++i) {
        const int32_t position = m_strip_first + i;
        const int32_t ulx = MapEditorMenu_ThumbLeft + i * MapEditorMenu_ThumbStep;

        if (position >= count) {
            m_buttons[MAP_EDITOR_BUTTON_THUMB_0 + i]->Disable(false);
            continue;
        }

        m_buttons[MAP_EDITOR_BUTTON_THUMB_0 + i]->Enable(true, false);

        const auto& image = Thumbnail(m_filtered[position]);

        buf_to_buf(const_cast<uint8_t*>(image.data()), MapEditorMenu_ThumbSize, MapEditorMenu_ThumbSize,
                   MapEditorMenu_ThumbSize, BufferAt(ulx, MapEditorMenu_ThumbTop), m_window->width);

        draw_box(m_window->buffer, m_window->width, ScaleX(ulx - 2), ScaleY(MapEditorMenu_ThumbTop - 2),
                 ScaleX(ulx + MapEditorMenu_ThumbSize + 1),
                 ScaleY(MapEditorMenu_ThumbTop + MapEditorMenu_ThumbSize + 1),
                 position == m_stamp ? COLOR_RED : MapEditorMenu_FrameColor);
    }
}

void MapEditorMenu::DrawStatus() {
    const Rect& panel = MapEditorMenu_Status;

    buf_fill(BufferAt(panel.ulx, panel.uly), panel.lrx - panel.ulx + 1, panel.lry - panel.uly + 1, m_window->width,
             MapEditorMenu_PanelColor);

    std::string text;

    if (m_hover_x >= 0) {
        const char* terrain[] = {_(dd49), _(dd4a), _(dd4b), _(dd4c)};
        char position[80];
        const uint8_t pass = m_editor.TilePass(m_editor.TileAt(m_hover_x, m_hover_y));

        snprintf(position, sizeof(position), _(dd4d), m_hover_x + 1, m_hover_y + 1,
                 terrain[std::min<int32_t>(pass, 3)]);

        text = position;
    }

    if (m_brush == MAP_EDITOR_BRUSH_ROCKS && !m_filtered.empty()) {
        char page[60];

        snprintf(page, sizeof(page), _(dd4e), m_strip_first + 1,
                 std::min<int32_t>(m_strip_first + MapEditorMenu_ThumbCount, m_filtered.size()),
                 static_cast<int32_t>(m_filtered.size()));

        text += (text.empty() ? "" : "  |  ") + std::string(page);
    }

    if (!m_message.empty()) {
        text += (text.empty() ? "" : "  |  ") + m_message;
    }

    Text_SetFont(GNW_TEXT_FONT_5);

    const std::string line = CustomMapMenu_FitText(text, panel.lrx - panel.ulx - 8);

    Text_TextBox(m_window->buffer, m_window->width, line.c_str(), ScaleX(panel.ulx + 4), ScaleY(panel.uly),
                 panel.lrx - panel.ulx - 8, panel.lry - panel.uly + 1, COLOR_GREEN, false, true);
}

void MapEditorMenu::DrawName() {
    Text_SetFont(GNW_TEXT_FONT_5);

    m_name.title = CustomMapMenu_FitText(m_title, m_name.bounds.lrx - m_name.bounds.ulx - 4);
    menu_draw_menu_title(m_window, &m_name, COLOR_GREEN, true);
}

void MapEditorMenu::UpdateButtons() {
    const bool rocks = m_brush == MAP_EDITOR_BRUSH_ROCKS;

    if (m_editor.CanUndo()) {
        m_buttons[MAP_EDITOR_BUTTON_UNDO]->Enable(true, false);

    } else {
        m_buttons[MAP_EDITOR_BUTTON_UNDO]->Disable(false);
    }

    if (m_editor.CanRedo()) {
        m_buttons[MAP_EDITOR_BUTTON_REDO]->Enable(true, false);

    } else {
        m_buttons[MAP_EDITOR_BUTTON_REDO]->Disable(false);
    }

    for (const int32_t index : {MAP_EDITOR_BUTTON_STRIP_PREVIOUS, MAP_EDITOR_BUTTON_STRIP_NEXT}) {
        if (rocks) {
            m_buttons[index]->Enable(true, false);

        } else {
            m_buttons[index]->Disable(false);
        }
    }

    if (!rocks) {
        for (int32_t i = 0; i < MapEditorMenu_ThumbCount; ++i) {
            m_buttons[MAP_EDITOR_BUTTON_THUMB_0 + i]->Disable(false);
        }
    }
}

void MapEditorMenu::Redraw() {
    UpdateButtons();
    DrawName();
    DrawView();
    DrawStrip();
    DrawMinimap();
    DrawTools();
    DrawStatus();

    win_draw(m_window->id);
}

void MapEditorMenu::SetZoom(int32_t zoom, int32_t anchor_x, int32_t anchor_y) {
    zoom = std::clamp(zoom, 0, static_cast<int32_t>(std::size(MapEditorMenu_Zooms)) - 1);

    if (zoom != m_zoom) {
        m_zoom = zoom;
        m_scaled.clear();
        CenterOn(anchor_x, anchor_y);
        Redraw();
    }
}

void MapEditorMenu::SetBrush(int32_t brush) {
    if (brush == MAP_EDITOR_BRUSH_ROCKS && m_set.Stamps().empty()) {
        return;
    }

    if (brush != m_brush) {
        /* the strip covers the bottom of the view; redraw what it covered or uncovered */
        DrawPanel(MapEditorMenu_View);
        m_brush = brush;
        ClampScroll();
    }

    m_message.clear();
    Redraw();
}

void MapEditorMenu::UpdateFilter() {
    const size_t previous = m_filtered.empty() ? SIZE_MAX : m_filtered[m_stamp];
    const auto& stamps = m_set.Stamps();

    m_filtered.clear();

    for (size_t i = 0; i < stamps.size(); ++i) {
        if (m_filter == RandomMap::STAMP_ALL || RandomMap::GetStampCategory(stamps[i]) == m_filter) {
            m_filtered.push_back(i);
        }
    }

    m_stamp = 0;

    for (size_t i = 0; i < m_filtered.size(); ++i) {
        if (m_filtered[i] == previous) {
            m_stamp = static_cast<int32_t>(i);
        }
    }

    if (m_random && previous == SIZE_MAX) {
        PickRandomStamp();

    } else {
        SelectStamp(m_stamp);
    }
}

void MapEditorMenu::PickRandomStamp() {
    if (m_filtered.empty()) {
        return;
    }

    /* weighted like the generator's rock placement: groups the originals use often come up more often */
    std::vector<double> weights;

    for (const auto index : m_filtered) {
        weights.push_back(std::sqrt(static_cast<double>(m_set.Stamps()[index].count)));
    }

    double total = 0.0;

    for (const auto weight : weights) {
        total += weight;
    }

    double target = SDL_randf() * total;
    int32_t pick = 0;

    for (size_t i = 0; i < weights.size(); ++i) {
        target -= weights[i];

        if (target < 0.0) {
            pick = static_cast<int32_t>(i);
            break;
        }
    }

    SelectStamp(pick);
}

void MapEditorMenu::SelectStamp(int32_t position) {
    const int32_t count = static_cast<int32_t>(m_filtered.size());

    m_stamp = count ? std::clamp(position, 0, count - 1) : 0;
    m_strip_first = (m_stamp / MapEditorMenu_ThumbCount) * MapEditorMenu_ThumbCount;
}

void MapEditorMenu::PageStrip(int32_t pages) {
    const int32_t count = static_cast<int32_t>(m_filtered.size());
    const int32_t first = m_strip_first + pages * MapEditorMenu_ThumbCount;

    if (first >= 0 && first < count) {
        m_strip_first = first;
        Redraw();
    }
}

void MapEditorMenu::StepRow(int32_t row, int32_t step) {
    if (!RowEnabled(row)) {
        return;
    }

    switch (row) {
        case MAP_EDITOR_ROW_BRUSH: {
            int32_t brush = (m_brush + step + MAP_EDITOR_BRUSH_COUNT) % MAP_EDITOR_BRUSH_COUNT;

            if (brush == MAP_EDITOR_BRUSH_ROCKS && m_set.Stamps().empty()) {
                brush = (brush + step + MAP_EDITOR_BRUSH_COUNT) % MAP_EDITOR_BRUSH_COUNT;
            }

            SetBrush(brush);
        }
            return;

        case MAP_EDITOR_ROW_TOOL: {
            m_tool = (m_tool + step + MAP_EDITOR_TOOL_COUNT) % MAP_EDITOR_TOOL_COUNT;
        } break;

        case MAP_EDITOR_ROW_SIZE: {
            if (m_brush == MAP_EDITOR_BRUSH_ROCKS) {
                m_filter = (m_filter + step + RandomMap::STAMP_CATEGORY_COUNT) % RandomMap::STAMP_CATEGORY_COUNT;
                UpdateFilter();

            } else {
                m_size = std::clamp(m_size + step, 1, 6);
            }
        } break;

        case MAP_EDITOR_ROW_COAST: {
            m_coast = !m_coast;
        } break;

        case MAP_EDITOR_ROW_RANDOM: {
            m_random = !m_random;
        } break;
    }

    Redraw();
}

void MapEditorMenu::ClickRow(int32_t row, int32_t mouse_x) {
    if (!RowEnabled(row)) {
        return;
    }

    int32_t word = -1;

    for (size_t i = 0; i < m_words[row].size(); ++i) {
        if (mouse_x >= m_words[row][i].ulx && mouse_x <= m_words[row][i].lrx) {
            word = static_cast<int32_t>(i);
        }
    }

    switch (row) {
        case MAP_EDITOR_ROW_BRUSH: {
            if (word >= 0) {
                SetBrush(word);
            }
        } break;

        case MAP_EDITOR_ROW_TOOL: {
            if (word >= 0) {
                m_tool = word;
                Redraw();
            }
        } break;

        case MAP_EDITOR_ROW_SIZE: {
            StepRow(row, word == 0 ? -1 : 1);
        } break;

        case MAP_EDITOR_ROW_COAST: {
            if (word >= 0) {
                m_coast = word == 0;
                Redraw();
            }
        } break;

        case MAP_EDITOR_ROW_RANDOM: {
            if (word >= 0) {
                m_random = word == 0;
                Redraw();
            }
        } break;
    }
}

void MapEditorMenu::Finish(int32_t painted, int32_t coast) {
    char text[120];

    if (painted > 0) {
        snprintf(text, sizeof(text), _(dd4f), painted, coast);
        m_message = text;

    } else {
        m_message.clear();
    }

    UpdatePreview();
    Redraw();
}

void MapEditorMenu::Undo() {
    if (m_editor.Undo()) {
        m_message.clear();
        UpdatePreview();
        Redraw();
    }
}

void MapEditorMenu::Redo() {
    if (m_editor.Redo()) {
        m_message.clear();
        UpdatePreview();
        Redraw();
    }
}

void MapEditorMenu::MouseInMenu(int32_t& x, int32_t& y) const {
    mouse_get_position(&x, &y);

    x -= m_window->window.ulx + ScaleX(0);
    y -= m_window->window.uly + ScaleY(0);
}

bool MapEditorMenu::MouseCell(int32_t mouse_x, int32_t mouse_y, int32_t& x, int32_t& y) const {
    const Rect view = ViewArea();

    if (mouse_x < view.ulx || mouse_x > view.lrx || mouse_y < view.uly || mouse_y > view.lry) {
        return false;
    }

    x = m_scroll_x + (mouse_x - view.ulx) / Zoom();
    y = m_scroll_y + (mouse_y - view.uly) / Zoom();

    return x < m_editor.Width() && y < m_editor.Height();
}

void MapEditorMenu::PollMouse() {
    int32_t mouse_x;
    int32_t mouse_y;
    int32_t x = -1;
    int32_t y = -1;
    const uint32_t buttons = mouse_get_buttons();
    const bool left = (buttons & (MOUSE_PRESS_LEFT | MOUSE_LONG_PRESS_LEFT)) && !(buttons & MOUSE_RELEASE_LEFT);
    const bool right = (buttons & (MOUSE_PRESS_RIGHT | MOUSE_LONG_PRESS_RIGHT)) && !(buttons & MOUSE_RELEASE_RIGHT);

    MouseInMenu(mouse_x, mouse_y);

    const bool in_view = MouseCell(mouse_x, mouse_y, x, y);
    const bool land = m_brush == MAP_EDITOR_BRUSH_LAND;

    /* a stroke in progress follows the mouse until the button is let go */
    if (m_painting) {
        const Rect view = ViewArea();
        const int32_t cx = std::clamp(m_scroll_x + (mouse_x - view.ulx) / Zoom(), 0, m_editor.Width() - 1);
        const int32_t cy = std::clamp(m_scroll_y + (mouse_y - view.uly) / Zoom(), 0, m_editor.Height() - 1);

        if (left) {
            if (cx != m_last_x || cy != m_last_y) {
                if (m_tool == MAP_EDITOR_TOOL_PENCIL) {
                    /* every cell on the line from the last position, so fast strokes leave no gaps */
                    int32_t px = m_last_x;
                    int32_t py = m_last_y;
                    const int32_t dx = std::abs(cx - px);
                    const int32_t dy = -std::abs(cy - py);
                    const int32_t sx = px < cx ? 1 : -1;
                    const int32_t sy = py < cy ? 1 : -1;
                    int32_t error = dx + dy;

                    while (px != cx || py != cy) {
                        const int32_t e2 = 2 * error;

                        if (e2 >= dy) {
                            error += dy;
                            px += sx;
                        }

                        if (e2 <= dx) {
                            error += dx;
                            py += sy;
                        }

                        m_editor.PaintPencil(px, py, m_size, land);
                    }
                }

                m_last_x = cx;
                m_last_y = cy;
                m_hover_x = cx;
                m_hover_y = cy;

                DrawView();
                DrawStatus();
                win_draw(m_window->id);
            }

            return;
        }

        m_painting = false;

        if (m_tool == MAP_EDITOR_TOOL_BOX) {
            m_editor.PaintBox(m_box_x, m_box_y, m_last_x, m_last_y, land);
        }

        int32_t painted = 0;
        const int32_t coast = m_editor.EndStroke(m_coast, &painted);

        Finish(painted, coast);

        return;
    }

    if (m_wait_release) {
        m_wait_release = left;

        return;
    }

    /* right drag pans the view */
    if (m_panning) {
        if (right) {
            const int32_t scroll_x = m_pan_scroll_x - (mouse_x - m_pan_mouse_x) / Zoom();
            const int32_t scroll_y = m_pan_scroll_y - (mouse_y - m_pan_mouse_y) / Zoom();

            if (scroll_x != m_scroll_x || scroll_y != m_scroll_y) {
                m_scroll_x = scroll_x;
                m_scroll_y = scroll_y;
                ClampScroll();
                Redraw();
            }

        } else {
            m_panning = false;
        }

        return;
    }

    if (right && in_view) {
        m_panning = true;
        m_pan_mouse_x = mouse_x;
        m_pan_mouse_y = mouse_y;
        m_pan_scroll_x = m_scroll_x;
        m_pan_scroll_y = m_scroll_y;

        return;
    }

    /* the minimap moves the view */
    const Rect& minimap = m_minimap_area;

    if (left && (m_minimap_drag || (mouse_x >= minimap.ulx && mouse_x <= minimap.lrx && mouse_y >= minimap.uly &&
                                    mouse_y <= minimap.lry))) {
        const int32_t width = minimap.lrx - minimap.ulx + 1;
        const int32_t height = minimap.lry - minimap.uly + 1;
        const int32_t mx = std::clamp(mouse_x - minimap.ulx, 0, width - 1);
        const int32_t my = std::clamp(mouse_y - minimap.uly, 0, height - 1);
        const int32_t old_x = m_scroll_x;
        const int32_t old_y = m_scroll_y;

        m_minimap_drag = true;
        CenterOn(mx * m_editor.Width() / width, my * m_editor.Height() / height);

        if (old_x != m_scroll_x || old_y != m_scroll_y) {
            Redraw();
        }

        return;
    }

    m_minimap_drag = false;

    if (in_view && left) {
        m_message.clear();

        if (m_brush == MAP_EDITOR_BRUSH_ROCKS) {
            const auto stamp = CurrentStamp();

            m_wait_release = true;

            if (stamp) {
                const int32_t ox = x - (stamp->width - 1) / 2;
                const int32_t oy = y - (stamp->height - 1) / 2;

                m_editor.BeginStroke();

                if (m_editor.PlaceStamp(*stamp, ox, oy)) {
                    m_editor.EndStroke(false);

                    if (m_random) {
                        PickRandomStamp();
                    }

                    UpdatePreview();
                    Redraw();

                } else {
                    m_editor.EndStroke(false);
                    m_message = _(dd50);
                    DrawStatus();
                    win_draw(m_window->id);
                }
            }

            return;
        }

        m_editor.BeginStroke();

        switch (m_tool) {
            case MAP_EDITOR_TOOL_PENCIL: {
                m_editor.PaintPencil(x, y, m_size, land);
                m_painting = true;
            } break;

            case MAP_EDITOR_TOOL_BOX: {
                m_box_x = x;
                m_box_y = y;
                m_painting = true;
            } break;

            case MAP_EDITOR_TOOL_FILL: {
                m_editor.PaintFill(x, y, land);

                int32_t painted = 0;
                const int32_t coast = m_editor.EndStroke(m_coast, &painted);

                m_wait_release = true;
                Finish(painted, coast);
            }
                return;
        }

        m_last_x = x;
        m_last_y = y;
        m_hover_x = x;
        m_hover_y = y;
        DrawView();
        win_draw(m_window->id);

        return;
    }

    /* the brush outline follows the mouse */
    if (!in_view) {
        x = -1;
        y = -1;
    }

    if (x != m_hover_x || y != m_hover_y) {
        m_hover_x = x;
        m_hover_y = y;

        DrawView();
        DrawStatus();
        win_draw(m_window->id);
    }
}

bool MapEditorMenu::ConfirmCancel() { return !m_editor.IsChanged() || OKCancelMenu_Menu(_(dd51)); }

bool MapEditorMenu::Run() {
    bool event_release = false;

    mouse_reset_wheel_events();

    while (!m_done && !m_cancel) {
        const int32_t key = get_input();

        {
            int32_t wheel_x;
            int32_t wheel_y;

            mouse_get_wheel_delta(&wheel_x, &wheel_y);

            if (wheel_y != 0 || wheel_x != 0) {
                int32_t mouse_x;
                int32_t mouse_y;

                MouseInMenu(mouse_x, mouse_y);

                int32_t notches = wheel_y / std::max(1, mouse_get_wheel_sensitivity());

                if (notches == 0 && wheel_y != 0) {
                    notches = wheel_y > 0 ? 1 : -1;
                }

                if (m_brush == MAP_EDITOR_BRUSH_ROCKS && mouse_y >= MapEditorMenu_Strip.uly &&
                    mouse_x >= MapEditorMenu_Strip.ulx) {
                    PageStrip(-notches);

                } else {
                    const int32_t step = std::max(1, 64 / Zoom());

                    m_scroll_y -= notches * step;
                    m_scroll_x += (wheel_x > 0 ? 1 : wheel_x < 0 ? -1 : 0) * step;
                    ClampScroll();
                    Redraw();
                }
            }
        }

        PollMouse();

        if (key <= 0) {
            continue;
        }

        if (key >= GNW_INPUT_PRESS && key < GNW_INPUT_PRESS + MAP_EDITOR_BUTTON_COUNT) {
            if (!event_release) {
                m_buttons[key - GNW_INPUT_PRESS]->PlaySound();
            }

            event_release = true;
            continue;
        }

        event_release = false;

        if (m_painting) {
            continue;
        }

        const int32_t page = std::max(1, 128 / Zoom());

        switch (key) {
            case GNW_KB_KEY_UP: {
                m_scroll_y -= page;
                ClampScroll();
                Redraw();
            } break;

            case GNW_KB_KEY_DOWN: {
                m_scroll_y += page;
                ClampScroll();
                Redraw();
            } break;

            case GNW_KB_KEY_LEFT: {
                m_scroll_x -= page;
                ClampScroll();
                Redraw();
            } break;

            case GNW_KB_KEY_RIGHT: {
                m_scroll_x += page;
                ClampScroll();
                Redraw();
            } break;

            case 'l':
            case 'L': {
                SetBrush(MAP_EDITOR_BRUSH_LAND);
            } break;

            case 'w':
            case 'W': {
                SetBrush(MAP_EDITOR_BRUSH_WATER);
            } break;

            case 'k':
            case 'K': {
                SetBrush(MAP_EDITOR_BRUSH_ROCKS);
            } break;

            case 'p':
            case 'P': {
                if (RowEnabled(MAP_EDITOR_ROW_TOOL)) {
                    m_tool = MAP_EDITOR_TOOL_PENCIL;
                    Redraw();
                }
            } break;

            case 'b':
            case 'B': {
                if (RowEnabled(MAP_EDITOR_ROW_TOOL)) {
                    m_tool = MAP_EDITOR_TOOL_BOX;
                    Redraw();
                }
            } break;

            case 'f':
            case 'F': {
                if (RowEnabled(MAP_EDITOR_ROW_TOOL)) {
                    m_tool = MAP_EDITOR_TOOL_FILL;
                    Redraw();
                }
            } break;

            case 'c':
            case 'C': {
                StepRow(MAP_EDITOR_ROW_COAST, 1);
            } break;

            case 'r':
            case 'R': {
                if (m_brush == MAP_EDITOR_BRUSH_ROCKS) {
                    PickRandomStamp();
                    Redraw();
                }
            } break;

            case GNW_KB_KEY_LEFTBRACKET: {
                StepRow(MAP_EDITOR_ROW_SIZE, -1);
            } break;

            case GNW_KB_KEY_RIGHTBRACKET: {
                StepRow(MAP_EDITOR_ROW_SIZE, 1);
            } break;

            case GNW_KB_KEY_COMMA: {
                PageStrip(-1);
            } break;

            case GNW_KB_KEY_PERIOD: {
                PageStrip(1);
            } break;

            case GNW_KB_KEY_MINUS:
            case 1000 + MAP_EDITOR_BUTTON_ZOOM_OUT: {
                const Rect view = ViewArea();

                SetZoom(m_zoom - 1, m_scroll_x + (view.lrx - view.ulx) / Zoom() / 2,
                        m_scroll_y + (view.lry - view.uly) / Zoom() / 2);
            } break;

            case GNW_KB_KEY_EQUALS:
            case GNW_KB_KEY_SHIFT_EQUALS:
            case 1000 + MAP_EDITOR_BUTTON_ZOOM_IN: {
                const Rect view = ViewArea();

                SetZoom(m_zoom + 1, m_scroll_x + (view.lrx - view.ulx) / Zoom() / 2,
                        m_scroll_y + (view.lry - view.uly) / Zoom() / 2);
            } break;

            case GNW_KB_KEY_CTRL_Z:
            case 1000 + MAP_EDITOR_BUTTON_UNDO: {
                Undo();
            } break;

            case GNW_KB_KEY_CTRL_Y:
            case 1000 + MAP_EDITOR_BUTTON_REDO: {
                Redo();
            } break;

            case 1000 + MAP_EDITOR_BUTTON_STRIP_PREVIOUS: {
                PageStrip(-1);
            } break;

            case 1000 + MAP_EDITOR_BUTTON_STRIP_NEXT: {
                PageStrip(1);
            } break;

            case GNW_KB_KEY_ESCAPE:
            case 1000 + MAP_EDITOR_BUTTON_CANCEL: {
                if (ConfirmCancel()) {
                    m_cancel = true;

                } else {
                    Redraw();
                }
            } break;

            case GNW_KB_KEY_SHIFT_DIVIDE:
            case 1000 + MAP_EDITOR_BUTTON_HELP: {
                HelpMenu_Menu("MAP_EDITOR_SETUP", WINDOW_MAIN_WINDOW);
            } break;

            case GNW_KB_KEY_RETURN:
            case 1000 + MAP_EDITOR_BUTTON_DONE: {
                m_done = true;
            } break;

            default: {
                if (key >= 1000 + MAP_EDITOR_BUTTON_ROW_0 && key < 1000 + MAP_EDITOR_BUTTON_THUMB_0) {
                    int32_t mouse_x;
                    int32_t mouse_y;

                    MouseInMenu(mouse_x, mouse_y);
                    ClickRow(key - (1000 + MAP_EDITOR_BUTTON_ROW_0), mouse_x);

                } else if (key >= 1000 + MAP_EDITOR_BUTTON_THUMB_0 && key < 1000 + MAP_EDITOR_BUTTON_COUNT) {
                    const int32_t position = m_strip_first + key - (1000 + MAP_EDITOR_BUTTON_THUMB_0);

                    if (position < static_cast<int32_t>(m_filtered.size())) {
                        m_stamp = position;
                        Redraw();
                    }
                }
            } break;
        }
    }

    SaveSettings();

    return m_done;
}

bool MapEditorMenu_Menu(RandomMap::Editor& editor, const std::string& title) {
    MapEditorMenu menu(editor, title);

    return menu.Run();
}
