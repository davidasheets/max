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

#ifndef FACTORYRALLY_HPP
#define FACTORYRALLY_HPP

#include <cstdint>
#include <optional>
#include <string>

#include "point.hpp"

class UnitInfo;

/* Rally points of the factories (item 118). A factory of a human player (land, light vehicle, air and ship plant, the
 * training hall) has a Rally button in its popup menu: the next click on the map sets the map square its units go
 * to, the button pressed again clears it. A finished unit of a factory with a rally point leaves the factory by itself
 * onto a free square next to it, the same activation the player's click makes, and then gets a move order to the rally
 * point, the same move order a click makes (so that it also goes out to the other players of a network game). Where
 * the units wait at the rally point and how the squares are found is described in rallypoints.hpp.
 *
 * The points are in rallypoints.cpp (and in the save file, extension "factory_rally"). Computer players have none.
 * Switches: "factory_rally" (Controls) for the button and the automatic activation, "rally_line" (Displays) for the
 * line to the rally point of the selected factory.
 */

/* the Rally button and the automatic activation are on: preference "factory_rally" */
[[nodiscard]] bool FactoryRally_IsOn();

/* the line to the rally point of the selected factory is drawn: preference "rally_line" */
[[nodiscard]] bool FactoryRally_IsLineOn();

/* the popup of the unit gets a Rally button: a factory of the player that is alive */
[[nodiscard]] bool FactoryRally_IsButtonAvailable(const UnitInfo* unit);

/* the rally point of the factory, nullptr if it has none */
[[nodiscard]] std::optional<Point> FactoryRally_GetPoint(const UnitInfo* unit);

/* the player picks the rally point of this factory with the next map click */
[[nodiscard]] bool FactoryRally_IsPicking(const UnitInfo* unit);

/* the Rally button of the popup: clears the rally point, or starts picking one (or ends the picking) */
void FactoryRally_PopupClick(UnitInfo* unit);

/* the cursor over the map square while the player picks the rally point */
[[nodiscard]] uint8_t FactoryRally_GetPickCursor(const UnitInfo* factory, int32_t grid_x, int32_t grid_y);

/* a left click on the map square while picking: sets the rally point there */
void FactoryRally_PickClick(UnitInfo* factory, int32_t grid_x, int32_t grid_y);

/* the picking ends without a point: Escape, a right click, another unit was selected */
void FactoryRally_CancelPick(const UnitInfo* unit, bool show_message);

/* Once per frame of the game: forgets the rally points of factories that are gone or changed team, brings the finished
 * units of the factories with a rally point out and sends them to the rally point. Only for the team of the player at
 * this computer, in the turn of the team, when no dialog is open.
 */
void FactoryRally_Tick();

/* new game or load: no rally points */
void FactoryRally_Clear();

/* the rally points as a JSON array of {factory, team, x, y} for save files, and the load of it */
[[nodiscard]] std::string FactoryRally_SaveState();
void FactoryRally_LoadState(const std::string& text);

#endif /* FACTORYRALLY_HPP */
