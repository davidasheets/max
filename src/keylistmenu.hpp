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

#ifndef KEYLISTMENU_HPP
#define KEYLISTMENU_HPP

#include <string>
#include <vector>

/* The key list (item 162, switch "key_reference" of the Controls dialog): a scrolling screen that lists every key of
 * the game with its current key, in groups. The keys that can be changed (the Keys dialog, the letters of Fill, Empty
 * and Repeat build, the key of the list itself) show what the settings say now; the fixed keys of the original game are
 * written in the table in keylistmenu.cpp. It opens from the More Preferences screen (the Key list button) and in a
 * game with the key set in the Keys dialog (F9 by default).
 */

struct KeyListEntry {
    /* a group title: only the label is used */
    bool is_header{false};
    std::string label;
    std::string key;
};

/* The entries of the list as they are now, from the settings. */
[[nodiscard]] std::vector<KeyListEntry> KeyListMenu_GetEntries();

/* the switch key_reference is on */
[[nodiscard]] bool KeyListMenu_IsAvailable();

/* Opens the list and returns when the player closes it. \p in_game tells whether a game is being played. */
void KeyListMenu_Menu(bool in_game);

#endif /* KEYLISTMENU_HPP */
