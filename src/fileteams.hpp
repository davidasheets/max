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

#ifndef FILETEAMS_HPP
#define FILETEAMS_HPP

#include <algorithm>
#include <cstdint>

#include "enums.hpp"
#include "resourcetable.hpp"
#include "smartfile.hpp"

/* Team numbers and per-team arrays in save files.
 *
 * The files of klei1984/max and the small layout of this version (SmartFileFormat::OWN) know 4 teams and store the
 * aliens as team 4, in arrays of 5 entries, with UNIT_LEGACY_END (93) unit entries per team. The large layout has the 8
 * teams and the aliens (team 8) in arrays of PLAYER_TEAM_MAX entries and UNIT_END unit entries (including SMLMINE).
 */

constexpr int32_t UNIT_LEGACY_END = 93;
static_assert(SMLMINE == UNIT_LEGACY_END, "SMLMINE must sit right at the end of the legacy 93 unit types.");
static_assert(SmartFile_KleiTableSizes[0] == PLAYER_TEAM_LEGACY_MAX && SmartFile_KleiTableSizes[1] == UNIT_LEGACY_END);
static_assert(SmartFile_OwnTableSizes[0] == PLAYER_TEAM_MAX && SmartFile_OwnTableSizes[1] == UNIT_END,
              "The large save layout changed: raise SmartFile_OwnRevision and give the older sizes a layout.");

[[nodiscard]] inline bool FileTeams_IsLegacy(SmartFileFormat format) {
    return format == SmartFileFormat::V70 || format == SmartFileFormat::V71 || format == SmartFileFormat::OLD_V71 ||
           format == SmartFileFormat::OWN;
}

/* the number of unit entries in per-team unit arrays in files of this format */
[[nodiscard]] inline int32_t FileTeams_GetUnitCount(SmartFileFormat format) {
    return FileTeams_IsLegacy(format) || format == SmartFileFormat::OLD_V72 ? UNIT_LEGACY_END : UNIT_END;
}

/* the number of entries of per-team arrays in files of this format */
[[nodiscard]] inline int32_t FileTeams_GetCount(SmartFileFormat format) {
    return FileTeams_IsLegacy(format) ? PLAYER_TEAM_LEGACY_MAX : PLAYER_TEAM_MAX;
}

/* The team numbers keep the type of the field they come from or go to, the file layout depends on it. */
template <typename T>
[[nodiscard]] inline T FileTeams_FromFile(T team, SmartFileFormat format) {
    if (FileTeams_IsLegacy(format) && team == static_cast<T>(PLAYER_TEAM_LEGACY_ALIEN)) {
        return static_cast<T>(PLAYER_TEAM_ALIEN);
    }

    return team;
}

template <typename T>
[[nodiscard]] inline T FileTeams_ToFile(T team, SmartFileFormat format) {
    if (FileTeams_IsLegacy(format) && team == static_cast<T>(PLAYER_TEAM_ALIEN)) {
        return static_cast<T>(PLAYER_TEAM_LEGACY_ALIEN);
    }

    return team;
}

/* Reads a per-team array of \p T entries, legacy files fill the teams 1 to 4 and the aliens. */
template <typename T>
inline void FileTeams_ReadArray(SmartFileReader& file, T (&values)[PLAYER_TEAM_MAX]) {
    const SmartFileFormat format = file.GetFormat();
    const int32_t count = FileTeams_GetCount(format);

    std::fill(std::begin(values), std::end(values), T{});

    for (int32_t i = 0; i < count; ++i) {
        T value{};

        file.Read(value);

        values[FileTeams_FromFile(static_cast<uint16_t>(i), format)] = value;
    }
}

/* Writes a per-team array, legacy files get the teams 1 to 4 and the aliens. */
template <typename T>
inline void FileTeams_WriteArray(SmartFileWriter& file, const T (&values)[PLAYER_TEAM_MAX]) {
    const SmartFileFormat format = file.GetFormat();
    const int32_t count = FileTeams_GetCount(format);

    for (int32_t i = 0; i < count; ++i) {
        const uint16_t team = FileTeams_FromFile(static_cast<uint16_t>(i), format);

        file.Write(values[team]);
    }
}

#endif /* FILETEAMS_HPP */
