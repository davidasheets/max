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

#ifndef SAVEQUEUE_HPP
#define SAVEQUEUE_HPP

#include <string>

/* Saving at a stable moment.
 *
 * A save written while computer players are in the middle of their turn, or while units are moving or fighting, keeps
 * half finished actions that a loaded game cannot continue the same way (a path on its way is not saved, the tasks of
 * the computer players are made anew). In single player and hot seat games a save asked for at such a moment waits: it
 * is written as soon as no computer player is taking its turn and no unit is busy (UnitState_IsBusy: moving, firing,
 * exploding, landing, loading, scaling, waiting for a path), or at the start of the next turn. It waits as long as it
 * takes; after a few seconds the log names the unit it waits for. Network games save as before.
 */

/* the setting "safe_save" (OPTIONS, Rules dialog) is on and the game is not a network game */
[[nodiscard]] bool SaveQueue_IsOn();

/* the game is at a moment that a save can keep completely, always true with the setting off */
[[nodiscard]] bool SaveQueue_IsSafeToSave();

/* saves now if that is safe, else keeps the request (replacing an earlier one) and tells the player; true if saved */
bool SaveQueue_Save(const char* file_name, const char* save_name, bool play_voice);

/* called with every game tick: writes a waiting save once that is safe */
void SaveQueue_Process();

/* called at the start of a turn, before anybody acts: a stable moment even while computer players are about to play */
void SaveQueue_ProcessAtTurnStart();

[[nodiscard]] bool SaveQueue_HasPending();
[[nodiscard]] std::string SaveQueue_GetPendingName();
/* what a save would wait for now: a computer player that plays, or the first busy unit ("" when it could save), for
 * bug reports */
[[nodiscard]] std::string SaveQueue_DescribeWait();
/* forgets a waiting save, for example when another game is loaded or started */
void SaveQueue_Cancel();

#endif /* SAVEQUEUE_HPP */
