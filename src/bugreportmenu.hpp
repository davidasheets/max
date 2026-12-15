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


#ifndef BUGREPORTMENU_HPP
#define BUGREPORTMENU_HPP

#include "saveload.hpp"

/* The bug report viewer (item 278), opened by the Reports button of the Load screen: the numbered report folders of
 * the game folder with their picture, info.txt, log and settings; reports can be marked and deleted, the folder opened,
 * and the game of a report loaded.
 *
 * \param save_file_info Receives the game file of the report to load if the function returns true.
 * \return true if the player chose to load the game of a report.
 */
[[nodiscard]] bool BugReportMenu_Menu(SaveFileInfo& save_file_info);

#endif /* BUGREPORTMENU_HPP */
