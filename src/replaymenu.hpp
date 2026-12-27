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

#ifndef REPLAYMENU_HPP
#define REPLAYMENU_HPP

#include <filesystem>

#include "saveload.hpp"

/* The replay of a recorded game: the units and buildings of every turn on a simple map, with
 * play, pause, reverse, a turn slider and the war diary. It only reads the record (gamereplay.hpp), a game that is
 * being played is not touched unless the player restarts the recorded one.
 */

/* \p show_all shows every team, else a record of a game that is not over shows only what the player's own team saw.
 * Tells the player when there is nothing to show. With \p restart the player can play on from the turns whose start is
 * saved with the record.
 *
 * \return true when the player wants that: \p restart is the save to load
 */
bool ReplayMenu_Menu(const std::filesystem::path& record, bool show_all, SaveFileInfo* restart);

#endif /* REPLAYMENU_HPP */
