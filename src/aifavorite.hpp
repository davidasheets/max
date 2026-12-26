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

#ifndef AIFAVORITE_HPP
#define AIFAVORITE_HPP

#include <cstdint>
#include <string>

#include "favoriterules.hpp"

/* Game rule (item 367): a computer player can have a favorite attack unit ("ai_favorite" in OPTIONS, off by default).
 * Each team rolls at its first turn whether it has one ("ai_favorite_chance" percent) and which of the allowed units it
 * is ("ai_favorite_tank" and so on). The rule, the chance, the share of the gold, the allowed units and what every
 * team has are kept in the save files. Custom and hot seat games take the rule from the settings, campaign, scenario and
 * network games and older saves have it off.
 */

/* the setting of the Rules dialog that allows a FavoriteUnit */
[[nodiscard]] const char* AiFavorite_GetSettingName(int32_t unit);

/// A new game: the rule from the settings, no team has rolled.
void AiFavorite_Init();
void AiFavorite_InitOff();

/// The Rules dialog can change the rule in a running custom game.
[[nodiscard]] bool AiFavorite_IsAvailable();

/* The values the running game has stored for the rows of the Rules dialog, also while Original game is on. */
[[nodiscard]] int32_t AiFavorite_GetStoredValue(const std::string& setting);

/* A team whose favorite is not one of the \p units any more picks another one at its next turn, one that has rolled no
 * favorite stays without. With \p by_strategy ("ai_favorite_by_strategy") the strategy of the team names the unit where
 * it can, the others roll.
 */
void AiFavorite_SetRules(bool on, int32_t chance, int32_t gold_percent, bool by_strategy, int32_t units);

/* the share of the upgrade gold that may go into the favorite ("ai_favorite_gold"), for all teams */
[[nodiscard]] int32_t AiFavorite_GetGoldPercent();

/* The favorite of the team, INVALID_ID for none. The test switch favorite goes over the rule: 1 to 5 the unit in the
 * order of FavoriteUnit, 6 one of all units by the roll, 0 none.
 */
[[nodiscard]] ResourceID AiFavorite_Get(uint16_t team);

/* the team can have a favorite, by the rule or by the test switch */
[[nodiscard]] bool AiFavorite_IsOn(uint16_t team);

/// The turn of a team begins: it picks its favorite if it has not yet, or if it may not keep the one it has.
void AiFavorite_BeginTurn(uint16_t team, int32_t strategy, bool is_islands);

[[nodiscard]] std::string AiFavorite_SaveState();
bool AiFavorite_LoadState(const std::string& text);

#endif /* AIFAVORITE_HPP */
