/* Copyright (c) 2022 M.A.X. Port Team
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

#ifndef BUILDMENU_HPP
#define BUILDMENU_HPP

#include "unitinfo.hpp"

bool BuildMenu_Menu(UnitInfo* unit);
bool BuildMenu_RepeatLastBuild(UnitInfo* unit);

struct BuildHotkey;

/* item 243: starts the build of a build hotkey (buildhotkeys.hpp) as the build menu would; false (with a message when
 * the unit cannot build it) when nothing was started
 */
bool BuildMenu_StartHotkeyBuild(UnitInfo* unit, const BuildHotkey& hotkey);

/* the builder is on its way or between two squares: a build order stops it first ("was still moving and has stopped") */
[[nodiscard]] bool BuildMenu_IsBuilderMoving(const UnitInfo* unit);

/* the speed the build menu of the unit opens with */
int32_t BuildMenu_GetUsualBuildRate(UnitInfo* unit);
/* \p builder_type is the unit that builds it: a constructor builds a block of four roads or platforms in four times the
 * turns of the engineer's road or platform (constructorblocks.hpp)
 */
int32_t BuildMenu_GetTurnsToBuild(ResourceID unit_type, uint16_t team, ResourceID builder_type = INVALID_ID);
int32_t BuildMenu_GetMaxPossibleBuildRate(ResourceID unit_type, int32_t build_time, int32_t storage);

/* The raw materials that a builder of the type spends on a build of the turns at the rate, as the rate drops for the
 * last turns, and the turns that the build takes.
 */
int32_t BuildMenu_GetBuildCost(ResourceID builder_type, int32_t build_time, int32_t build_rate, int32_t storage,
                               int32_t* turns_to_build);

#endif /* BUILDMENU_HPP */
