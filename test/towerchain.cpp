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

#include "towerchain.hpp"

#include <gtest/gtest.h>

#include <algorithm>

namespace {

constexpr TowerChainRules Rules{8, 80, 3 * TOWERCHAIN_STEP};

/* open, seen ground without enemies */
TowerChainGrid MakeGrid(int32_t width, int32_t height) {
    TowerChainGrid grid(width, height);

    for (auto& cell : grid.cells) {
        cell = TOWERCHAIN_PASSABLE | TOWERCHAIN_BUILDABLE | TOWERCHAIN_SEEN;
    }

    return grid;
}

/* a connected turret at the left with a cover of 11 squares, the enemy at the right */
struct Scene {
    TowerChainGrid grid{MakeGrid(60, 30)};
    std::vector<TowerChainCover> covers{{Point(10, 15), 11}};
    Point target{50, 15};
    TowerChainSite site;
    Point look_at;

    Scene() {
        grid.Set(10, 15, TOWERCHAIN_CONNECTED);
        grid.Clear(10, 15, TOWERCHAIN_BUILDABLE);
    }

    TowerChainSearch Find() {
        return TowerChain_FindSite(grid, covers, TowerChain_GetDistances(grid, {target}), Rules, site, look_at);
    }
};

}  // namespace

TEST(TowerChain, NextTurretStandsAtTheEdgeOfTheCoverTowardTheEnemy) {
    Scene setup;

    ASSERT_EQ(setup.Find(), TOWERCHAIN_SEARCH_FOUND);

    const int32_t dx = setup.site.turret.x - 10;
    const int32_t dy = setup.site.turret.y - 15;

    EXPECT_GE(dx, 9);
    EXPECT_LE(dx * dx + dy * dy, 10 * 10);
}

TEST(TowerChain, RouteLeadsFromTheConnectedEndToTheTurret) {
    Scene setup;

    ASSERT_EQ(setup.Find(), TOWERCHAIN_SEARCH_FOUND);

    const std::vector<Point>& route = setup.site.route;
    const auto distance = [](Point a, Point b) { return std::abs(a.x - b.x) + std::abs(a.y - b.y); };

    ASSERT_FALSE(route.empty());
    EXPECT_EQ(distance(route.front(), Point(10, 15)), 1);
    EXPECT_EQ(distance(route.back(), setup.site.turret), 1);
    EXPECT_EQ(static_cast<int32_t>(route.size()), distance(Point(10, 15), setup.site.turret) - 1);

    for (size_t i = 1; i < route.size(); ++i) {
        EXPECT_EQ(distance(route[i - 1], route[i]), 1);
    }

    /* the rest of the block stays free for its towers */
    for (const Point& square : route) {
        EXPECT_FALSE(square.x >= setup.site.block.x && square.x <= setup.site.block.x + 1 &&
                     square.y >= setup.site.block.y && square.y <= setup.site.block.y + 1);
    }
}

TEST(TowerChain, RouteUsesLinksThatStand) {
    TowerChainGrid grid = MakeGrid(30, 10);
    std::vector<Point> route;

    grid.Set(2, 5, TOWERCHAIN_CONNECTED);

    for (int32_t x = 3; x < 20; ++x) {
        if (x != 9) {
            grid.Clear(x, 5, TOWERCHAIN_BUILDABLE);
            grid.Set(x, 5, TOWERCHAIN_LINK);
        }
    }

    ASSERT_TRUE(TowerChain_FindRoute(grid, Point(20, 5), Point(20, 5), route));
    ASSERT_EQ(route.size(), 1u);
    EXPECT_EQ(route[0], Point(9, 5));

    grid.Set(9, 5, TOWERCHAIN_LINK);

    ASSERT_TRUE(TowerChain_FindRoute(grid, Point(20, 5), Point(20, 5), route));
    EXPECT_TRUE(route.empty());
}

TEST(TowerChain, NoRouteOverWaterOrThroughDanger) {
    TowerChainGrid grid = MakeGrid(30, 10);
    std::vector<Point> route;

    grid.Set(2, 5, TOWERCHAIN_CONNECTED);

    for (int32_t y = 0; y < 10; ++y) {
        grid.Clear(10, y, TOWERCHAIN_BUILDABLE);
    }

    EXPECT_FALSE(TowerChain_FindRoute(grid, Point(20, 5), Point(20, 5), route));

    grid.Set(10, 8, TOWERCHAIN_BUILDABLE);
    EXPECT_TRUE(TowerChain_FindRoute(grid, Point(20, 5), Point(20, 5), route));

    grid.Set(10, 8, TOWERCHAIN_DANGER);
    EXPECT_FALSE(TowerChain_FindRoute(grid, Point(20, 5), Point(20, 5), route));
}

TEST(TowerChain, NoTowerWhereTheGroundAheadIsNotInView) {
    Scene setup;

    /* nothing beyond column 14 was seen: the sites at the edge lack the view */
    for (int32_t y = 0; y < setup.grid.height; ++y) {
        for (int32_t x = 15; x < setup.grid.width; ++x) {
            setup.grid.Clear(x, y, TOWERCHAIN_SEEN);
        }
    }

    EXPECT_EQ(setup.Find(), TOWERCHAIN_SEARCH_NO_VIEW);
    EXPECT_GE(setup.look_at.x, 19);

    /* a shorter step is taken when the view allows no more */
    for (int32_t y = 0; y < setup.grid.height; ++y) {
        for (int32_t x = 15; x < 21; ++x) {
            setup.grid.Set(x, y, TOWERCHAIN_SEEN);
        }
    }

    ASSERT_EQ(setup.Find(), TOWERCHAIN_SEARCH_FOUND);
    EXPECT_LT(setup.site.turret.x, 19);
    EXPECT_GE(setup.site.turret.x, 13);
}

TEST(TowerChain, StopsAtTheReachOfAKnownEnemy) {
    Scene setup;

    for (int32_t y = 0; y < setup.grid.height; ++y) {
        for (int32_t x = 12; x < setup.grid.width; ++x) {
            setup.grid.Set(x, y, TOWERCHAIN_DANGER);
        }
    }

    EXPECT_EQ(setup.Find(), TOWERCHAIN_SEARCH_NO_SITE);
}

/* the table of docs/plans/ai-range.md: an engineer with a load of 40 */
TEST(TowerChain, PriceOfATowerBySpeed) {
    const auto expect = [](int32_t turns, int32_t rate, int32_t expected_turns, int32_t expected_raw) {
        const TowerChainPrice price = TowerChain_GetPrice(turns, rate, 40);

        EXPECT_EQ(price.turns, expected_turns) << turns << " turns at x" << rate;
        EXPECT_EQ(price.raw, expected_raw) << turns << " turns at x" << rate;
    };

    /* missile turret and radar: the load is too small for x4 */
    expect(12, 1, 12, 24);
    expect(12, 2, 8, 40);
    expect(12, 4, 8, 40);
    expect(9, 1, 9, 18);
    expect(9, 2, 5, 34);
    expect(9, 4, 5, 34);
    /* a cheaper radar */
    expect(8, 4, 3, 40);
    /* anti-air and gun turret */
    expect(6, 2, 3, 24);
    expect(6, 4, 2, 32);
    expect(4, 2, 2, 16);
    expect(4, 4, 1, 24);
}

TEST(TowerChain, PriceStaysWithinTheLoad) {
    for (int32_t turns = 1; turns <= 20; ++turns) {
        for (int32_t load = 0; load <= 60; ++load) {
            for (const int32_t rate : {2, 4}) {
                const TowerChainPrice price = TowerChain_GetPrice(turns, rate, load);

                EXPECT_LE(price.raw, std::max(load, 2 * turns));
                EXPECT_GE(price.turns, (turns + rate - 1) / rate);
                EXPECT_LE(price.turns, turns);
            }
        }
    }
}

TEST(TowerChain, NoSiteWithoutAWayOverLand) {
    Scene setup;

    for (int32_t y = 0; y < setup.grid.height; ++y) {
        setup.grid.Clear(30, y, TOWERCHAIN_PASSABLE | TOWERCHAIN_BUILDABLE);
    }

    EXPECT_EQ(setup.Find(), TOWERCHAIN_SEARCH_NO_SITE);
}

TEST(TowerChain, SiteNeedsARouteToTheBase) {
    Scene setup;

    for (int32_t y = 0; y < setup.grid.height; ++y) {
        setup.grid.Clear(12, y, TOWERCHAIN_BUILDABLE);
    }

    EXPECT_EQ(setup.Find(), TOWERCHAIN_SEARCH_NO_ROUTE);
}
