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

#include "randommapmenu.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <new>
#include <nlohmann/json.hpp>
#include <string>

#include "button.hpp"
#include "custommapmenu.hpp"
#include "custommaps.hpp"
#include "dialogmenu.hpp"
#include "grbuf.h"
#include "helpmenu.hpp"
#include "mapeditormenu.hpp"
#include "menu.hpp"
#include "mouse.h"
#include "randommap.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "text.h"
#include "text.hpp"
#include "textedit.hpp"
#include "timer.h"
#include "window_manager.hpp"

/* Same frame as the Custom Maps screen: the planet selection background with the six map frames covered by stone
 * texture, an options panel in the middle and the preview on the right. Coordinates are in the 640 x 480 menu space.
 */
static constexpr Rect RandomMapMenu_CoverArea{178, 36, 600, 320};
static constexpr Rect RandomMapMenu_StonePatch{4, 420, 124, 476};
static constexpr Rect RandomMapMenu_OptionsPanel{186, 44, 382, 312};
static constexpr Rect RandomMapMenu_PreviewPanel{392, 44, 592, 244};
static constexpr Rect RandomMapMenu_InfoPanel{392, 252, 592, 312};
static constexpr int32_t RandomMapMenu_PanelColor{COLOR_BLACK};
static constexpr int32_t RandomMapMenu_FrameColor{0x5E};
static constexpr int32_t RandomMapMenu_DisabledColor{0x5E};
static constexpr int32_t RandomMapMenu_RowTop{50};
static constexpr int32_t RandomMapMenu_RowHeight{26};
static constexpr int32_t RandomMapMenu_LabelX{192};
static constexpr int32_t RandomMapMenu_LabelWidth{72};
static constexpr int32_t RandomMapMenu_SeedLabelWidth{51};
static constexpr int32_t RandomMapMenu_RandomSeedX{246};
static constexpr int32_t RandomMapMenu_RandomSeedSize{18};
static constexpr int32_t RandomMapMenu_DecreaseX{266};
static constexpr int32_t RandomMapMenu_ValueX{282};
static constexpr int32_t RandomMapMenu_ValueWidth{82};
static constexpr int32_t RandomMapMenu_IncreaseX{364};
static constexpr int32_t RandomMapMenu_ArrowWidth{16};
static constexpr uint64_t RandomMapMenu_RegenerateDelayMs{150};
static constexpr size_t RandomMapMenu_TitleSize{31};

enum : int32_t {
    RANDOM_MAP_ROW_TILE_SET,
    RANDOM_MAP_ROW_WIDTH,
    RANDOM_MAP_ROW_HEIGHT,
    RANDOM_MAP_ROW_SYMMETRY,
    RANDOM_MAP_ROW_STRENGTH,
    RANDOM_MAP_ROW_LAND,
    RANDOM_MAP_ROW_BORDER,
    RANDOM_MAP_ROW_BLOBS,
    RANDOM_MAP_ROW_ROCKS,
    RANDOM_MAP_ROW_SEED,
    RANDOM_MAP_ROW_COUNT
};

enum : int32_t {
    RANDOM_MAP_BUTTON_PREVIOUS_SET,
    RANDOM_MAP_BUTTON_NEXT_SET,
    RANDOM_MAP_BUTTON_NEW_MAP,
    RANDOM_MAP_BUTTON_CANCEL,
    RANDOM_MAP_BUTTON_HELP,
    RANDOM_MAP_BUTTON_DONE,
    RANDOM_MAP_BUTTON_NAME,
    RANDOM_MAP_BUTTON_EDIT,
    RANDOM_MAP_BUTTON_OPEN,
    RANDOM_MAP_BUTTON_RANDOM_SEED,
    RANDOM_MAP_BUTTON_SEED_VALUE,
    RANDOM_MAP_BUTTON_ROW_0,
    RANDOM_MAP_BUTTON_DECREASE_0 = RANDOM_MAP_BUTTON_ROW_0 + RANDOM_MAP_ROW_COUNT,
    RANDOM_MAP_BUTTON_INCREASE_0 = RANDOM_MAP_BUTTON_DECREASE_0 + RANDOM_MAP_ROW_COUNT,
    RANDOM_MAP_BUTTON_COUNT = RANDOM_MAP_BUTTON_INCREASE_0 + RANDOM_MAP_ROW_COUNT
};

/* the tile library is built from the 24 original maps once per session */
static std::unique_ptr<RandomMap::Library> RandomMapMenu_Library;

static const RandomMap::Library* RandomMapMenu_GetLibrary() {
    if (RandomMapMenu_Library) {
        return RandomMapMenu_Library->GetCount() ? RandomMapMenu_Library.get() : nullptr;
    }

    RandomMapMenu_Library = std::make_unique<RandomMap::Library>();

    static const char* const names[] = {"SNOW", "CRATER", "GREEN", "DESERT"};

    for (int32_t i = 0; i < CUSTOM_MAPS_ORIGINAL_WORLD_COUNT; ++i) {
        std::filesystem::path path;
        FILE* fp =
            ResourceManager_OpenFileResource(static_cast<ResourceID>(SNOW_1 + i), ResourceType_GameData, "rb", &path);

        if (!fp) {
            continue;
        }

        fclose(fp);

        /* the map editor keeps the untouched original as NAME.WRL.orig when it replaces a planet */
        std::error_code ec;
        auto original = path;

        original += ".orig";

        if (std::filesystem::is_regular_file(original, ec)) {
            path = original;
        }

        std::ifstream file(path, std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        const std::string label = std::string(names[i / 6]) + "_" + std::to_string(i % 6 + 1) + ".WRL";

        if (!RandomMapMenu_Library->AddMap(data, label)) {
            SDL_Log("Random map: cannot read %s.", path.string().c_str());
        }
    }

    RandomMapMenu_Library->Finish();

    SDL_Log("Random map: %i tile sets from the original maps.",
            static_cast<int32_t>(RandomMapMenu_Library->GetCount()));

    return RandomMapMenu_Library->GetCount() ? RandomMapMenu_Library.get() : nullptr;
}

bool RandomMapMenu_IsEnabled() { return ResourceManager_GetSettings()->GetNumericValue("random_map_button", 1) != 0; }

bool RandomMapMenu_IsEditorEnabled() {
    return ResourceManager_GetSettings()->GetNumericValue("map_editor_button", 1) != 0;
}

/* What the screen works on. It outlives one RandomMapMenu: the screen is closed while the map editor or the custom
 * map list is shown and opened again afterwards.
 */
struct RandomMapState {
    bool initialized{false};
    int32_t tile_set{0}; /* -1: an opened map whose palette matches no tile set */
    RandomMap::Settings settings;
    RandomMap::Wrl map;
    RandomMap::Report report;
    bool have_map{false};
    bool title_custom{false};
    char title[RandomMapMenu_TitleSize]{};
    int32_t row{0};
    bool generated{true}; /* false: an opened custom map */
    bool edited{false};
    int32_t world_type{CUSTOM_MAP_WORLD_GREEN};
    std::filesystem::path open_path;
    std::string open_title;
    std::string open_description;
};

enum RandomMapRequest { RANDOM_MAP_REQUEST_NONE, RANDOM_MAP_REQUEST_EDIT, RANDOM_MAP_REQUEST_OPEN };

class RandomMapMenu {
    WindowInfo* m_window{nullptr};
    const RandomMap::Library& m_library;
    Button* m_buttons[RANDOM_MAP_BUTTON_COUNT]{};
    Image* m_name_background{nullptr};
    Image* m_description_background{nullptr};
    std::unique_ptr<uint8_t[]> m_stone;
    TextEdit* m_text_edit{nullptr};
    RandomMapState& m_state;
    char (&m_title_buffer)[RandomMapMenu_TitleSize];
    char m_seed_buffer[12]{};
    MenuTitleItem m_title{{230, 6, 410, 26}, _(dd00)};
    MenuTitleItem m_name{{16, 61, 165, 80}, ""};
    MenuTitleItem m_description{{41, 350, 600, 409}, ""};

    int32_t& m_tile_set;
    RandomMap::Settings& m_settings;
    RandomMap::Wrl& m_map;
    RandomMap::Report& m_report;
    bool& m_have_map;
    bool& m_title_custom;
    bool m_editing_seed{false};
    bool m_pending{false};
    uint64_t m_pending_time{0};
    int32_t& m_row;
    RandomMapRequest m_request{RANDOM_MAP_REQUEST_NONE};
    bool m_done{false};
    bool m_cancel{false};

    [[nodiscard]] int32_t ScaleX(int32_t x) const { return WindowManager_ScaleUlx(m_window, x); }
    [[nodiscard]] int32_t ScaleY(int32_t y) const { return WindowManager_ScaleUly(m_window, y); }
    [[nodiscard]] uint8_t* BufferAt(int32_t x, int32_t y) const {
        return &m_window->buffer[WindowManager_ScaleOffset(m_window, x, y)];
    }
    [[nodiscard]] const RandomMap::TileSet& TileSet() const { return *m_library.Get(m_tile_set); }
    [[nodiscard]] bool FromOptions() const { return m_state.generated && !m_state.edited; }
    [[nodiscard]] bool ConfirmDiscard();
    void BackToOptions();
    [[nodiscard]] bool Uniform() const { return m_settings.land_percent <= 0 || m_settings.land_percent >= 100; }
    [[nodiscard]] bool RowEnabled(int32_t row) const;
    [[nodiscard]] static int32_t RowUly(int32_t row) { return RandomMapMenu_RowTop + row * RandomMapMenu_RowHeight; }

    void CreateButton(int32_t index, ResourceID image, int32_t ulx, int32_t uly, int32_t width, int32_t height,
                      const char* caption, ResourceID sfx);
    void LoadSettings();
    void SaveSettings() const;
    void CoverMapFrames();
    void DrawPanel(const Rect& bounds);
    void DrawPlanet();
    void DrawOptions();
    void DrawPreview();
    void DrawName();
    void DrawDescription();
    void Redraw();
    void ChangeTileSet(int32_t step);
    void ChangeRow(int32_t row, int32_t step);
    void Changed(bool new_title = false);
    void Regenerate();
    void NewSeed();
    void UpdateAutoTitle();
    [[nodiscard]] std::string ValueText(int32_t row) const;
    [[nodiscard]] std::string TileSetName(int32_t index) const;
    void StartNameEdit();
    void StartSeedEdit();
    void FinishEdit(bool accept);
    bool ProcessEdit(int32_t key);
    bool Save(int32_t& world);

public:
    RandomMapMenu(const RandomMap::Library& library, RandomMapState& state);
    ~RandomMapMenu();

    [[nodiscard]] bool Run(int32_t& world);
    [[nodiscard]] RandomMapRequest GetRequest() const { return m_request; }
};

RandomMapMenu::RandomMapMenu(const RandomMap::Library& library, RandomMapState& state)
    : m_library(library),
      m_state(state),
      m_title_buffer(state.title),
      m_tile_set(state.tile_set),
      m_settings(state.settings),
      m_map(state.map),
      m_report(state.report),
      m_have_map(state.have_map),
      m_title_custom(state.title_custom),
      m_row(state.row) {
    m_window = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);

    if (!m_state.initialized) {
        /* a map opened from the Custom Maps screen keeps its tile set; the options start as last time */
        const int32_t opened_tile_set = m_tile_set;

        LoadSettings();
        NewSeed();

        if (m_have_map) {
            m_tile_set = opened_tile_set;
        }
    }

    mouse_hide();

    WindowManager_LoadBigImage(PLANETSE, m_window, m_window->width, false, false, -1, -1, true);

    CoverMapFrames();

    m_name_background =
        new (std::nothrow) Image(ScaleX(m_name.bounds.ulx), ScaleY(m_name.bounds.uly),
                                 m_name.bounds.lrx - m_name.bounds.ulx + 1, m_name.bounds.lry - m_name.bounds.uly + 1);
    m_name_background->Copy(m_window);

    m_description_background = new (std::nothrow)
        Image(ScaleX(m_description.bounds.ulx), ScaleY(m_description.bounds.uly),
              m_description.bounds.lrx - m_description.bounds.ulx, m_description.bounds.lry - m_description.bounds.uly);
    m_description_background->Copy(m_window);

    CreateButton(RANDOM_MAP_BUTTON_PREVIOUS_SET, MNULAROU, 60, 248, 0, 0, nullptr, PSELW0);
    CreateButton(RANDOM_MAP_BUTTON_NEXT_SET, MNURAROU, 92, 248, 0, 0, nullptr, PSELW0);
    CreateButton(RANDOM_MAP_BUTTON_NEW_MAP, MNUBTN4U, 243, 438, 0, 0, _(dd02), PDONE0);
    CreateButton(RANDOM_MAP_BUTTON_CANCEL, MNUBTN4U, 354, 438, 0, 0, _(9d35), PCANC0);
    CreateButton(RANDOM_MAP_BUTTON_HELP, MNUBTN5U, 465, 438, 0, 0, _(8a8d), PHELP0);
    CreateButton(RANDOM_MAP_BUTTON_DONE, MNUBTN6U, 514, 438, 0, 0, _(bf2c), PDONE0);
    CreateButton(RANDOM_MAP_BUTTON_NAME, INVALID_ID, m_name.bounds.ulx, m_name.bounds.uly,
                 m_name.bounds.lrx - m_name.bounds.ulx, m_name.bounds.lry - m_name.bounds.uly, nullptr, PSELM0);

    if (RandomMapMenu_IsEditorEnabled()) {
        CreateButton(RANDOM_MAP_BUTTON_EDIT, MNUBTN4U, 40, 288, 0, 0, _(dd38), PSELW0);
        CreateButton(RANDOM_MAP_BUTTON_OPEN, MNUBTN4U, 132, 438, 0, 0, _(dd39), PSELW0);
    }

    for (int32_t row = 0; row < RANDOM_MAP_ROW_COUNT; ++row) {
        const int32_t uly = RowUly(row);
        const int32_t height = RandomMapMenu_RowHeight - 6;

        if (row == RANDOM_MAP_ROW_SEED) {
            CreateButton(RANDOM_MAP_BUTTON_ROW_0 + row, INVALID_ID, RandomMapMenu_LabelX - 4, uly,
                         RandomMapMenu_RandomSeedX - RandomMapMenu_LabelX + 2, height, nullptr, PSELM0);
            CreateButton(RANDOM_MAP_BUTTON_RANDOM_SEED, INVALID_ID, RandomMapMenu_RandomSeedX, uly + 1,
                         RandomMapMenu_RandomSeedSize, RandomMapMenu_RandomSeedSize, nullptr, PDONE0);
            CreateButton(RANDOM_MAP_BUTTON_DECREASE_0 + row, INVALID_ID, RandomMapMenu_DecreaseX, uly,
                         RandomMapMenu_ArrowWidth, height, nullptr, PSELM0);
            CreateButton(RANDOM_MAP_BUTTON_SEED_VALUE, INVALID_ID, RandomMapMenu_ValueX, uly,
                         RandomMapMenu_ValueWidth, height, nullptr, PSELM0);
            CreateButton(RANDOM_MAP_BUTTON_INCREASE_0 + row, INVALID_ID, RandomMapMenu_IncreaseX, uly,
                         RandomMapMenu_ArrowWidth, height, nullptr, PSELM0);
        } else {
            CreateButton(RANDOM_MAP_BUTTON_ROW_0 + row, INVALID_ID, RandomMapMenu_LabelX - 4, uly,
                         RandomMapMenu_DecreaseX - RandomMapMenu_LabelX + 4, height, nullptr, PSELM0);
            CreateButton(RANDOM_MAP_BUTTON_DECREASE_0 + row, INVALID_ID, RandomMapMenu_DecreaseX, uly,
                         RandomMapMenu_ArrowWidth, height, nullptr, PSELM0);
            CreateButton(RANDOM_MAP_BUTTON_INCREASE_0 + row, INVALID_ID, RandomMapMenu_ValueX, uly,
                         RandomMapMenu_IncreaseX + RandomMapMenu_ArrowWidth - RandomMapMenu_ValueX, height, nullptr,
                         PSELM0);
        }
    }

    Text_SetFont(GNW_TEXT_FONT_5);
    menu_draw_menu_title(m_window, &m_title, COLOR_GREEN, true);

    if (!m_state.initialized) {
        m_state.initialized = true;

        if (!m_have_map) {
            Regenerate();
        }
    }

    Redraw();

    mouse_show();
}

RandomMapMenu::~RandomMapMenu() {
    delete m_text_edit;

    for (auto& button : m_buttons) {
        delete button;
    }

    delete m_name_background;
    delete m_description_background;
}

void RandomMapMenu::CreateButton(int32_t index, ResourceID image, int32_t ulx, int32_t uly, int32_t width,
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

void RandomMapMenu::LoadSettings() {
    const auto settings = ResourceManager_GetSettings();
    const int32_t count = static_cast<int32_t>(m_library.GetCount());

    m_tile_set = settings->GetNumericValue("random_map_tile_set", -1);

    if (m_tile_set < 0 || m_tile_set >= count) {
        /* default: the green tile set, else the first one */
        m_tile_set = 0;

        for (int32_t i = 0; i < count; ++i) {
            if (m_library.Get(i)->GetWorldType() == CUSTOM_MAP_WORLD_GREEN) {
                m_tile_set = i;
                break;
            }
        }
    }

    m_settings.width =
        std::clamp(settings->GetNumericValue("random_map_width", 112), RandomMap::MinSize, RandomMap::MaxSize);
    m_settings.height =
        std::clamp(settings->GetNumericValue("random_map_height", 112), RandomMap::MinSize, RandomMap::MaxSize);
    m_settings.symmetry =
        std::clamp(settings->GetNumericValue("random_map_symmetry", 0), 0, RandomMap::SYMMETRY_COUNT - 1);
    m_settings.symmetry_level =
        std::clamp(settings->GetNumericValue("random_map_strength", 0), 0, RandomMap::LEVEL_COUNT - 1);
    m_settings.land_percent = std::clamp(settings->GetNumericValue("random_map_land", 40), 0, 100);
    m_settings.border = std::clamp(settings->GetNumericValue("random_map_border", 0), 0, RandomMap::BORDER_COUNT - 1);
    m_settings.blobs = std::clamp(settings->GetNumericValue("random_map_blobs", 5), 1, 40);
    m_settings.blocker_percent = std::clamp(settings->GetNumericValue("random_map_rocks", 8), 0, 40);
}

void RandomMapMenu::SaveSettings() const {
    const auto settings = ResourceManager_GetSettings();

    settings->SetNumericValue("random_map_tile_set", m_tile_set);
    settings->SetNumericValue("random_map_width", m_settings.width);
    settings->SetNumericValue("random_map_height", m_settings.height);
    settings->SetNumericValue("random_map_symmetry", m_settings.symmetry);
    settings->SetNumericValue("random_map_strength", m_settings.symmetry_level);
    settings->SetNumericValue("random_map_land", m_settings.land_percent);
    settings->SetNumericValue("random_map_border", m_settings.border);
    settings->SetNumericValue("random_map_blobs", m_settings.blobs);
    settings->SetNumericValue("random_map_rocks", m_settings.blocker_percent);

    (void)settings->Save();
}

void RandomMapMenu::CoverMapFrames() {
    const int32_t patch_width = RandomMapMenu_StonePatch.lrx - RandomMapMenu_StonePatch.ulx;
    const int32_t patch_height = RandomMapMenu_StonePatch.lry - RandomMapMenu_StonePatch.uly;

    m_stone = std::make_unique<uint8_t[]>(patch_width * patch_height);

    buf_to_buf(BufferAt(RandomMapMenu_StonePatch.ulx, RandomMapMenu_StonePatch.uly), patch_width, patch_height,
               m_window->width, m_stone.get(), patch_width);

    for (int32_t y = RandomMapMenu_CoverArea.uly; y < RandomMapMenu_CoverArea.lry; y += patch_height) {
        for (int32_t x = RandomMapMenu_CoverArea.ulx; x < RandomMapMenu_CoverArea.lrx; x += patch_width) {
            const int32_t width = std::min(patch_width, RandomMapMenu_CoverArea.lrx - x);
            const int32_t height = std::min(patch_height, RandomMapMenu_CoverArea.lry - y);

            buf_to_buf(m_stone.get(), width, height, patch_width, BufferAt(x, y), m_window->width);
        }
    }

    DrawPanel(RandomMapMenu_OptionsPanel);
    DrawPanel(RandomMapMenu_PreviewPanel);
    DrawPanel(RandomMapMenu_InfoPanel);
}

void RandomMapMenu::DrawPanel(const Rect& bounds) {
    buf_fill(BufferAt(bounds.ulx, bounds.uly), bounds.lrx - bounds.ulx + 1, bounds.lry - bounds.uly + 1,
             m_window->width, RandomMapMenu_PanelColor);

    draw_box(m_window->buffer, m_window->width, ScaleX(bounds.ulx - 1), ScaleY(bounds.uly - 1), ScaleX(bounds.lrx + 1),
             ScaleY(bounds.lry + 1), RandomMapMenu_FrameColor);
}

std::string RandomMapMenu::TileSetName(int32_t index) const {
    const char* worlds[] = {_(dd19), _(dd1a), _(dd1b), _(dd1c)};
    const auto set = m_library.Get(index);

    /* "Snow 2-4, 6": the original planets whose tiles the set holds */
    std::vector<int32_t> numbers;

    for (const auto& name : set->GetMaps()) {
        const auto underscore = name.find('_');

        if (underscore != std::string::npos) {
            numbers.push_back(std::atoi(name.c_str() + underscore + 1));
        }
    }

    std::sort(numbers.begin(), numbers.end());

    std::string list;

    for (size_t i = 0; i < numbers.size();) {
        size_t j = i;

        while (j + 1 < numbers.size() && numbers[j + 1] == numbers[j] + 1) {
            ++j;
        }

        list += (list.empty() ? "" : ", ") + std::to_string(numbers[i]);

        if (j > i) {
            list += "-" + std::to_string(numbers[j]);
        }

        i = j + 1;
    }

    return std::string(worlds[std::clamp(set->GetWorldType(), 0, 3)]) + " " + list;
}

bool RandomMapMenu::RowEnabled(int32_t row) const {
    if (!FromOptions()) {
        return false;
    }

    switch (row) {
        case RANDOM_MAP_ROW_STRENGTH:
            return m_settings.symmetry != RandomMap::SYMMETRY_NONE;

        case RANDOM_MAP_ROW_BORDER:
        case RANDOM_MAP_ROW_BLOBS:
            return !Uniform();

        case RANDOM_MAP_ROW_ROCKS:
            return m_settings.land_percent > 0;

        default:
            return true;
    }
}

std::string RandomMapMenu::ValueText(int32_t row) const {
    char text[40];

    switch (row) {
        case RANDOM_MAP_ROW_TILE_SET:
            return m_tile_set >= 0 ? TileSetName(m_tile_set) : "-";

        case RANDOM_MAP_ROW_WIDTH:
            return std::to_string(m_settings.width);

        case RANDOM_MAP_ROW_HEIGHT:
            return std::to_string(m_settings.height);

        case RANDOM_MAP_ROW_SYMMETRY: {
            const char* values[] = {_(dd0e), _(dd0f), _(dd10), _(dd11)};

            return values[m_settings.symmetry];
        }

        case RANDOM_MAP_ROW_STRENGTH: {
            const char* values[] = {_(dd12), _(dd13), _(dd14), _(dd15), _(dd16)};

            return values[m_settings.symmetry_level];
        }

        case RANDOM_MAP_ROW_LAND:
            snprintf(text, sizeof(text), "%i%%", m_settings.land_percent);
            return text;

        case RANDOM_MAP_ROW_BORDER: {
            const char* values[] = {_(dd17), _(dd08), _(dd18)};

            return values[m_settings.border];
        }

        case RANDOM_MAP_ROW_BLOBS:
            return std::to_string(m_settings.blobs);

        case RANDOM_MAP_ROW_ROCKS:
            snprintf(text, sizeof(text), "%i%%", m_settings.blocker_percent);
            return text;

        case RANDOM_MAP_ROW_SEED:
            return std::to_string(m_settings.seed);

        default:
            return "";
    }
}

void RandomMapMenu::DrawPlanet() {
    const int32_t world_type = m_state.generated ? TileSet().GetWorldType() : m_state.world_type;
    const ResourceID planet_picture = static_cast<ResourceID>(SNOW_PIC + std::clamp(world_type, 0, 3));
    uint8_t* picture = ResourceManager_ReadResource(planet_picture);

    if (picture) {
        const auto header = reinterpret_cast<struct ImageBigHeader*>(picture);
        const int32_t ulx = header->ulx;
        const int32_t uly = header->uly;

        delete[] picture;

        WindowManager_LoadBigImage(planet_picture, m_window, m_window->width, false, false, ScaleX(ulx), ScaleY(uly),
                                   false);
    }
}

void RandomMapMenu::DrawOptions() {
    const Rect& panel = RandomMapMenu_OptionsPanel;
    const char* labels[RANDOM_MAP_ROW_COUNT] = {_(dd03), _(dd04), _(dd05), _(dd06), _(dd07),
                                                _(dd08), _(dd09), _(dd0a), _(dd0c), _(dd0d)};

    if (m_settings.land_percent >= 50) {
        labels[RANDOM_MAP_ROW_BLOBS] = _(dd0b);
    }

    buf_fill(BufferAt(panel.ulx, panel.uly), panel.lrx - panel.ulx + 1, panel.lry - panel.uly + 1, m_window->width,
             RandomMapMenu_PanelColor);

    Text_SetFont(GNW_TEXT_FONT_5);

    for (int32_t row = 0; row < RANDOM_MAP_ROW_COUNT; ++row) {
        const int32_t uly = RowUly(row);
        const int32_t height = RandomMapMenu_RowHeight - 6;
        const bool enabled = RowEnabled(row);
        const int32_t color = enabled ? COLOR_GREEN : RandomMapMenu_DisabledColor;

        if (row == m_row) {
            draw_box(m_window->buffer, m_window->width, ScaleX(panel.ulx + 2), ScaleY(uly - 2), ScaleX(panel.lrx - 2),
                     ScaleY(uly + height + 1), COLOR_RED);
        }

        const int32_t label_width =
            row == RANDOM_MAP_ROW_SEED ? RandomMapMenu_SeedLabelWidth : RandomMapMenu_LabelWidth;
        const std::string label = CustomMapMenu_FitText(labels[row], label_width);

        Text_TextBox(m_window->buffer, m_window->width, label.c_str(), ScaleX(RandomMapMenu_LabelX), ScaleY(uly),
                     label_width, height, color, false, true);

        if (row == RANDOM_MAP_ROW_SEED) {
            const int32_t bx = RandomMapMenu_RandomSeedX;
            const int32_t by = uly + 1;
            const int32_t bs = RandomMapMenu_RandomSeedSize;

            draw_box(m_window->buffer, m_window->width, ScaleX(bx), ScaleY(by), ScaleX(bx + bs - 1),
                     ScaleY(by + bs - 1), enabled ? RandomMapMenu_FrameColor : RandomMapMenu_DisabledColor);

            static constexpr int32_t pips[5][2] = {{4, 4}, {12, 4}, {8, 8}, {4, 12}, {12, 12}};

            for (const auto& pip : pips) {
                buf_fill(BufferAt(bx + pip[0], by + pip[1]), 2, 2, m_window->width, color);
            }
        }

        if (row == RANDOM_MAP_ROW_SEED && m_editing_seed) {
            continue;
        }

        Text_TextBox(m_window->buffer, m_window->width, "<", ScaleX(RandomMapMenu_DecreaseX), ScaleY(uly),
                     RandomMapMenu_ArrowWidth, height, color, true, true);
        Text_TextBox(m_window->buffer, m_window->width, ">", ScaleX(RandomMapMenu_IncreaseX), ScaleY(uly),
                     RandomMapMenu_ArrowWidth, height, color, true, true);

        const std::string value = CustomMapMenu_FitText(ValueText(row), RandomMapMenu_ValueWidth);

        Text_TextBox(m_window->buffer, m_window->width, value.c_str(), ScaleX(RandomMapMenu_ValueX), ScaleY(uly),
                     RandomMapMenu_ValueWidth, height, row == m_row && enabled ? COLOR_YELLOW : color, true, true);
    }
}

void RandomMapMenu::DrawPreview() {
    const Rect& panel = RandomMapMenu_PreviewPanel;
    const Rect& info = RandomMapMenu_InfoPanel;

    buf_fill(BufferAt(panel.ulx, panel.uly), panel.lrx - panel.ulx + 1, panel.lry - panel.uly + 1, m_window->width,
             RandomMapMenu_PanelColor);
    buf_fill(BufferAt(info.ulx, info.uly), info.lrx - info.ulx + 1, info.lry - info.uly + 1, m_window->width,
             RandomMapMenu_PanelColor);

    Text_SetFont(GNW_TEXT_FONT_5);

    if (m_pending || !m_have_map) {
        Text_TextBox(m_window->buffer, m_window->width, _(dd35), ScaleX(info.ulx + 6), ScaleY(info.uly + 4),
                     info.lrx - info.ulx - 12, 16, COLOR_GREEN, false, true);

        if (!m_have_map) {
            return;
        }
    }

    const int32_t inset = 4;

    CustomMaps_DrawMinimapData(m_map.width, m_map.height, m_map.minimap.data(), m_map.palette.data(),
                               BufferAt(panel.ulx + inset, panel.uly + inset), m_window->width,
                               panel.lrx - panel.ulx + 1 - 2 * inset, panel.lry - panel.uly + 1 - 2 * inset);

    if (m_pending) {
        return;
    }

    char lines[3][200];

    if (FromOptions()) {
        snprintf(lines[0], sizeof(lines[0]), _(dd30), m_map.width, m_map.height,
                 static_cast<int32_t>(std::lround(m_report.land_percent)));
        snprintf(lines[1], sizeof(lines[1]), _(dd2e), m_report.islands, m_report.lakes);
        snprintf(lines[2], sizeof(lines[2]), _(dd2f), static_cast<int32_t>(std::lround(m_report.blocker_percent)),
                 m_report.groups_placed);

    } else {
        snprintf(lines[0], sizeof(lines[0]), _(c0a6), m_map.width, m_map.height);

        if (m_state.generated) {
            snprintf(lines[1], sizeof(lines[1]), "%s", _(dd54));

        } else {
            snprintf(lines[1], sizeof(lines[1]), _(dd55), m_state.open_path.filename().string().c_str());
        }

        snprintf(lines[2], sizeof(lines[2]), "%s", (!m_state.generated && m_state.edited) ? _(dd54) : "");
    }

    for (int32_t i = 0; i < 3; ++i) {
        const std::string line = CustomMapMenu_FitText(lines[i], info.lrx - info.ulx - 12);

        Text_TextBox(m_window->buffer, m_window->width, line.c_str(), ScaleX(info.ulx + 6),
                     ScaleY(info.uly + 4 + i * 18), info.lrx - info.ulx - 12, 16, COLOR_GREEN, false, true);
    }
}

void RandomMapMenu::DrawName() {
    if (m_text_edit && !m_editing_seed) {
        return;
    }

    Text_SetFont(GNW_TEXT_FONT_5);

    m_name_background->Write(m_window);
    m_name.title = CustomMapMenu_FitText(m_title_buffer, m_name.bounds.lrx - m_name.bounds.ulx - 4);
    menu_draw_menu_title(m_window, &m_name, COLOR_GREEN, true);
}

void RandomMapMenu::DrawDescription() {
    const char* hint = "";

    if (m_text_edit && !m_editing_seed) {
        hint = _(dd36);

    } else if (!FromOptions()) {
        hint = m_state.tile_set < 0 ? _(dd52) : _(dd57);

    } else {
        switch (m_row) {
            case RANDOM_MAP_ROW_TILE_SET:
                hint = _(dd1e);
                break;

            case RANDOM_MAP_ROW_WIDTH:
            case RANDOM_MAP_ROW_HEIGHT:
                hint = _(dd1f);
                break;

            case RANDOM_MAP_ROW_SYMMETRY:
                hint = _(dd20);
                break;

            case RANDOM_MAP_ROW_STRENGTH: {
                const char* hints[] = {_(dd21), _(dd22), _(dd23), _(dd24), _(dd25)};

                hint = m_settings.symmetry == RandomMap::SYMMETRY_NONE ? _(dd26) : hints[m_settings.symmetry_level];
            } break;

            case RANDOM_MAP_ROW_LAND:
                hint = _(dd27);
                break;

            case RANDOM_MAP_ROW_BORDER:
                hint = Uniform() ? _(dd2b) : _(dd28);
                break;

            case RANDOM_MAP_ROW_BLOBS:
                hint = Uniform() ? _(dd2b) : (m_settings.land_percent >= 50 ? _(dd2a) : _(dd29));
                break;

            case RANDOM_MAP_ROW_ROCKS:
                hint = _(dd2c);
                break;

            case RANDOM_MAP_ROW_SEED:
                hint = _(dd2d);
                break;
        }
    }

    Text_SetFont(GNW_TEXT_FONT_5);

    m_description_background->Write(m_window);
    m_description.title = hint;
    menu_draw_menu_title(m_window, &m_description, COLOR_GREEN);
}

void RandomMapMenu::Redraw() {
    DrawPlanet();
    DrawName();
    DrawOptions();
    DrawPreview();
    DrawDescription();

    if (m_have_map) {
        m_buttons[RANDOM_MAP_BUTTON_DONE]->Enable(true, false);

    } else {
        m_buttons[RANDOM_MAP_BUTTON_DONE]->Disable(false);
    }

    if (m_buttons[RANDOM_MAP_BUTTON_EDIT]) {
        if (m_have_map && m_tile_set >= 0 && !m_pending) {
            m_buttons[RANDOM_MAP_BUTTON_EDIT]->Enable(true, false);

        } else {
            m_buttons[RANDOM_MAP_BUTTON_EDIT]->Disable(false);
        }
    }

    win_draw(m_window->id);
}

bool RandomMapMenu::ConfirmDiscard() {
    if (!m_state.edited) {
        return true;
    }

    const bool result = OKCancelMenu_Menu(_(dd51));

    Redraw();

    return result;
}

void RandomMapMenu::BackToOptions() {
    m_state.generated = true;
    m_state.edited = false;
    m_state.open_path.clear();
    m_state.open_title.clear();
    m_state.open_description.clear();

    if (m_tile_set < 0) {
        m_tile_set = 0;

        for (int32_t i = 0; i < static_cast<int32_t>(m_library.GetCount()); ++i) {
            if (m_library.Get(i)->GetWorldType() == CUSTOM_MAP_WORLD_GREEN) {
                m_tile_set = i;
                break;
            }
        }
    }

    m_title_custom = false;
    UpdateAutoTitle();
}

void RandomMapMenu::UpdateAutoTitle() {
    if (m_title_custom) {
        return;
    }

    const char* worlds[] = {_(dd19), _(dd1a), _(dd1b), _(dd1c)};

    snprintf(m_title_buffer, sizeof(m_title_buffer), _(dd31), worlds[std::clamp(TileSet().GetWorldType(), 0, 3)],
             m_settings.seed);
}

void RandomMapMenu::NewSeed() {
    /* SDL_rand, not the game's random numbers, so that network or saved game state is not touched */
    m_settings.seed = static_cast<uint32_t>(SDL_rand(99999)) + 1;

    UpdateAutoTitle();
}

void RandomMapMenu::Changed(bool new_title) {
    if (new_title) {
        UpdateAutoTitle();
    }

    /* regenerate shortly after the last change, so quick clicks through a value do not each wait for a new map */
    m_pending = true;
    m_pending_time = timer_get();

    Redraw();
}

void RandomMapMenu::Regenerate() {
    m_pending = false;

    const uint64_t start = timer_get();

    m_have_map = RandomMap::Generate(TileSet(), m_settings, m_map, m_report);

    SDL_Log("Random map: %s %ix%i seed %u, land %.0f%%, %i islands, %i lakes, rocks %.0f%% in %i ms.",
            TileSetName(m_tile_set).c_str(), m_settings.width, m_settings.height, m_settings.seed,
            m_report.land_percent, m_report.islands, m_report.lakes, m_report.blocker_percent,
            static_cast<int32_t>(timer_get() - start));
}

void RandomMapMenu::ChangeTileSet(int32_t step) {
    const int32_t count = static_cast<int32_t>(m_library.GetCount());

    if (!FromOptions()) {
        if (!ConfirmDiscard()) {
            return;
        }

        BackToOptions();
    }

    m_tile_set = (m_tile_set + step + count) % count;

    Changed(true);
}

void RandomMapMenu::ChangeRow(int32_t row, int32_t step) {
    if (row != m_row) {
        m_row = row;
        Redraw();
    }

    /* the options make a new map: an edited or opened map is replaced after asking */
    if (!FromOptions()) {
        if (!ConfirmDiscard()) {
            return;
        }

        BackToOptions();

        if (!RowEnabled(row)) {
            Changed(true);

            return;
        }
    }

    if (!RowEnabled(row)) {
        return;
    }

    const auto cycle = [step](int32_t value, int32_t count) { return (value + step + count) % count; };

    /* sizes in steps of 8 tiles (112 is the original size), percentages in steps of 5 or 2 */
    const auto stepped = [step](int32_t value, int32_t size, int32_t low, int32_t high) {
        value = step > 0 ? (value / size + 1) * size : ((value + size - 1) / size - 1) * size;

        return std::clamp(value, low, high);
    };

    switch (row) {
        case RANDOM_MAP_ROW_TILE_SET: {
            ChangeTileSet(step);
        }
            return;

        case RANDOM_MAP_ROW_WIDTH: {
            m_settings.width = stepped(m_settings.width, 8, RandomMap::MinSize, RandomMap::MaxSize);
        } break;

        case RANDOM_MAP_ROW_HEIGHT: {
            m_settings.height = stepped(m_settings.height, 8, RandomMap::MinSize, RandomMap::MaxSize);
        } break;

        case RANDOM_MAP_ROW_SYMMETRY: {
            m_settings.symmetry = cycle(m_settings.symmetry, RandomMap::SYMMETRY_COUNT);
        } break;

        case RANDOM_MAP_ROW_STRENGTH: {
            m_settings.symmetry_level = cycle(m_settings.symmetry_level, RandomMap::LEVEL_COUNT);
        } break;

        case RANDOM_MAP_ROW_LAND: {
            m_settings.land_percent = stepped(m_settings.land_percent, 5, 0, 100);
        } break;

        case RANDOM_MAP_ROW_BORDER: {
            m_settings.border = cycle(m_settings.border, RandomMap::BORDER_COUNT);
        } break;

        case RANDOM_MAP_ROW_BLOBS: {
            m_settings.blobs = std::clamp(m_settings.blobs + step, 1, 40);
        } break;

        case RANDOM_MAP_ROW_ROCKS: {
            m_settings.blocker_percent = stepped(m_settings.blocker_percent, 2, 0, 40);
        } break;

        case RANDOM_MAP_ROW_SEED: {
            m_settings.seed = std::clamp<int64_t>(static_cast<int64_t>(m_settings.seed) + step, 1, 999999999);
            Changed(true);
        }
            return;
    }

    Changed();
}

void RandomMapMenu::StartNameEdit() {
    FinishEdit(true);

    m_name_background->Write(m_window);

    m_text_edit =
        new (std::nothrow) TextEdit(m_window, m_title_buffer, sizeof(m_title_buffer), ScaleX(m_name.bounds.ulx + 4),
                                    ScaleY(m_name.bounds.uly + 2), m_name.bounds.lrx - m_name.bounds.ulx - 8,
                                    m_name.bounds.lry - m_name.bounds.uly - 3, COLOR_GREEN, GNW_TEXT_FONT_5);

    m_text_edit->LoadBgImage();
    m_text_edit->SetEditedText(m_title_buffer);
    m_text_edit->DrawFullText();
    m_text_edit->EnterTextEditField();

    DrawDescription();
    win_draw(m_window->id);
}

void RandomMapMenu::StartSeedEdit() {
    FinishEdit(true);

    m_row = RANDOM_MAP_ROW_SEED;
    m_editing_seed = true;

    snprintf(m_seed_buffer, sizeof(m_seed_buffer), "%u", m_settings.seed);

    DrawOptions();

    const int32_t uly = RowUly(RANDOM_MAP_ROW_SEED);

    m_text_edit =
        new (std::nothrow) TextEdit(m_window, m_seed_buffer, 10, ScaleX(RandomMapMenu_DecreaseX + 2), ScaleY(uly + 2),
                                    RandomMapMenu_IncreaseX + RandomMapMenu_ArrowWidth - RandomMapMenu_DecreaseX - 4,
                                    RandomMapMenu_RowHeight - 9, COLOR_YELLOW, GNW_TEXT_FONT_5);

    m_text_edit->SetMode(TEXTEDIT_MODE_INT);
    m_text_edit->LoadBgImage();
    m_text_edit->SetEditedText(m_seed_buffer);
    m_text_edit->DrawFullText();
    m_text_edit->EnterTextEditField();

    DrawDescription();
    win_draw(m_window->id);
}

void RandomMapMenu::FinishEdit(bool accept) {
    if (!m_text_edit) {
        return;
    }

    if (accept) {
        m_text_edit->ProcessKeyPress(GNW_KB_KEY_RETURN);

    } else {
        m_text_edit->ProcessKeyPress(GNW_KB_KEY_ESCAPE);
    }

    delete m_text_edit;
    m_text_edit = nullptr;

    if (m_editing_seed) {
        m_editing_seed = false;

        const uint32_t seed =
            static_cast<uint32_t>(std::clamp(std::strtoll(m_seed_buffer, nullptr, 10), 1LL, 999999999LL));

        if (accept && seed != m_settings.seed) {
            m_settings.seed = seed;
            Changed(true);

            return;
        }

    } else {
        /* an emptied name goes back to the automatic one */
        std::string title = m_title_buffer;

        title.erase(0, title.find_first_not_of(' '));

        if (title.empty()) {
            m_title_custom = false;
            UpdateAutoTitle();

        } else if (accept) {
            m_title_custom = true;
        }
    }

    Redraw();
}

bool RandomMapMenu::ProcessEdit(int32_t key) {
    if (!m_text_edit) {
        return false;
    }

    if (key == GNW_KB_KEY_RETURN) {
        FinishEdit(true);

        return true;
    }

    if (key == GNW_KB_KEY_ESCAPE) {
        FinishEdit(false);

        return true;
    }

    /* also keeps the cursor blinking */
    if (m_text_edit->ProcessKeyPress(key)) {
        return true;
    }

    /* typed characters arrive as text input; their key codes must not reach the shortcuts (space is New Map) */
    if (key >= GNW_KB_KEY_SPACE && key < 256) {
        return true;
    }

    /* a click anywhere else takes the text and goes on to whatever was clicked */
    if (key > 0) {
        FinishEdit(true);
    }

    return false;
}

bool RandomMapMenu::Save(int32_t& world) {
    const auto folders = CustomMaps_GetFolders();

    if (folders.empty()) {
        return false;
    }

    /* the user's own maps folder (next to the settings file) comes first */
    const auto folder = folders.front();
    std::error_code ec;

    std::filesystem::create_directories(folder, ec);

    std::string title = m_title_buffer;

    title.erase(0, title.find_first_not_of(' '));
    title.erase(title.find_last_not_of(' ') + 1);

    if (title.empty()) {
        m_title_custom = false;
        UpdateAutoTitle();
        title = m_title_buffer;
    }

    std::filesystem::path path;
    nlohmann::ordered_json sidecar;

    /* an opened map keeps its name only when the player chose to replace it; saved games on it stop loading */
    if (!m_state.generated && title == m_state.open_title) {
        char text[600];

        snprintf(text, sizeof(text), _(dd53), m_state.open_path.filename().string().c_str());

        const bool replace = OKCancelMenu_Menu(text);

        Redraw();

        if (!replace) {
            return false;
        }

        path = m_state.open_path;

        /* keep the other keys of its description file, e.g. translations */
        auto sidecar_path = path;

        sidecar_path.replace_extension(".json");

        std::ifstream file(sidecar_path, std::ios::binary);

        if (file) {
            sidecar = nlohmann::ordered_json::parse(file, nullptr, false);

            if (!sidecar.is_object()) {
                sidecar = nlohmann::ordered_json::object();
            }
        }

    } else {
        /* never overwrite a map: saved games refer to maps by their contents */
        const std::string stem = RandomMap::FileStem(title);

        path = folder / (stem + ".WRL");

        for (int32_t i = 2; std::filesystem::exists(path, ec) ||
                            std::filesystem::exists(folder / (path.stem().string() + ".json"), ec);
             ++i) {
            path = folder / (stem + "_" + std::to_string(i) + ".WRL");
        }

        sidecar["title"] = title;
    }

    static const char* const world_types[] = {"snow", "crater", "green", "desert"};

    if (m_state.generated) {
        const char* symmetries[] = {_(dd0e), _(dd0f), _(dd10), _(dd11)};
        char description[400];

        snprintf(description, sizeof(description), _(dd32), static_cast<int32_t>(std::lround(m_report.land_percent)),
                 m_report.islands, m_report.lakes, static_cast<int32_t>(std::lround(m_report.blocker_percent)),
                 symmetries[m_settings.symmetry], m_settings.seed);

        sidecar["description"] = description;
        sidecar["world_type"] = world_types[std::clamp(TileSet().GetWorldType(), 0, 3)];
        sidecar["generator"] = {{"tile_set", TileSet().GetMaps()},
                                {"width", m_settings.width},
                                {"height", m_settings.height},
                                {"symmetry", m_settings.symmetry},
                                {"symmetry_level", m_settings.symmetry_level},
                                {"land_percent", m_settings.land_percent},
                                {"border", m_settings.border},
                                {"blobs", m_settings.blobs},
                                {"blocker_percent", m_settings.blocker_percent},
                                {"seed", m_settings.seed}};

    } else {
        if (!sidecar.contains("description")) {
            sidecar["description"] = m_state.open_description;
        }

        sidecar["world_type"] = world_types[std::clamp(m_state.world_type, 0, 3)];
    }

    if (m_state.edited) {
        sidecar["edited"] = true;
    }

    bool saved = m_map.Save(path);

    if (saved) {
        auto sidecar_path = path;

        sidecar_path.replace_extension(".json");

        std::ofstream file(sidecar_path, std::ios::binary | std::ios::trunc);

        file << sidecar.dump(1, '\t') << "\n";
        saved = static_cast<bool>(file);
    }

    if (!saved) {
        char text[600];

        snprintf(text, sizeof(text), _(dd34), folder.string().c_str());
        DialogMenu_Menu(text);

        return false;
    }

    SDL_Log("Random map: saved %s.", path.string().c_str());

    CustomMaps_Refresh();

    for (size_t i = 0; i < CustomMaps_GetCount(); ++i) {
        const auto map = CustomMaps_GetMap(i);

        if (std::filesystem::equivalent(map->path, path, ec)) {
            world = CUSTOM_MAPS_WORLD_BASE + static_cast<int32_t>(i);

            return true;
        }
    }

    return false;
}

bool RandomMapMenu::Run(int32_t& world) {
    bool event_release = false;

    while (!m_done && !m_cancel && m_request == RANDOM_MAP_REQUEST_NONE) {
        int32_t key = get_input();

        if (ProcessEdit(key)) {
            continue;
        }

        if (m_pending && timer_elapsed_time(m_pending_time) >= RandomMapMenu_RegenerateDelayMs) {
            mouse_hide();
            Regenerate();
            Redraw();
            mouse_show();
        }

        if (key <= 0) {
            continue;
        }

        if (key >= GNW_INPUT_PRESS && key < GNW_INPUT_PRESS + RANDOM_MAP_BUTTON_COUNT) {
            if (!event_release) {
                m_buttons[key - GNW_INPUT_PRESS]->PlaySound();
            }

            event_release = true;
            continue;
        }

        event_release = false;

        switch (key) {
            case GNW_KB_KEY_UP: {
                m_row = (m_row + RANDOM_MAP_ROW_COUNT - 1) % RANDOM_MAP_ROW_COUNT;
                Redraw();
            } break;

            case GNW_KB_KEY_DOWN: {
                m_row = (m_row + 1) % RANDOM_MAP_ROW_COUNT;
                Redraw();
            } break;

            case GNW_KB_KEY_LEFT: {
                ChangeRow(m_row, -1);
            } break;

            case GNW_KB_KEY_RIGHT: {
                ChangeRow(m_row, 1);
            } break;

            case GNW_KB_KEY_ESCAPE:
            case 1000 + RANDOM_MAP_BUTTON_CANCEL: {
                m_cancel = ConfirmDiscard();
            } break;

            case GNW_KB_KEY_SPACE:
            case 1000 + RANDOM_MAP_BUTTON_NEW_MAP: {
                if (!FromOptions()) {
                    if (!ConfirmDiscard()) {
                        break;
                    }

                    BackToOptions();
                }

                NewSeed();
                Changed();
            } break;

            case 'e':
            case 'E':
            case 1000 + RANDOM_MAP_BUTTON_EDIT: {
                if (!m_buttons[RANDOM_MAP_BUTTON_EDIT]) {
                    break;
                }

                if (m_pending) {
                    Regenerate();
                }

                if (m_have_map && m_tile_set >= 0) {
                    m_request = RANDOM_MAP_REQUEST_EDIT;

                } else if (m_tile_set < 0) {
                    DialogMenu_Menu(_(dd52));
                    Redraw();
                }
            } break;

            case 1000 + RANDOM_MAP_BUTTON_OPEN: {
                if (ConfirmDiscard()) {
                    m_request = RANDOM_MAP_REQUEST_OPEN;
                }
            } break;

            case GNW_KB_KEY_SHIFT_DIVIDE:
            case 1000 + RANDOM_MAP_BUTTON_HELP: {
                HelpMenu_Menu("RANDOM_MAP_SETUP", WINDOW_MAIN_WINDOW);
            } break;

            case 1000 + RANDOM_MAP_BUTTON_PREVIOUS_SET: {
                ChangeTileSet(-1);
            } break;

            case 1000 + RANDOM_MAP_BUTTON_NEXT_SET: {
                ChangeTileSet(1);
            } break;

            case 1000 + RANDOM_MAP_BUTTON_RANDOM_SEED: {
                m_row = RANDOM_MAP_ROW_SEED;

                if (!FromOptions()) {
                    if (!ConfirmDiscard()) {
                        break;
                    }

                    BackToOptions();
                }

                NewSeed();
                Changed(true);
            } break;

            case 1000 + RANDOM_MAP_BUTTON_SEED_VALUE: {
                m_row = RANDOM_MAP_ROW_SEED;

                if (!FromOptions()) {
                    if (!ConfirmDiscard()) {
                        break;
                    }

                    BackToOptions();
                }

                StartSeedEdit();
            } break;

            case 1000 + RANDOM_MAP_BUTTON_NAME: {
                StartNameEdit();
            } break;

            case GNW_KB_KEY_RETURN:
            case 1000 + RANDOM_MAP_BUTTON_DONE: {
                if (m_pending) {
                    Regenerate();
                    Redraw();
                }

                if (m_have_map && Save(world)) {
                    m_done = true;
                }
            } break;

            default: {
                if (key >= 1000 + RANDOM_MAP_BUTTON_ROW_0 && key < 1000 + RANDOM_MAP_BUTTON_DECREASE_0) {
                    m_row = key - (1000 + RANDOM_MAP_BUTTON_ROW_0);
                    Redraw();

                } else if (key >= 1000 + RANDOM_MAP_BUTTON_DECREASE_0 && key < 1000 + RANDOM_MAP_BUTTON_INCREASE_0) {
                    ChangeRow(key - (1000 + RANDOM_MAP_BUTTON_DECREASE_0), -1);

                } else if (key >= 1000 + RANDOM_MAP_BUTTON_INCREASE_0 && key < 1000 + RANDOM_MAP_BUTTON_COUNT) {
                    ChangeRow(key - (1000 + RANDOM_MAP_BUTTON_INCREASE_0), 1);
                }
            } break;
        }
    }

    SaveSettings();

    return m_done;
}

/* Makes \p map the screen's map, as an opened custom map. */
static bool RandomMapMenu_OpenMap(RandomMapState& state, const RandomMap::Library& library, const CustomMap* map) {
    std::ifstream file(map->path, std::ios::binary);
    const std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    RandomMap::Wrl wrl;

    if (!wrl.Parse(data)) {
        char text[600];

        snprintf(text, sizeof(text), _(dd58), map->file_name.c_str());
        DialogMenu_Menu(text);

        return false;
    }

    state.map = std::move(wrl);
    state.have_map = true;
    state.generated = false;
    state.edited = false;
    state.tile_set = library.FindByPalette(state.map.palette);
    state.world_type = map->world_type;
    state.open_path = map->path;
    state.open_title = map->title;
    state.open_description = map->description;
    state.title_custom = true;

    /* "Title (edited)", or "Title (edited 2)" etc. for a map that already is an edited copy */
    std::string base = map->title;
    int32_t copy = 1;
    const std::string suffix = std::string(" ") + _(dd5a);

    if (base.size() > suffix.size() && base.compare(base.size() - suffix.size(), suffix.size(), suffix) == 0) {
        base.erase(base.size() - suffix.size());
        copy = 2;

    } else if (const auto open = base.rfind(std::string(" (") + _(dd5b) + " ");
               open != std::string::npos && base.back() == ')') {
        const int32_t number = std::atoi(base.c_str() + open + 3 + strlen(_(dd5b)));

        if (number > 0) {
            base.erase(open);
            copy = number + 1;
        }
    }

    if (copy == 1) {
        snprintf(state.title, sizeof(state.title), _(dd56), base.c_str());

    } else {
        snprintf(state.title, sizeof(state.title), "%s (%s %i)", base.c_str(), _(dd5b), copy);
    }

    SDL_Log("Random map: opened %s (tile set %i) as \"%s\".", map->path.string().c_str(), state.tile_set, state.title);

    return true;
}

/* Runs the map editor on the screen's map; true if the map was changed. */
static bool RandomMapMenu_RunEditor(RandomMapState& state, const RandomMap::Library& library) {
    /* a fresh editor per visit; Cancel there leaves the map as it was */
    RandomMap::Editor editor(*library.Get(state.tile_set), state.map, SDL_rand(INT32_MAX));

    if (MapEditorMenu_Menu(editor, state.title) && editor.IsChanged()) {
        state.map = editor.Build();
        state.edited = true;

        return true;
    }

    return false;
}

static bool RandomMapMenu_Loop(int32_t& world, const RandomMap::Library& library, RandomMapState& state) {
    for (;;) {
        RandomMapRequest request;

        {
            RandomMapMenu menu(library, state);

            if (menu.Run(world)) {
                return true;
            }

            request = menu.GetRequest();
        }

        if (request == RANDOM_MAP_REQUEST_EDIT) {
            RandomMapMenu_RunEditor(state, library);

        } else if (request == RANDOM_MAP_REQUEST_OPEN) {
            int32_t custom_world{-1};

            if (CustomMapMenu_Pick(custom_world)) {
                RandomMapMenu_OpenMap(state, library, CustomMaps_GetMapByWorld(custom_world));
            }

        } else {
            return false;
        }
    }
}

bool RandomMapMenu_Menu(int32_t& world) {
    const auto library = RandomMapMenu_GetLibrary();

    if (!library) {
        DialogMenu_Menu(_(dd33));

        return false;
    }

    RandomMapState state;

    return RandomMapMenu_Loop(world, *library, state);
}

bool RandomMapMenu_EditMap(int32_t& world, int32_t custom_world) {
    const auto library = RandomMapMenu_GetLibrary();
    const auto map = CustomMaps_GetMapByWorld(custom_world);

    if (!library || !map) {
        DialogMenu_Menu(_(dd33));

        return false;
    }

    RandomMapState state;

    if (!RandomMapMenu_OpenMap(state, *library, map)) {
        return false;
    }

    if (state.tile_set < 0) {
        DialogMenu_Menu(_(dd59));

        return false;
    }

    /* straight into the editor; after Done the Random Map screen names and saves the map */
    if (!RandomMapMenu_RunEditor(state, *library)) {
        return false;
    }

    return RandomMapMenu_Loop(world, *library, state);
}
