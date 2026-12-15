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

#ifndef BUGREPORT_HPP
#define BUGREPORT_HPP

/* Bug reports: one key press collects what is needed to reproduce a bug.
 *
 * <game folder of the settings>/bugreports/NNN/ gets screen.bmp (the screen as the player sees it), game.dta (the game
 * as the Files menu saves it, not in network games), copies of stdout.txt, ai_log.txt, ai_log.prev.txt and
 * settings.json, and info.txt (version, turn, map, teams, the selected unit, the mouse position). A message box tells
 * where the folder is, or what went wrong.
 */

/* the key of the action HOTKEY_BUG_REPORT was pressed (\p interactive), or the test command: only while the game is on
 * the map. With \p interactive and the setting bug_report_marking on (not in network games) the game stands still
 * while the player marks units and squares of interest and types a description (item 279); marks.bmp then holds the
 * map with the marks, info.txt the marked units and squares and the description.
 */
void BugReport_Create(bool interactive = false);

/* whether a bug report can be made now: a game on the map, also during the turns of the computer players (no save
 * then)
 */
[[nodiscard]] bool BugReport_IsAvailable();

/* item 160: on startup at the main menu, check once for a newer crash report in <pref>/crashes; if found and
 * "crash_report_prompt" is on, ask once whether to create a bug report from the saved crash files and show it.
 */
void BugReport_CheckCrashOnStartup();

#endif /* BUGREPORT_HPP */
