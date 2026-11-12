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

#ifndef MAPEDITORMENU_HPP
#define MAPEDITORMENU_HPP

#include <string>

#include "randommap.hpp"

/* The Map Editor screen, opened with EDIT on the Random Map screen: a scrolling, zooming view of the map with land
 * and water brushes (pencil, box, fill) that fit the coastline after each stroke, rock / feature groups from a
 * thumbnail strip, and undo / redo.
 *
 * \param editor The map being edited; keeps its changes (and undo history) when the function returns true.
 * \param title The map's name, shown above the minimap.
 * \return true for DONE, false for CANCEL (the caller then drops \p editor).
 */
bool MapEditorMenu_Menu(RandomMap::Editor& editor, const std::string& title);

#endif /* MAPEDITORMENU_HPP */
