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


#ifndef EVENTSPANEL_HPP
#define EVENTSPANEL_HPP

#include <cstdint>

#include "rect.h"

class UnitInfo;

/* The events panel (issue 8 on GitHub, setting "events_panel"): what happened to the player since the last End Turn, in
 * a list at the right edge of the map. The Events button of the top bar and a key open and close it. Check boxes choose
 * the kinds of events, a click on an event centers the map on its square. The lists are in turnevents.hpp.
 */

/* the key values of the buttons of the panel, the lines of the list come last */
constexpr int32_t EVENTS_PANEL_KEY = 0x2400;
constexpr int32_t EVENTS_PANEL_KEY_COUNT = 0x200;

/* the pixels of a check box line for the name of the kind and the number of its events, at 640 x 480 */
constexpr int32_t EVENTS_PANEL_KIND_ROOM = 142;

/* \p target of a team was hit by \p attacker of another team; the attacker is noted only if the team saw it. The units
 * in a unit that was destroyed are lost with it. The team of the attacker notes a destroyed target that it saw, without
 * the units inside, which it did not see. Only the teams of human players have events.
 */
void EventsPanel_RecordHit(UnitInfo* target, UnitInfo* attacker, bool is_destroyed);

/* the team of \p unit loses it: captured, or drowned with its bridge */
void EventsPanel_RecordLost(UnitInfo* unit);

/* \p unit was disabled by an enemy infiltrator */
void EventsPanel_RecordDisabled(UnitInfo* unit);

/* \p unit came into the sight of \p team */
void EventsPanel_RecordSpotted(UnitInfo* unit, uint16_t team);

/* A loaded game goes on: events count again. A game saved before the list existed gets the start of its turn. */
void EventsPanel_AfterLoad();

/* Shows, hides or draws the panel anew when something changed, called for every frame. \p is_covered is true while
 * another panel or a unit menu is open over the map, which stays above the events panel.
 */
void EventsPanel_Update(bool is_covered);

/* removes the buttons of the open panel, EventsPanel_Update() brings them back */
void EventsPanel_Hide();

/* opens or closes the panel, for the button of the top bar, the key and the arrow */
void EventsPanel_Toggle();

/* the player has the panel at all (setting "events_panel"), and it is open (also while a dialog hides it) */
[[nodiscard]] bool EventsPanel_IsOn();
[[nodiscard]] bool EventsPanel_IsOpen();

/* the place of the open panel on the screen with a list of \p lines lines, for the size of the window */
[[nodiscard]] Rect EventsPanel_GetPlace(int32_t lines);

/* whether \p key is a key value of the panel, which does what its button does */
bool EventsPanel_ProcessKey(int32_t key);

/* scrolls the list by \p lines, down when it is positive */
void EventsPanel_Scroll(int32_t lines);

/* the mouse is over the open panel */
[[nodiscard]] bool EventsPanel_IsMouseOver(int32_t x, int32_t y);

/* the pixels that the open panel takes at the right edge of the map, messages stay left of it */
[[nodiscard]] int32_t EventsPanel_GetCoveredWidth();

/* the text of the check box of the kind, see TurnEventKind */
[[nodiscard]] const char* EventsPanel_GetKindName(int32_t kind);

#endif /* EVENTSPANEL_HPP */
