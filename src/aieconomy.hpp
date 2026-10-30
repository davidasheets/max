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

#ifndef AIECONOMY_HPP
#define AIECONOMY_HPP

#include <array>
#include <cstdint>
#include <string>

/* How computer opponents grow their economy: mines, factories and surveyors.
 *
 * The original game builds a mine only when its production falls short of what its buildings use, and only once no
 * other building job is pending. Factories of the main type grow with a third of all factories. These values change
 * that. The built-in defaults reproduce the original game.
 *
 * The values of a game are kept in its save files. New custom and hot seat games take them from the settings (section
 * AI_ECONOMY), every other game uses the built-in defaults.
 */

enum AiEconomyValue : int32_t {
    /* material per turn mined beyond the needs */
    AI_ECONOMY_SURPLUS_RAW,
    /* fuel per turn mined beyond the needs */
    AI_ECONOMY_SURPLUS_FUEL,
    /* gold per turn mined beyond the needs */
    AI_ECONOMY_SURPLUS_GOLD,
    /* percent of stored materials that count against the needs */
    AI_ECONOMY_STOCKPILE,
    /* factories of the main type grow with all factories divided by this */
    AI_ECONOMY_FACTORY_DIVISOR,
    /* one more factory every this many turns, 0 is off */
    AI_ECONOMY_FACTORY_TURNS,
    /* 1 checks for mines before the other building jobs */
    AI_ECONOMY_FIRST,
    /* mines kept at least */
    AI_ECONOMY_MIN_MINES,
    /* one more minimum mine every this many turns, 0 is off */
    AI_ECONOMY_MINE_TURNS,
    /* mines at most, 0 is no limit */
    AI_ECONOMY_MAX_MINES,
    /* surveyors kept searching */
    AI_ECONOMY_SURVEYORS,
    AI_ECONOMY_COUNT
};

struct AiEconomyValueInfo {
    const char* key;
    int32_t default_value;
    int32_t minimum;
    int32_t maximum;
    int32_t step;
};

struct AiEconomyConfig {
    std::array<int32_t, AI_ECONOMY_COUNT> values{};

    bool operator==(const AiEconomyConfig&) const = default;
};

[[nodiscard]] const AiEconomyValueInfo& AiEconomy_GetValueInfo(int32_t value);
[[nodiscard]] const char* AiEconomy_GetValueName(int32_t value);
[[nodiscard]] const char* AiEconomy_GetValueDescription(int32_t value);
[[nodiscard]] std::string AiEconomy_GetValueText(int32_t value, int32_t number);
[[nodiscard]] AiEconomyConfig AiEconomy_Clamp(const AiEconomyConfig& config);

/* the built-in defaults, the original game */
[[nodiscard]] AiEconomyConfig AiEconomy_GetDefaultConfig();

/* the values new custom games start with, from the settings */
[[nodiscard]] AiEconomyConfig AiEconomy_GetSettingsConfig();
void AiEconomy_SetSettingsConfig(const AiEconomyConfig& config);

/* the values of the game being played */
[[nodiscard]] const AiEconomyConfig& AiEconomy_GetConfig();
[[nodiscard]] int32_t AiEconomy_Get(int32_t value);
void AiEconomy_SetConfig(const AiEconomyConfig& config);

/* Starts a new game: custom and hot seat games use the settings, every other game the built-in defaults. */
void AiEconomy_Init();

/* Called for games saved before the option existed, they keep the original rules. */
void AiEconomy_InitDefaults();

/* The number of mines computer players aim for at least on the present turn. */
[[nodiscard]] int32_t AiEconomy_GetMinimumMines();

/* The number of factories the expansion rules add on the present turn. */
[[nodiscard]] int32_t AiEconomy_GetFactoryBonus();

/* Game state for save files, a JSON text. */
[[nodiscard]] std::string AiEconomy_SaveState();
[[nodiscard]] bool AiEconomy_LoadState(const std::string& text);

#endif /* AIECONOMY_HPP */
