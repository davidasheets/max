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


#include "bugreportmenu.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <format>
#include <memory>
#include <new>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "bugreportfolder.hpp"
#include "button.hpp"
#include "color.h"
#include "custommapmenu.hpp"
#include "grbuf.h"
#include "helpmenu.hpp"
#include "menu.hpp"
#include "mouse.h"
#include "mousewheel.hpp"
#include "resource_manager.hpp"
#include "sound_manager.hpp"
#include "text.h"
#include "text.hpp"
#include "window_manager.hpp"

/* The screen reuses the background of the custom map list: the planet selection picture, covered with its stone
 * texture between the title and the button row. All coordinates are in the 640 x 480 menu space.
 */
static constexpr Rect BugReportMenu_CoverArea{6, 34, 634, 430};
static constexpr Rect BugReportMenu_StonePatch{4, 420, 124, 476};
static constexpr Rect BugReportMenu_ListPanel{14, 42, 212, 412};
static constexpr Rect BugReportMenu_ViewPanel{222, 42, 627, 348};
static constexpr Rect BugReportMenu_SummaryPanel{222, 378, 627, 412};
static constexpr int32_t BugReportMenu_TabsUly{356};
static constexpr int32_t BugReportMenu_TabHeight{16};
static constexpr int32_t BugReportMenu_ListRowHeight{16};
static constexpr int32_t BugReportMenu_ListRows{21};
static constexpr int32_t BugReportMenu_MarkBoxWidth{14};
static constexpr int32_t BugReportMenu_PanelColor{COLOR_BLACK};
static constexpr int32_t BugReportMenu_FrameColor{0x5E};
/* the part of a long log that is read */
static constexpr size_t BugReportMenu_LogBytes{96 * 1024};

enum BugReportView : int32_t {
    BUG_REPORT_VIEW_SCREEN,
    BUG_REPORT_VIEW_MARKS,
    BUG_REPORT_VIEW_INFO,
    BUG_REPORT_VIEW_LOG,
    BUG_REPORT_VIEW_SETTINGS,
    BUG_REPORT_VIEW_COUNT
};

enum : int32_t {
    BUG_REPORT_MENU_BUTTON_UP,
    BUG_REPORT_MENU_BUTTON_DOWN,
    BUG_REPORT_MENU_BUTTON_DELETE,
    BUG_REPORT_MENU_BUTTON_MARK,
    BUG_REPORT_MENU_BUTTON_CANCEL,
    BUG_REPORT_MENU_BUTTON_HELP,
    BUG_REPORT_MENU_BUTTON_LOAD,
    BUG_REPORT_MENU_BUTTON_FOLDER,
    BUG_REPORT_MENU_BUTTON_VIEW_UPPER,
    BUG_REPORT_MENU_BUTTON_VIEW_LOWER,
    BUG_REPORT_MENU_BUTTON_TAB_0,
    BUG_REPORT_MENU_BUTTON_ROW_0 = BUG_REPORT_MENU_BUTTON_TAB_0 + BUG_REPORT_VIEW_COUNT,
    BUG_REPORT_MENU_BUTTON_COUNT = BUG_REPORT_MENU_BUTTON_ROW_0 + BugReportMenu_ListRows
};

/* the tabs and the Folder button share the row under the view, the Folder button last */
static constexpr int32_t BugReportMenu_TabCount{BUG_REPORT_VIEW_COUNT + 1};

class BugReportMenu {
    WindowInfo* m_window{nullptr};
    Button* m_buttons[BUG_REPORT_MENU_BUTTON_COUNT]{};
    MenuTitleItem m_title{{230, 6, 410, 26}, _(e278)};
    std::filesystem::path m_base;
    std::vector<BugReportSummary> m_reports;
    std::set<std::string> m_marked;
    int32_t m_selected{-1};
    int32_t m_first_row{0};
    int32_t m_view{BUG_REPORT_VIEW_SCREEN};
    /* the text of a text view, broken into lines, and the first line shown */
    std::vector<std::string> m_lines;
    int32_t m_first_line{0};
    /* the picture shown, already scaled and in the colors of the menu */
    std::vector<uint8_t> m_picture;
    int32_t m_picture_width{0};
    int32_t m_picture_height{0};
    std::filesystem::path m_picture_path;
    bool m_done{false};
    bool m_cancel{false};

    [[nodiscard]] int32_t GetCount() const { return static_cast<int32_t>(m_reports.size()); }
    [[nodiscard]] const BugReportSummary* GetSelected() const {
        return m_selected >= 0 && m_selected < GetCount() ? &m_reports[m_selected] : nullptr;
    }
    [[nodiscard]] int32_t ScaleX(int32_t x) const { return WindowManager_ScaleUlx(m_window, x); }
    [[nodiscard]] int32_t ScaleY(int32_t y) const { return WindowManager_ScaleUly(m_window, y); }
    [[nodiscard]] uint8_t* BufferAt(int32_t x, int32_t y) const {
        return &m_window->buffer[WindowManager_ScaleOffset(m_window, x, y)];
    }
    [[nodiscard]] Rect GetTabBounds(int32_t tab) const;
    [[nodiscard]] int32_t GetTextRows() const;

    void CreateButton(int32_t index, ResourceID image, int32_t ulx, int32_t uly, const char* caption, ResourceID sfx);
    void CreateArea(int32_t index, const Rect& bounds, ResourceID sfx);
    void CoverBackground();
    void FillPanel(const Rect& bounds, bool frame);
    void DrawList();
    void DrawTabs();
    void DrawView();
    void DrawPicture(const std::filesystem::path& path);
    void DrawText();
    void DrawSummary();
    void Redraw();
    void LoadView();
    void LoadPicture(const std::filesystem::path& path);
    void Refresh(const std::string& keep_name);
    void Select(int32_t index);
    void ScrollList(int32_t rows);
    void ScrollText(int32_t lines);
    void ToggleMark(int32_t index);
    void SetView(int32_t view);
    void Delete();
    void OpenFolder();
    void Load();
    void ShowMessage(const std::string& text);

public:
    BugReportMenu();
    ~BugReportMenu();

    [[nodiscard]] bool Run(SaveFileInfo& save_file_info);

private:
    SaveFileInfo m_save_file_info;
};

BugReportMenu::BugReportMenu() {
    m_window = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    m_base = (ResourceManager_FilePathGamePref / "bugreports").lexically_normal();
    m_reports = BugReportFolder_List(m_base);
    m_selected = m_reports.empty() ? -1 : 0;

    mouse_hide();

    WindowManager_LoadBigImage(PLANETSE, m_window, m_window->width, false, false, -1, -1, true);

    CoverBackground();

    CreateButton(BUG_REPORT_MENU_BUTTON_UP, MNUUAROU, 33, 438, nullptr, PSELW0);
    CreateButton(BUG_REPORT_MENU_BUTTON_DOWN, MNUDAROU, 63, 438, nullptr, PSELW0);
    CreateButton(BUG_REPORT_MENU_BUTTON_DELETE, MNUBTN2U, 132, 438, _(e27a), PSELW0);
    CreateButton(BUG_REPORT_MENU_BUTTON_MARK, MNUBTN3U, 243, 438, _(e27b), PSELW0);
    CreateButton(BUG_REPORT_MENU_BUTTON_CANCEL, MNUBTN4U, 354, 438, _(9d35), PCANC0);
    CreateButton(BUG_REPORT_MENU_BUTTON_HELP, MNUBTN5U, 465, 438, _(8a8d), PHELP0);
    CreateButton(BUG_REPORT_MENU_BUTTON_LOAD, MNUBTN6U, 514, 438, _(f846), PDONE0);

    for (int32_t tab = 0; tab < BugReportMenu_TabCount; ++tab) {
        CreateArea(tab < BUG_REPORT_VIEW_COUNT ? BUG_REPORT_MENU_BUTTON_TAB_0 + tab : BUG_REPORT_MENU_BUTTON_FOLDER,
                   GetTabBounds(tab), KCARG0);
    }

    {
        const Rect& view = BugReportMenu_ViewPanel;
        const int32_t middle = (view.uly + view.lry) / 2;

        CreateArea(BUG_REPORT_MENU_BUTTON_VIEW_UPPER, {view.ulx, view.uly, view.lrx, middle}, INVALID_ID);
        CreateArea(BUG_REPORT_MENU_BUTTON_VIEW_LOWER, {view.ulx, middle + 1, view.lrx, view.lry}, INVALID_ID);
    }

    for (int32_t row = 0; row < BugReportMenu_ListRows; ++row) {
        const int32_t uly = BugReportMenu_ListPanel.uly + 4 + row * BugReportMenu_ListRowHeight;

        CreateArea(BUG_REPORT_MENU_BUTTON_ROW_0 + row,
                   {BugReportMenu_ListPanel.ulx + 2, uly, BugReportMenu_ListPanel.lrx - 2,
                    uly + BugReportMenu_ListRowHeight - 1},
                   PSELM0);
    }

    Text_SetFont(GNW_TEXT_FONT_5);
    menu_draw_menu_title(m_window, &m_title, COLOR_GREEN, true);

    LoadView();
    Redraw();

    mouse_show();
}

BugReportMenu::~BugReportMenu() {
    for (auto& button : m_buttons) {
        delete button;
    }
}

void BugReportMenu::CreateButton(int32_t index, ResourceID image, int32_t ulx, int32_t uly, const char* caption,
                                 ResourceID sfx) {
    Text_SetFont(GNW_TEXT_FONT_1);

    Button* button = new (std::nothrow) Button(image, static_cast<ResourceID>(image + 1), ScaleX(ulx), ScaleY(uly));

    if (caption) {
        button->SetCaption(caption);
    }

    button->SetFlags(0);
    button->SetRValue(1000 + index);
    button->SetPValue(GNW_INPUT_PRESS + index);
    button->SetSfx(sfx);
    button->RegisterButton(m_window->id);
    button->Enable();

    m_buttons[index] = button;
}

/* an invisible button over a part of the screen that the menu draws itself */
void BugReportMenu::CreateArea(int32_t index, const Rect& bounds, ResourceID sfx) {
    Button* button = new (std::nothrow)
        Button(ScaleX(bounds.ulx), ScaleY(bounds.uly), bounds.lrx - bounds.ulx + 1, bounds.lry - bounds.uly + 1);

    button->SetFlags(0);
    button->SetRValue(1000 + index);
    button->SetPValue(GNW_INPUT_PRESS + index);

    if (sfx != INVALID_ID) {
        button->SetSfx(sfx);
    }

    button->RegisterButton(m_window->id);
    button->Enable();

    m_buttons[index] = button;
}

Rect BugReportMenu::GetTabBounds(int32_t tab) const {
    const Rect& view = BugReportMenu_ViewPanel;
    const int32_t gap = 4;
    const int32_t width = (view.lrx - view.ulx + 1 - gap * (BugReportMenu_TabCount - 1)) / BugReportMenu_TabCount;
    const int32_t ulx = view.ulx + tab * (width + gap);

    return {ulx, BugReportMenu_TabsUly, ulx + width - 1, BugReportMenu_TabsUly + BugReportMenu_TabHeight - 1};
}

int32_t BugReportMenu::GetTextRows() const {
    Text_SetFont(GNW_TEXT_FONT_5);

    /* one row less for the line count in the corner */
    return std::max(1, (BugReportMenu_ViewPanel.lry - BugReportMenu_ViewPanel.uly - 8) / (Text_GetHeight() + 2) - 1);
}

void BugReportMenu::CoverBackground() {
    const int32_t patch_width = BugReportMenu_StonePatch.lrx - BugReportMenu_StonePatch.ulx;
    const int32_t patch_height = BugReportMenu_StonePatch.lry - BugReportMenu_StonePatch.uly;
    auto stone = std::make_unique<uint8_t[]>(patch_width * patch_height);

    buf_to_buf(BufferAt(BugReportMenu_StonePatch.ulx, BugReportMenu_StonePatch.uly), patch_width, patch_height,
               m_window->width, stone.get(), patch_width);

    for (int32_t y = BugReportMenu_CoverArea.uly; y < BugReportMenu_CoverArea.lry; y += patch_height) {
        for (int32_t x = BugReportMenu_CoverArea.ulx; x < BugReportMenu_CoverArea.lrx; x += patch_width) {
            const int32_t width = std::min(patch_width, BugReportMenu_CoverArea.lrx - x);
            const int32_t height = std::min(patch_height, BugReportMenu_CoverArea.lry - y);

            buf_to_buf(stone.get(), width, height, patch_width, BufferAt(x, y), m_window->width);
        }
    }

    FillPanel(BugReportMenu_ListPanel, true);
    FillPanel(BugReportMenu_ViewPanel, true);
    FillPanel(BugReportMenu_SummaryPanel, true);
}

void BugReportMenu::FillPanel(const Rect& bounds, bool frame) {
    buf_fill(BufferAt(bounds.ulx, bounds.uly), bounds.lrx - bounds.ulx + 1, bounds.lry - bounds.uly + 1,
             m_window->width, BugReportMenu_PanelColor);

    if (frame) {
        draw_box(m_window->buffer, m_window->width, ScaleX(bounds.ulx - 1), ScaleY(bounds.uly - 1),
                 ScaleX(bounds.lrx + 1), ScaleY(bounds.lry + 1), BugReportMenu_FrameColor);
    }
}

void BugReportMenu::DrawList() {
    const Rect& panel = BugReportMenu_ListPanel;

    FillPanel(panel, false);

    Text_SetFont(GNW_TEXT_FONT_5);

    const int32_t text_ulx = panel.ulx + 4 + BugReportMenu_MarkBoxWidth;
    const int32_t text_width = panel.lrx - text_ulx - 4;

    if (m_reports.empty()) {
        Text_TextBox(m_window->buffer, m_window->width, _(e282), ScaleX(panel.ulx + 6), ScaleY(panel.uly + 6),
                     panel.lrx - panel.ulx - 12, 120, COLOR_GREEN, false, false);
    }

    for (int32_t row = 0; row < BugReportMenu_ListRows; ++row) {
        const int32_t index = m_first_row + row;
        const int32_t row_uly = panel.uly + 4 + row * BugReportMenu_ListRowHeight;
        Button* button = m_buttons[BUG_REPORT_MENU_BUTTON_ROW_0 + row];

        if (index >= GetCount()) {
            button->Disable(false);

            continue;
        }

        button->Enable(true, false);

        const BugReportSummary& report = m_reports[index];
        const bool selected = index == m_selected;
        const bool marked = m_marked.contains(report.name);
        const int32_t color = selected ? COLOR_YELLOW : COLOR_GREEN;

        if (selected) {
            draw_box(m_window->buffer, m_window->width, ScaleX(panel.ulx + 2), ScaleY(row_uly), ScaleX(panel.lrx - 2),
                     ScaleY(row_uly + BugReportMenu_ListRowHeight - 1), COLOR_RED);
        }

        /* the mark box, crossed when the report is marked */
        {
            const int32_t box_ulx = panel.ulx + 5;
            const int32_t box_uly = row_uly + 3;
            const int32_t box_size = BugReportMenu_ListRowHeight - 7;

            draw_box(m_window->buffer, m_window->width, ScaleX(box_ulx), ScaleY(box_uly), ScaleX(box_ulx + box_size),
                     ScaleY(box_uly + box_size), color);

            if (marked) {
                draw_line(m_window->buffer, m_window->width, ScaleX(box_ulx + 2), ScaleY(box_uly + 2),
                          ScaleX(box_ulx + box_size - 2), ScaleY(box_uly + box_size - 2), COLOR_RED);
                draw_line(m_window->buffer, m_window->width, ScaleX(box_ulx + box_size - 2), ScaleY(box_uly + 2),
                          ScaleX(box_ulx + 2), ScaleY(box_uly + box_size - 2), COLOR_RED);
            }
        }

        /* "059 T139 12-14 21:05", a crash report shows "crash" for the turn */
        std::string text = report.name;

        if (report.is_crash) {
            text += " crash";

        } else if (report.turn >= 0) {
            text += std::format(" T{}", report.turn);
        }

        if (report.date.size() >= 16) {
            text += " " + report.date.substr(5, 11);
        }

        Text_TextBox(m_window->buffer, m_window->width, CustomMapMenu_FitText(text, text_width).c_str(),
                     ScaleX(text_ulx), ScaleY(row_uly), text_width, BugReportMenu_ListRowHeight, color, false, true);
    }

    /* scroll position, e.g. "16-30 of 42", and the count of marked reports */
    if (GetCount() > BugReportMenu_ListRows || !m_marked.empty()) {
        char text[80];

        snprintf(text, sizeof(text), _(c0a7), m_first_row + 1,
                 std::min(m_first_row + BugReportMenu_ListRows, GetCount()), GetCount());

        std::string line = text;

        if (!m_marked.empty()) {
            snprintf(text, sizeof(text), _(e288), static_cast<int32_t>(m_marked.size()));
            line += ", ";
            line += text;
        }

        Text_TextBox(m_window->buffer, m_window->width, line.c_str(), ScaleX(panel.ulx + 6), ScaleY(panel.lry - 12),
                     panel.lrx - panel.ulx - 12, 10, COLOR_GREEN, true, true);
    }
}

void BugReportMenu::DrawTabs() {
    const char* captions[BugReportMenu_TabCount] = {_(e27c), _(e27d), _(e27e), _(e27f), _(e280), _(e281)};
    const BugReportSummary* report = GetSelected();

    Text_SetFont(GNW_TEXT_FONT_5);

    for (int32_t tab = 0; tab < BugReportMenu_TabCount; ++tab) {
        const Rect bounds = GetTabBounds(tab);
        const bool is_current = tab == m_view;
        bool is_available = report != nullptr;

        if (report && tab == BUG_REPORT_VIEW_SCREEN) {
            is_available = report->has_screen;

        } else if (report && tab == BUG_REPORT_VIEW_MARKS) {
            is_available = report->has_marks;
        }

        buf_fill(BufferAt(bounds.ulx, bounds.uly), bounds.lrx - bounds.ulx + 1, bounds.lry - bounds.uly + 1,
                 m_window->width, is_current ? BugReportMenu_FrameColor : BugReportMenu_PanelColor);
        draw_box(m_window->buffer, m_window->width, ScaleX(bounds.ulx), ScaleY(bounds.uly), ScaleX(bounds.lrx),
                 ScaleY(bounds.lry), is_current ? COLOR_YELLOW : BugReportMenu_FrameColor);

        Text_TextBox(m_window->buffer, m_window->width, captions[tab], ScaleX(bounds.ulx), ScaleY(bounds.uly),
                     bounds.lrx - bounds.ulx + 1, bounds.lry - bounds.uly + 1,
                     is_current ? COLOR_YELLOW : (is_available ? COLOR_GREEN : BugReportMenu_FrameColor), true, true);
    }
}

/* the nearest color of the menu palette to every color of the picture, the picture scaled to fit into the view */
void BugReportMenu::LoadPicture(const std::filesystem::path& path) {
    if (path == m_picture_path) {
        return;
    }

    m_picture_path = path;
    m_picture.clear();
    m_picture_width = 0;
    m_picture_height = 0;

    SDL_Surface* loaded = SDL_LoadBMP(path.string().c_str());

    if (!loaded) {
        SDL_Log("Bug report viewer: %s: %s", path.string().c_str(), SDL_GetError());

        return;
    }

    SDL_Surface* surface = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGB24);

    SDL_DestroySurface(loaded);

    if (!surface || surface->w <= 0 || surface->h <= 0) {
        SDL_DestroySurface(surface);

        return;
    }

    const Rect& view = BugReportMenu_ViewPanel;
    const int32_t slot_width = view.lrx - view.ulx + 1 - 6;
    const int32_t slot_height = view.lry - view.uly + 1 - 6;
    const double scale = std::min(1.0, std::min(static_cast<double>(slot_width) / surface->w,
                                                static_cast<double>(slot_height) / surface->h));

    m_picture_width = std::max(1, static_cast<int32_t>(surface->w * scale));
    m_picture_height = std::max(1, static_cast<int32_t>(surface->h * scale));
    m_picture.resize(static_cast<size_t>(m_picture_width) * m_picture_height);

    const uint8_t* palette = Color_GetSystemPalette();
    std::unordered_map<uint32_t, uint8_t> nearest;

    const auto map_color = [&](uint32_t r, uint32_t g, uint32_t b) -> uint8_t {
        const uint32_t key = (r << 16) | (g << 8) | b;
        const auto found = nearest.find(key);

        if (found != nearest.end()) {
            return found->second;
        }

        int32_t best = 0;
        int32_t best_distance = INT32_MAX;

        for (int32_t i = 0; i < PALETTE_SIZE; ++i) {
            const int32_t dr = static_cast<int32_t>(r) - palette[i * PALETTE_STRIDE + 0] * 4;
            const int32_t dg = static_cast<int32_t>(g) - palette[i * PALETTE_STRIDE + 1] * 4;
            const int32_t db = static_cast<int32_t>(b) - palette[i * PALETTE_STRIDE + 2] * 4;
            const int32_t distance = dr * dr * 3 + dg * dg * 4 + db * db * 2;

            if (distance < best_distance) {
                best_distance = distance;
                best = i;
            }
        }

        nearest[key] = static_cast<uint8_t>(best);

        return static_cast<uint8_t>(best);
    };

    const auto* pixels = static_cast<const uint8_t*>(surface->pixels);

    /* every picture square is the average of the screen pixels it covers */
    for (int32_t y = 0; y < m_picture_height; ++y) {
        const int32_t source_y0 = y * surface->h / m_picture_height;
        const int32_t source_y1 = std::max(source_y0 + 1, (y + 1) * surface->h / m_picture_height);

        for (int32_t x = 0; x < m_picture_width; ++x) {
            const int32_t source_x0 = x * surface->w / m_picture_width;
            const int32_t source_x1 = std::max(source_x0 + 1, (x + 1) * surface->w / m_picture_width);
            uint32_t sum[3]{};
            uint32_t count = 0;

            for (int32_t sy = source_y0; sy < source_y1; ++sy) {
                const uint8_t* row = pixels + static_cast<size_t>(sy) * surface->pitch;

                for (int32_t sx = source_x0; sx < source_x1; ++sx) {
                    sum[0] += row[sx * 3 + 0];
                    sum[1] += row[sx * 3 + 1];
                    sum[2] += row[sx * 3 + 2];
                    ++count;
                }
            }

            /* nearby colors share a palette entry, which keeps the lookups few */
            m_picture[static_cast<size_t>(y) * m_picture_width + x] =
                map_color((sum[0] / count) & ~3u, (sum[1] / count) & ~3u, (sum[2] / count) & ~3u);
        }
    }

    SDL_DestroySurface(surface);
}

void BugReportMenu::DrawPicture(const std::filesystem::path& path) {
    const Rect& view = BugReportMenu_ViewPanel;

    LoadPicture(path);

    if (m_picture.empty()) {
        Text_TextBox(m_window->buffer, m_window->width, _(e283), ScaleX(view.ulx), ScaleY(view.uly),
                     view.lrx - view.ulx + 1, view.lry - view.uly + 1, COLOR_GREEN, true, true);

        return;
    }

    const int32_t ulx = view.ulx + (view.lrx - view.ulx + 1 - m_picture_width) / 2;
    const int32_t uly = view.uly + (view.lry - view.uly + 1 - m_picture_height) / 2;

    buf_to_buf(m_picture.data(), m_picture_width, m_picture_height, m_picture_width, BufferAt(ulx, uly),
               m_window->width);
}

void BugReportMenu::DrawText() {
    const Rect& view = BugReportMenu_ViewPanel;

    Text_SetFont(GNW_TEXT_FONT_5);

    const int32_t row_height = Text_GetHeight() + 2;
    const int32_t rows = GetTextRows();

    for (int32_t row = 0; row < rows && m_first_line + row < static_cast<int32_t>(m_lines.size()); ++row) {
        const std::string& line = m_lines[m_first_line + row];

        if (!line.empty()) {
            Text_Blit(BufferAt(view.ulx + 4, view.uly + 4 + row * row_height), line.c_str(), view.lrx - view.ulx - 8,
                      m_window->width, COLOR_GREEN);
        }
    }

    /* "lines 1-25 of 300" in the corner when the text is longer than the view */
    if (static_cast<int32_t>(m_lines.size()) > rows) {
        char text[60];

        snprintf(text, sizeof(text), _(c0a7), m_first_line + 1,
                 std::min(m_first_line + rows, static_cast<int32_t>(m_lines.size())),
                 static_cast<int32_t>(m_lines.size()));

        const int32_t width = Text_GetWidth(text) + 8;

        buf_fill(BufferAt(view.lrx - width, view.lry - row_height), width, row_height, m_window->width,
                 BugReportMenu_FrameColor);
        Text_TextBox(m_window->buffer, m_window->width, text, ScaleX(view.lrx - width), ScaleY(view.lry - row_height),
                     width, row_height, COLOR_YELLOW, true, true);
    }
}

void BugReportMenu::DrawView() {
    FillPanel(BugReportMenu_ViewPanel, false);

    const BugReportSummary* report = GetSelected();

    if (!report) {
        return;
    }

    if (m_view == BUG_REPORT_VIEW_SCREEN || m_view == BUG_REPORT_VIEW_MARKS) {
        DrawPicture(report->folder / (m_view == BUG_REPORT_VIEW_SCREEN ? "screen.bmp" : "marks.bmp"));

    } else {
        DrawText();
    }
}

void BugReportMenu::DrawSummary() {
    const Rect& panel = BugReportMenu_SummaryPanel;
    const BugReportSummary* report = GetSelected();

    FillPanel(panel, false);

    if (!report) {
        return;
    }

    char text[300];
    std::string first = report->name;

    if (report->is_crash) {
        first += " ";
        first += _(e28a);

    } else if (report->turn >= 0) {
        snprintf(text, sizeof(text), _(e289), report->turn);
        first += ", ";
        first += text;
    }

    if (!report->date.empty()) {
        first += ", " + report->date;
    }

    if (!report->map.empty()) {
        first += ", " + report->map;
    }

    snprintf(text, sizeof(text), _(e28b), report->units_of_interest, report->points_of_interest,
             report->has_game ? "game.dta" : "-");

    std::string description = report->description;
    const auto line_end = description.find('\n');

    if (line_end != std::string::npos) {
        description = description.substr(0, line_end) + " ...";
    }

    const std::string lines[] = {first, text, description};
    const int32_t width = panel.lrx - panel.ulx - 8;

    Text_SetFont(GNW_TEXT_FONT_5);

    for (size_t i = 0; i < std::size(lines); ++i) {
        Text_TextBox(m_window->buffer, m_window->width, CustomMapMenu_FitText(lines[i], width).c_str(),
                     ScaleX(panel.ulx + 4), ScaleY(panel.uly + 1 + static_cast<int32_t>(i) * 11), width, 11,
                     i == 2 ? COLOR_YELLOW : COLOR_GREEN, false, true);
    }
}

void BugReportMenu::Redraw() {
    DrawList();
    DrawTabs();
    DrawView();
    DrawSummary();

    const bool has_report = GetSelected() != nullptr;

    m_buttons[BUG_REPORT_MENU_BUTTON_LOAD]->Enable(has_report && GetSelected()->has_game, false);
    m_buttons[BUG_REPORT_MENU_BUTTON_DELETE]->Enable(has_report, false);
    m_buttons[BUG_REPORT_MENU_BUTTON_MARK]->Enable(has_report, false);

    win_draw(m_window->id);
}

/* the text of a text view, read again when the report or the view changes */
void BugReportMenu::LoadView() {
    const BugReportSummary* report = GetSelected();

    m_lines.clear();
    m_first_line = 0;

    if (!report) {
        return;
    }

    /* a picture the report does not have: its text instead */
    if ((m_view == BUG_REPORT_VIEW_SCREEN && !report->has_screen) ||
        (m_view == BUG_REPORT_VIEW_MARKS && !report->has_marks)) {
        m_view = BUG_REPORT_VIEW_INFO;
    }

    const char* file = nullptr;
    size_t limit = 256 * 1024;

    switch (m_view) {
        case BUG_REPORT_VIEW_INFO: {
            file = "info.txt";
        } break;

        case BUG_REPORT_VIEW_LOG: {
            file = "stdout.txt";
            limit = BugReportMenu_LogBytes;
        } break;

        case BUG_REPORT_VIEW_SETTINGS: {
            file = "settings.json";
        } break;

        default: {
            return;
        } break;
    }

    Text_SetFont(GNW_TEXT_FONT_5);

    const int32_t width = BugReportMenu_ViewPanel.lrx - BugReportMenu_ViewPanel.ulx - 8;

    m_lines = BugReportFolder_WrapText(BugReportFolder_ReadText(report->folder / file, limit), width,
                                       [](const std::string& line) { return Text_GetWidth(line.c_str()); });

    /* the log is read from its end, where the bug is */
    if (m_view == BUG_REPORT_VIEW_LOG) {
        m_first_line = std::max(0, static_cast<int32_t>(m_lines.size()) - GetTextRows());
    }
}

void BugReportMenu::Refresh(const std::string& keep_name) {
    m_reports = BugReportFolder_List(m_base);
    m_selected = m_reports.empty() ? -1 : 0;

    for (int32_t i = 0; i < GetCount(); ++i) {
        if (m_reports[i].name == keep_name) {
            m_selected = i;
        }
    }

    std::erase_if(m_marked, [this](const std::string& name) {
        return std::none_of(m_reports.begin(), m_reports.end(),
                            [&name](const BugReportSummary& report) { return report.name == name; });
    });

    m_first_row = std::clamp(m_first_row, 0, std::max(0, GetCount() - BugReportMenu_ListRows));
    m_picture_path.clear();

    if (m_selected >= 0) {
        Select(m_selected);
    }

    LoadView();
    Redraw();
}

void BugReportMenu::Select(int32_t index) {
    const int32_t count = GetCount();

    if (count == 0) {
        return;
    }

    index = std::clamp(index, 0, count - 1);

    if (index < m_first_row) {
        m_first_row = index;

    } else if (index >= m_first_row + BugReportMenu_ListRows) {
        m_first_row = index - BugReportMenu_ListRows + 1;
    }

    if (index != m_selected) {
        m_selected = index;

        /* each report opens on its picture */
        if (m_view == BUG_REPORT_VIEW_MARKS || m_view == BUG_REPORT_VIEW_INFO) {
            m_view = m_reports[index].has_screen ? BUG_REPORT_VIEW_SCREEN : BUG_REPORT_VIEW_INFO;
        }

        if (m_view == BUG_REPORT_VIEW_SCREEN && !m_reports[index].has_screen) {
            m_view = BUG_REPORT_VIEW_INFO;
        }

        LoadView();
    }

    Redraw();
}

void BugReportMenu::ScrollList(int32_t rows) {
    const int32_t last_first_row = std::max(0, GetCount() - BugReportMenu_ListRows);
    const int32_t first_row = std::clamp(m_first_row + rows, 0, last_first_row);

    if (first_row != m_first_row) {
        m_first_row = first_row;
        Redraw();
    }
}

void BugReportMenu::ScrollText(int32_t lines) {
    const int32_t last_first_line = std::max(0, static_cast<int32_t>(m_lines.size()) - GetTextRows());
    const int32_t first_line = std::clamp(m_first_line + lines, 0, last_first_line);

    if (first_line != m_first_line) {
        m_first_line = first_line;
        DrawView();
        win_draw(m_window->id);
    }
}

void BugReportMenu::ToggleMark(int32_t index) {
    if (index < 0 || index >= GetCount()) {
        return;
    }

    const std::string& name = m_reports[index].name;

    if (!m_marked.erase(name)) {
        m_marked.insert(name);
    }

    Redraw();
}

void BugReportMenu::SetView(int32_t view) {
    const BugReportSummary* report = GetSelected();

    if (!report || (view == BUG_REPORT_VIEW_SCREEN && !report->has_screen) ||
        (view == BUG_REPORT_VIEW_MARKS && !report->has_marks)) {
        return;
    }

    if (view != m_view) {
        m_view = view;
        LoadView();
        Redraw();
    }
}

void BugReportMenu::ShowMessage(const std::string& text) {
    DialogMenu_Menu(text.c_str());
    Redraw();
}

/* the marked reports, or the selected one when none is marked, after a question */
void BugReportMenu::Delete() {
    const BugReportSummary* report = GetSelected();

    if (!report) {
        return;
    }

    std::vector<std::filesystem::path> folders;
    char question[300];

    if (m_marked.size() == 1) {
        report = &*std::find_if(m_reports.begin(), m_reports.end(), [this](const BugReportSummary& entry) {
            return m_marked.contains(entry.name);
        });
    }

    if (m_marked.size() <= 1) {
        folders.push_back(report->folder);
        snprintf(question, sizeof(question), _(e284), report->name.c_str());

    } else {
        for (const auto& entry : m_reports) {
            if (m_marked.contains(entry.name)) {
                folders.push_back(entry.folder);
            }
        }

        snprintf(question, sizeof(question), _(e286), static_cast<int32_t>(folders.size()));
    }

    const std::string keep_name = GetSelected()->name;
    const bool confirmed = OKCancelMenu_Menu(question);

    std::string errors;

    if (confirmed) {
        for (const auto& folder : folders) {
            std::string error;

            if (!BugReportFolder_Delete(m_base, folder, error)) {
                SDL_Log("Bug report viewer: %s", error.c_str());

                errors += error + "\n";

            } else {
                SDL_Log("Bug report viewer: deleted %s", folder.string().c_str());
            }
        }

        m_marked.clear();
    }

    Refresh(keep_name);

    if (!errors.empty()) {
        ShowMessage(errors);
    }
}

/* the report folder in the file manager of the system */
void BugReportMenu::OpenFolder() {
    const BugReportSummary* report = GetSelected();
    const std::filesystem::path folder = report ? report->folder : m_base;
    std::string path = std::filesystem::absolute(folder).generic_string();

    if (path.empty() || path.front() != '/') {
        path.insert(path.begin(), '/');
    }

    const std::string url = "file://" + path;

    if (!SDL_OpenURL(url.c_str())) {
        char text[600];

        snprintf(text, sizeof(text), _(e28c), folder.string().c_str());
        SDL_Log("Bug report viewer: %s: %s", url.c_str(), SDL_GetError());

        ShowMessage(text);
    }
}

void BugReportMenu::Load() {
    const BugReportSummary* report = GetSelected();

    if (!report) {
        return;
    }

    if (!report->has_game) {
        ShowMessage(_(e287));

        return;
    }

    SaveFileInfo info;

    if (!SaveLoad_GetSaveFileInfo(report->folder / "game.dta", info) ||
        !SaveLoad_IsSaveFileFormatSupported(info.version) || info.damaged) {
        ShowMessage(_(e28d));

        return;
    }

    m_save_file_info = std::move(info);
    m_done = true;
}

bool BugReportMenu::Run(SaveFileInfo& save_file_info) {
    bool event_release = false;

    MouseWheel_Reset();

    while (!m_done && !m_cancel) {
        int32_t key = get_input();

        {
            const int32_t notches = MouseWheel_TakeNotches();

            if (notches != 0) {
                const Rect& view = BugReportMenu_ViewPanel;
                const Rect& list = BugReportMenu_ListPanel;

                if (MouseWheel_IsOver(ScaleX(view.ulx), ScaleY(view.uly), view.lrx - view.ulx + 1,
                                      view.lry - view.uly + 1)) {
                    ScrollText(-notches * 3);

                } else if (MouseWheel_IsOver(ScaleX(list.ulx), ScaleY(list.uly), list.lrx - list.ulx + 1,
                                             list.lry - list.uly + 1)) {
                    ScrollList(-notches * 3);
                }
            }
        }

        if (key <= 0) {
            continue;
        }

        if (key >= GNW_INPUT_PRESS && key < GNW_INPUT_PRESS + BUG_REPORT_MENU_BUTTON_COUNT) {
            if (!event_release) {
                m_buttons[key - GNW_INPUT_PRESS]->PlaySound();
            }

            event_release = true;

            continue;
        }

        event_release = false;

        switch (key) {
            case GNW_KB_KEY_UP:
            case 1000 + BUG_REPORT_MENU_BUTTON_UP: {
                Select(m_selected - 1);
            } break;

            case GNW_KB_KEY_DOWN:
            case 1000 + BUG_REPORT_MENU_BUTTON_DOWN: {
                Select(m_selected + 1);
            } break;

            case GNW_KB_KEY_PAGEUP: {
                Select(m_selected - BugReportMenu_ListRows);
            } break;

            case GNW_KB_KEY_PAGEDOWN: {
                Select(m_selected + BugReportMenu_ListRows);
            } break;

            case GNW_KB_KEY_HOME: {
                Select(0);
            } break;

            case GNW_KB_KEY_END: {
                Select(GetCount() - 1);
            } break;

            case GNW_KB_KEY_ESCAPE:
            case 1000 + BUG_REPORT_MENU_BUTTON_CANCEL: {
                m_cancel = true;
            } break;

            case GNW_KB_KEY_RETURN:
            case 1000 + BUG_REPORT_MENU_BUTTON_LOAD: {
                Load();
            } break;

            case ' ':
            case 1000 + BUG_REPORT_MENU_BUTTON_MARK: {
                ToggleMark(m_selected);
            } break;

            case GNW_KB_KEY_DELETE:
            case 1000 + BUG_REPORT_MENU_BUTTON_DELETE: {
                Delete();
            } break;

            case GNW_KB_KEY_SHIFT_DIVIDE:
            case 1000 + BUG_REPORT_MENU_BUTTON_HELP: {
                HelpMenu_Menu("BUG_REPORTS_SETUP", WINDOW_MAIN_WINDOW);
            } break;

            case 1000 + BUG_REPORT_MENU_BUTTON_FOLDER: {
                OpenFolder();
            } break;

            case 1000 + BUG_REPORT_MENU_BUTTON_VIEW_UPPER: {
                ScrollText(-(GetTextRows() - 1));
            } break;

            case 1000 + BUG_REPORT_MENU_BUTTON_VIEW_LOWER: {
                ScrollText(GetTextRows() - 1);
            } break;

            default: {
                if (key >= 1000 + BUG_REPORT_MENU_BUTTON_TAB_0 &&
                    key < 1000 + BUG_REPORT_MENU_BUTTON_TAB_0 + BUG_REPORT_VIEW_COUNT) {
                    SetView(key - (1000 + BUG_REPORT_MENU_BUTTON_TAB_0));

                } else if (key >= 1000 + BUG_REPORT_MENU_BUTTON_ROW_0 && key < 1000 + BUG_REPORT_MENU_BUTTON_COUNT) {
                    const int32_t index = m_first_row + key - (1000 + BUG_REPORT_MENU_BUTTON_ROW_0);

                    if (index < GetCount()) {
                        int32_t mouse_x;
                        int32_t mouse_y;

                        mouse_get_position(&mouse_x, &mouse_y);

                        /* a click on the mark box marks the report, elsewhere on the row it selects it */
                        if (mouse_x < ScaleX(BugReportMenu_ListPanel.ulx + 4 + BugReportMenu_MarkBoxWidth)) {
                            ToggleMark(index);

                        } else {
                            Select(index);
                        }
                    }
                }
            } break;
        }
    }

    if (m_done) {
        save_file_info = std::move(m_save_file_info);
    }

    return m_done;
}

bool BugReportMenu_Menu(SaveFileInfo& save_file_info) {
    BugReportMenu menu;

    return menu.Run(save_file_info);
}
