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

#include "autohistory.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <nlohmann/json.hpp>
#include <vector>

#include "access.hpp"
#include "autounits.hpp"
#include "enemyrange.hpp"
#include "game_manager.hpp"
#include "heatmap.hpp"
#include "message_manager.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "ticktimer.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

namespace {

/* a team whose view did not change is checked again after this many milliseconds, for enemies that moved */
constexpr uint64_t AutoHistory_CheckTime{250};

constexpr int32_t AutoHistory_MinTurns{2};
constexpr int32_t AutoHistory_MaxTurns{100};
constexpr int32_t AutoHistory_DefaultTurns{10};

struct AutoHistory_Check {
    uint64_t change_counter{0};
    uint64_t time{0};
    bool done{false};
};

/* what the history did since the start of the team's last turn, written to the game log at the start of its turn */
struct AutoHistory_Counters {
    int32_t recorded{0};
    int32_t refused_targets{0};
    int32_t routes_round_areas{0};
    int32_t forgotten_early{0};
    int32_t forgotten_by_time{0};
};

std::array<AutoHistory_Counters, PLAYER_TEAM_MAX> AutoHistory_Counts;
std::array<AttackHistory, PLAYER_TEAM_MAX> AutoHistory_Teams;
std::array<AutoHistory_Check, PLAYER_TEAM_MAX> AutoHistory_Checks;
bool AutoHistory_DisplayOn{false};

bool AutoHistory_IsHumanTeam(uint16_t team) {
    return team < PLAYER_TEAM_MAX - 1 && UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER;
}

bool AutoHistory_IsMine(const UnitInfo* unit) {
    return unit->GetUnitType() == LANDMINE || unit->GetUnitType() == SEAMINE;
}

template <typename Function>
void AutoHistory_ForEachEnemy(uint16_t team, Function function) {
    for (auto* list : {&UnitsManager_StationaryUnits, &UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if (EnemyRange_IsKnownArmedEnemy(it->Get(), team)) {
                function(it->Get());
            }
        }
    }
}

/* Looks at what the team sees: entries whose square is out of view are marked, entries whose square is in view with
 * no enemy that can fire there are dropped (the decision is AttackHistory_ShouldDrop). The enemy test is the centre
 * test: the enemy's range reaches the key square of the entry (a known attacker's own square, or the square of the
 * unit that was hit) and it can fire at a class of units the entry applies to. A known attacker that is still seen
 * where it can fire into the area keeps its entry (so that it is not forgotten when it slips into the fog); the real
 * enemy fire covers the units meanwhile.
 */
void AutoHistory_Revalidate(uint16_t team) {
    AttackHistory& history = AutoHistory_Teams[team];
    const HeatMap* const heat_map = UnitsManager_TeamInfo[team].heat_map.get();

    if (history.IsEmpty() || heat_map == nullptr) {
        return;
    }

    std::vector<UnitInfo*> enemies;

    AutoHistory_ForEachEnemy(team, [&](UnitInfo* enemy) { enemies.push_back(enemy); });

    const size_t dropped = history.Revalidate(
        [&](int32_t x, int32_t y) { return heat_map->IsVisible(x, y); },
        [&](const AttackHistoryEntry& entry) {
            const uint32_t targets =
                entry.known ? Access_GetValidAttackTargetTypes(static_cast<ResourceID>(entry.attacker_type))
                            : 0xFFFFFFFFu;

            for (UnitInfo* const enemy : enemies) {
                if (AttackHistory_SharesTargets(targets, Access_GetValidAttackTargetTypes(enemy->GetUnitType())) &&
                    Access_IsWithinAttackRange(enemy, entry.key_x, entry.key_y,
                                               enemy->GetBaseValues()->GetAttribute(ATTRIB_RANGE))) {
                    return true;
                }
            }

            return false;
        });

    /* a known attacker that is seen now where it cannot fire at its old square any more has moved away: its area is
     * forgotten, the live enemy fire keeps the units out of its reach where it is now (item 256)
     */
    const size_t moved = history.DropMovedAttackers([&](const AttackHistoryEntry& entry) {
        for (UnitInfo* const enemy : enemies) {
            if (enemy->GetId() == entry.attacker_id) {
                return enemy->IsVisibleToTeam(team) &&
                       !Access_IsWithinAttackRange(enemy, entry.key_x, entry.key_y,
                                                   enemy->GetBaseValues()->GetAttribute(ATTRIB_RANGE));
            }
        }

        return false;
    });

    AutoHistory_Counts[team].forgotten_early += static_cast<int32_t>(dropped + moved);

    if (dropped) {
        SDL_Log("Attack history of team %d: %d area(s) seen again with no enemy, %d left.", static_cast<int>(team),
                static_cast<int>(dropped), static_cast<int>(history.GetEntries().size()));
    }

    if (moved) {
        SDL_Log("Attack history of team %d: %d area(s) of attackers seen elsewhere forgotten, %d left.",
                static_cast<int>(team), static_cast<int>(moved), static_cast<int>(history.GetEntries().size()));
    }

    AutoHistory_Check& check = AutoHistory_Checks[team];

    check.done = true;
    check.change_counter = heat_map->GetChangeCounter();
    check.time = TickTimer_GetGameTime();
}

bool AutoHistory_AppliesTo(const UnitInfo* unit, int32_t attacker_type) {
    return Access_IsValidAttackTargetType(static_cast<ResourceID>(attacker_type), unit->GetUnitType());
}

void AutoHistory_LogEntries(uint16_t team) {
    const auto& entries = AutoHistory_Teams[team].GetEntries();

    SDL_Log("Attack history of team %d: %d entries (turns kept: %d).", static_cast<int>(team),
            static_cast<int>(entries.size()), AutoHistory_GetTurns());

    for (const auto& entry : entries) {
        if (entry.known) {
            SDL_Log("  team %d key [%d,%d] radius %d known attacker type %d id %d turn %d view %s",
                    static_cast<int>(team), entry.key_x + 1, entry.key_y + 1, entry.radius, entry.attacker_type,
                    entry.attacker_id, entry.turn, entry.was_out_of_view ? "was out" : "in view");

        } else {
            SDL_Log("  team %d key [%d,%d] 5x5 unknown attacker turn %d view %s", static_cast<int>(team),
                    entry.key_x + 1, entry.key_y + 1, entry.turn, entry.was_out_of_view ? "was out" : "in view");
        }
    }
}

}  // namespace

bool AutoHistory_EntryAppliesTo(const UnitInfo* unit, int32_t attacker_type) {
    return AutoHistory_AppliesTo(unit, attacker_type);
}

bool AutoHistory_IsOn() { return AutoUnits_IsAvoidDangerOn() && Rules_GetValue("auto_units_attack_history", 0) != 0; }

int32_t AutoHistory_GetTurns() {
    return std::clamp<int32_t>(
        ResourceManager_GetSettings()->GetNumericValue("auto_units_attack_history_turns", AutoHistory_DefaultTurns),
        AutoHistory_MinTurns, AutoHistory_MaxTurns);
}

void AutoHistory_Record(UnitInfo* target, UnitInfo* attacker) {
    const uint16_t team = target->team;

    if (!AutoHistory_IsHumanTeam(team) || attacker->team == team) {
        return;
    }

    if (!AutoHistory_IsOn()) {
        AutoHistory_Teams[team].Clear();

        return;
    }

    AttackHistoryEntry entry;

    entry.turn = GameManager_TurnCounter;

    if (attacker->IsVisibleToTeam(team) && !AutoHistory_IsMine(attacker)) {
        entry.known = true;
        entry.key_x = static_cast<int16_t>(attacker->grid_x);
        entry.key_y = static_cast<int16_t>(attacker->grid_y);
        entry.radius =
            static_cast<int16_t>(std::clamp<int32_t>(attacker->GetBaseValues()->GetAttribute(ATTRIB_RANGE), 1, 255));
        entry.attacker_type = attacker->GetUnitType();
        entry.attacker_id = attacker->GetId();

    } else {
        /* a mine counts as unknown: the 5 x 5 squares round the hit may hold other mines */
        entry.key_x = static_cast<int16_t>(target->grid_x);
        entry.key_y = static_cast<int16_t>(target->grid_y);
    }

    ++AutoHistory_Counts[team].recorded;

    if (AutoHistory_Teams[team].Record(entry)) {
        SDL_Log("Attack history of team %d: new area, %s at [%d,%d] turn %d (%d entries).", static_cast<int>(team),
                entry.known ? "attacker seen" : "attacker unknown, hit unit", entry.key_x + 1, entry.key_y + 1,
                entry.turn, static_cast<int>(AutoHistory_Teams[team].GetEntries().size()));
    }
}

void AutoHistory_Destroyed(UnitInfo* unit) {
    for (uint16_t team = 0; team < PLAYER_TEAM_MAX - 1; ++team) {
        AttackHistory& history = AutoHistory_Teams[team];

        if (team == unit->team || history.IsEmpty() || !AutoHistory_IsHumanTeam(team) || !unit->IsVisibleToTeam(team)) {
            continue;
        }

        const size_t dropped = history.DropAttacker(unit->GetId());

        AutoHistory_Counts[team].forgotten_early += static_cast<int32_t>(dropped);

        if (dropped) {
            SDL_Log("Attack history of team %d: attacker %d destroyed in view, %d area(s) forgotten, %d left.",
                    static_cast<int>(team), static_cast<int>(unit->GetId()), static_cast<int>(dropped),
                    static_cast<int>(history.GetEntries().size()));
        }
    }
}

void AutoHistory_StartTurn(uint16_t team) {
    if (!AutoHistory_IsHumanTeam(team)) {
        return;
    }

    if (!AutoHistory_IsOn()) {
        AutoHistory_Teams[team].Clear();

        return;
    }

    AutoHistory_Counters& counts = AutoHistory_Counts[team];

    /* the summary of the last turn, for the test games */
    if (counts.recorded || counts.refused_targets || counts.routes_round_areas || counts.forgotten_early ||
        counts.forgotten_by_time) {
        SDL_Log(
            "Attack history of team %d, since its last turn: %d attacks recorded, %d target squares refused, %d routes "
            "round areas, %d areas forgotten early, %d by time.",
            static_cast<int>(team), counts.recorded, counts.refused_targets, counts.routes_round_areas,
            counts.forgotten_early, counts.forgotten_by_time);
    }

    counts = {};

    const size_t expired = AutoHistory_Teams[team].Expire(GameManager_TurnCounter, AutoHistory_GetTurns());

    counts.forgotten_by_time += static_cast<int32_t>(expired);

    if (expired) {
        SDL_Log("Attack history of team %d: %d area(s) forgotten, %d left.", static_cast<int>(team),
                static_cast<int>(expired), static_cast<int>(AutoHistory_Teams[team].GetEntries().size()));
    }

    AutoHistory_Revalidate(team);
}

void AutoHistory_Tick() {
    for (uint16_t team = 0; team < PLAYER_TEAM_MAX - 1; ++team) {
        AttackHistory& history = AutoHistory_Teams[team];

        if (history.IsEmpty()) {
            continue;
        }

        const HeatMap* const heat_map = UnitsManager_TeamInfo[team].heat_map.get();

        /* the history of a team that is no human player any more (an AI took over) or of preferences that are off */
        if (!AutoHistory_IsHumanTeam(team) || !AutoHistory_IsOn() || heat_map == nullptr) {
            history.Clear();

            continue;
        }

        const AutoHistory_Check& check = AutoHistory_Checks[team];

        if (!check.done || check.change_counter != heat_map->GetChangeCounter() ||
            TickTimer_GetGameTime() - check.time >= AutoHistory_CheckTime) {
            AutoHistory_Revalidate(team);
        }
    }
}

bool AutoHistory_IsSquareAvoided(UnitInfo* unit, Point square) {
    if (unit->team >= PLAYER_TEAM_MAX || AutoHistory_Teams[unit->team].IsEmpty() || !AutoHistory_IsOn() ||
        !AutoUnits_AvoidsDanger(unit)) {
        return false;
    }

    const int32_t size = (unit->flags & BUILDING) ? 2 : 1;
    const AttackHistory& history = AutoHistory_Teams[unit->team];

    for (int32_t dx = 0; dx < size; ++dx) {
        for (int32_t dy = 0; dy < size; ++dy) {
            if (history.IsAvoided(square.x + dx, square.y + dy, [unit](int32_t attacker_type) {
                    return AutoHistory_AppliesTo(unit, attacker_type);
                })) {
                ++AutoHistory_Counts[unit->team].refused_targets;

                return true;
            }
        }
    }

    return false;
}

void AutoHistory_ForEachAvoidedColumn(UnitInfo* unit, const std::function<void(int32_t, int32_t, int32_t)>& function) {
    if (unit->team >= PLAYER_TEAM_MAX || AutoHistory_Teams[unit->team].IsEmpty() || !AutoHistory_IsOn() ||
        !AutoUnits_AvoidsDanger(unit)) {
        return;
    }

    bool any = false;

    for (const auto& entry : AutoHistory_Teams[unit->team].GetEntries()) {
        if ((entry.known && !AutoHistory_AppliesTo(unit, entry.attacker_type)) ||
            AttackHistory_Contains(entry, unit->grid_x, unit->grid_y)) {
            continue;
        }

        any = true;

        AttackHistory_ForEachColumn(entry, ResourceManager_MapSize.x, ResourceManager_MapSize.y, function);
    }

    if (any) {
        ++AutoHistory_Counts[unit->team].routes_round_areas;
    }
}

const AttackHistory& AutoHistory_Get(uint16_t team) {
    return AutoHistory_Teams[std::min<size_t>(team, PLAYER_TEAM_MAX - 1)];
}

void AutoHistory_Clear() {
    for (auto& history : AutoHistory_Teams) {
        history.Clear();
    }

    AutoHistory_Checks.fill({});
    AutoHistory_Counts.fill({});
}

std::string AutoHistory_SaveState() {
    json data = json::object();
    json teams = json::array();

    for (uint16_t team = 0; team < PLAYER_TEAM_MAX - 1; ++team) {
        const auto& entries = AutoHistory_Teams[team].GetEntries();

        if (entries.empty() || !AutoHistory_IsHumanTeam(team)) {
            continue;
        }

        json list = json::array();

        for (const auto& entry : entries) {
            list.push_back({{"x", entry.key_x},
                            {"y", entry.key_y},
                            {"known", entry.known},
                            {"radius", entry.radius},
                            {"type", entry.attacker_type},
                            {"id", entry.attacker_id},
                            {"turn", entry.turn},
                            {"out", entry.was_out_of_view}});
        }

        teams.push_back({{"team", team}, {"entries", list}});
    }

    data["teams"] = teams;

    return data.dump();
}

bool AutoHistory_LoadState(const std::string& text) {
    AutoHistory_Clear();

    try {
        const json data = json::parse(text);

        if (!data.is_object()) {
            return false;
        }

        const json teams = data.value("teams", json::array());

        if (!teams.is_array()) {
            return false;
        }

        for (const auto& team_data : teams) {
            if (!team_data.is_object()) {
                continue;
            }

            const int32_t team = team_data.value("team", -1);
            const json list = team_data.value("entries", json::array());

            if (team < 0 || team >= PLAYER_TEAM_MAX - 1 || !list.is_array()) {
                continue;
            }

            std::vector<AttackHistoryEntry> entries;

            for (const auto& item : list) {
                if (!item.is_object()) {
                    continue;
                }

                AttackHistoryEntry entry;

                entry.key_x = static_cast<int16_t>(item.value("x", -1));
                entry.key_y = static_cast<int16_t>(item.value("y", -1));
                entry.known = item.value("known", false);
                entry.radius = static_cast<int16_t>(std::clamp<int32_t>(item.value("radius", 0), 0, 255));
                entry.attacker_type = item.value("type", -1);
                entry.attacker_id = static_cast<uint16_t>(item.value("id", 0xFFFF));
                entry.turn = item.value("turn", 0);
                entry.was_out_of_view = item.value("out", false);

                /* a known attacker has a unit type of the game */
                if (entry.known && (entry.attacker_type < UNIT_START || entry.attacker_type >= UNIT_END)) {
                    continue;
                }

                entries.push_back(entry);
            }

            AutoHistory_Teams[team].Set(std::move(entries));
        }

    } catch (const std::exception& e) {
        SDL_Log("The attack history of the save is damaged (%s).", e.what());

        AutoHistory_Clear();

        return false;
    }

    return true;
}

bool AutoHistory_ProcessCommand(const std::string& text) {
    std::string upper = text;

    std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return std::toupper(c); });

    if (upper != "[AUTOHIS]") {
        return false;
    }

    AutoHistory_DisplayOn = !AutoHistory_DisplayOn;

    const uint16_t team = GameManager_PlayerTeam;
    char message[80];

    if (AutoHistory_DisplayOn) {
        const int32_t count =
            team < PLAYER_TEAM_MAX ? static_cast<int32_t>(AutoHistory_Teams[team].GetEntries().size()) : 0;

        SDL_snprintf(message, sizeof(message), _(deff), static_cast<int>(count));

        if (team < PLAYER_TEAM_MAX) {
            AutoHistory_LogEntries(team);
        }

    } else {
        SDL_snprintf(message, sizeof(message), "%s", _(df00));
    }

    SDL_Log("%s", message);

    MessageManager_DrawMessage(message, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

    return true;
}

bool AutoHistory_IsDisplayOn() { return AutoHistory_DisplayOn; }

void AutoHistory_ClearDisplay() { AutoHistory_DisplayOn = false; }
