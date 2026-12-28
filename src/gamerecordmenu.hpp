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

#ifndef GAMERECORDMENU_HPP
#define GAMERECORDMENU_HPP

#include <cstdint>
#include <filesystem>
#include <string>

#include "gamerecordfolder.hpp"
#include "saveload.hpp"

/* The Game Replays screen (item 318), opened by the Replays button of the Load screen: the game records of the game
 * folder with map, turns, result and the numbers of each team; records can be marked and deleted and their folder
 * opened. What the other teams had shows only once the game is over. The Replay button shows a record turn by turn
 * (replaymenu.hpp).
 *
 * \return true when the player wants to play on from a turn of a record: \p restart is the save to load
 */
bool GameRecordMenu_Menu(SaveFileInfo& restart);

/* a unit, a building, or neither like roads, connectors and mines */
[[nodiscard]] GameRecordUnitKind GameRecordMenu_GetUnitKind(int32_t type);

/* Unpacks the map that is kept with the record. Not for a map that is installed just as it was, nor when the record has
 * none or another one than it says.
 */
[[nodiscard]] bool GameRecordMenu_ReadMap(const GameRecordSummary& record, std::string& data);

/* The file of the map that was played on, empty when there is none. A map that is not installed, but kept with the
 * record, is unpacked for it.
 */
[[nodiscard]] std::filesystem::path GameRecordMenu_GetMapPath(const GameRecordSummary& record);

#endif /* GAMERECORDMENU_HPP */
