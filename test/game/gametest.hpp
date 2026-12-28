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

#ifndef GAMETEST_HPP
#define GAMETEST_HPP

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "enums.hpp"
#include "point.hpp"
#include "smartpointer.hpp"
#include "unitinfo.hpp"

/* The base of the tests that use the game itself (max_game_tests): settings at their defaults in an empty folder of
 * their own, a single player custom game of the red player against green computer players on a map of 64 x 64 squares
 * (without terrain), no units.
 */
class GameTest : public ::testing::Test {
protected:
    void SetUp() override;
    void TearDown() override;

    /* a unit that waits for orders on the square, not in any list */
    static SmartPointer<UnitInfo> MakeUnit(ResourceID unit_type, uint16_t team, uint32_t id, int32_t grid_x = 10,
                                           int32_t grid_y = 10);

    /* the same in the list of the land and sea units */
    static SmartPointer<UnitInfo> AddUnit(ResourceID unit_type, uint16_t team, uint32_t id, int32_t grid_x = 10,
                                          int32_t grid_y = 10);

    /* a building of the team on the square, in the list of the buildings */
    static SmartPointer<UnitInfo> AddBuilding(ResourceID unit_type, uint16_t team, uint32_t id, int32_t grid_x = 20,
                                              int32_t grid_y = 20);

    static void Set(const std::string& setting, int32_t value);

    /* unit names, texts, schemas and the rules of a custom game, for the tests that need them (takes a moment) */
    static void LoadGameData();

    std::filesystem::path folder;

private:
    Point old_map_size;
};

/* The base of the tests that need what the units can really do: every team has the unit values of the game without clan
 * and upgrades, and a unit has its flags and stands on its square.
 */
class RealUnitsTest : public GameTest {
protected:
    void SetUp() override;
    void TearDown() override;

    /* a unit or building with full hits, shots and ammunition in the list of its kind; its cargo space is empty */
    static SmartPointer<UnitInfo> AddReal(ResourceID unit_type, uint16_t team, uint32_t id, int32_t grid_x,
                                          int32_t grid_y);

    /* the team sees the unit */
    static void Show(UnitInfo& unit, uint16_t team = PLAYER_TEAM_RED);

    /* new values of a type for units built or upgraded from now on */
    static void Improve(ResourceID unit_type, uint16_t team, char attribute, int32_t value);
};

#endif /* GAMETEST_HPP */
