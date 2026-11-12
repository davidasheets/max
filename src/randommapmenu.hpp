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

#ifndef RANDOMMAPMENU_HPP
#define RANDOMMAPMENU_HPP

#include <cstdint>

/* The Random Map screen, opened with GENERATE on the Custom Maps screen. The player picks a tile set and the
 * generator options, the preview follows every change (same seed, NEW MAP rolls a new one), and DONE saves the map
 * with its name into the user's maps folder.
 *
 * \param world Receives the world index of the saved custom map if the function returns true.
 * \return true if a map was saved, false if the screen was cancelled.
 */
bool RandomMapMenu_Menu(int32_t& world);

/* Opens the map editor on custom map \p custom_world (a world index). After DONE there the Random Map screen shows the
 * edited map to name and save it ("TITLE (edited)" by default). Returns like RandomMapMenu_Menu; false also when the
 * editor was cancelled or nothing was changed.
 */
bool RandomMapMenu_EditMap(int32_t& world, int32_t custom_world);

/* Whether the GENERATE button is offered ("random_map_button" setting). */
bool RandomMapMenu_IsEnabled();

/* Whether the EDIT and OPEN buttons are offered ("map_editor_button" setting). */
bool RandomMapMenu_IsEditorEnabled();

#endif /* RANDOMMAPMENU_HPP */
