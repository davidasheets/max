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

#include <algorithm>
#include <vector>

#include "color.h"
#include "colorpalette.hpp"
#include "drawmap.hpp"
#include "game_manager.hpp"
#include "gametest.hpp"
#include "gfx.hpp"
#include "resource_manager.hpp"
#include "sentryfire.hpp"
#include "settings.hpp"
#include "survey.hpp"
#include "window_manager.hpp"

/* What the marks on the map tell: the turns left on building sites and factories, and the styles of the survey numbers.
 */

namespace {

class BuildTurnsLeftTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        old_team = GameManager_PlayerTeam;
        GameManager_PlayerTeam = PLAYER_TEAM_RED;
    }

    void TearDown() override {
        GameManager_PlayerTeam = old_team;
        RealUnitsTest::TearDown();
    }

    /* a building that builds the type */
    static SmartPointer<UnitInfo> AddFactory(ResourceID factory_type, ResourceID unit_type, int32_t build_time,
                                             int32_t build_rate, uint16_t team = PLAYER_TEAM_RED) {
        SmartPointer<UnitInfo> factory = AddReal(factory_type, team, 1, 20, 20);
        SmartObjectArray<ResourceID> build_list;

        build_list.PushBack(&unit_type);
        factory->SetBuildList(build_list);
        factory->SetBuildRate(build_rate);
        factory->build_time = build_time;
        factory->SetOrder(ORDER_BUILD);
        factory->SetOrderState(ORDER_STATE_EXECUTING_ORDER);

        return factory;
    }

    uint8_t old_team;
};

/* the turns until the unit is there, counted as the start of a turn does (GameManager_SpawnNewUnits) */
int32_t CountTurns(int32_t build_time, int32_t build_rate) {
    int32_t turns = 1;

    for (; build_time > build_rate; build_time -= build_rate) {
        ++turns;
    }

    return turns;
}

TEST_F(BuildTurnsLeftTest, FactoriesTellWhenTheUnitIsReady) {
    for (const int32_t build_rate : {1, 2, 4}) {
        for (int32_t build_time = 1; build_time <= 13; ++build_time) {
            const auto factory = AddFactory(LANDPLT, TANK, build_time, build_rate);

            EXPECT_EQ(DrawMap_GetBuildTurnsLeft(factory.Get()), CountTurns(build_time, build_rate))
                << build_time << " at rate " << build_rate;
        }
    }
}

TEST_F(BuildTurnsLeftTest, EveryKindOfFactoryHasTheNumber) {
    EXPECT_EQ(DrawMap_GetBuildTurnsLeft(AddFactory(LIGHTPLT, SCOUT, 5, 1).Get()), 5);
    EXPECT_EQ(DrawMap_GetBuildTurnsLeft(AddFactory(LANDPLT, TANK, 5, 1).Get()), 5);
    EXPECT_EQ(DrawMap_GetBuildTurnsLeft(AddFactory(AIRPLT, FIGHTER, 5, 1).Get()), 5);
    EXPECT_EQ(DrawMap_GetBuildTurnsLeft(AddFactory(SHIPYARD, FASTBOAT, 5, 1).Get()), 5);
    EXPECT_EQ(DrawMap_GetBuildTurnsLeft(AddFactory(TRAINHAL, COMMANDO, 5, 1).Get()), 5);
}

TEST_F(BuildTurnsLeftTest, NothingToBuildOrFinishedHasNone) {
    const auto factory = AddFactory(LANDPLT, TANK, 0, 1);

    EXPECT_EQ(DrawMap_GetBuildTurnsLeft(factory.Get()), 0);

    factory->build_time = 5;
    factory->SetOrderState(ORDER_STATE_UNIT_READY);
    EXPECT_EQ(DrawMap_GetBuildTurnsLeft(factory.Get()), 0);

    factory->SetOrder(ORDER_AWAIT);
    factory->SetOrderState(ORDER_STATE_EXECUTING_ORDER);
    EXPECT_EQ(DrawMap_GetBuildTurnsLeft(factory.Get()), 0);

    EXPECT_EQ(DrawMap_GetBuildTurnsLeft(nullptr), 0);
}

TEST_F(BuildTurnsLeftTest, OtherPlayersFactoriesKeepTheirSecret) {
    EXPECT_EQ(DrawMap_GetBuildTurnsLeft(AddFactory(LANDPLT, TANK, 5, 1, PLAYER_TEAM_GREEN).Get()), 0);
}

TEST_F(BuildTurnsLeftTest, EngineersStillTellTheirs) {
    const auto engineer = AddReal(ENGINEER, PLAYER_TEAM_RED, 1, 10, 10);
    SmartObjectArray<ResourceID> build_list;
    ResourceID unit_type = ADUMP;

    build_list.PushBack(&unit_type);
    engineer->storage = 60;
    engineer->SetBuildList(build_list);
    engineer->SetBuildRate(1);
    engineer->build_time = 3;
    engineer->SetOrder(ORDER_BUILD);
    engineer->SetOrderState(ORDER_STATE_BUILD_IN_PROGRESS);

    EXPECT_EQ(DrawMap_GetBuildTurnsLeft(engineer.Get()), 3);
}

/* the turns stand in the lower right corner of a factory, not on its other squares */
TEST_F(BuildTurnsLeftTest, TheCornerOfAFactoryIsTaken) {
    const auto factory = AddFactory(LANDPLT, TANK, 5, 1);

    /* the middle of the four squares of a building */
    factory->x = 21 * GFX_MAP_TILE_SIZE;
    factory->y = 21 * GFX_MAP_TILE_SIZE;

    EXPECT_TRUE(DrawMap_HasCountdownInCorner(21, 21));
    EXPECT_FALSE(DrawMap_HasCountdownInCorner(20, 20));
    EXPECT_FALSE(DrawMap_HasCountdownInCorner(21, 20));
    EXPECT_FALSE(DrawMap_HasCountdownInCorner(22, 22));

    factory->build_time = 0;
    EXPECT_FALSE(DrawMap_HasCountdownInCorner(21, 21));
}

/* the marks of debris make room for a unit on it, but only for one that the player sees */
TEST_F(BuildTurnsLeftTest, DebrisMakesRoomForAUnitThatIsSeen) {
    const auto debris = AddReal(SMLRUBLE, PLAYER_TEAM_GREEN, 1, 10, 10);
    const auto beside = AddReal(SP_FLAK, PLAYER_TEAM_GREEN, 2, 11, 10);

    beside->SetVisibleToTeam(PLAYER_TEAM_RED, true);
    EXPECT_FALSE(DrawMap_IsUnitOnDebris(debris.Get()));

    const auto enemy = AddReal(SP_FLAK, PLAYER_TEAM_GREEN, 3, 10, 10);

    enemy->SetVisibleToTeam(PLAYER_TEAM_RED, false);
    EXPECT_FALSE(DrawMap_IsUnitOnDebris(debris.Get()));

    enemy->SetVisibleToTeam(PLAYER_TEAM_RED, true);
    EXPECT_TRUE(DrawMap_IsUnitOnDebris(debris.Get()));
}

TEST_F(GameTest, TheSurveyNumbersHaveThreeStyles) {
    EXPECT_EQ(Survey_GetNumberStyle(), SURVEY_NUMBERS_RING);

    Set("clear_survey_numbers", 0);
    EXPECT_EQ(Survey_GetNumberStyle(), SURVEY_NUMBERS_ORIGINAL);
    Set("clear_survey_numbers", 2);
    EXPECT_EQ(Survey_GetNumberStyle(), SURVEY_NUMBERS_CORNER);
    Set("clear_survey_numbers", 7);
    EXPECT_EQ(Survey_GetNumberStyle(), SURVEY_NUMBERS_CORNER);
    Set("clear_survey_numbers", -1);
    EXPECT_EQ(Survey_GetNumberStyle(), SURVEY_NUMBERS_ORIGINAL);
}

/* the settings and the Displays dialog have the same default colors, and the dialog offers each of them */
TEST_F(GameTest, TheDefaultColorsOfTheMarksAgree) {
    for (const auto& overlay : ColorPalette_Overlays) {
        EXPECT_EQ(ResourceManager_GetSettings()->GetNumericValue(overlay.setting_key, -1), overlay.default_color)
            << overlay.setting_key;
        EXPECT_NE(std::find(ColorPalette_Colors.begin(), ColorPalette_Colors.end(), overlay.default_color),
                  ColorPalette_Colors.end())
            << overlay.setting_key;
    }
}

class MapDrawingTest : public GameTest {
protected:
    static constexpr int32_t Size{40};
    static constexpr uint8_t Ground{7};
    static constexpr uint8_t Ring{99};

    void SetUp() override {
        GameTest::SetUp();
        old_width = WindowManager_MapWidth;
        old_height = WindowManager_MapHeight;
        WindowManager_MapWidth = Size;
        WindowManager_MapHeight = Size;
        window.buffer = pixels.data();
        window.width = Size;
    }

    void TearDown() override {
        WindowManager_MapWidth = old_width;
        WindowManager_MapHeight = old_height;
        GameTest::TearDown();
    }

    uint8_t At(int32_t x, int32_t y) const { return pixels[y * Size + x]; }

    std::vector<uint8_t> pixels = std::vector<uint8_t>(Size * Size, Ground);
    WindowInfo window{};
    int32_t old_width;
    int32_t old_height;
};

/* what stands on the square shows through the middle */
TEST_F(MapDrawingTest, TheRingIsOpenInside) {
    DrawMap_RenderRing(&window, 10, 10, 20, 2, Ring);

    for (int32_t i = 12; i < 28; ++i) {
        EXPECT_EQ(At(i, 20), Ground);
        EXPECT_EQ(At(20, i), Ground);
    }

    for (const int32_t i : {10, 11, 28, 29}) {
        EXPECT_EQ(At(i, 20), Ring);
        EXPECT_EQ(At(20, i), Ring);
    }

    EXPECT_EQ(At(10, 10), Ground);
    EXPECT_EQ(At(9, 20), Ground);
    EXPECT_EQ(At(30, 20), Ground);
}

/* a ring partly out of view does not write beside the map */
TEST_F(MapDrawingTest, TheRingIsCutOffAtTheEdges) {
    DrawMap_RenderRing(&window, -10, -10, 20, 2, Ring);
    DrawMap_RenderRing(&window, 30, 30, 20, 2, Ring);
    DrawMap_RenderRing(&window, -30, 5, 20, 2, Ring);
    DrawMap_RenderRing(&window, 5, 45, 20, 2, Ring);

    EXPECT_EQ(At(9, 0), Ring);
    EXPECT_EQ(At(0, 9), Ring);
    EXPECT_EQ(At(30, 39), Ring);
    EXPECT_EQ(At(39, 30), Ring);
    EXPECT_EQ(At(39, 9), Ground);
    EXPECT_EQ(At(20, 20), Ground);
    EXPECT_GT(std::count(pixels.begin(), pixels.end(), Ring), 0);
}

/* the number 1 is four pixels wide and five high, the box is one pixel larger on each side */
TEST_F(MapDrawingTest, TheBoxIsOnePixelLargerThanTheNumber) {
    DrawMap_RenderCornerNumber(&window, 1, 30, 30, 1, Ring, true, Rect{0, 0, Size, Size});

    int32_t digit_pixels = 0;

    for (int32_t y = 0; y < Size; ++y) {
        for (int32_t x = 0; x < Size; ++x) {
            if (x >= 25 && x < 31 && y >= 24 && y < 31) {
                EXPECT_NE(At(x, y), Ground) << x << "," << y;
                digit_pixels += At(x, y) == Ring;

            } else {
                EXPECT_EQ(At(x, y), Ground) << x << "," << y;
            }
        }
    }

    EXPECT_EQ(digit_pixels, 8);
}

TEST_F(MapDrawingTest, TheNumberStaysInsideTheClip) {
    DrawMap_RenderCornerNumber(&window, 16, 30, 30, 2, Ring, true, Rect{20, 25, 28, 40});
    DrawMap_RenderCornerNumber(&window, 16, 3, 3, 2, Ring, true, Rect{-9, -9, 0, 0});

    for (int32_t y = 0; y < Size; ++y) {
        for (int32_t x = 0; x < Size; ++x) {
            if (x < 20 || x >= 28 || y < 25) {
                EXPECT_EQ(At(x, y), Ground) << x << "," << y;
            }
        }
    }
}

/* the letters of the sentry badge: the U of a turret, its normal state, only when it is asked for */
using SentryLetterTest = BuildTurnsLeftTest;

TEST_F(SentryLetterTest, OnlyTheUOfTurretsCanBeLeftOut) {
    const auto turret = AddReal(GUNTURRT, PLAYER_TEAM_RED, 1, 20, 20);
    const auto tank = AddReal(TANK, PLAYER_TEAM_RED, 2, 24, 20);

    for (UnitInfo* const unit : {turret.Get(), tank.Get()}) {
        const bool is_turret = unit == turret.Get();

        SentryFire_SetMode(unit, SENTRY_MODE_UNITS, false);
        ASSERT_TRUE(unit->IsOnSentry());
        EXPECT_EQ(DrawMap_GetSentryLetters(unit, true), "U");
        EXPECT_EQ(DrawMap_GetSentryLetters(unit, false), is_turret ? "" : "U");

        for (const bool has_turret_u : {false, true}) {
            SentryFire_SetMode(unit, SENTRY_MODE_BUILDINGS, false);
            EXPECT_EQ(DrawMap_GetSentryLetters(unit, has_turret_u), "B");
            SentryFire_SetMode(unit, SENTRY_MODE_BOTH, false);
            EXPECT_EQ(DrawMap_GetSentryLetters(unit, has_turret_u), "UB");
        }
    }
}

TEST_F(SentryLetterTest, NoLetterForOthersAndOffSentry) {
    const auto enemy = AddReal(TANK, PLAYER_TEAM_GREEN, 1, 20, 20);
    const auto tank = AddReal(TANK, PLAYER_TEAM_RED, 1, 24, 20);

    enemy->SetSentry(true);
    EXPECT_EQ(DrawMap_GetSentryLetters(enemy.Get(), true), "");

    tank->SetSentry(false);
    EXPECT_EQ(DrawMap_GetSentryLetters(tank.Get(), true), "");
}

/* the badge of a full store stays in the lower left corner of its square, at every zoom and next to storage bars */
TEST_F(MapDrawingTest, TheFullBadgeStaysInItsCorner) {
    for (int32_t square = 16; square <= 32; ++square) {
        for (const int32_t inset : {0, 5, 30}) {
            std::fill(pixels.begin(), pixels.end(), Ground);
            DrawMap_RenderFullBadge(&window, 4, 4, square, inset, Ring, Rect{0, 0, Size, Size});

            int32_t top = Size;
            int32_t letter_pixels = 0;

            for (int32_t y = 0; y < Size; ++y) {
                for (int32_t x = 0; x < Size; ++x) {
                    if (At(x, y) != Ground) {
                        EXPECT_TRUE(x >= 4 && x < 4 + square && y >= 4 && y < 4 + square)
                            << square << " " << inset << " " << x << "," << y;
                        top = std::min(top, y);
                        letter_pixels += At(x, y) == Ring;
                    }
                }
            }

            EXPECT_LE(4 + square - top, 11) << square;
            EXPECT_GT(letter_pixels, 40) << square;
        }
    }
}

TEST_F(MapDrawingTest, TheFullBadgeHasAFrameAndIsClipped) {
    DrawMap_RenderFullBadge(&window, 0, 0, 32, 0, Ring, Rect{0, 0, 20, Size});

    /* the frame starts two pixels from the corner, the F two pixels further in */
    EXPECT_EQ(At(1, 29), Ground);
    EXPECT_EQ(At(2, 29), Ring);
    EXPECT_EQ(At(2, 21), Ring);
    EXPECT_EQ(At(2, 20), Ground);
    EXPECT_EQ(At(3, 28), COLOR_BLACK);
    EXPECT_EQ(At(4, 23), Ring);
    EXPECT_EQ(At(19, 29), Ring);
    EXPECT_EQ(At(20, 29), Ground);
}

/* the ring in the middle of the square is open, the number is in the corner */
TEST_F(MapDrawingTest, TheCornerStyleLeavesTheMiddleOpen) {
    const auto old_scaling = Gfx_MapScalingFactor;
    const auto old_ulx = Gfx_MapWindowUlx;
    const auto old_uly = Gfx_MapWindowUly;

    /* squares of 32 pixels */
    Gfx_MapScalingFactor = 2 * GFX_SCALE_DENOMINATOR;
    Gfx_MapWindowUlx = 0;
    Gfx_MapWindowUly = 0;

    DrawMap_RenderSurveyCornerNumber(&window, 0, 0, 1, Ring);

    Gfx_MapScalingFactor = old_scaling;
    Gfx_MapWindowUlx = old_ulx;
    Gfx_MapWindowUly = old_uly;

    /* the ring is 19 pixels wide and starts at 6 */
    for (int32_t i = 7; i < 24; ++i) {
        EXPECT_EQ(At(i, 15), Ground) << i;
        EXPECT_EQ(At(15, i), Ground) << i;
    }

    EXPECT_EQ(At(6, 15), Ring);
    EXPECT_EQ(At(24, 15), Ring);

    /* the lower line of the 1 ends three pixels before the corner of the square */
    EXPECT_EQ(At(28, 28), Ring);
    EXPECT_EQ(At(29, 29), COLOR_BLACK);
    EXPECT_EQ(At(30, 30), Ground);
}

}  // namespace
