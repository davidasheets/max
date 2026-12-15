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

#ifndef CONSTRUCTORSERIES_HPP
#define CONSTRUCTORSERIES_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "builderseries.hpp"
#include "resourcetable.hpp"

class UnitInfo;

/* Series of buildings of a constructor (item 150, switch "constructor_series" of the Controls dialog, only while the
 * rule "auto_transfer" is on).
 *
 * The build menu of a constructor has the Path and Square buttons of the engineer. A line of sites (2x2 areas next to
 * each other, builderseries.hpp) or the four sites of a 4x4 square are picked on the map like the line of an engineer;
 * the sites show while choosing (GameManager_RenderSeriesPreview) and a series with a blocked site cannot be picked.
 * The constructor builds the first building. As soon as it is finished the constructor leaves it onto the next site
 * (the way a click on a square next to the finished building does it), takes the material for the next building from
 * the complex of the finished building (the auto transfer of item 149) and starts it at the same build rate. If the
 * material cannot be had or the next site is blocked when the constructor gets there, the series ends: the constructor
 * waits for orders. Computer players do not build series.
 *
 * The state is kept per constructor and saved in the extension "constructor_series".
 */

/* a constructor of a human player can build series: the switch is on and Auto transfer is on (not in network games) */
[[nodiscard]] bool ConstructorSeries_IsAvailable(const UnitInfo* unit);

/* The constructor has picked the \p sites (the first is where it builds now) for the buildings of \p unit_type, built
 * at \p build_rate. Called when the first building is ordered.
 */
void ConstructorSeries_Begin(UnitInfo* unit, ResourceID unit_type, int32_t build_rate,
                             const std::vector<SeriesSite>& sites);

/* the constructor has a series under way */
[[nodiscard]] bool ConstructorSeries_IsActive(const UnitInfo* unit);

/* The sites that the series of the unit still has to build, not counting the one it builds now (item 142); empty when
 * the unit has no series.
 */
[[nodiscard]] std::vector<SeriesSite> ConstructorSeries_GetRemainingSites(const UnitInfo* unit);

/* item 241: the last site of the unit's series, none when it has no series */
[[nodiscard]] std::optional<SeriesSite> ConstructorSeries_GetLastSite(const UnitInfo* unit);

/* item 241: the \p sites (a chained line, BuilderSeries_GetChainLine) follow the unit's series */
void ConstructorSeries_Append(const UnitInfo* unit, const std::vector<SeriesSite>& sites);

/* the series of the unit ends (an order of the player, the unit is lost, ...) */
void ConstructorSeries_End(const UnitInfo* unit);

/* all four squares of the sites can be built on by \p unit_type, the constructor's own square counts as free */
[[nodiscard]] bool ConstructorSeries_AreSitesFree(UnitInfo* unit, ResourceID unit_type,
                                                  const std::vector<SeriesSite>& sites, bool ignore_units = false);

/* the work of the series, every tick of the game */
/* item 244: the sites have one that needs building (a series of only covered sites is nothing to do) */
[[nodiscard]] bool ConstructorSeries_HasWork(UnitInfo* unit, ResourceID unit_type, const std::vector<SeriesSite>& sites);

/* item 244: the build of the current site of the unit's series could not start because the site needs nothing: the
 * series goes on to the next site; false if the unit has no series or the site needs building
 */
bool ConstructorSeries_PassOverCurrent(UnitInfo* unit);

void ConstructorSeries_Tick();

void ConstructorSeries_Clear();
[[nodiscard]] std::string ConstructorSeries_SaveState();
[[nodiscard]] bool ConstructorSeries_LoadState(const std::string& text);

#endif /* CONSTRUCTORSERIES_HPP */
