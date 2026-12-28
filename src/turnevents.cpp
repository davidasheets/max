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


#include "turnevents.hpp"

#include <algorithm>
#include <array>
#include <nlohmann/json.hpp>

namespace {

/* no map is larger, no number is higher */
constexpr int32_t TurnEvents_MaxMapSize{1000};
constexpr int32_t TurnEvents_MaxValue{1000000};

/* the numbers of a saved event in the order of the fields, the name follows them */
constexpr size_t TurnEvents_EntrySize{9};

/* the names of units are shorter */
constexpr size_t TurnEvents_MaxNameSize{100};

struct TurnEventsTeam {
    std::vector<TurnEvent> events;
    int32_t turn{0};
};

std::array<TurnEventsTeam, TURNEVENTS_TEAM_COUNT> TurnEvents_Teams;
const TurnEventsTeam TurnEvents_None;
uint32_t TurnEvents_Version{0};

/* a saved game is being loaded, the lists take no events */
bool TurnEvents_IsLoading;

bool TurnEvents_IsTeam(int32_t team) { return team >= 0 && team < TURNEVENTS_TEAM_COUNT; }

const TurnEventsTeam& TurnEvents_GetTeam(int32_t team) {
    return TurnEvents_IsTeam(team) ? TurnEvents_Teams[team] : TurnEvents_None;
}

bool TurnEvents_IsValid(const TurnEvent& event) {
    const auto is_in = [](int32_t value, int32_t low, int32_t high) { return value >= low && value <= high; };

    return is_in(event.kind, 0, TURN_EVENT_KIND_COUNT - 1) && is_in(event.unit_type, 0, UNIT_END - 1) &&
           is_in(event.unit_id, 0, UINT16_MAX) && is_in(event.number, 0, TurnEvents_MaxValue) &&
           TurnEvents_IsTeam(event.owner) && is_in(event.grid_x, 0, TurnEvents_MaxMapSize) &&
           is_in(event.grid_y, 0, TurnEvents_MaxMapSize) && is_in(event.count, 1, TurnEvents_MaxValue);
}

}  // namespace

void TurnEvents_Clear() {
    for (auto& list : TurnEvents_Teams) {
        list = {};
    }

    ++TurnEvents_Version;
}

void TurnEvents_BeginLoad() {
    TurnEvents_Clear();

    TurnEvents_IsLoading = true;
}

void TurnEvents_EndLoad() { TurnEvents_IsLoading = false; }

void TurnEvents_Add(int32_t team, TurnEvent event) {
    if (TurnEvents_IsLoading || !TurnEvents_IsTeam(team) || !TurnEvents_IsValid(event)) {
        return;
    }

    auto& [events, turn] = TurnEvents_Teams[team];

    event.is_in_turn = turn != 0;

    const auto same = std::find_if(events.begin(), events.end(), [&event](const TurnEvent& other) {
        return other.kind == event.kind && other.unit_id == event.unit_id && other.unit_type == event.unit_type &&
               other.is_in_turn == event.is_in_turn;
    });

    if (same != events.end()) {
        event.count = std::min(event.count + same->count, TurnEvents_MaxValue);
        events.erase(same);

    } else if (events.size() >= TURNEVENTS_MAX_COUNT) {
        events.erase(events.begin());
    }

    events.push_back(std::move(event));

    ++TurnEvents_Version;
}

void TurnEvents_EndTurn(int32_t team) {
    if (TurnEvents_IsTeam(team) && TurnEvents_Teams[team].turn != 0) {
        TurnEvents_Teams[team] = {};

        ++TurnEvents_Version;
    }
}

void TurnEvents_StartTurn(int32_t team, int32_t turn) {
    if (TurnEvents_IsTeam(team) && turn > 0) {
        /* a turn that ended without the team ending it */
        TurnEvents_EndTurn(team);

        TurnEvents_IsLoading = false;
        TurnEvents_Teams[team].turn = turn;

        ++TurnEvents_Version;
    }
}

const std::vector<TurnEvent>& TurnEvents_Get(int32_t team) { return TurnEvents_GetTeam(team).events; }

int32_t TurnEvents_GetTurn(int32_t team) { return TurnEvents_GetTeam(team).turn; }

std::vector<int32_t> TurnEvents_GetLines(int32_t team, int32_t kind_mask) {
    const auto& [events, turn] = TurnEvents_GetTeam(team);
    std::vector<int32_t> lines;
    bool needs_turn_line = turn != 0;

    for (int32_t index = static_cast<int32_t>(events.size()) - 1; index >= 0; --index) {
        if (needs_turn_line && !events[index].is_in_turn) {
            lines.push_back(TURNEVENTS_TURN_LINE);
            needs_turn_line = false;
        }

        if ((kind_mask & (1 << events[index].kind)) != 0) {
            lines.push_back(index);
        }
    }

    if (needs_turn_line) {
        lines.push_back(TURNEVENTS_TURN_LINE);
    }

    return lines;
}

int32_t TurnEvents_Count(int32_t team, TurnEventKind kind) {
    const auto& events = TurnEvents_Get(team);

    return static_cast<int32_t>(
        std::count_if(events.begin(), events.end(), [kind](const TurnEvent& event) { return event.kind == kind; }));
}

uint32_t TurnEvents_GetVersion() { return TurnEvents_Version; }

std::string TurnEvents_SaveState() {
    auto teams = nlohmann::json::array();

    for (int32_t team = 0; team < TURNEVENTS_TEAM_COUNT; ++team) {
        const auto& [events, turn] = TurnEvents_Teams[team];

        if (events.empty() && turn == 0) {
            continue;
        }

        auto entries = nlohmann::json::array();

        for (const TurnEvent& event : events) {
            entries.push_back({static_cast<int32_t>(event.kind), static_cast<int32_t>(event.unit_type), event.unit_id,
                               event.number, event.owner, event.grid_x, event.grid_y, event.count,
                               event.is_in_turn ? 1 : 0, event.name});
        }

        teams.push_back({{"team", team}, {"turn", turn}, {"events", entries}});
    }

    /* a name that is no proper text must not stop the save */
    return teams.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

void TurnEvents_LoadState(const std::string& text) {
    TurnEvents_Clear();

    const auto teams = nlohmann::json::parse(text, nullptr, false);

    if (!teams.is_array()) {
        return;
    }

    for (const auto& entry : teams) {
        if (!entry.is_object() || !entry.contains("team") || !entry["team"].is_number_integer() ||
            !entry.contains("turn") || !entry["turn"].is_number_integer() || !entry.contains("events") ||
            !entry["events"].is_array()) {
            continue;
        }

        const int32_t team = entry["team"].get<int32_t>();
        const int32_t turn = entry["turn"].get<int32_t>();

        if (!TurnEvents_IsTeam(team) || turn < 0) {
            continue;
        }

        TurnEventsTeam list;

        list.turn = turn;

        for (const auto& saved : entry["events"]) {
            if (list.events.size() >= TURNEVENTS_MAX_COUNT || !saved.is_array() ||
                saved.size() != TurnEvents_EntrySize + 1 || !saved[TurnEvents_EntrySize].is_string()) {
                continue;
            }

            std::array<int32_t, TurnEvents_EntrySize> values{};
            bool is_valid = true;

            for (size_t i = 0; i < values.size(); ++i) {
                is_valid = is_valid && saved[i].is_number_integer();

                if (is_valid) {
                    values[i] = saved[i].get<int32_t>();
                }
            }

            /* checked before they become values of their types */
            if (!is_valid || values[0] < 0 || values[0] >= TURN_EVENT_KIND_COUNT || values[1] < 0 ||
                values[1] >= UNIT_END) {
                continue;
            }

            TurnEvent event{static_cast<TurnEventKind>(values[0]),
                            static_cast<ResourceID>(values[1]),
                            values[2],
                            values[3],
                            values[4],
                            values[5],
                            values[6],
                            values[7],
                            turn != 0 && values[8] != 0,
                            saved[TurnEvents_EntrySize].get<std::string>()};

            if (TurnEvents_IsValid(event) && event.name.size() <= TurnEvents_MaxNameSize) {
                list.events.push_back(std::move(event));
            }
        }

        TurnEvents_Teams[team] = std::move(list);
    }
}
