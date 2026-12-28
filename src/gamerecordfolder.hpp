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

#ifndef GAMERECORDFOLDER_HPP
#define GAMERECORDFOLDER_HPP

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "turnrecord.hpp"

/* The files of the game records (gamerecord.hpp) for the Game Replays screen: list, contents and deletion. Like
 * turnrecord.hpp this knows nothing of the game.
 */

inline constexpr const char* GameRecordFolder_Extension{".maxrec"};
/* the map (unless it came with the game) and the saves of a record, in a file of the same name: packed as .gz files,
 * one after the other
 */
inline constexpr const char* GameRecordFolder_SavesExtension{".maxsaves"};
/* the war diary that the replay exported */
inline constexpr const char* GameRecordFolder_DiaryExtension{".html"};

struct GameRecordTeam {
    int32_t team{0};
    bool is_computer{false};
    /* the name of the player, empty in a record without names */
    std::string name;
    int32_t clan{0};
    int32_t strategy{0};
    /* what the team had at the end of the record and did until then, set by GameRecordFolder_Read() */
    int32_t units{0};
    int32_t buildings{0};
    int32_t destroyed{0};
    int32_t lost{0};
};

struct GameRecordSummary {
    std::filesystem::path path;
    /* the file name without the extension, "2026-12-25_102648" */
    std::string name;
    /* "2026-12-25 10:26", empty when the file has another name */
    std::string date;
    /* with the saves */
    uint64_t size{0};
    /* the first line could be read, else only the values above are set */
    bool is_valid{false};
    std::string version;
    std::string map;
    /* for CustomMaps_FindWorldByKey() */
    std::string map_key;
    /* where the packed map begins in the file of the saves, -1 for none, and its CustomMapWorldType */
    int64_t map_place{-1};
    int32_t map_type{-1};
    int32_t map_width{0};
    int32_t map_height{0};
    int32_t player{0};
    bool is_network{false};
    /* every team saw the whole map */
    bool all_visible{false};
    std::vector<GameRecordTeam> teams;
    int32_t last_turn{0};
    /* the game was played to its end, not left */
    bool is_over{false};
    bool has_won{false};
};

struct GameRecordContents {
    int32_t first_turn{0};
    /* the state after the last line */
    TurnRecordState state;
};

enum GameRecordUnitKind : int32_t {
    GAME_RECORD_UNIT_KIND_NONE,
    GAME_RECORD_UNIT_KIND_UNIT,
    GAME_RECORD_UNIT_KIND_BUILDING,
};

/* the record \p path; reads only its first and last lines */
[[nodiscard]] GameRecordSummary GameRecordFolder_GetSummary(const std::filesystem::path& path);

/* the records in \p base, the newest first */
[[nodiscard]] std::vector<GameRecordSummary> GameRecordFolder_List(const std::filesystem::path& base);

/* Reads the whole record and completes \p summary. Turns given up by loading an older save do not count.
 *
 * \param get_kind Tells whether a unit type counts as a unit, a building or neither (roads and the like).
 */
[[nodiscard]] bool GameRecordFolder_Read(GameRecordSummary& summary, GameRecordContents& contents,
                                         const std::function<GameRecordUnitKind(int32_t)>& get_kind);

/* Whether there are teams that the player may want to keep hidden, above all while the game goes on. Not in a game of
 * computer players alone, and not in a network game, whose record has only the player's own team.
 */
[[nodiscard]] bool GameRecordFolder_CanHide(const GameRecordSummary& summary);

/* Whether the screen tells what the team had. With \p show_all every team that is in the record, else only the player's
 * own one, and none when several human players shared the computer.
 */
[[nodiscard]] bool GameRecordFolder_IsVisible(const GameRecordSummary& summary, int32_t team, bool show_all);

/* Unpacks what begins at \p place in the saves of the record \p path: a save (TurnRecordTrace::save) or the map
 * (GameRecordSummary::map_place).
 *
 * \return false when the file is missing or the save is damaged
 */
[[nodiscard]] bool GameRecordFolder_ReadSave(const std::filesystem::path& path, int64_t place, std::string& save);

/* The part of a record that belongs to a save made in one of its turns: what comes after it is given up when the game
 * is played on from there.
 */
struct GameRecordCut {
    /* bytes of the record and of its saves that stay */
    uint64_t size{0};
    uint64_t saves_size{0};
    /* the last turn that is given up, -1 when none is: the end of a game that was only left does not count */
    int32_t last_lost_turn{-1};
};

/* Finds the end of the record \p path as it was at the start of \p turn.
 *
 * \param size The size of the record when the game was saved, 0 when unknown. It finds the right place when
 * the turn was played several times. A value that does not fit is not used.
 *
 * \return false when the record cannot be read or begins later
 */
[[nodiscard]] bool GameRecordFolder_FindCut(const std::filesystem::path& path, int32_t turn, uint64_t size,
                                            GameRecordCut& cut);

/* Takes what comes after \p cut away from the record \p path and its saves. */
[[nodiscard]] bool GameRecordFolder_Cut(const std::filesystem::path& path, const GameRecordCut& cut,
                                        std::string& error);

/* Makes the record \p target, which must not exist, from the part of \p path before \p cut. */
[[nodiscard]] bool GameRecordFolder_Copy(const std::filesystem::path& path, const GameRecordCut& cut,
                                         const std::filesystem::path& target, std::string& error);

/* Deletes the record \p path with its saves and its diary. Only a record right in \p base is deleted.
 *
 * \return true when it is gone, else false with \p error set.
 */
[[nodiscard]] bool GameRecordFolder_Delete(const std::filesystem::path& base, const std::filesystem::path& path,
                                           std::string& error);

#endif /* GAMERECORDFOLDER_HPP */
