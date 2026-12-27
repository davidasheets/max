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


#include "fogmemory.hpp"

#include <algorithm>
#include <array>
#include <nlohmann/json.hpp>

namespace {

/* the numbers of a saved entry: the team that remembers and the fields of the mark in their order */
constexpr size_t FogMemory_EntrySize{16};

/* no map is larger, no picture or value has a higher number */
constexpr int32_t FogMemory_MaxMapSize{1000};
constexpr int32_t FogMemory_MaxValue{1000000};

std::array<std::vector<FogMark>, FOGMEMORY_TEAM_COUNT> FogMemory_Marks;
uint32_t FogMemory_Version{0};

bool FogMemory_IsTeam(int32_t team) { return team >= 0 && team < FOGMEMORY_TEAM_COUNT; }

bool FogMemory_IsOverlapping(const FogMark& left, const FogMark& right) {
    return left.grid_x < right.grid_x + right.size && right.grid_x < left.grid_x + left.size &&
           left.grid_y < right.grid_y + right.size && right.grid_y < left.grid_y + left.size;
}

bool FogMemory_IsValid(const FogMark& mark) {
    const auto is_in = [](int32_t value, int32_t low, int32_t high) { return value >= low && value <= high; };

    return is_in(mark.unit_type, 0, UNIT_END - 1) && FogMemory_IsTeam(mark.team) &&
           is_in(mark.grid_x, 0, FogMemory_MaxMapSize) && is_in(mark.grid_y, 0, FogMemory_MaxMapSize) &&
           is_in(mark.size, 1, 2) && is_in(mark.turn, 0, FogMemory_MaxValue) && is_in(mark.image, 0, INT16_MAX) &&
           is_in(mark.turret_image, -1, INT16_MAX) && is_in(mark.turret_x, INT8_MIN, INT8_MAX) &&
           is_in(mark.turret_y, INT8_MIN, INT8_MAX) && is_in(mark.connector_image, 0, INT16_MAX) &&
           is_in(mark.connectors, 0, UINT16_MAX) && is_in(mark.attack, 0, INT16_MAX) &&
           is_in(mark.range, 0, FogMemory_MaxMapSize) && is_in(mark.shots, 0, INT16_MAX);
}

}  // namespace

void FogMemory_Clear() {
    for (auto& marks : FogMemory_Marks) {
        marks.clear();
    }

    ++FogMemory_Version;
}

void FogMemory_Remember(int32_t team, const FogMark& mark) {
    if (FogMemory_IsTeam(team) && FogMemory_IsValid(mark)) {
        std::erase_if(FogMemory_Marks[team], [&mark](const FogMark& other) {
            return mark.IsMine() == other.IsMine() && FogMemory_IsOverlapping(mark, other);
        });

        FogMemory_Marks[team].push_back(mark);
        ++FogMemory_Version;
    }
}

void FogMemory_Forget(int32_t team, Point square) {
    /* this runs for every square that any team uncovers, nearly always with an empty list */
    if (FogMemory_IsTeam(team) && !FogMemory_Marks[team].empty() &&
        std::erase_if(FogMemory_Marks[team], [square](const FogMark& mark) { return mark.Covers(square); }) > 0) {
        ++FogMemory_Version;
    }
}

void FogMemory_ForgetOwner(int32_t owner) {
    for (auto& marks : FogMemory_Marks) {
        if (std::erase_if(marks, [owner](const FogMark& mark) { return mark.team == owner; }) > 0) {
            ++FogMemory_Version;
        }
    }
}

const FogMark* FogMemory_Find(int32_t team, Point square) {
    for (const FogMark& mark : FogMemory_Get(team)) {
        if (mark.Covers(square)) {
            return &mark;
        }
    }

    return nullptr;
}

const std::vector<FogMark>& FogMemory_Get(int32_t team) {
    static const std::vector<FogMark> empty;

    return FogMemory_IsTeam(team) ? FogMemory_Marks[team] : empty;
}

uint32_t FogMemory_GetVersion() { return FogMemory_Version; }

int32_t FogMemory_GetShade(int32_t seen_turn, int32_t turn) {
    const int32_t age = turn - seen_turn;

    return age >= FOGMEMORY_SECOND_SHADE_TURNS ? 2 : (age >= FOGMEMORY_FIRST_SHADE_TURNS ? 1 : 0);
}

std::string FogMemory_SaveState() {
    auto entries = nlohmann::json::array();

    for (int32_t team = 0; team < FOGMEMORY_TEAM_COUNT; ++team) {
        for (const FogMark& mark : FogMemory_Marks[team]) {
            entries.push_back({team, static_cast<int32_t>(mark.unit_type), mark.team, mark.grid_x, mark.grid_y,
                               mark.size, mark.turn, mark.image, mark.turret_image, mark.turret_x, mark.turret_y,
                               mark.connector_image, mark.connectors, mark.attack, mark.range, mark.shots});
        }
    }

    return entries.dump();
}

void FogMemory_LoadState(const std::string& text) {
    FogMemory_Clear();

    const auto entries = nlohmann::json::parse(text, nullptr, false);

    if (!entries.is_array()) {
        return;
    }

    for (const auto& entry : entries) {
        std::array<int32_t, FogMemory_EntrySize> values{};
        bool is_valid = entry.is_array() && entry.size() == values.size();

        for (size_t i = 0; is_valid && i < values.size(); ++i) {
            is_valid = entry[i].is_number_integer() && entry[i].get<int64_t>() >= INT32_MIN &&
                       entry[i].get<int64_t>() <= INT32_MAX;

            if (is_valid) {
                values[i] = entry[i].get<int32_t>();
            }
        }

        if (is_valid && values[1] >= 0 && values[1] < UNIT_END) {
            const FogMark mark{static_cast<ResourceID>(values[1]),
                               values[2],
                               values[3],
                               values[4],
                               values[5],
                               values[6],
                               values[7],
                               values[8],
                               values[9],
                               values[10],
                               values[11],
                               values[12],
                               values[13],
                               values[14],
                               values[15]};

            FogMemory_Remember(values[0], mark);
        }
    }
}
