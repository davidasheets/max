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

#include "turnrecord.hpp"

#include <algorithm>
#include <charconv>
#include <nlohmann/json.hpp>

using json = nlohmann::ordered_json;

const std::array<const char*, TURNRECORD_FIELD_COUNT> TurnRecord_FieldKeys{"t", "o", "x", "y", "i", "h", "m", "l",
                                                                           "v", "b", "r", "p", "R", "F", "G", "c", "s",
                                                                           "d", "a"};

TurnRecordUnit::TurnRecordUnit() {
    values.fill(0);

    values[TURNRECORD_INSIDE] = TURNRECORD_NONE;
    values[TURNRECORD_BUILD] = TURNRECORD_NONE;
}

/* [id, key, value, ...] with the fields that differ, but not a move: those are in a list of their own */
static json TurnRecord_GetUnit(uint32_t id, const TurnRecordUnit& before, const TurnRecordUnit& after, bool is_new) {
    json result = json::array({id});

    for (size_t i = 0; i < after.values.size(); ++i) {
        if (before.values[i] != after.values[i] && (is_new || (i != TURNRECORD_X && i != TURNRECORD_Y))) {
            result.push_back(TurnRecord_FieldKeys[i]);
            result.push_back(after.values[i]);
        }
    }

    if (after.values[TURNRECORD_BUILD] != TURNRECORD_NONE &&
        (before.values[TURNRECORD_BUILD] != after.values[TURNRECORD_BUILD] ||
         before.values[TURNRECORD_RATE] != after.values[TURNRECORD_RATE] || before.turns_left < after.turns_left)) {
        result.push_back("n");
        result.push_back(after.turns_left);
    }

    /* the first item of a longer queue goes with every finished unit: b tells it, the rest is as it was */
    const bool is_queue_known =
        before.queue == after.queue ||
        (!before.queue.empty() && std::equal(before.queue.begin() + 1, before.queue.end(), after.queue.begin(),
                                             after.queue.end())) ||
        (before.queue.size() < 2 && after.queue.size() < 2);

    if (!is_queue_known) {
        result.push_back("q");
        result.push_back(after.queue);
    }

    return result;
}

std::string TurnRecord_GetLine(const char* kind, int32_t turn, const TurnRecordState& before,
                               const TurnRecordState& after, const std::vector<TurnRecordHit>& hits,
                               const std::vector<TurnRecordUpgrade>& upgrades, const TurnRecordResult* result,
                               const TurnRecordTrace* trace) {
    json line;
    json created = json::array();
    json changed = json::array();
    json moved = json::array();
    json gone = json::array();
    json teams = json::array();
    json hit_rows = json::array();
    json upgrade_rows = json::array();
    json sighting_rows = json::array();
    json passed_rows = json::array();
    json surveyed_rows = json::array();
    json act_rows = json::array();

    line[kind] = turn;

    if (result) {
        line["over"] = {{"won", result->won ? 1 : 0}, {"places", result->places}};
    }

    for (const auto& [id, unit] : after.units) {
        const auto it = before.units.find(id);

        if (it == before.units.end()) {
            created.push_back(TurnRecord_GetUnit(id, TurnRecordUnit(), unit, true));

            continue;
        }

        if (it->second.values[TURNRECORD_X] != unit.values[TURNRECORD_X] ||
            it->second.values[TURNRECORD_Y] != unit.values[TURNRECORD_Y]) {
            moved.push_back(id);
            moved.push_back(unit.values[TURNRECORD_X]);
            moved.push_back(unit.values[TURNRECORD_Y]);
        }

        if (json row = TurnRecord_GetUnit(id, it->second, unit, false); row.size() > 1) {
            changed.push_back(std::move(row));
        }
    }

    for (const auto& [id, unit] : before.units) {
        if (!after.units.contains(id)) {
            gone.push_back(id);
        }
    }

    for (size_t team = 0; team < after.teams.size(); ++team) {
        const std::vector<int32_t>& values = after.teams[team];
        json row = json::array({team});

        for (size_t i = 0; i < values.size(); ++i) {
            const int32_t old_value =
                team < before.teams.size() && i < before.teams[team].size() ? before.teams[team][i] : 0;

            if (values[i] != old_value) {
                row.push_back(i);
                row.push_back(values[i]);
            }
        }

        if (row.size() > 1) {
            teams.push_back(std::move(row));
        }
    }

    for (const TurnRecordHit& hit : hits) {
        hit_rows.push_back({hit.attacker, hit.attacker_type, hit.attacker_team, hit.target, hit.target_type,
                            hit.target_team, hit.damage, hit.destroyed ? 1 : 0, hit.was_seen ? 1 : 0});
    }

    for (const TurnRecordUpgrade& upgrade : upgrades) {
        upgrade_rows.push_back({upgrade.team, upgrade.unit_type, upgrade.attribute, upgrade.value});
    }

    if (trace) {
        for (const TurnRecordSighting& sighting : trace->sightings) {
            sighting_rows.push_back({sighting.team, sighting.unit, sighting.x, sighting.y});
        }

        using Texts = std::pair<const std::vector<std::string>*, json*>;

        for (const auto& [texts, rows] :
             {Texts{&trace->passed, &passed_rows}, Texts{&trace->surveyed, &surveyed_rows}}) {
            for (size_t team = 0; team < texts->size(); ++team) {
                if (!(*texts)[team].empty()) {
                    rows->push_back({team, (*texts)[team]});
                }
            }
        }

        for (const TurnRecordAct& act : trace->acts) {
            json row = json::array({std::string(1, act.kind), act.tick});

            for (const int32_t value : act.values) {
                row.push_back(value);
            }

            if (act.kind == TURNRECORD_ACT_MOVE) {
                row.push_back(act.way);
            }

            act_rows.push_back(std::move(row));
        }

        if (trace->save >= 0) {
            line["save"] = trace->save;
        }
    }

    for (const auto& [key, rows] : {std::pair<const char*, const json*>{"new", &created},
                                    {"mv", &moved},
                                    {"chg", &changed},
                                    {"gone", &gone},
                                    {"team", &teams},
                                    {"hit", &hit_rows},
                                    {"up", &upgrade_rows},
                                    {"saw", &sighting_rows},
                                    {"pass", &passed_rows},
                                    {"svy", &surveyed_rows},
                                    {"act", &act_rows}}) {
        if (!rows->empty()) {
            line[key] = *rows;
        }
    }

    return line.dump() + "\n";
}

bool TurnRecord_ReadKind(const std::string& text, std::string& kind, int32_t& turn) {
    for (const char* const name : {"t", "start", "load", "end"}) {
        const std::string begin = std::string("{\"") + name + "\":";

        if (text.starts_with(begin)) {
            const char* const first = text.data() + begin.size();

            kind = name;

            return std::from_chars(first, text.data() + text.size(), turn).ec == std::errc();
        }
    }

    return false;
}

/* a list of whole numbers, empty when it is anything else */
static std::vector<int32_t> TurnRecord_GetNumbers(const json& list) {
    std::vector<int32_t> result;

    if (list.is_array()) {
        for (const json& entry : list) {
            if (!entry.is_number_integer()) {
                return {};
            }

            result.push_back(entry.get<int32_t>());
        }
    }

    return result;
}

/* the rows of a part of the line, none when the line does not have it */
static const json& TurnRecord_GetPart(const json& line, const char* key) {
    static const json empty = json::array();
    const auto it = line.find(key);

    return it != line.end() && it->is_array() ? *it : empty;
}

/* [id, key, value, ...] as TurnRecord_GetUnit() writes it */
static void TurnRecord_ReadUnit(const json& row, TurnRecordState& state) {
    if (!row.is_array() || row.empty() || !row[0].is_number_integer()) {
        return;
    }

    TurnRecordUnit& unit = state.units[row[0].get<uint32_t>()];
    const int32_t old_type = unit.values[TURNRECORD_BUILD];
    bool is_queue_given = false;

    for (size_t i = 1; i + 1 < row.size(); i += 2) {
        if (!row[i].is_string()) {
            return;
        }

        const std::string key = row[i].get<std::string>();

        if (key == "q") {
            unit.queue = TurnRecord_GetNumbers(row[i + 1]);
            is_queue_given = true;

        } else if (row[i + 1].is_number_integer()) {
            const auto field = std::find(TurnRecord_FieldKeys.begin(), TurnRecord_FieldKeys.end(), key);

            if (field != TurnRecord_FieldKeys.end()) {
                unit.values[field - TurnRecord_FieldKeys.begin()] = row[i + 1].get<int32_t>();

            } else if (key == "n") {
                unit.turns_left = row[i + 1].get<int32_t>();
            }
        }
    }

    /* the queue moves up without being written again */
    const int32_t type = unit.values[TURNRECORD_BUILD];

    if (is_queue_given || type == old_type) {
        return;
    }

    if (type == TURNRECORD_NONE) {
        unit.queue.clear();

    } else if (unit.queue.size() > 1 && unit.queue[1] == type) {
        unit.queue.erase(unit.queue.begin());

    } else {
        unit.queue = {type};
    }
}

/* [team, text] rows, the texts by team */
static std::vector<std::string> TurnRecord_ReadTexts(const json& rows) {
    std::vector<std::string> result;

    for (const json& row : rows) {
        if (!row.is_array() || row.size() < 2 || !row[0].is_number_integer() || !row[1].is_string()) {
            continue;
        }

        const int32_t team = row[0].get<int32_t>();

        if (team < 0 || team > 100) {
            continue;
        }

        if (result.size() <= static_cast<size_t>(team)) {
            result.resize(team + 1);
        }

        result[team] = row[1].get<std::string>();
    }

    return result;
}

static std::vector<TurnRecordAct> TurnRecord_ReadActs(const json& rows) {
    std::vector<TurnRecordAct> result;

    for (const json& row : rows) {
        if (!row.is_array() || row.size() < 2 || !row[0].is_string() || row[0].get<std::string>().size() != 1 ||
            !row[1].is_number_integer()) {
            continue;
        }

        TurnRecordAct act{row[0].get<std::string>()[0], row[1].get<int32_t>(), {}, {}};

        for (size_t i = 2; i < row.size(); ++i) {
            if (row[i].is_number_integer()) {
                act.values.push_back(row[i].get<int32_t>());

            } else if (row[i].is_string()) {
                act.way = row[i].get<std::string>();
            }
        }

        result.push_back(std::move(act));
    }

    return result;
}

bool TurnRecord_ReadLine(const std::string& text, TurnRecordState& state, TurnRecordLine& line) {
    TurnRecordLine result;

    if (!TurnRecord_ReadKind(text, result.kind, result.turn)) {
        return false;
    }

    const json data = json::parse(text, nullptr, false);

    if (!data.is_object()) {
        return false;
    }

    if (result.kind == "start" || result.kind == "load") {
        state = TurnRecordState();
    }

    for (const json& row : TurnRecord_GetPart(data, "new")) {
        TurnRecord_ReadUnit(row, state);
    }

    for (const json& row : TurnRecord_GetPart(data, "chg")) {
        TurnRecord_ReadUnit(row, state);
    }

    const std::vector<int32_t> moved = TurnRecord_GetNumbers(TurnRecord_GetPart(data, "mv"));

    for (size_t i = 0; i + 2 < moved.size(); i += 3) {
        const auto unit = state.units.find(static_cast<uint32_t>(moved[i]));

        if (unit != state.units.end()) {
            unit->second.values[TURNRECORD_X] = moved[i + 1];
            unit->second.values[TURNRECORD_Y] = moved[i + 2];
        }
    }

    for (const int32_t id : TurnRecord_GetNumbers(TurnRecord_GetPart(data, "gone"))) {
        state.units.erase(static_cast<uint32_t>(id));
    }

    for (const json& row : TurnRecord_GetPart(data, "team")) {
        const std::vector<int32_t> values = TurnRecord_GetNumbers(row);

        /* the limits are far above what the game writes, a damaged file shall not fill the memory */
        if (values.empty() || values[0] < 0 || values[0] > 100) {
            continue;
        }

        if (state.teams.size() <= static_cast<size_t>(values[0])) {
            state.teams.resize(values[0] + 1);
        }

        std::vector<int32_t>& team = state.teams[values[0]];

        for (size_t i = 1; i + 1 < values.size(); i += 2) {
            if (values[i] >= 0 && values[i] < 1000) {
                if (team.size() <= static_cast<size_t>(values[i])) {
                    team.resize(values[i] + 1, 0);
                }

                team[values[i]] = values[i + 1];
            }
        }
    }

    for (const json& row : TurnRecord_GetPart(data, "hit")) {
        if (const std::vector<int32_t> values = TurnRecord_GetNumbers(row); values.size() >= 8) {
            result.hits.push_back({static_cast<uint32_t>(values[0]), values[1], values[2],
                                   static_cast<uint32_t>(values[3]), values[4], values[5], values[6],
                                   values[7] != 0, values.size() < 9 || values[8] != 0});
        }
    }

    for (const json& row : TurnRecord_GetPart(data, "saw")) {
        if (const std::vector<int32_t> values = TurnRecord_GetNumbers(row); values.size() >= 4) {
            result.trace.sightings.push_back(
                {values[0], static_cast<uint32_t>(values[1]), values[2], values[3]});
        }
    }

    result.trace.passed = TurnRecord_ReadTexts(TurnRecord_GetPart(data, "pass"));
    result.trace.surveyed = TurnRecord_ReadTexts(TurnRecord_GetPart(data, "svy"));
    result.trace.acts = TurnRecord_ReadActs(TurnRecord_GetPart(data, "act"));

    if (const auto save = data.find("save"); save != data.end() && save->is_number_integer()) {
        result.trace.save = save->get<int64_t>();
    }

    if (const auto over = data.find("over"); over != data.end() && over->is_object()) {
        result.is_over = true;
        result.result.won = over->contains("won") && (*over)["won"] == 1;

        if (over->contains("places")) {
            result.result.places = TurnRecord_GetNumbers((*over)["places"]);
        }
    }

    line = std::move(result);

    return true;
}

static const std::string TurnRecord_Letters{"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};

static void TurnRecord_AddRun(std::string& text, size_t count) {
    for (; count >= 32; count /= 32) {
        text += TurnRecord_Letters[32 + count % 32];
    }

    text += TurnRecord_Letters[count];
}

std::string TurnRecord_GetRuns(const std::vector<bool>& cells) {
    std::string result;
    bool is_marked = false;
    size_t count = 0;

    for (const bool cell : cells) {
        if (cell != is_marked) {
            TurnRecord_AddRun(result, count);

            is_marked = cell;
            count = 0;
        }

        ++count;
    }

    /* what follows the last marked cell needs no number */
    if (is_marked) {
        TurnRecord_AddRun(result, count);
    }

    return result;
}

std::vector<bool> TurnRecord_ReadRuns(const std::string& text, size_t count) {
    std::vector<bool> result(count, false);
    bool is_marked = false;
    size_t cell = 0;
    size_t run = 0;
    int32_t shift = 0;

    for (const char letter : text) {
        const size_t value = TurnRecord_Letters.find(letter);

        /* no letter of such a text, or a number beyond every map */
        if (value == std::string::npos || shift > 30) {
            break;
        }

        run |= (value % 32) << shift;
        shift += 5;

        if (value < 32) {
            for (; run > 0 && cell < count; --run, ++cell) {
                result[cell] = is_marked;
            }

            is_marked = !is_marked;
            run = 0;
            shift = 0;
        }
    }

    return result;
}

std::string TurnRecord_GetAmounts(const std::vector<uint8_t>& cells) {
    std::string result;
    size_t count = 0;

    for (const uint8_t amount : cells) {
        if (amount == 0) {
            ++count;

        } else {
            TurnRecord_AddRun(result, count);
            TurnRecord_AddRun(result, amount);

            count = 0;
        }
    }

    return result;
}

char TurnRecord_GetStep(int32_t offset_x, int32_t offset_y) {
    static const std::string letters{"habg cfed"};

    if (offset_x < -1 || offset_x > 1 || offset_y < -1 || offset_y > 1 || (offset_x == 0 && offset_y == 0)) {
        return 0;
    }

    return letters[(offset_y + 1) * 3 + offset_x + 1];
}

void TurnRecord_AddHit(std::vector<TurnRecordHit>& hits, const TurnRecordHit& hit) {
    const auto it = std::find_if(hits.begin(), hits.end(), [&hit](const TurnRecordHit& entry) {
        return entry.attacker == hit.attacker && entry.target == hit.target;
    });

    if (it == hits.end()) {
        hits.push_back(hit);

    } else {
        it->damage += hit.damage;
        it->destroyed = it->destroyed || hit.destroyed;
    }
}
