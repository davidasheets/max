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

#ifndef FILLARRIVAL_HPP
#define FILLARRIVAL_HPP

#include <cstdint>
#include <string>

class UnitInfo;

/* Fill on arrival (item 333, setting "fill_on_arrival"): an engineer or constructor of the player that stops next to a
 * complex with material fills itself, with the transfer of the Fill button. The Auto button of the unit menu switches
 * it for one unit; the setting says what a unit without a choice of its own does. Not in network games.
 */
enum FillOnArrivalMode : uint8_t {
    FILL_ON_ARRIVAL_OFF,
    /* the units the player has switched on */
    FILL_ON_ARRIVAL_CHOSEN,
    /* all builders but the ones the player has switched off */
    FILL_ON_ARRIVAL_ALL
};

/* the unit is a builder that can have the switch */
[[nodiscard]] bool FillOnArrival_IsAvailable(const UnitInfo* unit);
[[nodiscard]] bool FillOnArrival_IsOn(const UnitInfo* unit);
/* the button: a unit that is switched on next to a complex fills itself at once */
void FillOnArrival_Toggle(const UnitInfo* unit);

/* fills the builders that have stopped at a new square, each game tick */
void FillOnArrival_Tick();

void FillOnArrival_Clear();
[[nodiscard]] std::string FillOnArrival_SaveState();
void FillOnArrival_LoadState(const std::string& text);

#endif /* FILLARRIVAL_HPP */
