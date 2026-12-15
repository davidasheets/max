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

#include "debuginspect.hpp"

#if !defined(NDEBUG)

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <format>
#include <map>
#include <queue>
#include <set>

#include "access.hpp"
#include "aiattack.hpp"
#include "ailog.hpp"
#include "aiplayer.hpp"
#include "attackhistory.hpp"
#include "autohistory.hpp"
#include "autounits.hpp"
#include "enemyrange.hpp"
#include "game_manager.hpp"
#include "message_manager.hpp"
#include "missionmanager.hpp"
#include "order_log.hpp"
#include "resource_manager.hpp"
#include "saveload.hpp"
#include "savequeue.hpp"
#include "spottedunit.hpp"
#include "task.hpp"
#include "taskautobulldozer.hpp"
#include "taskautorepair.hpp"
#include "taskautoscout.hpp"
#include "taskautosupply.hpp"
#include "taskautosurvey.hpp"
#include "transportermap.hpp"
#include "unitdump.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

/* the squares each unit reached in the turn, for [OSC] */
struct DebugInspect_Visits {
    int32_t turn{-1};
    std::vector<Point> squares;
};

/* a unit that came back to a square it had left in the same turn */
struct DebugInspect_Return {
    uint16_t unit_id;
    int32_t turn;
    std::string text;
};

std::set<uint16_t> DebugInspect_Traced;
std::map<uint16_t, DebugInspect_Visits> DebugInspect_Visited;
std::vector<DebugInspect_Return> DebugInspect_Returns;
/* the squares the traced units reached this turn, for the map */
std::map<uint16_t, std::vector<Point>> DebugInspect_TracePaths;

int32_t DebugInspect_PendingEndTurns{0};
int32_t DebugInspect_EndTurnSeen{-1};
uint64_t DebugInspect_EndTurnTick{0};

bool DebugInspect_ClaimsOverlay{false};
bool DebugInspect_LanesOverlay{false};

constexpr size_t DebugInspect_ShownLines = 10;
/* the message box keeps its text in a buffer of 800 bytes (message_manager.cpp), the wrapped lines included */
constexpr size_t DebugInspect_ShownChars = 560;
constexpr size_t DebugInspect_ShownLineChars = 120;

/* every line goes to stdout.txt, the first ones also into the message box */
void DebugInspect_Show(const std::vector<std::string>& lines) {
    std::string text;
    size_t shown = 0;

    for (size_t i = 0; i < lines.size(); ++i) {
        SDL_Log("Test command: %s", lines[i].c_str());

        std::string line = lines[i].size() > DebugInspect_ShownLineChars
                               ? lines[i].substr(0, DebugInspect_ShownLineChars - 3) + "..."
                               : lines[i];

        if (shown == i && shown < DebugInspect_ShownLines && text.size() + line.size() + 1 < DebugInspect_ShownChars) {
            text += (i ? "\n" : "") + line;
            ++shown;
        }
    }

    if (lines.size() > shown) {
        text += std::format("\n... {} more lines in stdout.txt", lines.size() - shown);
    }

    MessageManager_DrawMessage(text.c_str(), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
}

void DebugInspect_Show(const std::string& line) { DebugInspect_Show(std::vector<std::string>{line}); }

bool DebugInspect_ParseInt(const std::string& token, int32_t& value) {
    if (token.empty()) {
        return false;
    }

    char* end = nullptr;
    const long parsed = std::strtol(token.c_str(), &end, 10);

    if (!end || *end != '\0') {
        return false;
    }

    value = static_cast<int32_t>(parsed);

    return true;
}

UnitInfo* DebugInspect_FindUnit(int32_t id) {
    for (auto* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits,
                       &UnitsManager_GroundCoverUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if (static_cast<int64_t>((*it).GetId()) == id) {
                return it->Get();
            }
        }
    }

    return nullptr;
}

std::string DebugInspect_Name(const UnitInfo* unit) {
    return std::format("{} {} (team {}) at [{},{}]", ResourceManager_ResourceIdList[unit->GetUnitType()],
                       unit->GetId(), unit->team, unit->grid_x + 1, unit->grid_y + 1);
}

/* the unit of the token at \p index, or the selected unit when there is no such token; nullptr with a message */
UnitInfo* DebugInspect_UnitArg(const std::vector<std::string>& tokens, size_t index, const char* usage) {
    int32_t id = 0;

    if (tokens.size() > index) {
        if (!DebugInspect_ParseInt(tokens[index], id)) {
            DebugInspect_Show(usage);

            return nullptr;
        }

        UnitInfo* const unit = DebugInspect_FindUnit(id);

        if (!unit) {
            DebugInspect_Show(std::format("No unit with id {}.", id));
        }

        return unit;
    }

    UnitInfo* const unit = GameManager_SelectedUnit.Get();

    if (!unit) {
        DebugInspect_Show(std::format("No unit is selected. {}", usage));
    }

    return unit;
}

bool DebugInspect_IsOnMap(Point square) {
    return square.x >= 0 && square.y >= 0 && square.x < ResourceManager_MapSize.x &&
           square.y < ResourceManager_MapSize.y;
}

int32_t DebugInspect_StepDistance(Point a, Point b) { return AutoUnits_GetStepDistance(a, b); }

template <typename Callback>
void DebugInspect_ForEachUnit(Callback callback) {
    for (auto* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            callback(it->Get());
        }
    }
}

/* [DUMP] (item 291) */
void DebugInspect_Dump() {
    const auto path = (ResourceManager_FilePathGamePref / "units.csv").lexically_normal();
    int32_t count = 0;

    for (auto* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits,
                       &UnitsManager_GroundCoverUnits}) {
        count += list->GetCount();
    }

    if (UnitDump_Write(path)) {
        DebugInspect_Show(std::format("{} units written to {}.", count, path.string()));

    } else {
        DebugInspect_Show(std::format("{}: write error.", path.string()));
    }
}

/* [AILOG ...] (item 290) */
void DebugInspect_AiLog(const std::vector<std::string>& tokens) {
    const std::string mode = tokens.size() > 1 ? tokens[1] : "";
    int32_t value = 0;

    if (mode == "ON") {
        AiLog_Open();

    } else if (mode == "OFF") {
        AiLog_Close();

    } else if (mode == "LIMIT" && tokens.size() > 2 && DebugInspect_ParseInt(tokens[2], value)) {
        AiLog_SetEntryLimit(value);

    } else if (mode == "UNIT" && tokens.size() > 2 && DebugInspect_ParseInt(tokens[2], value)) {
        UnitInfo* const unit = DebugInspect_FindUnit(value);

        if (!unit) {
            DebugInspect_Show(std::format("No unit with id {}.", value));

            return;
        }

        /* the log names units by their display name, many entries also by "id N" */
        char name[64] = {};

        unit->GetDisplayName(name, sizeof(name));

        AiLog_SetTextFilter(name);

    } else if (mode == "FIND" && tokens.size() > 2) {
        std::string text;

        for (size_t i = 2; i < tokens.size(); ++i) {
            text += (i > 2 ? " " : "") + tokens[i];
        }

        AiLog_SetTextFilter(text);

    } else if (mode == "ALL") {
        AiLog_SetTextFilter("");

    } else if (!mode.empty()) {
        DebugInspect_Show("[AILOG] / [AILOG ON|OFF] / [AILOG LIMIT n] (0 no limit) / [AILOG UNIT id] / [AILOG FIND text] / "
                          "[AILOG ALL]");

        return;
    }

    const std::string filter = AiLog_GetTextFilter();

    DebugInspect_Show(std::format("AI log {}, entry limit {}, filter {}.", AiLog_IsEnabled() ? "on" : "off",
                                  AiLog_GetEntryLimit() ? std::to_string(AiLog_GetEntryLimit()) : "none",
                                  filter.empty() ? "none" : "\"" + filter + "\""));
}

/* [WHY id] (item 284) */
void DebugInspect_Why(UnitInfo* unit) {
    std::vector<std::string> lines;

    lines.push_back(std::format("WHY {}: order {} state {}, speed {}, hits {}", DebugInspect_Name(unit),
                                OrderLog_GetOrderName(unit->GetOrder()), OrderLog_GetStateName(unit->GetOrderState()),
                                unit->speed, unit->hits));

    const std::string chain = UnitDump_GetTaskChain(*unit);

    lines.push_back(chain.empty() ? "task: none" : "task: " + chain);

    bool described = false;

    for (auto it = unit->GetTasks().Begin(), it_end = unit->GetTasks().End(); it != it_end && !described; ++it) {
        Task* const task = it->Get();

        described = true;

        switch (task->GetType()) {
            case TaskType_TaskAutoSupply: {
                static_cast<TaskAutoSupply*>(task)->DebugDescribe(lines);
            } break;

            case TaskType_TaskAutoBulldozer: {
                static_cast<TaskAutoBulldozer*>(task)->DebugDescribe(lines);
            } break;

            case TaskType_TaskAutoRepair: {
                static_cast<TaskAutoRepair*>(task)->DebugDescribe(lines);
            } break;

            case TaskType_TaskAutoScout: {
                static_cast<TaskAutoScout*>(task)->DebugDescribe(lines);
            } break;

            case TaskType_TaskAutoSurvey: {
                static_cast<TaskAutoSurvey*>(task)->DebugDescribe(lines);
            } break;

            default: {
                described = false;
            } break;
        }
    }

    if (!described) {
        if (UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_COMPUTER) {
            lines.push_back(std::format("computer unit: see [TRACE {0}], [TARGETS {0}], [AILOG UNIT {0}]", unit->GetId()));

        } else {
            lines.push_back("no auto task: it waits for the player's orders");
        }

        const UnitInfo* const enemy = unit->GetEnemy();

        if (enemy) {
            lines.push_back("target: " + DebugInspect_Name(enemy));
        }
    }

    const auto captured = AiLog_GetCaptured(unit->GetId());
    const size_t first = captured.size() > 12 ? captured.size() - 12 : 0;

    if (!captured.empty()) {
        lines.push_back("its last decisions:");
    }

    for (size_t i = first; i < captured.size(); ++i) {
        lines.push_back("  " + captured[i]);
    }

    DebugInspect_Show(lines);
}

/* [DANGER] / [DANGER x y] / [DANGER x y id] (item 286), x y as the game shows them */
void DebugInspect_Danger(Point square, UnitInfo* unit) {
    std::vector<std::string> lines;
    const uint16_t team = unit ? unit->team : GameManager_PlayerTeam;

    lines.push_back(std::format("DANGER [{},{}] for {}", square.x + 1, square.y + 1,
                                unit ? DebugInspect_Name(unit) : std::format("team {}", team)));

    if (unit) {
        lines.push_back(std::format("as the unit judges it: dangerous {}, enemy fire reaches it {}, avoids danger {}, "
                                    "caution level {}",
                                    AutoUnits_IsSquareDangerous(unit, square),
                                    EnemyRange_IsSquareThreatened(unit, square), AutoUnits_AvoidsDanger(unit),
                                    AutoUnits_GetCautionLevel(unit->team)));
    }

    int32_t enemies = 0;

    DebugInspect_ForEachUnit([&](UnitInfo* enemy) {
        const int32_t range = enemy->GetBaseValues()->GetAttribute(ATTRIB_RANGE);

        if (enemy->team == team || enemy->hits <= 0 || enemy->GetBaseValues()->GetAttribute(ATTRIB_ATTACK) <= 0 ||
            !Access_IsWithinAttackRange(enemy, square.x, square.y, range)) {
            return;
        }

        ++enemies;

        lines.push_back(std::format("  in range of {}: attack {}, range {}, ammo {}, seen by team {} {}{}",
                                    DebugInspect_Name(enemy), enemy->GetBaseValues()->GetAttribute(ATTRIB_ATTACK),
                                    range, enemy->ammo, team, enemy->IsVisibleToTeam(team),
                                    unit ? std::format(", can hit the unit {}",
                                                       Access_IsValidAttackTarget(enemy->GetUnitType(),
                                                                                  unit->GetUnitType(), square))
                                         : std::string()));
    });

    if (!enemies) {
        lines.push_back("  no enemy unit has it in range");
    }

    if (team < PLAYER_TEAM_MAX) {
        int32_t entries = 0;

        for (const auto& entry : AutoHistory_Get(team).GetEntries()) {
            if (!AttackHistory_Contains(entry, square.x, square.y)) {
                continue;
            }

            ++entries;

            lines.push_back(std::format(
                "  attack history: key [{},{}] radius {}, {}, turn {}, out of view since {}{}", entry.key_x + 1,
                entry.key_y + 1, entry.radius,
                entry.known ? std::format("attacker {} {}", ResourceManager_ResourceIdList[entry.attacker_type],
                                          entry.attacker_id)
                            : std::string("attacker unknown"),
                entry.turn, entry.was_out_of_view,
                unit && entry.known ? std::format(", applies to the unit {}",
                                                  AutoHistory_EntryAppliesTo(unit, entry.attacker_type))
                                    : std::string()));
        }

        if (!entries) {
            lines.push_back("  no attack-history area covers it");
        }
    }

    for (uint16_t ai_team = 0; ai_team < PLAYER_TEAM_MAX - 1; ++ai_team) {
        if (UnitsManager_TeamInfo[ai_team].team_type != TEAM_TYPE_COMPUTER) {
            continue;
        }

        int16_t** const map = AiPlayer_Teams[ai_team].GetDamagePotentialMap(unit ? unit->GetUnitType() : TANK,
                                                                           CAUTION_LEVEL_AVOID_ALL_DAMAGE);

        if (map) {
            lines.push_back(std::format("  computer team {} damage potential for a {}: {}", ai_team,
                                        ResourceManager_ResourceIdList[unit ? unit->GetUnitType() : TANK],
                                        map[square.x][square.y]));
        }
    }

    DebugInspect_Show(lines);
}

/* [CLAIMS] / [CLAIMS ON|OFF] (item 285) */
void DebugInspect_Claims(const std::vector<std::string>& tokens) {
    if (tokens.size() > 1) {
        DebugInspect_ClaimsOverlay = tokens[1] == "ON";
        GameManager_UpdateDrawBounds();
    }

    std::vector<std::string> lines;
    auto claims = AutoUnits_ListClaims();

    std::sort(claims.begin(), claims.end(), [](const AutoClaimInfo& a, const AutoClaimInfo& b) {
        return a.team != b.team ? a.team < b.team : std::string(a.kind) < std::string(b.kind);
    });

    lines.push_back(std::format("CLAIMS: {} (map lines {})", claims.size(), DebugInspect_ClaimsOverlay ? "on" : "off"));

    for (const AutoClaimInfo& claim : claims) {
        const UnitInfo* const owner = DebugInspect_FindUnit(claim.unit_id);
        const std::string who = owner ? DebugInspect_Name(owner) : std::format("unit {} (gone)", claim.unit_id);
        const int32_t distance =
            owner ? DebugInspect_StepDistance(Point(owner->grid_x, owner->grid_y), claim.square) : -1;

        if (claim.is_lane) {
            lines.push_back(std::format("  {} {} -> lane [{},{}]-[{},{}]", claim.kind, who, claim.lane_start.x + 1,
                                        claim.lane_start.y + 1, claim.square.x + 1, claim.square.y + 1));

        } else if (claim.radius > 0) {
            lines.push_back(std::format("  {} {} -> area [{},{}] radius {}", claim.kind, who, claim.square.x + 1,
                                        claim.square.y + 1, claim.radius));

        } else {
            const UnitInfo* const target = claim.target_id ? DebugInspect_FindUnit(claim.target_id) : nullptr;

            lines.push_back(std::format("  {} {} -> {}, {} steps", claim.kind, who,
                                        target ? DebugInspect_Name(target)
                                               : std::format("[{},{}]", claim.square.x + 1, claim.square.y + 1),
                                        distance));
        }
    }

    DebugInspect_Show(lines);
}

/* [TRACE id] / [TRACE OFF] / [TRACE] (item 287) */
void DebugInspect_Trace(const std::vector<std::string>& tokens) {
    if (tokens.size() > 1 && tokens[1] == "OFF") {
        DebugInspect_Traced.clear();
        DebugInspect_TracePaths.clear();
        GameManager_UpdateDrawBounds();

        DebugInspect_Show("No unit is traced.");

        return;
    }

    if (tokens.size() > 1) {
        UnitInfo* const unit = DebugInspect_UnitArg(tokens, 1, "[TRACE id] / [TRACE OFF] / [TRACE]");

        if (!unit) {
            return;
        }

        DebugInspect_Traced.insert(unit->GetId());
        DebugInspect_TracePaths[unit->GetId()] = {Point(unit->grid_x, unit->grid_y)};
    }

    std::string ids;

    for (const uint16_t id : DebugInspect_Traced) {
        ids += (ids.empty() ? "" : " ") + std::to_string(id);
    }

    DebugInspect_Show(ids.empty() ? std::string("No unit is traced. [TRACE id] traces one.")
                                  : "Traced (each square in stdout.txt and the AI log, the path on the map): " + ids);
}

/* [OSC] / [OSC CLEAR] (item 287) */
void DebugInspect_Osc(const std::vector<std::string>& tokens) {
    if (tokens.size() > 1 && tokens[1] == "CLEAR") {
        DebugInspect_Returns.clear();
        DebugInspect_Show("The list of returns is cleared.");

        return;
    }

    std::vector<std::string> lines;
    /* per unit and turn: how often it came back, and its last way round */
    std::map<std::pair<int32_t, uint16_t>, std::pair<int32_t, std::string>> returns;

    for (const auto& item : DebugInspect_Returns) {
        if (item.turn >= GameManager_TurnCounter - 1) {
            auto& entry = returns[{item.turn, item.unit_id}];

            ++entry.first;
            entry.second = item.text;
        }
    }

    lines.push_back(std::format("OSC: {} times a unit came back to a square it had left in the same turn (this turn "
                                "and the last one)",
                                returns.size()));

    for (const auto& [key, entry] : returns) {
        const UnitInfo* const unit = DebugInspect_FindUnit(key.second);

        lines.push_back(std::format("  turn {} {}: {} returns, last {}", key.first,
                                    unit ? DebugInspect_Name(unit) : std::format("unit {}", key.second), entry.first,
                                    entry.second));
    }

    DebugInspect_Show(lines);
}

/* [TARGETS id] (item 288) */
void DebugInspect_Targets(UnitInfo* unit) {
    std::vector<std::string> lines;
    const int32_t range = unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE);

    lines.push_back(std::format("TARGETS of {}: range {}, ammo {}, shots {}, target {}", DebugInspect_Name(unit), range,
                                unit->ammo, unit->shots,
                                unit->GetEnemy() ? DebugInspect_Name(unit->GetEnemy()) : std::string("none")));

    if (unit->GetBaseValues()->GetAttribute(ATTRIB_ATTACK) <= 0) {
        lines.push_back("  it has no weapon");
        DebugInspect_Show(lines);

        return;
    }

    struct Line {
        int32_t distance;
        std::string text;
    };

    std::vector<Line> found;

    if (UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_COMPUTER && unit->team < PLAYER_TEAM_MAX - 1) {
        /* as the computer's choice of targets sees them (AiAttack_SelectTargetToAttack, AiAttack_CanAttack) */
        for (auto it = AiPlayer_Teams[unit->team].GetSpottedUnits().Begin(),
                  it_end = AiPlayer_Teams[unit->team].GetSpottedUnits().End();
             it != it_end; ++it) {
            const SpottedUnit& target = *it;
            const Point position = target.IsVisible() ? UnitsManager_GetAttackPosition(unit, target.GetVisibleUnit())
                                                      : target.GetLastPosition();
            const int32_t distance = Access_GetSquaredDistance(unit, position);

            found.push_back({distance, std::format("  {} {} (team {}) seen {}, fires at [{},{}], distance² {} of {}: "
                                                   "valid {}, can attack {}",
                                                   ResourceManager_ResourceIdList[target.GetUnitType()],
                                                   target.GetUnitId() == UINT32_MAX ? std::string("?")
                                                                                    : std::to_string(target.GetUnitId()),
                                                   target.GetUnitTeam(), target.IsVisible(),
                                                   position.x + 1, position.y + 1, distance, range * range,
                                                   AiAttack_IsValidAttackTarget(unit, target),
                                                   AiAttack_CanAttack(unit, target))});
        }

        SpottedUnit* const chosen = AiAttack_SelectTargetToAttack(unit, range, 0, CAUTION_LEVEL_NONE, false);

        lines.push_back(chosen ? std::format("  the computer would pick {} {}",
                                             ResourceManager_ResourceIdList[chosen->GetUnitType()],
                                             chosen->GetUnitId())
                               : std::string("  the computer would pick none"));

    } else {
        /* the units the player's unit could fire at (sentry fire picks among those in range) */
        DebugInspect_ForEachUnit([&](UnitInfo* enemy) {
            if (enemy->team == unit->team || enemy->hits <= 0 || !enemy->IsVisibleToTeam(unit->team)) {
                return;
            }

            const Point position = UnitsManager_GetAttackPosition(unit, enemy);
            const int32_t distance = Access_GetSquaredDistance(unit, position);

            if (distance > (range + 4) * (range + 4)) {
                return;
            }

            found.push_back({distance, std::format("  {} fires at [{},{}], distance² {} of {}: in range {}, valid {}",
                                                   DebugInspect_Name(enemy), position.x + 1, position.y + 1, distance,
                                                   range * range, UnitsManager_IsWithinAttackRange(unit, enemy),
                                                   Access_IsValidAttackTarget(unit, enemy))});
        });
    }

    std::sort(found.begin(), found.end(), [](const Line& a, const Line& b) { return a.distance < b.distance; });

    if (found.size() > 15) {
        found.resize(15);
    }

    for (const Line& line : found) {
        lines.push_back(line.text);
    }

    if (found.empty()) {
        lines.push_back("  no enemy known near it");
    }

    DebugInspect_Show(lines);
}

/* the cheapest way from the unit to \p goal through squares that Access_IsAccessible lets the unit enter with
 * \p flags, diagonal steps costing half more as on the ground paths; the squares of the way, empty if there is none
 */
std::vector<Point> DebugInspect_FindWay(UnitInfo* unit, Point goal, uint32_t flags, int32_t* total_cost) {
    const int32_t width = ResourceManager_MapSize.x;
    const int32_t height = ResourceManager_MapSize.y;
    std::vector<int32_t> cost(width * height, INT32_MAX);
    std::vector<int32_t> previous(width * height, -1);
    using Item = std::pair<int32_t, int32_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    const int32_t start = unit->grid_y * width + unit->grid_x;

    cost[start] = 0;
    open.push({0, start});

    while (!open.empty()) {
        const auto [current_cost, index] = open.top();

        open.pop();

        if (current_cost != cost[index]) {
            continue;
        }

        const int32_t x = index % width;
        const int32_t y = index / width;

        if (x == goal.x && y == goal.y) {
            break;
        }

        for (int32_t dy = -1; dy <= 1; ++dy) {
            for (int32_t dx = -1; dx <= 1; ++dx) {
                const int32_t nx = x + dx;
                const int32_t ny = y + dy;

                if ((!dx && !dy) || nx < 0 || ny < 0 || nx >= width || ny >= height) {
                    continue;
                }

                int32_t step = static_cast<int32_t>(Access_IsAccessible(unit->GetUnitType(), unit->team, nx, ny, flags));

                if (step <= 0) {
                    continue;
                }

                if (dx && dy) {
                    step = step * 3 / 2;
                }

                const int32_t next = ny * width + nx;

                if (current_cost + step < cost[next]) {
                    cost[next] = current_cost + step;
                    previous[next] = index;
                    open.push({cost[next], next});
                }
            }
        }
    }

    std::vector<Point> way;
    const int32_t goal_index = goal.y * width + goal.x;

    if (cost[goal_index] == INT32_MAX) {
        return way;
    }

    for (int32_t index = goal_index; index != -1; index = previous[index]) {
        way.emplace_back(index % width, index / width);
    }

    std::reverse(way.begin(), way.end());

    *total_cost = cost[goal_index];

    return way;
}

/* [PATH id x y] (item 289), x y as the game shows them */
void DebugInspect_Path(UnitInfo* unit, Point goal) {
    std::vector<std::string> lines;
    const int32_t base_speed = std::max(1, unit->GetBaseValues()->GetAttribute(ATTRIB_SPEED));
    /* a square costs 4 movement quarters on plain ground: a speed of 7 moves 28 quarters a turn */
    const int32_t turn_cost = base_speed * 4;

    lines.push_back(std::format("PATH of {} to [{},{}]: speed {}/{}", DebugInspect_Name(unit), goal.x + 1, goal.y + 1,
                                unit->speed, base_speed));

    if (!(unit->flags & MOBILE_AIR_UNIT) && !(unit->flags & MOBILE_LAND_UNIT) && !(unit->flags & MOBILE_SEA_UNIT)) {
        lines.push_back("  the unit cannot move");
        DebugInspect_Show(lines);

        return;
    }

    if (!Access_IsAccessible(unit->GetUnitType(), unit->team, goal.x, goal.y, AccessModifier_NoModifiers)) {
        lines.push_back("  the square itself cannot be entered by the unit (terrain or a building)");
    }

    {
        TransporterMap map(unit, 2, CAUTION_LEVEL_NONE);

        lines.push_back(std::format("  reachable as the auto units search (transporters too), ignoring danger: {}",
                                    map.Search(goal)));
    }

    {
        const uint8_t caution = AutoUnits_GetCautionLevel(unit->team);
        TransporterMap map(unit, 2, caution);

        lines.push_back(std::format("  reachable keeping out of danger (caution level {}): {}", caution,
                                    map.Search(goal)));
    }

    int32_t cost_terrain = 0;
    int32_t cost_units = 0;
    const auto way_terrain = DebugInspect_FindWay(unit, goal, AccessModifier_NoModifiers, &cost_terrain);
    const auto way_units = DebugInspect_FindWay(unit, goal, AccessModifier_SameClassBlocks, &cost_units);

    if (way_units.empty()) {
        lines.push_back("  no way past the units on the map");

    } else {
        lines.push_back(std::format("  way past the units: {} steps, cost {}, about {} turns", way_units.size() - 1,
                                    cost_units, (cost_units + turn_cost - 1) / turn_cost));
    }

    if (way_terrain.empty()) {
        lines.push_back("  no way over the terrain at all (land, water, buildings)");

    } else {
        lines.push_back(std::format("  way over the terrain: {} steps, cost {}, about {} turns", way_terrain.size() - 1,
                                    cost_terrain, (cost_terrain + turn_cost - 1) / turn_cost));

        if (way_units.empty() || cost_units > cost_terrain) {
            int32_t shown = 0;

            for (const Point& square : way_terrain) {
                if (shown < 5 && !(square.x == unit->grid_x && square.y == unit->grid_y) &&
                    !Access_IsAccessible(unit->GetUnitType(), unit->team, square.x, square.y,
                                         AccessModifier_SameClassBlocks)) {
                    lines.push_back(std::format("    blocked by a unit at [{},{}]", square.x + 1, square.y + 1));
                    ++shown;
                }
            }
        }

        int32_t dangerous = 0;

        for (const Point& square : way_terrain) {
            if (EnemyRange_IsSquareThreatened(unit, square)) {
                ++dangerous;
            }
        }

        lines.push_back(std::format("    {} squares of it in known enemy fire", dangerous));
    }

    DebugInspect_Show(lines);
}

/* [LANES] / [LANES ON|OFF] (item 293) */
void DebugInspect_Lanes(const std::vector<std::string>& tokens) {
    if (tokens.size() > 1) {
        DebugInspect_LanesOverlay = tokens[1] == "ON";
        GameManager_UpdateDrawBounds();
    }

    std::vector<std::string> lines;
    const auto records = AutoSurvey_GetPlanRecords();

    lines.push_back(std::format("LANES: {} surveyors planned (map {})", records.size(),
                                DebugInspect_LanesOverlay ? "on" : "off"));

    for (const auto& record : records) {
        const UnitInfo* const unit = DebugInspect_FindUnit(record.unit_id);

        lines.push_back(std::format(
            "  {} turn {}: base [{},{}], frontier {}, ring {}: {}",
            unit ? DebugInspect_Name(unit) : std::format("unit {} (gone)", record.unit_id), record.turn,
            record.base.x + 1, record.base.y + 1, record.frontier, record.ring,
            record.has_lane ? std::format("lane [{},{}]-[{},{}], {} new, {} left beside it", record.lane_start.x + 1,
                                          record.lane_start.y + 1, record.lane_end.x + 1, record.lane_end.y + 1,
                                          record.new_squares, record.gap_squares)
                            : std::string("no lane")));
    }

    DebugInspect_Show(lines);
}

}  // namespace

bool DebugInspect_Process(const std::vector<std::string>& tokens) {
    if (tokens.empty()) {
        return false;
    }

    const std::string& command = tokens[0];
    int32_t a = 0;
    int32_t b = 0;
    int32_t c = 0;
    const bool has_a = tokens.size() > 1 && DebugInspect_ParseInt(tokens[1], a);
    const bool has_b = tokens.size() > 2 && DebugInspect_ParseInt(tokens[2], b);
    const bool has_c = tokens.size() > 3 && DebugInspect_ParseInt(tokens[3], c);

    if (command == "DUMP") {
        DebugInspect_Dump();

    } else if (command == "AILOG") {
        DebugInspect_AiLog(tokens);

    } else if (command == "WHY") {
        if (UnitInfo* const unit = DebugInspect_UnitArg(tokens, 1, "[WHY id]")) {
            DebugInspect_Why(unit);
        }

    } else if (command == "DANGER") {
        Point square = GameManager_MousePosition;
        UnitInfo* unit = nullptr;

        if (has_a && has_b) {
            square = Point(a - 1, b - 1);
        }

        if (has_c) {
            unit = DebugInspect_FindUnit(c);

            if (!unit) {
                DebugInspect_Show(std::format("No unit with id {}.", c));

                return true;
            }

        } else if (GameManager_SelectedUnit != nullptr && GameManager_SelectedUnit->team == GameManager_PlayerTeam) {
            unit = GameManager_SelectedUnit.Get();
        }

        if (!DebugInspect_IsOnMap(square)) {
            DebugInspect_Show("[DANGER] (square under the mouse) / [DANGER x y] / [DANGER x y id]");

            return true;
        }

        DebugInspect_Danger(square, unit);

    } else if (command == "CLAIMS") {
        DebugInspect_Claims(tokens);

    } else if (command == "TRACE") {
        DebugInspect_Trace(tokens);

    } else if (command == "OSC") {
        DebugInspect_Osc(tokens);

    } else if (command == "TARGETS") {
        if (UnitInfo* const unit = DebugInspect_UnitArg(tokens, 1, "[TARGETS id]")) {
            DebugInspect_Targets(unit);
        }

    } else if (command == "PATH") {
        if (!has_a || !has_b || !has_c) {
            DebugInspect_Show("[PATH id x y]");

            return true;
        }

        UnitInfo* const unit = DebugInspect_FindUnit(a);
        const Point goal(b - 1, c - 1);

        if (!unit) {
            DebugInspect_Show(std::format("No unit with id {}.", a));

        } else if (!DebugInspect_IsOnMap(goal)) {
            DebugInspect_Show("[PATH id x y]: the square is off the map.");

        } else {
            DebugInspect_Path(unit, goal);
        }

    } else if (command == "KILL") {
        if (!has_a) {
            DebugInspect_Show("[KILL id]");

            return true;
        }

        UnitInfo* const unit = DebugInspect_FindUnit(a);

        if (!unit || unit->hits <= 0) {
            DebugInspect_Show(std::format("No unit with id {}.", a));

        } else {
            DebugInspect_Show(std::format("{} self-destructs.", DebugInspect_Name(unit)));
            UnitsManager_SetNewOrder(unit, ORDER_EXPLODE, ORDER_STATE_EXPLODE);
        }

    } else if (command == "SPEED") {
        if (!has_a || !has_b) {
            DebugInspect_Show("[SPEED id n]");

            return true;
        }

        UnitInfo* const unit = DebugInspect_FindUnit(a);

        if (!unit) {
            DebugInspect_Show(std::format("No unit with id {}.", a));

        } else {
            unit->speed = static_cast<uint16_t>(std::clamp(b, 0, unit->GetBaseValues()->GetAttribute(ATTRIB_SPEED)));

            DebugInspect_Show(std::format("{} speed {}.", DebugInspect_Name(unit), unit->speed));

            if (GameManager_SelectedUnit == unit) {
                GameManager_UpdateInfoDisplay(unit);
            }
        }

    } else if (command == "REVEAL") {
        /* the same switch as the [MAXSPY] cheat code */
        GameManager_MaxSpy = !GameManager_MaxSpy;
        GameManager_UpdateDrawBounds();

        if (GameManager_SelectedUnit != nullptr) {
            GameManager_UpdateInfoDisplay(&*GameManager_SelectedUnit);
        }

        DebugInspect_Show(GameManager_MaxSpy ? "The whole map is shown." : "The map shows what the player sees.");

    } else if (command == "SAVE") {
        if (!has_a || a < 1) {
            DebugInspect_Show("[SAVE n] (slot n of the Save screen)");

            return true;
        }

        const auto category =
            SaveLoad_GetSaveFileCategory(ResourceManager_GetMissionManager()->GetMission()->GetCategory());
        std::string file_name;

        (void)SaveLoad_GetFilePath(category, a, &file_name);

        const bool saved = SaveQueue_Save(file_name.c_str(), std::format("Test save {}", a).c_str(), false);

        DebugInspect_Show(saved ? std::format("Saved to {}.", file_name)
                                : std::format("{} is saved once that is safe.", file_name));

    } else if (command == "LANES") {
        DebugInspect_Lanes(tokens);

    } else {
        return false;
    }

    return true;
}

void DebugInspect_SetPendingEndTurns(int32_t count) {
    DebugInspect_PendingEndTurns = std::max(count, 0);
    /* the turn being ended now; the next end waits for a later turn */
    DebugInspect_EndTurnSeen = GameManager_TurnCounter;
    DebugInspect_EndTurnTick = 0;
}

void DebugInspect_Tick() {
    if (DebugInspect_PendingEndTurns <= 0 || GameManager_ActiveTurnTeam != GameManager_PlayerTeam ||
        !GameManager_IsMainMenuEnabled || !GameManager_IsActiveTurn(GameManager_PlayerTeam)) {
        return;
    }

    const uint64_t now = SDL_GetTicks();

    /* the turn that was ended last is still going on (the end is being processed) */
    if (DebugInspect_EndTurnSeen == GameManager_TurnCounter && DebugInspect_EndTurnTick == 0) {
        return;
    }

    /* a new turn of the player: the units of the turn start act first */
    if (DebugInspect_EndTurnSeen != GameManager_TurnCounter) {
        DebugInspect_EndTurnSeen = GameManager_TurnCounter;
        DebugInspect_EndTurnTick = now + 1500;

        return;
    }

    if (now < DebugInspect_EndTurnTick) {
        return;
    }

    --DebugInspect_PendingEndTurns;
    DebugInspect_EndTurnTick = 0;

    SDL_Log("Test command: [ENDTURN] ends turn %d, %d more to go.", static_cast<int32_t>(GameManager_TurnCounter),
            DebugInspect_PendingEndTurns);

    GameManager_DebugEndTurn();
}

void DebugInspect_OnUnitSquare(const UnitInfo* unit, Point from) {
    const Point square(unit->grid_x, unit->grid_y);
    DebugInspect_Visits& visits = DebugInspect_Visited[unit->GetId()];

    if (visits.turn != GameManager_TurnCounter) {
        visits.turn = GameManager_TurnCounter;
        visits.squares.clear();
        visits.squares.push_back(from);
    }

    /* back on a square it left earlier in the turn (not the one it just came from: a unit may turn round once) */
    const auto it = std::find(visits.squares.begin(), visits.squares.end(), square);

    if (it != visits.squares.end() && visits.squares.size() >= 2 && it != visits.squares.end() - 1) {
        std::string text;

        for (auto step = it; step != visits.squares.end(); ++step) {
            text += std::format("[{},{}] ", step->x + 1, step->y + 1);
        }

        text += std::format("[{},{}]", square.x + 1, square.y + 1);

        DebugInspect_Returns.push_back({static_cast<uint16_t>(unit->GetId()), GameManager_TurnCounter, text});

        if (DebugInspect_Returns.size() > 500) {
            DebugInspect_Returns.erase(DebugInspect_Returns.begin());
        }
    }

    if (visits.squares.size() < 200) {
        visits.squares.push_back(square);
    }

    if (DebugInspect_Traced.contains(unit->GetId())) {
        Task* const task = unit->GetTask();
        const std::string line =
            std::format("TRACE turn {}: {} [{},{}] -> [{},{}], order {} {}, task {}", GameManager_TurnCounter,
                        ResourceManager_ResourceIdList[unit->GetUnitType()], from.x + 1, from.y + 1, square.x + 1,
                        square.y + 1, OrderLog_GetOrderName(unit->GetOrder()),
                        OrderLog_GetStateName(unit->GetOrderState()), task ? task->WriteStatusLog() : "none");

        SDL_Log("%s (unit %d)", line.c_str(), unit->GetId());

        AILOG(log, "{} (unit {})", line, unit->GetId());

        auto& path = DebugInspect_TracePaths[unit->GetId()];

        if (path.empty() || path.back() != from) {
            path.push_back(from);
        }

        path.push_back(square);

        if (path.size() > 300) {
            path.erase(path.begin(), path.begin() + 100);
        }
    }
}

void DebugInspect_Clear() {
    DebugInspect_Traced.clear();
    DebugInspect_Visited.clear();
    DebugInspect_Returns.clear();
    DebugInspect_TracePaths.clear();
    DebugInspect_PendingEndTurns = 0;
    AiLog_ClearCaptured();
    AutoSurvey_ClearPlanRecords();
}

std::vector<DebugOverlay_Shape> DebugOverlay_GetShapes() {
    std::vector<DebugOverlay_Shape> shapes;

    if (DebugInspect_ClaimsOverlay) {
        for (const AutoClaimInfo& claim : AutoUnits_ListClaims()) {
            const UnitInfo* const owner = DebugInspect_FindUnit(claim.unit_id);

            if (!owner || owner->team != GameManager_PlayerTeam) {
                continue;
            }

            const Point position(owner->grid_x, owner->grid_y);

            if (claim.is_lane) {
                shapes.push_back({claim.lane_start, claim.square, COLOR_GREEN, false});

            } else if (claim.radius > 0) {
                shapes.push_back({Point(claim.square.x - claim.radius, claim.square.y - claim.radius),
                                  Point(claim.square.x + claim.radius, claim.square.y + claim.radius), COLOR_BLUE,
                                  true});

            } else {
                shapes.push_back({position, claim.square, COLOR_YELLOW, false});
                shapes.push_back({claim.square, claim.square, COLOR_YELLOW, true});
            }
        }
    }

    if (DebugInspect_LanesOverlay) {
        for (const auto& record : AutoSurvey_GetPlanRecords()) {
            if (record.team != GameManager_PlayerTeam) {
                continue;
            }

            if (record.ring >= 0) {
                shapes.push_back({Point(record.base.x - record.ring, record.base.y - record.ring),
                                  Point(record.base.x + record.ring, record.base.y + record.ring), COLOR_BLUE, true});
            }

            if (record.has_lane) {
                shapes.push_back({record.lane_start, record.lane_end, COLOR_GREEN, false});
            }
        }
    }

    for (const auto& [id, path] : DebugInspect_TracePaths) {
        for (size_t i = 1; i < path.size(); ++i) {
            shapes.push_back({path[i - 1], path[i], COLOR_RED, false});
        }
    }

    for (auto& shape : shapes) {
        shape.from.x = std::clamp<int32_t>(shape.from.x, 0, ResourceManager_MapSize.x - 1);
        shape.from.y = std::clamp<int32_t>(shape.from.y, 0, ResourceManager_MapSize.y - 1);
        shape.to.x = std::clamp<int32_t>(shape.to.x, 0, ResourceManager_MapSize.x - 1);
        shape.to.y = std::clamp<int32_t>(shape.to.y, 0, ResourceManager_MapSize.y - 1);
    }

    return shapes;
}

#endif /* !defined(NDEBUG) */
