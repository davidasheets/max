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

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "eventspanel.hpp"
#include "fontwidths.hpp"
#include "gametest.hpp"
#include "resource_manager.hpp"
#include "text.h"
#include "topbar.hpp"
#include "window_manager.hpp"

namespace {

struct ScreenSize {
    int32_t width;
    int32_t height;
};

/* the picture that the game draws has the height of the settings, 480 at least, and the sides of the display */
constexpr ScreenSize ScreenSizes[]{{640, 480},  {720, 480},  {768, 480},   {854, 480},   {1120, 480},
                                   {800, 600},  {1024, 768}, {1280, 720},  {1280, 960},  {1280, 1024},
                                   {1440, 1080}, {1920, 1080}, {1920, 1200}, {2560, 1080}, {3840, 2160}};

/* Hungarian shows the English texts where it has none yet */
constexpr const char* Languages[]{"en-US", "fr-FR", "de-DE", "it-IT", "es-ES", "ru-RU", "hu-HU"};

int32_t GetHeight() { return 10; }

class ScreenLayoutTest : public GameTest {
protected:
    text_width_func old_width{Text_GetWidth};
    text_height_func old_height{Text_GetHeight};
    std::string old_locale{ResourceManager_GetSystemLocale()};
    int32_t old_map_width{WindowManager_MapWidth};
    int32_t old_map_height{WindowManager_MapHeight};
    std::vector<uint8_t> screen;
    std::string name;

    void SetUp() override {
        GameTest::SetUp();
        LoadGameData();

        /* the small capitals of the buttons */
        FontWidths_Load("FONT2.sfd", 9);
        Text_GetWidth = FontWidths_GetWidth;
        Text_GetHeight = GetHeight;
    }

    void TearDown() override {
        static std::vector<uint8_t> original_screen(640 * 480);

        WindowManager_PlaceWindows(0, original_screen.data(), 640, 480);
        WindowManager_MapWidth = old_map_width;
        WindowManager_MapHeight = old_map_height;
        Text_GetWidth = old_width;
        Text_GetHeight = old_height;
        ResourceManager_SetSystemLocale(old_locale);
        LoadGameData();
        GameTest::TearDown();
    }

    void Place(const ScreenSize& size, const char* language) {
        name = std::to_string(size.width) + "x" + std::to_string(size.height) + " " + language;
        screen.assign(static_cast<size_t>(size.width) * size.height, 0);

        WindowManager_PlaceWindows(0, screen.data(), size.width, size.height);
        TopBar_PlaceButtons();
    }

    static Rect GetRect(uint8_t id) { return WindowManager_GetWindow(id)->window; }
};

void ExpectInside(const Rect& inner, const Rect& outer, const std::string& name) {
    EXPECT_LE(inner.ulx, inner.lrx) << name;
    EXPECT_LE(inner.uly, inner.lry) << name;
    EXPECT_GE(inner.ulx, outer.ulx) << name;
    EXPECT_GE(inner.uly, outer.uly) << name;
    EXPECT_LE(inner.lrx, outer.lrx) << name;
    EXPECT_LE(inner.lry, outer.lry) << name;
}

}  // namespace

TEST_F(ScreenLayoutTest, WindowsAreOnTheScreen) {
    for (const auto& size : ScreenSizes) {
        Place(size, "en-US");

        for (int32_t id = 0; id < WINDOW_COUNT; ++id) {
            /* these two get their places when they open */
            if (id != WINDOW_POPUP_BUTTONS && id != WINDOW_MESSAGE_BOX) {
                ExpectInside(GetRect(id), {0, 0, size.width - 1, size.height - 1},
                             name + " window " + std::to_string(id));
            }
        }
    }
}

TEST_F(ScreenLayoutTest, TopBarHasRoomForAllButtons) {
    /* from the left to the right */
    constexpr uint8_t bar[]{WINDOW_FILES_BUTTON,    WINDOW_PREFS_BUTTON,         WINDOW_WATCH_AI_BUTTON,
                            WINDOW_FAST_AI_BUTTON,  WINDOW_MOVE_UNITS_BUTTON,    WINDOW_CHECKLIST_BUTTON,
                            WINDOW_BEHAVIOR_BUTTON, WINDOW_EVENTS_BUTTON,        WINDOW_ENDTURN_BUTTON,
                            WINDOW_TURN_COUNTER_DISPLAY, WINDOW_TURN_TIMER_DISPLAY};

    for (const char* const language : Languages) {
        ResourceManager_SetSystemLocale(language);
        LoadGameData();

        for (const auto& size : ScreenSizes) {
            Place(size, language);

            for (size_t i = 1; i < std::size(bar); ++i) {
                EXPECT_GT(GetRect(bar[i]).ulx, GetRect(bar[i - 1]).lrx + 1) << name << " button " << i;
            }

            /* the left panel ends where the map begins */
            EXPECT_GE(GetRect(WINDOW_WATCH_AI_BUTTON).ulx, GetRect(WINDOW_MAIN_MAP).ulx) << name;

            for (int32_t slot = 0; slot < TOP_BAR_SLOT_COUNT; ++slot) {
                const Rect rect = GetRect(TopBar_GetWindowId(slot));
                const char* const caption = TopBar_GetCaption(slot);

                EXPECT_STRNE(caption, "") << name;
                EXPECT_LE(FontWidths_GetWidth(caption) + TOP_BAR_CAPTION_MARGIN, rect.lrx - rect.ulx + 1)
                    << name << " " << caption;
                EXPECT_EQ(rect.uly, GetRect(WINDOW_ENDTURN_BUTTON).uly) << name;
            }
        }
    }
}

TEST_F(ScreenLayoutTest, WideWindowsShowTheWholeCaptions) {
    for (const char* const language : Languages) {
        ResourceManager_SetSystemLocale(language);
        LoadGameData();

        Place({854, 480}, language);

        EXPECT_STREQ(TopBar_GetCaption(TOP_BAR_MOVE), _(dddf)) << name;
        EXPECT_STREQ(TopBar_GetCaption(TOP_BAR_TASKS), _(dde6)) << name;
        EXPECT_STREQ(TopBar_GetCaption(TOP_BAR_BEHAVIOR), _(df3c)) << name;
        EXPECT_STREQ(TopBar_GetCaption(TOP_BAR_EVENTS), _(e2fc)) << name;

        /* Events is beside End Turn, the others stay at the left */
        EXPECT_LE(GetRect(WINDOW_ENDTURN_BUTTON).ulx - GetRect(WINDOW_EVENTS_BUTTON).lrx, 6) << name;
        EXPECT_GT(GetRect(WINDOW_EVENTS_BUTTON).ulx - GetRect(WINDOW_BEHAVIOR_BUTTON).lrx, 40) << name;
    }

    /* the English ones fit into the narrowest window too */
    ResourceManager_SetSystemLocale("en-US");
    LoadGameData();
    Place({640, 480}, "en-US");

    EXPECT_STREQ(TopBar_GetCaption(TOP_BAR_BEHAVIOR), _(df3c));
}

TEST_F(ScreenLayoutTest, EventsPanelIsOnTheMap) {
    for (const auto& size : ScreenSizes) {
        Place(size, "en-US");

        for (const int32_t lines : {0, 8, 30, 1000}) {
            const Rect place = EventsPanel_GetPlace(lines);
            const std::string text = name + " lines " + std::to_string(lines);

            ExpectInside(place, GetRect(WINDOW_MAIN_MAP), text);
            EXPECT_GT(place.uly, GetRect(WINDOW_EVENTS_BUTTON).lry) << text;
            /* some of the map stays free */
            EXPECT_GT(place.ulx - GetRect(WINDOW_MAIN_MAP).ulx, place.lrx - place.ulx) << text;
        }

        /* a longer list makes the panel higher */
        EXPECT_GT(EventsPanel_GetPlace(12).lry, EventsPanel_GetPlace(0).lry) << name;
    }
}
