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

#ifndef ATTACKMARKERS_HPP
#define ATTACKMARKERS_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

/* The squares where the units of a team were hit by an enemy, for the "under attack" marks of the minimap (item 114).
 * This file knows nothing of the game state, see the callers in unitinfo.cpp and game_manager.cpp. Nothing here is
 * saved or sent.
 */

enum AttackMarkerKind : uint8_t {
    ATTACK_MARKER_ATTACKER,  /* the square of an attacker the team could see, a hollow square */
    ATTACK_MARKER_HIT,       /* the square of a unit that was hit, a cross */
    ATTACK_MARKER_DESTROYED, /* the last square of a unit that was destroyed, an X */
};

struct AttackMarker {
    int16_t x;
    int16_t y;
    AttackMarkerKind kind;
    uint8_t age; /* 0 = since the start of the team's current turn, 1 = during the turn before it */
};

class AttackMarkerList {
public:
    /* at most this many points are kept, the oldest go first */
    static constexpr size_t MAX_MARKERS = 32;
    /* a point of the same kind within this many squares (in both directions) of an earlier one replaces it */
    static constexpr int32_t MERGE_DISTANCE = 3;

    /* records a point: it takes the place of the point of the same kind that is within MERGE_DISTANCE squares (the
     * closest, the oldest of equals), otherwise it is added at the end and the oldest point is dropped if there are
     * more than MAX_MARKERS
     */
    void Add(int32_t x, int32_t y, AttackMarkerKind kind);

    /* The team's turn starts: the points of the turn before this one stay for this turn, the older ones go, so that
     * the player sees everything that happened since the start of the last turn (what the enemies did while the
     * player waited in a turn based game too).
     */
    void StartTurn();

    void Clear();

    [[nodiscard]] const std::vector<AttackMarker>& GetMarkers() const { return markers; }

    /* changes whenever the list changes, for the code that redraws the minimap */
    [[nodiscard]] uint32_t GetVersion() const { return version; }

private:
    std::vector<AttackMarker> markers;
    uint32_t version{0};
};

/* the number of teams of the game, one list each (PLAYER_TEAM_MAX) */
inline constexpr size_t ATTACK_MARKER_TEAM_COUNT = 9;

extern std::array<AttackMarkerList, ATTACK_MARKER_TEAM_COUNT> AttackMarkers_Teams;

void AttackMarkers_ClearAll();

/* Plots the points into a minimap image of one byte per map square (width x height): a cross for a hit, an X for a
 * destroyed unit, a hollow square for an attacker; parts outside the image are left out.
 */
void AttackMarkers_Plot(const AttackMarkerList& list, uint8_t* image, int32_t width, int32_t height, uint8_t color);

#endif /* ATTACKMARKERS_HPP */
