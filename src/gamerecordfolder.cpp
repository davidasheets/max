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

#include "gamerecordfolder.hpp"

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <nlohmann/json.hpp>

#include "gzip.hpp"

using json = nlohmann::json;

/* enough for the last line of nearly every record, else the whole file is read */
static constexpr std::streamoff GameRecordFolder_TailBytes{64 * 1024};

static int32_t GameRecordFolder_GetNumber(const json& data, const char* key) {
    const auto it = data.find(key);

    return it != data.end() && it->is_number_integer() ? it->get<int32_t>() : 0;
}

static std::string GameRecordFolder_GetText(const json& data, const char* key) {
    const auto it = data.find(key);

    return it != data.end() && it->is_string() ? it->get<std::string>() : std::string();
}

/* "2026-12-25_102648" becomes "2026-12-25 10:26" */
static std::string GameRecordFolder_GetDate(const std::string& name) {
    const std::string pattern = "0000-00-00_000000";

    if (name.size() < pattern.size()) {
        return {};
    }

    for (size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] == '0' ? (name[i] < '0' || name[i] > '9') : name[i] != pattern[i]) {
            return {};
        }
    }

    return name.substr(0, 10) + " " + name.substr(11, 2) + ":" + name.substr(13, 2);
}

static bool GameRecordFolder_ReadHeader(const std::string& line, GameRecordSummary& summary) {
    const json data = json::parse(line, nullptr, false);

    if (!data.is_object() || GameRecordFolder_GetNumber(data, "maxrec") != 1) {
        return false;
    }

    summary.version = GameRecordFolder_GetText(data, "game");
    summary.map = GameRecordFolder_GetText(data, "map");
    summary.map_key = GameRecordFolder_GetText(data, "map_key");

    if (const auto place = data.find("map_file"); place != data.end() && place->is_number_integer()) {
        summary.map_place = place->get<int64_t>();
        summary.map_type = GameRecordFolder_GetNumber(data, "map_type");
    }

    summary.player = GameRecordFolder_GetNumber(data, "player");
    summary.is_network = GameRecordFolder_GetNumber(data, "network") != 0;

    if (const auto rules = data.find("rules"); rules != data.end() && rules->is_object()) {
        summary.all_visible = GameRecordFolder_GetNumber(*rules, "all_visible") != 0;
    }

    if (const auto size = data.find("size"); size != data.end() && size->is_array() && size->size() == 2 &&
                                             (*size)[0].is_number_integer() && (*size)[1].is_number_integer()) {
        summary.map_width = (*size)[0].get<int32_t>();
        summary.map_height = (*size)[1].get<int32_t>();
    }

    if (const auto teams = data.find("teams"); teams != data.end() && teams->is_array()) {
        for (const json& entry : *teams) {
            if (entry.is_object()) {
                GameRecordTeam team;

                team.team = GameRecordFolder_GetNumber(entry, "team");
                team.is_computer = GameRecordFolder_GetText(entry, "kind") == "computer";
                team.name = GameRecordFolder_GetText(entry, "name");
                team.clan = GameRecordFolder_GetNumber(entry, "clan");
                team.strategy = GameRecordFolder_GetNumber(entry, "strategy");

                summary.teams.push_back(std::move(team));
            }
        }
    }

    summary.is_valid = true;

    return true;
}

/* the last line that is complete, from the end of the file */
static bool GameRecordFolder_ReadLastLine(std::ifstream& file, std::streamoff size, std::streamoff tail,
                                          TurnRecordLine& result) {
    const std::streamoff start = std::max<std::streamoff>(0, size - tail);
    std::string text(static_cast<size_t>(size - start), '\0');

    file.clear();
    file.seekg(start);
    file.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<size_t>(std::max<std::streamsize>(0, file.gcount())));

    size_t end = text.rfind('\n');

    while (end != std::string::npos && end > 0) {
        const size_t line_break = text.rfind('\n', end - 1);

        if (line_break == std::string::npos && start > 0) {
            /* the line begins before the part that was read */
            return false;
        }

        const size_t begin = line_break == std::string::npos ? 0 : line_break + 1;
        TurnRecordState state;

        if (TurnRecord_ReadLine(text.substr(begin, end - begin), state, result)) {
            return true;
        }

        end = line_break;
    }

    return false;
}

static std::filesystem::path GameRecordFolder_GetSavesPath(std::filesystem::path path) {
    return path.replace_extension(GameRecordFolder_SavesExtension);
}

GameRecordSummary GameRecordFolder_GetSummary(const std::filesystem::path& path) {
    std::error_code ec;
    GameRecordSummary summary;

    summary.path = path;
    summary.name = path.stem().string();
    summary.date = GameRecordFolder_GetDate(summary.name);
    summary.size = std::filesystem::file_size(path, ec);

    if (ec) {
        ec.clear();
        summary.size = 0;
    }

    std::ifstream file(summary.path, std::ios::binary);
    std::string header;

    if (std::getline(file, header) && GameRecordFolder_ReadHeader(header, summary)) {
        const auto size = static_cast<std::streamoff>(summary.size);
        TurnRecordLine line;

        if (GameRecordFolder_ReadLastLine(file, size, GameRecordFolder_TailBytes, line) ||
            GameRecordFolder_ReadLastLine(file, size, size, line)) {
            summary.last_turn = line.turn;
            summary.is_over = line.is_over;
            summary.has_won = line.result.won;
        }
    }

    const uint64_t saves_size = std::filesystem::file_size(GameRecordFolder_GetSavesPath(path), ec);

    if (!ec) {
        summary.size += saves_size;
    }

    return summary;
}

std::vector<GameRecordSummary> GameRecordFolder_List(const std::filesystem::path& base) {
    std::vector<GameRecordSummary> result;
    std::error_code ec;

    for (const auto& entry : std::filesystem::directory_iterator(base, ec)) {
        if (entry.path().extension() != GameRecordFolder_Extension || !entry.is_regular_file(ec)) {
            ec.clear();

            continue;
        }

        result.push_back(GameRecordFolder_GetSummary(entry.path()));
    }

    /* the names begin with the date */
    std::sort(result.begin(), result.end(),
              [](const GameRecordSummary& a, const GameRecordSummary& b) { return a.name > b.name; });

    return result;
}

bool GameRecordFolder_Read(GameRecordSummary& summary, GameRecordContents& contents,
                           const std::function<GameRecordUnitKind(int32_t)>& get_kind) {
    std::ifstream file(summary.path, std::ios::binary);
    std::string text;

    if (!std::getline(file, text)) {
        return false;
    }

    const json header = json::parse(text, nullptr, false);

    if (!header.is_object() || GameRecordFolder_GetNumber(header, "maxrec") != 1) {
        return false;
    }

    /* the units each team destroyed and lost, by turn: a load takes back the turns after it */
    std::map<int32_t, std::vector<std::pair<int32_t, int32_t>>> losses;
    GameRecordContents result;
    bool has_state = false;

    while (std::getline(file, text)) {
        TurnRecordLine line;

        if (!TurnRecord_ReadLine(text, result.state, line)) {
            continue;
        }

        if (!has_state) {
            result.first_turn = line.turn;
            has_state = true;
        }

        if (line.kind == "load") {
            losses.erase(losses.lower_bound(line.turn), losses.end());
        }

        for (const TurnRecordHit& hit : line.hits) {
            if (hit.destroyed) {
                losses[line.turn].emplace_back(hit.attacker_team, hit.target_team);
            }
        }

        summary.last_turn = line.turn;
        summary.is_over = line.is_over;
        summary.has_won = line.result.won;
    }

    for (GameRecordTeam& team : summary.teams) {
        team.units = 0;
        team.buildings = 0;
        team.destroyed = 0;
        team.lost = 0;

        for (const auto& [id, unit] : result.state.units) {
            if (unit.values[TURNRECORD_TEAM] == team.team) {
                const GameRecordUnitKind kind = get_kind(unit.values[TURNRECORD_TYPE]);

                team.units += kind == GAME_RECORD_UNIT_KIND_UNIT ? 1 : 0;
                team.buildings += kind == GAME_RECORD_UNIT_KIND_BUILDING ? 1 : 0;
            }
        }

        for (const auto& [turn, pairs] : losses) {
            for (const auto& [attacker, target] : pairs) {
                team.destroyed += attacker == team.team && target != team.team ? 1 : 0;
                team.lost += target == team.team ? 1 : 0;
            }
        }
    }

    contents = std::move(result);

    return has_state;
}

static int64_t GameRecordFolder_CountHumans(const GameRecordSummary& summary) {
    return std::count_if(summary.teams.begin(), summary.teams.end(),
                         [](const GameRecordTeam& entry) { return !entry.is_computer; });
}

bool GameRecordFolder_CanHide(const GameRecordSummary& summary) {
    return !summary.is_network && GameRecordFolder_CountHumans(summary) > 0;
}

bool GameRecordFolder_IsVisible(const GameRecordSummary& summary, int32_t team, bool show_all) {
    if (summary.is_network) {
        return team == summary.player;
    }

    return show_all || !GameRecordFolder_CanHide(summary) ||
           (team == summary.player && GameRecordFolder_CountHumans(summary) == 1);
}

bool GameRecordFolder_ReadSave(const std::filesystem::path& path, int64_t place, std::string& save) {
    std::ifstream file(std::filesystem::path(path).replace_extension(GameRecordFolder_SavesExtension),
                       std::ios::binary);

    save.clear();

    if (place < 0 || !file.seekg(place)) {
        return false;
    }

    /* the other saves that follow are small */
    const std::string data{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};

    return Gzip_Unpack(data, 0, save);
}

bool GameRecordFolder_FindCut(const std::filesystem::path& path, int32_t turn, uint64_t size, GameRecordCut& cut) {
    struct Line {
        uint64_t end;
        std::string kind;
        int32_t turn;
        int64_t save;
        bool is_over;
    };

    std::ifstream file(path, std::ios::binary);
    std::string text;
    std::vector<Line> lines;

    if (turn < 0 || !std::getline(file, text) || !text.starts_with("{\"maxrec\"")) {
        return false;
    }

    uint64_t end = text.size() + 1;

    while (std::getline(file, text)) {
        Line line{end + text.size() + 1, "", 0, -1, false};

        /* the last line can be cut short by a crash */
        if (file.eof()) {
            break;
        }

        end = line.end;

        if (!TurnRecord_ReadKind(text, line.kind, line.turn)) {
            continue;
        }

        /* most lines have neither */
        if (text.find("\"save\":") != std::string::npos || text.find("\"over\":") != std::string::npos) {
            const json data = json::parse(text, nullptr, false);

            if (data.is_object()) {
                line.save = data.contains("save") ? GameRecordFolder_GetNumber(data, "save") : -1;
                line.is_over = data.contains("over");
            }
        }

        lines.push_back(std::move(line));
    }

    /* the first line that is given up */
    size_t first = 0;

    if (size > 0) {
        for (size_t i = 0; i < lines.size(); ++i) {
            /* the turn of the save had not ended */
            if (lines[i].end == size && lines[i].turn <= turn - (lines[i].kind == "t" ? 1 : 0)) {
                first = i + 1;
            }
        }
    }

    /* the end of the turn before, the last one when it was played several times */
    for (size_t i = lines.size(); first == 0 && i > 0; --i) {
        if (lines[i - 1].kind == "t" && lines[i - 1].turn == turn - 1) {
            first = i;
        }
    }

    /* the record begins, or goes on after a pause, in this turn or before it */
    for (size_t i = lines.size(); first == 0 && i > 0; --i) {
        if (lines[i - 1].turn < turn || (lines[i - 1].turn == turn && lines[i - 1].kind == "start")) {
            first = i;
        }
    }

    if (first == 0) {
        return false;
    }

    GameRecordCut result;
    std::error_code ec;
    const uintmax_t saves_size =
        std::filesystem::file_size(std::filesystem::path(path).replace_extension(GameRecordFolder_SavesExtension), ec);

    result.size = lines[first - 1].end;
    result.saves_size = ec ? 0 : saves_size;

    for (size_t i = first; i < lines.size(); ++i) {
        if (lines[i].kind == "t" || lines[i].is_over) {
            result.last_lost_turn = std::max(result.last_lost_turn, lines[i].turn);
        }

        if (lines[i].save >= 0) {
            result.saves_size = std::min(result.saves_size, static_cast<uint64_t>(lines[i].save));
        }
    }

    cut = result;

    return true;
}

bool GameRecordFolder_Cut(const std::filesystem::path& path, const GameRecordCut& cut, std::string& error) {
    const auto saves = std::filesystem::path(path).replace_extension(GameRecordFolder_SavesExtension);
    std::error_code ec;

    /* never longer than it is: that would add zeros */
    if (const uintmax_t size = std::filesystem::file_size(path, ec); ec || size < cut.size) {
        error = std::format("{}: {}", path.string(), ec ? ec.message() : "too short");

        return false;
    }

    std::filesystem::resize_file(path, cut.size, ec);

    if (ec) {
        error = std::format("{}: {}", path.string(), ec.message());

        return false;
    }

    /* saves that stay behind only take space */
    if (const uintmax_t size = std::filesystem::file_size(saves, ec); !ec && size > cut.saves_size) {
        std::filesystem::resize_file(saves, cut.saves_size, ec);
    }

    return true;
}

/* copies the first \p size bytes */
static bool GameRecordFolder_CopyStart(const std::filesystem::path& path, uint64_t size,
                                       const std::filesystem::path& target, std::string& error) {
    std::ifstream file(path, std::ios::binary);
    std::ofstream copy(target, std::ios::binary | std::ios::trunc);
    std::vector<char> buffer(size_t{1} << 16);

    while (size > 0 && file && copy) {
        const auto count = static_cast<std::streamsize>(std::min<uint64_t>(size, buffer.size()));

        if (!file.read(buffer.data(), count)) {
            break;
        }

        copy.write(buffer.data(), count);
        size -= static_cast<uint64_t>(count);
    }

    copy.close();

    if (size > 0 || !copy) {
        error = std::format("{}: cannot be copied to {}", path.string(), target.string());

        return false;
    }

    return true;
}

bool GameRecordFolder_Copy(const std::filesystem::path& path, const GameRecordCut& cut,
                           const std::filesystem::path& target, std::string& error) {
    const auto saves = std::filesystem::path(path).replace_extension(GameRecordFolder_SavesExtension);
    const auto target_saves = std::filesystem::path(target).replace_extension(GameRecordFolder_SavesExtension);
    std::error_code ec;

    if (std::filesystem::exists(target, ec)) {
        error = std::format("{}: exists", target.string());

        return false;
    }

    /* the saves first: when they cannot be copied, there is no record that lacks them */
    if ((cut.saves_size > 0 && !GameRecordFolder_CopyStart(saves, cut.saves_size, target_saves, error)) ||
        !GameRecordFolder_CopyStart(path, cut.size, target, error)) {
        std::filesystem::remove(target_saves, ec);
        std::filesystem::remove(target, ec);

        return false;
    }

    return true;
}

bool GameRecordFolder_Delete(const std::filesystem::path& base, const std::filesystem::path& path,
                             std::string& error) {
    std::error_code ec;

    if (path.parent_path().lexically_normal() != base.lexically_normal() ||
        path.extension() != GameRecordFolder_Extension || !std::filesystem::is_regular_file(path, ec)) {
        error = std::format("{}: not a game record", path.string());

        return false;
    }

    /* what belongs to it first: when that cannot be deleted, the record stays in the list */
    for (const char* const extension : {GameRecordFolder_SavesExtension, GameRecordFolder_DiaryExtension}) {
        const auto other = std::filesystem::path(path).replace_extension(extension);

        if (!std::filesystem::remove(other, ec) && ec) {
            error = std::format("{}: {}", other.string(), ec.message());

            return false;
        }
    }

    if (!std::filesystem::remove(path, ec) || ec) {
        error = std::format("{}: {}", path.string(), ec.message());

        return false;
    }

    return true;
}
