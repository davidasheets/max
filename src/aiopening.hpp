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

#ifndef AIOPENING_HPP
#define AIOPENING_HPP

#include <cstdint>
#include <string>

#include "openingrules.hpp"

/* The rules of openingrules.hpp for the teams of the running game. What a team remembers (the last enemies near its
 * base) is part of the save file.
 */

/* the rules the team follows, a sum of OpeningRule (test switch opening; by default OPENING_ALL for Builder and Creeper,
 * none for the others)
 */
[[nodiscard]] int32_t AiOpening_GetRules(uint16_t team);

/* The team needs turrets before anything else (Opening_NeedsCover()). Looked up once per turn, always false without
 * the rule.
 */
[[nodiscard]] bool AiOpening_NeedsCover(uint16_t team);

/* a gun or missile turret the team needs now, built as fast as the material allows */
[[nodiscard]] bool AiOpening_IsUrgent(uint16_t team, ResourceID unit_type);

/* the buildings of the type and those the builders of the team are at work on, each once */
[[nodiscard]] int32_t AiOpening_CountBuildings(uint16_t team, ResourceID unit_type);

/* The speed of the first turrets and the first radar (Opening_GetFirstCoverRate()), 0 for all other buildings. They
 * come before the other jobs of the engineers.
 */
[[nodiscard]] int32_t AiOpening_GetFirstCoverRate(uint16_t team, ResourceID unit_type);

/* one of the first new mines (Opening_IsFastMine()) */
[[nodiscard]] bool AiOpening_IsFastMine(uint16_t team, ResourceID unit_type);

/* Sends the builders without a job behind the nearest turret while enemies are near or were lately. Called at the
 * start of the turn of a computer player.
 */
void AiOpening_ShelterBuilders(uint16_t team);

/* the turns so far in which the team needed turrets first */
[[nodiscard]] int32_t AiOpening_GetCoverTurns(uint16_t team);

void AiOpening_Reset(uint16_t team);
void AiOpening_Clear();

[[nodiscard]] std::string AiOpening_SaveState();
bool AiOpening_LoadState(const std::string& text);

#endif /* AIOPENING_HPP */
