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

#include <map>
#include <string>

#include "fillarrival.hpp"
#include "gametest.hpp"
#include "resource_manager.hpp"
#include "units_manager.hpp"

/* Which buttons the menu of a unit puts into which group in the colored styles, and which go into a sub-menu. */

namespace {

class UnitMenusTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        UnitsManager_InitPopupMenus();
        Set("follow_button", 1);
        Set("fill_on_arrival", FILL_ON_ARRIVAL_CHOSEN);
    }

    /* the buttons of the unit by what is written on them in the style */
    static std::map<std::string, UnitMenuEntry> GetMenu(UnitInfo* unit, UnitMenuStyle style) {
        std::map<std::string, UnitMenuEntry> result;
        struct PopupButtons buttons;

        /* gives the unit the menu of its type */
        unit->Init();
        buttons.popup_count = 0;
        UnitsManager_InitPopup(unit, &buttons);

        for (int32_t i = 0; i < buttons.popup_count; ++i) {
            result[UnitsManager_GetPopupCaption(unit, &buttons, i, style)] =
                UnitsManager_GetPopupEntry(unit, &buttons, i);
        }

        return result;
    }

    static void ExpectEntry(const std::map<std::string, UnitMenuEntry>& menu, const char* caption, UnitMenuGroup group,
                            bool folds) {
        const auto it = menu.find(caption);

        ASSERT_NE(it, menu.end()) << caption;
        EXPECT_EQ(it->second.group, group) << caption;
        EXPECT_EQ(it->second.folds, folds) << caption;
    }
};

TEST_F(UnitMenusTest, Engineer) {
    const auto engineer = AddReal(ENGINEER, PLAYER_TEAM_RED, 1, 20, 20);
    const auto menu = GetMenu(engineer.Get(), UNITMENU_STYLE_SUBMENUS);

    ExpectEntry(menu, _(b3ef), UNITMENU_GROUP_WORK, false);
    ExpectEntry(menu, _(886b), UNITMENU_GROUP_CARGO, true);
    ExpectEntry(menu, _(e2d5), UNITMENU_GROUP_CARGO, true); /* Auto is Refill */
    ExpectEntry(menu, _(e08d), UNITMENU_GROUP_JOIN, true);
    ExpectEntry(menu, _(dde7), UNITMENU_GROUP_JOIN, true);
    ExpectEntry(menu, _(e2d6), UNITMENU_GROUP_STATE, false); /* Sentry is Park */
    ExpectEntry(menu, _(2b7d), UNITMENU_GROUP_STATE, false);
}

TEST_F(UnitMenusTest, TheOriginalStyleKeepsTheNames) {
    const auto engineer = AddReal(ENGINEER, PLAYER_TEAM_RED, 1, 20, 20);
    const auto menu = GetMenu(engineer.Get(), UNITMENU_STYLE_PLAIN);

    EXPECT_TRUE(menu.contains(_(0286)));
    EXPECT_TRUE(menu.contains(_(524e)));
    EXPECT_FALSE(menu.contains(_(e2d5)));
    EXPECT_FALSE(menu.contains(_(e2d6)));
}

TEST_F(UnitMenusTest, ArmedUnitsStayOnSentry) {
    const auto tank = AddReal(TANK, PLAYER_TEAM_RED, 1, 20, 20);
    const auto menu = GetMenu(tank.Get(), UNITMENU_STYLE_SUBMENUS);

    ExpectEntry(menu, _(e183), UNITMENU_GROUP_WORK, false);
    ExpectEntry(menu, _(524e), UNITMENU_GROUP_STATE, false);
    EXPECT_FALSE(menu.contains(_(e2d6)));
}

TEST_F(UnitMenusTest, LoadStaysInTheMenuOfATransport) {
    const auto transport = AddReal(AIRTRANS, PLAYER_TEAM_RED, 1, 20, 20);
    const auto menu = GetMenu(transport.Get(), UNITMENU_STYLE_SUBMENUS);

    ExpectEntry(menu, _(8452), UNITMENU_GROUP_WORK, false);
    ExpectEntry(menu, _(e08d), UNITMENU_GROUP_JOIN, true);
    ExpectEntry(menu, _(dde7), UNITMENU_GROUP_JOIN, true);
}

TEST_F(UnitMenusTest, AutoOpensItsOwnSubMenu) {
    const auto surveyor = AddReal(SURVEYOR, PLAYER_TEAM_RED, 1, 20, 20);
    const auto menu = GetMenu(surveyor.Get(), UNITMENU_STYLE_SUBMENUS);

    ExpectEntry(menu, _(0286), UNITMENU_GROUP_WORK, false);
    EXPECT_TRUE(menu.at(_(0286)).opens_menu);
    EXPECT_FALSE(menu.at(_(e2d6)).opens_menu);
}

}  // namespace
