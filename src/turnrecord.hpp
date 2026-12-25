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

#ifndef TURNRECORD_HPP
#define TURNRECORD_HPP

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

/* The lines of a game record (gamerecord.hpp): what changed from the end of one turn to the end of the next. This file
 * knows nothing of the game, it compares two states and writes the difference as JSON, and it reads such lines again.
 * The format is described in docs/game-record.md, tools/gamerecord/gamerecord.py reads it too.
 */

/* what the record keeps of a unit, with the key that stands for it in the file (TurnRecord_FieldKeys) */
enum TurnRecordField : int32_t {
    TURNRECORD_TYPE,
    TURNRECORD_TEAM,
    TURNRECORD_X,
    TURNRECORD_Y,
    /* the id of the unit or building it is inside of */
    TURNRECORD_INSIDE,
    TURNRECORD_HITS,
    /* a sum of TurnRecordMode */
    TURNRECORD_MODE,
    /* the material, fuel or gold on board, for rubble the material in it */
    TURNRECORD_LOAD,
    /* the mark, 1 for a unit without upgrades */
    TURNRECORD_MARK,
    /* the type it builds */
    TURNRECORD_BUILD,
    TURNRECORD_RATE,
    TURNRECORD_REPEAT,
    TURNRECORD_MINING_RAW,
    TURNRECORD_MINING_FUEL,
    TURNRECORD_MINING_GOLD,
    /* how far it scans for its team now, 0 while it does not (inside another unit, disabled): the team sees every cell
     * whose distance from x, y is not larger
     */
    TURNRECORD_SCAN,
    /* the enemy teams that see it, 1 << team each */
    TURNRECORD_SEEN,
    /* the direction it faces, 0 to 7 clockwise from north; for a building the direction of its turret */
    TURNRECORD_ANGLE,
    TURNRECORD_AMMO,
    TURNRECORD_FIELD_COUNT
};

enum TurnRecordMode : int32_t {
    TURNRECORD_MODE_SENTRY = 0x01,
    TURNRECORD_MODE_OFF = 0x02,
    TURNRECORD_MODE_DISABLED = 0x04,
    TURNRECORD_MODE_AUTO_SURVEY = 0x08,
    TURNRECORD_MODE_AUTO_BULLDOZER = 0x10,
    TURNRECORD_MODE_AUTO_REPAIR = 0x20,
    TURNRECORD_MODE_AUTO_UPGRADE = 0x40,
    TURNRECORD_MODE_AUTO_SUPPLY = 0x80,
    TURNRECORD_MODE_AUTO_SCOUT = 0x100,
};

/* no unit, no type */
constexpr int32_t TURNRECORD_NONE = -1;

struct TurnRecordUnit {
    std::array<int32_t, TURNRECORD_FIELD_COUNT> values;
    /* the types a factory or builder has still to build, the present one first; only written for two or more */
    std::vector<int32_t> queue;
    /* the turns the present job still takes at x1 (at x2 and x4 as many count for one turn), only written when the job
     * or its speed changes
     */
    int32_t turns_left{0};

    TurnRecordUnit();
};

struct TurnRecordState {
    /* by id */
    std::map<uint32_t, TurnRecordUnit> units;
    /* the numbers of each team, in an order that only the caller knows */
    std::vector<std::vector<int32_t>> teams;
};

/* one unit hit another, all hits of the pair in a turn together */
struct TurnRecordHit {
    uint32_t attacker;
    int32_t attacker_type;
    int32_t attacker_team;
    uint32_t target;
    int32_t target_type;
    int32_t target_team;
    int32_t damage;
    bool destroyed;
    /* the target's team saw the attacker when it fired first */
    bool was_seen{true};
};

/* an enemy unit that a team saw in the turn but not at its end, and where it was when it left the sight of the team */
struct TurnRecordSighting {
    int32_t team;
    uint32_t unit;
    int32_t x;
    int32_t y;
};

enum TurnRecordActKind : char {
    /* a unit went over the map: id, duration in ticks, x and y where it began, and the way */
    TURNRECORD_ACT_MOVE = 'm',
    /* a shot that hit: attacker id, target id, damage, hits left */
    TURNRECORD_ACT_HIT = 'f',
    /* a unit or factory began or resumed a job: its id, the type it builds, the speed */
    TURNRECORD_ACT_JOB = 'j',
    /* a unit or building was finished: id, type, team, x, y */
    TURNRECORD_ACT_FINISHED = 'n',
    /* an upgrade was paid for: team, unit type */
    TURNRECORD_ACT_UPGRADE = 'u',
};

/* something that happened in the turn; a turn has a list of them in the order in which they began */
struct TurnRecordAct {
    char kind;
    /* game ticks since the end of the turn before, a normal game has 24 a second */
    int32_t tick;
    std::vector<int32_t> values;
    /* of a move: a letter for every square (TurnRecord_GetStep), empty when the unit appeared at x, y, for example out
     * of a transport
     */
    std::string way;
};

/* What happened in the turn and does not follow from the state at its end: what the teams saw and surveyed, and the
 * order of things. What they see at the end of a turn is in TURNRECORD_SCAN and TURNRECORD_SEEN of the units.
 */
struct TurnRecordTrace {
    std::vector<TurnRecordSighting> sightings;
    /* for each team the cells seen in passing, neither at the end of the turn before nor at the end of this one
     * (TurnRecord_GetRuns)
     */
    std::vector<std::string> passed;
    /* for each team the cells its surveyors examined since the line before, all of them in the first line and after a
     * load (TurnRecord_GetRuns)
     */
    std::vector<std::string> surveyed{};
    std::vector<TurnRecordAct> acts{};
    /* where the packed save of the beginning of the turn starts in the file of the saves, -1 for none */
    int64_t save{-1};
};

/* an upgrade the team paid for: an attribute of a unit type (UnitValues) and its new value */
struct TurnRecordUpgrade {
    int32_t team;
    int32_t unit_type;
    int32_t attribute;
    int32_t value;
};

/* how a game ended, written with its last line */
struct TurnRecordResult {
    /* the player has won */
    bool won{false};
    /* the place of each team, 0 for a team that was out before the end */
    std::vector<int32_t> places;
};

/* what a line says besides the state */
struct TurnRecordLine {
    /* "t", "start", "load" or "end" */
    std::string kind;
    int32_t turn{0};
    std::vector<TurnRecordHit> hits;
    /* the game was over with this line */
    bool is_over{false};
    TurnRecordResult result;
    TurnRecordTrace trace;
};

extern const std::array<const char*, TURNRECORD_FIELD_COUNT> TurnRecord_FieldKeys;

/* The line of a turn, with a line break: \p kind is "t" for the end of a turn, "start", "load" or "end". An empty
 * \p before gives the whole state. \p result is given when the game is over, \p trace when there is something in it.
 */
[[nodiscard]] std::string TurnRecord_GetLine(const char* kind, int32_t turn, const TurnRecordState& before,
                                             const TurnRecordState& after, const std::vector<TurnRecordHit>& hits,
                                             const std::vector<TurnRecordUpgrade>& upgrades,
                                             const TurnRecordResult* result = nullptr,
                                             const TurnRecordTrace* trace = nullptr);

/* Reads the kind and turn at the beginning of a line, without the rest of it. */
[[nodiscard]] bool TurnRecord_ReadKind(const std::string& text, std::string& kind, int32_t& turn);

/* Reads a line that TurnRecord_GetLine() made: \p state becomes the state after it. Only the upgrades are left out.
 *
 * \return false when \p text is no such line, for example one cut short by a crash; \p state is then unchanged.
 */
[[nodiscard]] bool TurnRecord_ReadLine(const std::string& text, TurnRecordState& state, TurnRecordLine& line);

/* The marked cells of a map, row by row, as text: how many cells are not marked, how many are, and so on up to the last
 * marked cell. Each number is written with the letters of Base64, five bits a letter, the lowest first, and 32 added to
 * a letter that others follow. Empty when no cell is marked.
 */
[[nodiscard]] std::string TurnRecord_GetRuns(const std::vector<bool>& cells);
/* the cells of a map with \p count cells again, those that a damaged text leaves out are not marked */
[[nodiscard]] std::vector<bool> TurnRecord_ReadRuns(const std::string& text, size_t count);

/* The amounts (0 to 31) in the cells of a map, row by row, as text in the same letters: how many cells have none, then
 * the amount in the next one, and so on up to the last cell with any.
 */
[[nodiscard]] std::string TurnRecord_GetAmounts(const std::vector<uint8_t>& cells);

/* The letter of a step to a neighbouring cell, "a" for north and on clockwise to "h", or 0 when it is no such step. */
[[nodiscard]] char TurnRecord_GetStep(int32_t offset_x, int32_t offset_y);

/* adds a hit to those of the turn */
void TurnRecord_AddHit(std::vector<TurnRecordHit>& hits, const TurnRecordHit& hit);

#endif /* TURNRECORD_HPP */
