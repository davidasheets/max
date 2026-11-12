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

#ifndef CUSTOMMAPMENU_HPP
#define CUSTOMMAPMENU_HPP

#include <cstdint>
#include <string>

/* Shows the list of custom maps with a preview of the selected one. The menu rescans the map folders first and
 * preselects the custom map of the "world" setting, if any.
 *
 * \param world Receives the world index of the chosen map if the function returns true.
 * \return true if the player picked a map, false if the menu was cancelled.
 */
bool CustomMapMenu_Menu(int32_t& world);

/* The same list without the GENERATE button, to choose a map to open in the Random Map screen. */
bool CustomMapMenu_Pick(int32_t& world);

/* Shortens \p text with "..." to fit into \p width pixels in the current font. */
std::string CustomMapMenu_FitText(const std::string& text, int32_t width);

#endif /* CUSTOMMAPMENU_HPP */
