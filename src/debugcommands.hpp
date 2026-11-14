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

#ifndef DEBUGCOMMANDS_HPP
#define DEBUGCOMMANDS_HPP

#include <string>

/* Test commands of debug builds (item 46), typed on the map like the cheat codes: "[" starts the input, Return
 * runs it. They are for testing and only exist when NDEBUG is not defined; release builds do not have them. Commands
 * act on the square under the mouse or on the selected unit, see docs/plans/DEV-NOTES.md for the list.
 *
 * \param text the typed text in upper case, with the brackets, e.g. "[DEBRIS 20]"
 * \return true if the text was a test command (it was run or its error shown), false to try the cheat codes
 */
bool DebugCommands_Process(const std::string& text);

#endif /* DEBUGCOMMANDS_HPP */
