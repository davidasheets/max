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

#include "gamereplay.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <utility>

/* the numbers of a team in a record (GameRecord_TeamKeys) */
static constexpr size_t GameReplay_PointsIndex{1};
/* a diary entry for losses needs so many of them, tells of at most so many turns, and ends with a quiet turn */
static constexpr int32_t GameReplay_LossesMinimum{5};
static constexpr int32_t GameReplay_LossesTurns{10};
/* a new leader has to stay in front so long */
static constexpr int32_t GameReplay_LeadTurns{5};
/* a team number in a damaged file */
static constexpr int32_t GameReplay_TeamLimit{16};

bool GameReplay_GetView(const GameRecordSummary& summary, bool show_all, int32_t& viewer) {
    size_t count = 0;

    for (const GameRecordTeam& team : summary.teams) {
        if (GameRecordFolder_IsVisible(summary, team.team, show_all)) {
            viewer = team.team;
            ++count;
        }
    }

    if (count == summary.teams.size() && !summary.is_network) {
        viewer = GAMEREPLAY_ALL;
    }

    return count > 0;
}

static bool GameReplay_IsTeam(int32_t team) { return team >= 0 && team < GameReplay_TeamLimit; }

static GameReplayTurn GameReplay_GetTurn(const TurnRecordState& state, const GameReplayTypes& get_type) {
    GameReplayTurn result;

    result.teams.resize(state.teams.size());

    for (size_t team = 0; team < state.teams.size(); ++team) {
        if (state.teams[team].size() > GameReplay_PointsIndex) {
            result.teams[team].points = state.teams[team][GameReplay_PointsIndex];
        }
    }

    for (const auto& [id, unit] : state.units) {
        const int32_t team = unit.values[TURNRECORD_TEAM];

        if (!GameReplay_IsTeam(team)) {
            continue;
        }

        const GameRecordUnitKind kind = get_type(unit.values[TURNRECORD_TYPE]).kind;

        if (kind != GAME_RECORD_UNIT_KIND_NONE) {
            if (result.teams.size() <= static_cast<size_t>(team)) {
                result.teams.resize(team + 1);
            }

            GameReplayTeam& entry = result.teams[team];

            ++(kind == GAME_RECORD_UNIT_KIND_BUILDING ? entry.buildings : entry.units);
        }

        /* what is inside another unit is not on the map */
        if (unit.values[TURNRECORD_INSIDE] == TURNRECORD_NONE &&
            (kind != GAME_RECORD_UNIT_KIND_NONE || unit.values[TURNRECORD_SCAN] > 0)) {
            result.units.push_back({id, static_cast<int16_t>(unit.values[TURNRECORD_TYPE]),
                                    static_cast<int16_t>(unit.values[TURNRECORD_X]),
                                    static_cast<int16_t>(unit.values[TURNRECORD_Y]),
                                    static_cast<int16_t>(unit.values[TURNRECORD_SCAN]),
                                    static_cast<uint16_t>(unit.values[TURNRECORD_SEEN]), static_cast<uint8_t>(team),
                                    static_cast<uint8_t>(kind)});
        }
    }

    return result;
}

/* what the line says besides the state: hits, losses, finished and captured units */
static void GameReplay_AddEvents(GameReplayTurn& turn, const TurnRecordLine& line, const TurnRecordState& before,
                                 const TurnRecordState& after, const GameReplayTypes& get_type) {
    for (const TurnRecordHit& hit : line.hits) {
        if (!GameReplay_IsTeam(hit.target_team)) {
            continue;
        }

        const int32_t attacker_team = GameReplay_IsTeam(hit.attacker_team) ? hit.attacker_team : -1;

        turn.hits.push_back({attacker_team, hit.target_team, hit.was_seen});

        if (hit.destroyed && get_type(hit.target_type).kind != GAME_RECORD_UNIT_KIND_NONE) {
            const auto unit = before.units.find(hit.target);
            const bool is_known = unit != before.units.end();

            turn.losses.push_back({attacker_team, hit.target_team, hit.target_type,
                                   is_known ? unit->second.values[TURNRECORD_X] : -1,
                                   is_known ? unit->second.values[TURNRECORD_Y] : -1, hit.was_seen});
        }
    }

    for (const TurnRecordAct& act : line.trace.acts) {
        if (act.kind == TURNRECORD_ACT_FINISHED && act.values.size() >= 5 && GameReplay_IsTeam(act.values[2]) &&
            get_type(act.values[1]).is_notable) {
            WarDiaryEvent event{WAR_DIARY_FIRST_TYPE, line.turn, act.values[2]};

            event.type = act.values[1];
            event.x = act.values[3];
            event.y = act.values[4];

            turn.marks.push_back(event);
        }
    }

    for (const auto& [id, unit] : after.units) {
        const auto old = before.units.find(id);

        if (old == before.units.end()) {
            continue;
        }

        const int32_t team = unit.values[TURNRECORD_TEAM];
        const int32_t old_team = old->second.values[TURNRECORD_TEAM];

        if (team != old_team && GameReplay_IsTeam(team) && GameReplay_IsTeam(old_team) &&
            get_type(unit.values[TURNRECORD_TYPE]).kind != GAME_RECORD_UNIT_KIND_NONE) {
            WarDiaryEvent event{WAR_DIARY_CAPTURED, line.turn, team, old_team, unit.values[TURNRECORD_TYPE]};

            event.x = unit.values[TURNRECORD_X];
            event.y = unit.values[TURNRECORD_Y];

            turn.marks.push_back(event);
        }
    }
}

bool GameReplay_Read(const std::filesystem::path& path, const GameReplayTypes& get_type, GameReplay& replay) {
    GameReplay result;

    result.summary = GameRecordFolder_GetSummary(path);

    if (!result.summary.is_valid) {
        return false;
    }

    std::ifstream file(path, std::ios::binary);
    std::string text;
    TurnRecordState state;

    /* the header */
    std::getline(file, text);

    while (std::getline(file, text)) {
        TurnRecordState before = state;
        TurnRecordLine line;

        if (!TurnRecord_ReadLine(text, state, line)) {
            continue;
        }

        const bool is_whole = line.kind == "start" || line.kind == "load";

        if (line.kind == "load") {
            while (!result.turns.empty() && result.turns.back().turn >= line.turn) {
                result.turns.pop_back();
            }

            /* the start of the turn that was loaded is the same as before */
            result.saves.erase(result.saves.upper_bound(line.turn), result.saves.end());
        }

        if (line.trace.save >= 0) {
            result.saves[line.turn] = line.trace.save;
        }

        GameReplayTurn turn = GameReplay_GetTurn(state, get_type);

        turn.turn = line.turn;

        if (!is_whole) {
            GameReplay_AddEvents(turn, line, before, state, get_type);
        }

        if (!is_whole && !result.turns.empty() && result.turns.back().turn == line.turn) {
            /* the state in which the record begins and the end of the same turn, or the game was left in this turn */
            GameReplayTurn& last = result.turns.back();

            turn.losses.insert(turn.losses.begin(), last.losses.begin(), last.losses.end());
            turn.marks.insert(turn.marks.begin(), last.marks.begin(), last.marks.end());
            turn.hits.insert(turn.hits.begin(), last.hits.begin(), last.hits.end());

            last = std::move(turn);

        } else {
            result.turns.push_back(std::move(turn));
        }

        result.winner = -1;

        if (line.is_over) {
            const auto& places = line.result.places;
            const auto winner = std::find(places.begin(), places.end(), 1);

            if (line.result.won) {
                /* the goal of a mission does not go by the places */
                result.winner = result.summary.player;

            } else if (winner != places.end() && winner - places.begin() != result.summary.player) {
                result.winner = static_cast<int32_t>(winner - places.begin());
            }
        }
    }

    /* the sums over the turns */
    std::vector<GameReplayTeam> sums(GameReplay_TeamLimit);

    for (GameReplayTurn& turn : result.turns) {
        for (const GameReplayLoss& loss : turn.losses) {
            ++sums[loss.team].lost;

            if (loss.attacker_team >= 0 && loss.attacker_team != loss.team) {
                ++sums[loss.attacker_team].destroyed;
            }
        }

        for (size_t team = 0; team < turn.teams.size() && team < sums.size(); ++team) {
            turn.teams[team].destroyed = sums[team].destroyed;
            turn.teams[team].lost = sums[team].lost;
        }
    }

    if (result.turns.empty()) {
        return false;
    }

    replay = std::move(result);

    return true;
}

int32_t GameReplay_Find(const GameReplay& replay, int32_t turn) {
    const auto it = std::lower_bound(replay.turns.begin(), replay.turns.end(), turn,
                                     [](const GameReplayTurn& entry, int32_t value) { return entry.turn < value; });

    return std::clamp(static_cast<int32_t>(it - replay.turns.begin()), 0,
                      std::max(0, static_cast<int32_t>(replay.turns.size()) - 1));
}

int32_t GameReplay_FindSave(const GameReplay& replay, int32_t turn) {
    const auto next = replay.saves.upper_bound(turn);

    return next == replay.saves.begin() ? -1 : std::prev(next)->first;
}

std::vector<bool> GameReplay_GetSight(const GameReplay& replay, int32_t index, int32_t team) {
    const int32_t width = std::max(0, replay.summary.map_width);
    const int32_t height = std::max(0, replay.summary.map_height);
    const bool sees_all = team == GAMEREPLAY_ALL || replay.summary.all_visible;
    std::vector<bool> result(static_cast<size_t>(width) * height, sees_all);

    if (sees_all || index < 0 || index >= static_cast<int32_t>(replay.turns.size())) {
        return result;
    }

    for (const GameReplayUnit& unit : replay.turns[index].units) {
        const int32_t scan = unit.scan;

        if (unit.team != team || scan <= 0) {
            continue;
        }

        for (int32_t y = std::max(0, unit.y - scan); y <= std::min(height - 1, unit.y + scan); ++y) {
            for (int32_t x = std::max(0, unit.x - scan); x <= std::min(width - 1, unit.x + scan); ++x) {
                const int32_t dx = x - unit.x;
                const int32_t dy = y - unit.y;

                if (dx * dx + dy * dy <= scan * scan) {
                    result[static_cast<size_t>(width) * y + x] = true;
                }
            }
        }
    }

    return result;
}

bool GameReplay_IsSeen(const GameReplay& replay, const GameReplayUnit& unit, int32_t viewer) {
    return viewer == GAMEREPLAY_ALL || unit.team == viewer || replay.summary.all_visible ||
           (unit.seen & (1 << viewer)) != 0;
}

/* who fired, as far as the viewer knows */
static int32_t GameReplay_GetAttacker(int32_t attacker_team, int32_t team, bool was_seen, int32_t viewer) {
    return viewer != GAMEREPLAY_ALL && team == viewer && !was_seen ? -1 : attacker_team;
}

static void GameReplay_AddLosses(const GameReplay& replay, int32_t viewer, std::vector<WarDiaryEvent>& diary) {
    struct Run {
        int32_t first_turn{0};
        int32_t last_turn{0};
        int32_t count{0};
        /* -1 is the unknown attacker */
        std::map<int32_t, int32_t> attackers;
        int32_t x{-1};
        int32_t y{-1};
    };

    std::map<int32_t, Run> runs;

    const auto end_run = [&diary](int32_t team, const Run& run) {
        if (run.count < GameReplay_LossesMinimum) {
            return;
        }

        const auto most = std::max_element(run.attackers.begin(), run.attackers.end(),
                                           [](const auto& a, const auto& b) { return a.second < b.second; });
        WarDiaryEvent event{WAR_DIARY_LOSSES, run.first_turn, team, most->first};

        event.count = run.count;
        event.last_turn = run.last_turn;
        event.x = run.x;
        event.y = run.y;

        diary.push_back(event);
    };

    for (const GameReplayTurn& turn : replay.turns) {
        for (auto it = runs.begin(); it != runs.end();) {
            if (turn.turn > it->second.last_turn + 1 ||
                turn.turn >= it->second.first_turn + GameReplay_LossesTurns) {
                end_run(it->first, it->second);

                it = runs.erase(it);

            } else {
                ++it;
            }
        }

        for (const GameReplayLoss& loss : turn.losses) {
            if (viewer != GAMEREPLAY_ALL && loss.team != viewer) {
                continue;
            }

            Run& run = runs[loss.team];

            if (run.count == 0) {
                run.first_turn = turn.turn;
                run.x = loss.x;
                run.y = loss.y;
            }

            run.last_turn = turn.turn;
            ++run.count;
            ++run.attackers[GameReplay_GetAttacker(loss.attacker_team, loss.team, loss.was_seen, viewer)];
        }
    }

    for (const auto& [team, run] : runs) {
        end_run(team, run);
    }
}

static void GameReplay_AddLeaders(const GameReplay& replay, std::vector<WarDiaryEvent>& diary) {
    /* the team with more points than every other one, or -1 */
    const auto get_leader = [](const GameReplayTurn& turn) {
        int32_t result = -1;
        int32_t most = 0;

        for (size_t team = 0; team < turn.teams.size(); ++team) {
            if (turn.teams[team].points > most) {
                most = turn.teams[team].points;
                result = static_cast<int32_t>(team);

            } else if (turn.teams[team].points == most) {
                result = -1;
            }
        }

        return result;
    };

    int32_t leader = -1;

    for (size_t i = 0; i < replay.turns.size(); ++i) {
        const int32_t team = get_leader(replay.turns[i]);

        if (team < 0 || team == leader) {
            continue;
        }

        bool stays = true;

        for (size_t j = i + 1; j < replay.turns.size() && j <= i + GameReplay_LeadTurns && stays; ++j) {
            stays = get_leader(replay.turns[j]) == team;
        }

        if (stays) {
            WarDiaryEvent event{WAR_DIARY_LEAD, replay.turns[i].turn, team};

            event.count = replay.turns[i].teams[team].points;

            diary.push_back(event);

            leader = team;
        }
    }
}

std::vector<WarDiaryEvent> GameReplay_GetDiary(const GameReplay& replay, const GameReplayTypes& get_type,
                                               int32_t viewer) {
    std::vector<WarDiaryEvent> result;
    std::set<std::pair<int32_t, int32_t>> wars;
    std::set<int32_t> types;
    std::array<bool, GameReplay_TeamLimit> was_there{};
    bool has_loss = false;

    const auto concerns = [viewer](int32_t team, int32_t other_team) {
        return viewer == GAMEREPLAY_ALL || team == viewer || other_team == viewer;
    };

    for (size_t i = 0; i < replay.turns.size(); ++i) {
        const GameReplayTurn& turn = replay.turns[i];

        if (i == 0) {
            for (const GameReplayUnit& unit : turn.units) {
                if (concerns(unit.team, -1)) {
                    types.insert(unit.type);
                }
            }
        }

        for (const GameReplayTurn::Hit& hit : turn.hits) {
            const int32_t attacker = GameReplay_GetAttacker(hit.attacker_team, hit.team, hit.was_seen, viewer);

            if (attacker >= 0 && attacker != hit.team && concerns(attacker, hit.team) &&
                wars.insert(std::minmax(attacker, hit.team)).second) {
                result.push_back({WAR_DIARY_FIRST_SHOTS, turn.turn, attacker, hit.team});
            }
        }

        for (const GameReplayLoss& loss : turn.losses) {
            const int32_t attacker = GameReplay_GetAttacker(loss.attacker_team, loss.team, loss.was_seen, viewer);

            if (!concerns(attacker, loss.team)) {
                continue;
            }

            const bool is_mine = get_type(loss.type).is_mine;

            if (!has_loss || is_mine) {
                WarDiaryEvent event{is_mine ? WAR_DIARY_MINE_LOST : WAR_DIARY_FIRST_LOSS, turn.turn, loss.team,
                                    attacker, loss.type};

                event.x = loss.x;
                event.y = loss.y;

                result.push_back(event);
            }

            has_loss = true;
        }

        for (const WarDiaryEvent& mark : turn.marks) {
            if (concerns(mark.team, mark.other_team) &&
                (mark.kind != WAR_DIARY_FIRST_TYPE || types.insert(mark.type).second)) {
                result.push_back(mark);
            }
        }

        for (int32_t team = 0; team < GameReplay_TeamLimit; ++team) {
            const bool is_there = static_cast<size_t>(team) < turn.teams.size() &&
                                  turn.teams[team].units + turn.teams[team].buildings > 0;

            if (was_there[team] && !is_there && concerns(team, -1)) {
                result.push_back({WAR_DIARY_OUT, turn.turn, team});
            }

            was_there[team] = is_there;
        }
    }

    GameReplay_AddLosses(replay, viewer, result);

    /* the points of all teams stand on the Reports screen, but not in the record of a network game */
    if (!replay.summary.is_network) {
        GameReplay_AddLeaders(replay, result);
    }

    std::stable_sort(result.begin(), result.end(),
                     [](const WarDiaryEvent& a, const WarDiaryEvent& b) { return a.turn < b.turn; });

    if (replay.summary.is_over && !replay.turns.empty()) {
        result.push_back({WAR_DIARY_OVER, replay.turns.back().turn, replay.winner});
    }

    return result;
}
