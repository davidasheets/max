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

#ifndef COLORPICKERMENU_HPP
#define COLORPICKERMENU_HPP

#include <cstdint>

/* The colors of the map overlays (the stripes of off buildings, off generators, debris, idle constructors and idle
 * engineers, the arrow of upgradable buildings and units and the ring of the debris material), opened from More
 * Preferences. Each color is a palette index in the settings "color_off_buildings", "color_off_generators",
 * "color_debris", "color_idle_builders" (constructors), "color_idle_engineers" and "color_upgradable" of the
 * PREFERENCES section. The window has two pages (map markers, status marks) with twelve colors in all, among them the
 * colors of the storage bars and the auto badge ("color_storage_buildings", "color_storage_units", "color_auto_badge").
 * Done writes them and saves the settings, Cancel keeps them as they were. \p in_game tells whether a game is being
 * played, for the help.
 */
void ColorPickerMenu_Menu(bool in_game);

#endif /* COLORPICKERMENU_HPP */
