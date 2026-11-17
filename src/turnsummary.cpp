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

#include "turnsummary.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <nlohmann/json.hpp>

#include "complex.hpp"
#include "ctinfo.hpp"
#include "economyreport.hpp"
#include "enums.hpp"
#include "resource_manager.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

/* everything of a team that the overview compares against the turn before; all values cumulative since the game
 * (mission) started, the deltas of one call are one game turn */
struct TurnOverviewSnapshot {
    int32_t credits{0};
    int32_t materials{0};
    int32_t fuel{0};
    int32_t units_built{0};
    int32_t buildings_built{0};
    int32_t factories_built{0};
    int32_t mines_built{0};
    int32_t units_lost{0};
    int32_t buildings_lost{0};
    int32_t upgrades_gold{0};
    int32_t research_levels{0};
    int32_t research_underway{0};
    int32_t points{0};
};

/* The summary of the last turn of every team, filled at the end of a game turn (item 57). The first turn's summary is
 * invalid (deltas need a turn before them), the first RecordTurn call after a game start only stores the baseline. */
struct TurnOverviewSnapshot turn_snapshots[PLAYER_TEAM_MAX - 1];
struct TurnOverviewSnapshot turn_first_snapshots[PLAYER_TEAM_MAX - 1];
struct TurnSummaryValues turn_summaries[PLAYER_TEAM_MAX - 1];
static bool turn_snapshots_taken[PLAYER_TEAM_MAX - 1] = {false};

/* the sums of the stores of a team: the complexes plus the cargo of every unit */
static void TurnSummary_GetStores(uint16_t team, int32_t& credits, int32_t& materials, int32_t& fuel) {
    credits = static_cast<int32_t>(UnitsManager_TeamInfo[team].team_units->GetGold());
    materials = 0;
    fuel = 0;

    for (Complex* const complex : EconomyReport_GetComplexes(team)) {
        materials += complex->material;
        fuel += complex->fuel;
    }

    /* the cargo of the units by its kind: a fuel tanker carries fuel and a gold truck gold, not material; the gold
     * of a truck is not in the gold reserve of the team either, so it is left out
     */
    const auto add_cargo = [team, &materials, &fuel](SmartList<UnitInfo>& units) {
        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            if ((*it).team != team || (*it).storage <= 0) {
                continue;
            }

            switch (ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType()) {
                case Unit::CargoType::CARGO_TYPE_RAW: {
                    materials += (*it).storage;
                } break;

                case Unit::CargoType::CARGO_TYPE_FUEL: {
                    fuel += (*it).storage;
                } break;

                default: {
                } break;
            }
        }
    };

    add_cargo(UnitsManager_MobileLandSeaUnits);
    add_cargo(UnitsManager_MobileAirUnits);
}

static void TurnSummary_GetCounters(uint16_t team, TurnOverviewSnapshot& snapshot) {
    const CTInfo& info = UnitsManager_TeamInfo[team];

    snapshot.credits = 0;
    snapshot.materials = 0;
    snapshot.fuel = 0;
    TurnSummary_GetStores(team, snapshot.credits, snapshot.materials, snapshot.fuel);

    snapshot.units_built = info.stats_units_built;
    snapshot.buildings_built = info.stats_buildings_built;
    snapshot.factories_built = info.stats_factories_built;
    snapshot.mines_built = info.stats_mines_built;
    snapshot.units_lost = 0;
    snapshot.buildings_lost = 0;

    for (int32_t type = 0; type < UNIT_END; ++type) {
        if (ResourceManager_GetUnit(static_cast<ResourceID>(type)).GetFlags() & BUILDING) {
            snapshot.buildings_lost += static_cast<int32_t>(info.casualties[type]);

        } else {
            snapshot.units_lost += static_cast<int32_t>(info.casualties[type]);
        }
    }

    snapshot.upgrades_gold = static_cast<int32_t>(info.stats_gold_spent_on_upgrades);

    snapshot.research_levels = 0;
    snapshot.research_underway = 0;
    /* one point of a topic's level is one finished topic */
    for (int32_t topic = 0; topic < RESEARCH_TOPIC_COUNT; ++topic) {
        snapshot.research_levels += info.research_topics[topic].research_level;
        if (info.research_topics[topic].allocation > 0) {
            ++snapshot.research_underway;
        }
    }

    snapshot.points = static_cast<int32_t>(info.team_points);
}

void TurnSummary_RecordTurn(int32_t turn) {
    for (uint16_t team = 0; team < PLAYER_TEAM_MAX - 1; ++team) {
        const auto team_type = UnitsManager_TeamInfo[team].team_type;

        if (team_type == TEAM_TYPE_NONE || team_type == TEAM_TYPE_ELIMINATED) {
            turn_snapshots_taken[team] = false;
            turn_summaries[team].valid = false;

            continue;
        }

        /* the rank of the team and the number of teams still in play */
        int32_t rank = 1;
        int32_t teams = 0;

        for (uint16_t other = 0; other < PLAYER_TEAM_MAX - 1; ++other) {
            const auto other_type = UnitsManager_TeamInfo[other].team_type;

            if (other_type == TEAM_TYPE_NONE) {
                continue;
            }

            ++teams;

            if (other != team && UnitsManager_TeamInfo[other].team_points > UnitsManager_TeamInfo[team].team_points) {
                ++rank;
            }
        }

        TurnSummaryValues* summary = &turn_summaries[team];
        TurnOverviewSnapshot snapshot;
        TurnSummary_GetCounters(team, snapshot);

        if (!turn_snapshots_taken[team]) {
            *summary = TurnSummaryValues{};
            summary->turn = turn;
            summary->valid = false;
            summary->credits_now = snapshot.credits;
            summary->material_now = snapshot.materials;
            summary->fuel_now = snapshot.fuel;
            summary->score_now = snapshot.points;
            summary->rank = rank;
            summary->team_count = teams;

            turn_snapshots[team] = snapshot;
            turn_first_snapshots[team] = snapshot;
            turn_snapshots_taken[team] = true;

            continue;
        }

        const TurnOverviewSnapshot& before = turn_snapshots[team];

        *summary = TurnSummaryValues{};
        summary->turn = turn;
        summary->valid = true;
        summary->credits_delta = snapshot.credits - before.credits;
        summary->credits_now = snapshot.credits;
        summary->material_delta = snapshot.materials - before.materials;
        summary->material_now = snapshot.materials;
        summary->fuel_delta = snapshot.fuel - before.fuel;
        summary->fuel_now = snapshot.fuel;
        summary->units_built = snapshot.units_built - before.units_built;
        summary->buildings_built = snapshot.buildings_built - before.buildings_built;
        summary->factories_built = snapshot.factories_built - before.factories_built;
        summary->mines_built = snapshot.mines_built - before.mines_built;
        summary->units_lost = snapshot.units_lost - before.units_lost;
        summary->buildings_lost = snapshot.buildings_lost - before.buildings_lost;
        summary->upgrades_gold = snapshot.upgrades_gold - before.upgrades_gold;
        summary->research_finished = snapshot.research_levels - before.research_levels;
        summary->research_underway = snapshot.research_underway;
        summary->score_delta = snapshot.points - before.points;
        summary->score_now = snapshot.points;
        summary->rank = rank;
        summary->team_count = teams;

        turn_snapshots[team] = snapshot;
    }
}

void TurnSummary_Clear() {
    for (uint16_t team = 0; team < PLAYER_TEAM_MAX - 1; ++team) {
        turn_snapshots[team] = TurnOverviewSnapshot{};
        turn_first_snapshots[team] = TurnOverviewSnapshot{};
        turn_summaries[team] = TurnSummaryValues{};
        turn_snapshots_taken[team] = false;
    }
}

bool TurnSummary_GetSummary(uint16_t team, TurnSummaryValues& summary) {
    if (team >= PLAYER_TEAM_MAX - 1 || !turn_summaries[team].valid) {
        return false;
    }

    summary = turn_summaries[team];

    return true;
}

bool TurnSummary_GetTotals(uint16_t team, TurnSummaryValues& totals) {
    if (team >= PLAYER_TEAM_MAX - 1 || !turn_snapshots_taken[team] || turn_summaries[team].turn < 0) {
        return false;
    }

    const TurnOverviewSnapshot& snapshot = turn_snapshots[team];
    const TurnOverviewSnapshot& first = turn_first_snapshots[team];
    const TurnSummaryValues& summary = turn_summaries[team];

    totals = TurnSummaryValues{};
    totals.valid = true;
    totals.turn = turn_summaries[team].turn;
    totals.credits_delta = snapshot.credits - first.credits;
    totals.credits_now = summary.credits_now;
    totals.material_delta = snapshot.materials - first.materials;
    totals.material_now = summary.material_now;
    totals.fuel_delta = snapshot.fuel - first.fuel;
    totals.fuel_now = summary.fuel_now;
    totals.units_built = snapshot.units_built - first.units_built;
    totals.buildings_built = snapshot.buildings_built - first.buildings_built;
    totals.factories_built = snapshot.factories_built - first.factories_built;
    totals.mines_built = snapshot.mines_built - first.mines_built;
    totals.units_lost = snapshot.units_lost - first.units_lost;
    totals.buildings_lost = snapshot.buildings_lost - first.buildings_lost;
    totals.upgrades_gold = snapshot.upgrades_gold - first.upgrades_gold;
    totals.research_finished = snapshot.research_levels - first.research_levels;
    totals.research_underway = snapshot.research_underway;
    totals.score_delta = snapshot.points - first.points;
    totals.score_now = summary.score_now;
    totals.rank = summary.rank;
    totals.team_count = summary.team_count;

    return true;
}

std::string TurnSummary_SaveState() {
    auto array = json::array();

    for (uint16_t team = 0; team < PLAYER_TEAM_MAX - 1; ++team) {
        const TurnOverviewSnapshot& snapshot = turn_snapshots[team];
        const TurnSummaryValues& summary = turn_summaries[team];

        auto entry = json::object();
        entry["taken"] = turn_snapshots_taken[team];
        entry["credits"] = snapshot.credits;
        entry["materials"] = snapshot.materials;
        entry["fuel"] = snapshot.fuel;
        entry["units_built"] = snapshot.units_built;
        entry["buildings_built"] = snapshot.buildings_built;
        entry["factories_built"] = snapshot.factories_built;
        entry["mines_built"] = snapshot.mines_built;
        entry["units_lost"] = snapshot.units_lost;
        entry["buildings_lost"] = snapshot.buildings_lost;
        entry["upgrades_gold"] = snapshot.upgrades_gold;
        entry["research_levels"] = snapshot.research_levels;
        entry["research_underway"] = snapshot.research_underway;
        entry["points"] = snapshot.points;

        const TurnOverviewSnapshot& first = turn_first_snapshots[team];

        entry["first_credits"] = first.credits;
        entry["first_materials"] = first.materials;
        entry["first_fuel"] = first.fuel;
        entry["first_units_built"] = first.units_built;
        entry["first_buildings_built"] = first.buildings_built;
        entry["first_factories_built"] = first.factories_built;
        entry["first_mines_built"] = first.mines_built;
        entry["first_units_lost"] = first.units_lost;
        entry["first_buildings_lost"] = first.buildings_lost;
        entry["first_upgrades_gold"] = first.upgrades_gold;
        entry["first_research_levels"] = first.research_levels;
        entry["first_research_underway"] = first.research_underway;
        entry["first_points"] = first.points;

        entry["valid"] = summary.valid;
        entry["turn"] = summary.turn;
        entry["credits_delta"] = summary.credits_delta;
        entry["credits_now2"] = summary.credits_now;
        entry["material_delta"] = summary.material_delta;
        entry["material_now2"] = summary.material_now;
        entry["fuel_delta"] = summary.fuel_delta;
        entry["fuel_now2"] = summary.fuel_now;
        entry["units_built2"] = summary.units_built;
        entry["buildings_built2"] = summary.buildings_built;
        entry["factories_built2"] = summary.factories_built;
        entry["mines_built2"] = summary.mines_built;
        entry["units_lost2"] = summary.units_lost;
        entry["buildings_lost2"] = summary.buildings_lost;
        entry["upgrades_gold2"] = summary.upgrades_gold;
        entry["research_finished"] = summary.research_finished;
        entry["research_underway2"] = summary.research_underway;
        entry["score_delta"] = summary.score_delta;
        entry["score_now2"] = summary.score_now;
        entry["rank"] = summary.rank;
        entry["team_count"] = summary.team_count;

        array.push_back(entry);
    }

    json data;
    data["turn_summaries"] = array;

    return data.dump();
}

bool TurnSummary_LoadState(const std::string& text) {
    TurnSummary_Clear();

    try {
        const auto data = json::parse(text);
        const auto& array = data.at("turn_summaries");

        if (!array.is_array()) {
            return false;
        }

        const int32_t count = std::min<int32_t>(static_cast<int32_t>(array.size()), PLAYER_TEAM_MAX - 1);

        for (int32_t team = 0; team < count; ++team) {
            const auto& entry = array[team];
            TurnOverviewSnapshot& snapshot = turn_snapshots[team];
            TurnSummaryValues& summary = turn_summaries[team];

            turn_snapshots_taken[team] = entry.value("taken", false);

            snapshot.credits = entry.value("credits", 0);
            snapshot.materials = entry.value("materials", 0);
            snapshot.fuel = entry.value("fuel", 0);
            snapshot.units_built = entry.value("units_built", 0);
            snapshot.buildings_built = entry.value("buildings_built", 0);
            snapshot.factories_built = entry.value("factories_built", 0);
            snapshot.mines_built = entry.value("mines_built", 0);
            snapshot.units_lost = entry.value("units_lost", 0);
            snapshot.buildings_lost = entry.value("buildings_lost", 0);
            snapshot.upgrades_gold = entry.value("upgrades_gold", 0);
            snapshot.research_levels = entry.value("research_levels", 0);
            snapshot.research_underway = entry.value("research_underway", 0);
            snapshot.points = entry.value("points", 0);

            TurnOverviewSnapshot& first = turn_first_snapshots[team];

            first.credits = entry.value("first_credits", snapshot.credits);
            first.materials = entry.value("first_materials", snapshot.materials);
            first.fuel = entry.value("first_fuel", snapshot.fuel);
            first.units_built = entry.value("first_units_built", snapshot.units_built);
            first.buildings_built = entry.value("first_buildings_built", snapshot.buildings_built);
            first.factories_built = entry.value("first_factories_built", snapshot.factories_built);
            first.mines_built = entry.value("first_mines_built", snapshot.mines_built);
            first.units_lost = entry.value("first_units_lost", snapshot.units_lost);
            first.buildings_lost = entry.value("first_buildings_lost", snapshot.buildings_lost);
            first.upgrades_gold = entry.value("first_upgrades_gold", snapshot.upgrades_gold);
            first.research_levels = entry.value("first_research_levels", snapshot.research_levels);
            first.research_underway = entry.value("first_research_underway", snapshot.research_underway);
            first.points = entry.value("first_points", snapshot.points);

            summary = TurnSummaryValues{};
            summary.valid = entry.value("valid", false);
            summary.turn = entry.value("turn", -1);
            summary.credits_delta = entry.value("credits_delta", 0);
            summary.credits_now = entry.value("credits_now2", 0);
            summary.material_delta = entry.value("material_delta", 0);
            summary.material_now = entry.value("material_now2", 0);
            summary.fuel_delta = entry.value("fuel_delta", 0);
            summary.fuel_now = entry.value("fuel_now2", 0);
            summary.units_built = entry.value("units_built2", 0);
            summary.buildings_built = entry.value("buildings_built2", 0);
            summary.factories_built = entry.value("factories_built2", 0);
            summary.mines_built = entry.value("mines_built2", 0);
            summary.units_lost = entry.value("units_lost2", 0);
            summary.buildings_lost = entry.value("buildings_lost2", 0);
            summary.upgrades_gold = entry.value("upgrades_gold2", 0);
            summary.research_finished = entry.value("research_finished", 0);
            summary.research_underway = entry.value("research_underway2", 0);
            summary.score_delta = entry.value("score_delta", 0);
            summary.score_now = entry.value("score_now2", 0);
            summary.rank = entry.value("rank", 0);
            summary.team_count = entry.value("team_count", 0);
        }

        return true;

    } catch (const std::exception& exception) {
        SDL_Log("Turn summary load: %s", exception.what());

        return false;
    }
}
