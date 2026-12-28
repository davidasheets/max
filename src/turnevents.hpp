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


#ifndef TURNEVENTS_HPP
#define TURNEVENTS_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "resourcetable.hpp"

/* The events of the events panel (issue 8 on GitHub, eventspanel.cpp): what happened to a team since it ended its last
 * turn, one list for each team, saved with the game. An event keeps the type, number and square of its unit and not the
 * unit, so that it stays when the unit is gone and tells nothing new about an enemy. This file knows nothing of the
 * game state.
 */

/* the teams that can have a list (PLAYER_TEAM_MAX of the game) */
constexpr int32_t TURNEVENTS_TEAM_COUNT = 9;

/* the oldest events of a team go when there are more */
constexpr size_t TURNEVENTS_MAX_COUNT = 500;

/* the values are saved, new kinds go to the end */
enum TurnEventKind : int32_t {
    /* a unit or building of the team was destroyed or captured */
    TURN_EVENT_LOST,
    /* a unit or building of the team was hit or disabled */
    TURN_EVENT_ATTACKED,
    /* an enemy unit came into sight */
    TURN_EVENT_SPOTTED,
    /* an enemy unit that the team saw when it fired at it */
    TURN_EVENT_ATTACKER,
    /* an enemy unit or building that the team saw and destroyed */
    TURN_EVENT_DESTROYED,
    TURN_EVENT_KIND_COUNT
};

constexpr int32_t TURN_EVENT_MASK_ALL = (1 << TURN_EVENT_KIND_COUNT) - 1;

struct TurnEvent {
    TurnEventKind kind{TURN_EVENT_LOST};
    ResourceID unit_type{INVALID_ID};
    /* the id of the unit in the game and its number in its name */
    int32_t unit_id{0};
    int32_t number{0};
    /* the owner of the unit */
    int32_t owner{0};
    /* where it happened last */
    int32_t grid_x{0};
    int32_t grid_y{0};
    /* how often it happened */
    int32_t count{1};
    /* since the turn of the team started, not before */
    bool is_in_turn{false};
    /* the name the player gave the unit, empty for none */
    std::string name;

    bool operator==(const TurnEvent& other) const = default;
};

/* the line of the list where the turn of the team started, the others are indices of events */
constexpr int32_t TURNEVENTS_TURN_LINE = -1;

void TurnEvents_Clear();

/* The event goes to the end of the list. An event of the same kind and unit on the same side of the start of the turn
 * is taken out of the list and counted in.
 */
void TurnEvents_Add(int32_t team, TurnEvent event);

/* \p team ended its turn: its list starts anew. Does nothing until its next turn started. */
void TurnEvents_EndTurn(int32_t team);

/* the turn \p turn of \p team starts */
void TurnEvents_StartTurn(int32_t team, int32_t turn);

/* the events of \p team, the oldest first; valid until the next change */
[[nodiscard]] const std::vector<TurnEvent>& TurnEvents_Get(int32_t team);

/* the turn of \p team that goes on, 0 after it ended its turn */
[[nodiscard]] int32_t TurnEvents_GetTurn(int32_t team);

/* The lines of the panel, the newest event first: indices of the events whose kind is in \p kind_mask, and
 * TURNEVENTS_TURN_LINE between those since the start of the turn and those before it.
 */
[[nodiscard]] std::vector<int32_t> TurnEvents_GetLines(int32_t team, int32_t kind_mask);

/* the number of events of the kind */
[[nodiscard]] int32_t TurnEvents_Count(int32_t team, TurnEventKind kind);

/* changes with every change of a list */
[[nodiscard]] uint32_t TurnEvents_GetVersion();

[[nodiscard]] std::string TurnEvents_SaveState();

/* a damaged text or entry is left out */
void TurnEvents_LoadState(const std::string& text);

/* A saved game is being loaded: the lists are empty and take no events until TurnEvents_EndLoad() or the start of a
 * turn. The game works out anew which units each team sees, that is no news.
 */
void TurnEvents_BeginLoad();
void TurnEvents_EndLoad();

#endif /* TURNEVENTS_HPP */
