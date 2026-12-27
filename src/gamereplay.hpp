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

#ifndef GAMEREPLAY_HPP
#define GAMEREPLAY_HPP

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <vector>

#include "gamerecordfolder.hpp"

/* A game record (gamerecord.hpp) as a list of turns for the replay (replaymenu.hpp), and the war diary: what happened in
 * the game, in short. Like turnrecord.hpp this knows nothing of the game.
 */

/* what the replay has to know of a unit type */
struct GameReplayType {
    GameRecordUnitKind kind{GAME_RECORD_UNIT_KIND_NONE};
    /* a mining station */
    bool is_mine{false};
    /* the first one of the game stands in the diary */
    bool is_notable{false};
};

using GameReplayTypes = std::function<GameReplayType(int32_t)>;

/* only what the replay shows, a long game has a million of them */
struct GameReplayUnit {
    uint32_t id;
    int16_t type;
    int16_t x;
    int16_t y;
    int16_t scan;
    /* the enemy teams that see it, 1 << team each */
    uint16_t seen;
    uint8_t team;
    /* GameRecordUnitKind, NONE for what only scans */
    uint8_t kind;
};

/* something was destroyed */
struct GameReplayLoss {
    /* -1 when nobody knows */
    int32_t attacker_team;
    int32_t team;
    int32_t type;
    int32_t x;
    int32_t y;
    /* the team saw who fired */
    bool was_seen;
};

struct GameReplayTeam {
    int32_t units{0};
    int32_t buildings{0};
    int32_t points{0};
    /* enemy units and buildings destroyed and own ones lost until then */
    int32_t destroyed{0};
    int32_t lost{0};
};

enum WarDiaryKind : int32_t {
    /* the first hit between team and other_team */
    WAR_DIARY_FIRST_SHOTS,
    /* the first loss of the game: type of team, by other_team */
    WAR_DIARY_FIRST_LOSS,
    /* the first one of a type in the game, by team */
    WAR_DIARY_FIRST_TYPE,
    /* team lost count units and buildings until last_turn, most of them to other_team */
    WAR_DIARY_LOSSES,
    /* team lost a mining station to other_team */
    WAR_DIARY_MINE_LOST,
    /* team took over a unit or building of other_team */
    WAR_DIARY_CAPTURED,
    /* team has the most points, count of them */
    WAR_DIARY_LEAD,
    /* team has nothing left */
    WAR_DIARY_OUT,
    /* the game is over, team has won */
    WAR_DIARY_OVER,
};

struct WarDiaryEvent {
    WarDiaryKind kind;
    int32_t turn;
    /* -1 where the value has no meaning or nobody knows it, for all below */
    int32_t team{-1};
    int32_t other_team{-1};
    int32_t type{-1};
    int32_t count{-1};
    int32_t last_turn{-1};
    int32_t x{-1};
    int32_t y{-1};
};

struct GameReplayTurn {
    int32_t turn{0};
    std::vector<GameReplayUnit> units;
    /* by team number */
    std::vector<GameReplayTeam> teams;
    std::vector<GameReplayLoss> losses;
    /* what the diary needs besides: first shots, captures and finished units, not filtered */
    std::vector<WarDiaryEvent> marks;
    /* hits of the turn: attacker team, target team, and whether the target saw it */
    struct Hit {
        int32_t attacker_team;
        int32_t team;
        bool was_seen;
    };
    std::vector<Hit> hits;
};

struct GameReplay {
    GameRecordSummary summary;
    /* one for each turn, the first is the state in which the record begins */
    std::vector<GameReplayTurn> turns;
    /* the turns whose start was saved, with the places for GameRecordFolder_ReadSave() */
    std::map<int32_t, int64_t> saves;
    /* the team with the first place, -1 for none or a game that is not over */
    int32_t winner{-1};
};

/* no team: everything is shown */
constexpr int32_t GAMEREPLAY_ALL{-1};

/* What the replay of a record may show (GameRecordFolder_IsVisible()): GAMEREPLAY_ALL, or the one team that it is
 * limited to.
 *
 * \return false when there is nothing it may show
 */
[[nodiscard]] bool GameReplay_GetView(const GameRecordSummary& summary, bool show_all, int32_t& viewer);

/* Reads the record \p path. Turns given up by loading an older save are left out.
 *
 * \return false when there is no turn in it
 */
[[nodiscard]] bool GameReplay_Read(const std::filesystem::path& path, const GameReplayTypes& get_type,
                                   GameReplay& replay);

/* the index of \p turn in GameReplay::turns, or of the nearest one there is */
[[nodiscard]] int32_t GameReplay_Find(const GameReplay& replay, int32_t turn);

/* the last turn until \p turn whose start was saved, -1 for none */
[[nodiscard]] int32_t GameReplay_FindSave(const GameReplay& replay, int32_t turn);

/* the cells of the map that \p team sees at the end of a turn, all of them for GAMEREPLAY_ALL */
[[nodiscard]] std::vector<bool> GameReplay_GetSight(const GameReplay& replay, int32_t index, int32_t team);

/* whether \p viewer sees the unit at the end of the turn */
[[nodiscard]] bool GameReplay_IsSeen(const GameReplay& replay, const GameReplayUnit& unit, int32_t viewer);

/* The diary in the order of the turns, with what \p viewer took part in and could know, or everything for
 * GAMEREPLAY_ALL.
 */
[[nodiscard]] std::vector<WarDiaryEvent> GameReplay_GetDiary(const GameReplay& replay, const GameReplayTypes& get_type,
                                                             int32_t viewer);

#endif /* GAMEREPLAY_HPP */
