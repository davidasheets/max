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


#ifndef FOGMEMORY_HPP
#define FOGMEMORY_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "point.hpp"
#include "resourcetable.hpp"

/* What the players of this computer remember of enemy buildings and mines that went out of their sight (items 322 and
 * 357, settings "fog_memory" and "fog_memory_mines"): a copy of what was last seen, one list for each team. This file
 * knows nothing of the game state, access.cpp brings the buildings and drawmap.cpp draws them.
 */

/* the teams that can have a list (PLAYER_TEAM_MAX of the game) */
constexpr int32_t FOGMEMORY_TEAM_COUNT = 9;

/* a remembered mine is drawn one shade grayer after each of these numbers of turns */
constexpr int32_t FOGMEMORY_FIRST_SHADE_TURNS = 10;
constexpr int32_t FOGMEMORY_SECOND_SHADE_TURNS = 25;

struct FogMark {
    ResourceID unit_type{INVALID_ID};
    /* the owner */
    int32_t team{0};
    /* the upper left square, and the squares covered in each direction */
    int32_t grid_x{0};
    int32_t grid_y{0};
    int32_t size{1};
    /* the turn in which it was last seen */
    int32_t turn{0};
    /* the pictures of the body, the turret (-1 for none) and the connectors */
    int32_t image{0};
    int32_t turret_image{-1};
    int32_t turret_x{0};
    int32_t turret_y{0};
    int32_t connector_image{0};
    int32_t connectors{0};
    /* the weapon, attack is 0 without one */
    int32_t attack{0};
    int32_t range{0};
    int32_t shots{0};

    auto operator<=>(const FogMark& other) const = default;

    [[nodiscard]] bool IsMine() const { return unit_type == LANDMINE || unit_type == SEAMINE; }

    [[nodiscard]] bool Covers(Point square) const {
        return square.x >= grid_x && square.x < grid_x + size && square.y >= grid_y && square.y < grid_y + size;
    }
};

void FogMemory_Clear();

/* \p team remembers the building; it takes the place of the marks on its squares. A mine can lie below a connector, so
 * mines and buildings do not replace each other.
 */
void FogMemory_Remember(int32_t team, const FogMark& mark);

/* \p team sees the square again: the mark on it goes, what is there now is on the map */
void FogMemory_Forget(int32_t team, Point square);

/* every team knows that \p owner lost all of its buildings */
void FogMemory_ForgetOwner(int32_t owner);

/* the mark of \p team on the square, nullptr for none; valid until the next change */
[[nodiscard]] const FogMark* FogMemory_Find(int32_t team, Point square);

/* the marks of \p team, in the order in which they were last seen */
[[nodiscard]] const std::vector<FogMark>& FogMemory_Get(int32_t team);

/* changes with every change of a list */
[[nodiscard]] uint32_t FogMemory_GetVersion();

/* how gray a mine is that was last seen in \p seen_turn: 0, 1 or 2 */
[[nodiscard]] int32_t FogMemory_GetShade(int32_t seen_turn, int32_t turn);

[[nodiscard]] std::string FogMemory_SaveState();

/* a damaged text or entry is left out, the list is empty then or holds the entries that are right */
void FogMemory_LoadState(const std::string& text);

#endif /* FOGMEMORY_HPP */
