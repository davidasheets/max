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


#ifndef LEADALERTS_HPP
#define LEADALERTS_HPP

#include <cstdint>
#include <string>

/* Messages when the lead in eco-spheres or in score passes between a human player and the computer players (item 265):
 * a computer player pulls ahead of the player, or the player gets ahead of every computer player. The totals are those
 * of the Score tab of the Reports screen (working eco-spheres, points). The check runs at the start of the player's
 * turn, the text goes into the "Begin turn" message. Setting lead_change_messages.
 */

/* who leads: unknown before the first check of a game (that check only takes note) */
enum LeadState : uint8_t { LEAD_UNKNOWN, LEAD_TIE, LEAD_PLAYER, LEAD_COMPUTER };

enum LeadEvent : uint8_t { LEAD_EVENT_NONE, LEAD_EVENT_COMPUTER_AHEAD, LEAD_EVENT_PLAYER_AHEAD };

/* the new state for the player's \p player_value against the best computer player's \p computer_value, and in \p event
 * what changed: a computer player is now ahead where it was not, or the player is now ahead where it was not
 */
[[nodiscard]] inline LeadState LeadAlerts_Evaluate(LeadState previous, int64_t player_value, int64_t computer_value,
                                                   LeadEvent& event) {
    const LeadState state = player_value > computer_value   ? LEAD_PLAYER
                            : player_value < computer_value ? LEAD_COMPUTER
                                                            : LEAD_TIE;

    event = LEAD_EVENT_NONE;

    if (previous != LEAD_UNKNOWN && state != previous) {
        if (state == LEAD_COMPUTER) {
            event = LEAD_EVENT_COMPUTER_AHEAD;

        } else if (state == LEAD_PLAYER) {
            event = LEAD_EVENT_PLAYER_AHEAD;
        }
    }

    return state;
}

/* the lines for the "Begin turn" message of human team \p team, empty when nothing changed or the setting is off */
[[nodiscard]] std::string LeadAlerts_CheckTurnStart(uint16_t team);

/* a new or loaded game starts without knowing the leads */
void LeadAlerts_Clear();

#endif /* LEADALERTS_HPP */
