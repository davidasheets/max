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

#ifndef RECORDCHOICEMENU_HPP
#define RECORDCHOICEMENU_HPP

#include <cstdint>
#include <filesystem>
#include <string>

#include "saveload.hpp"

/* Asks what becomes of the record (the replay) of a game that is loaded from a turn before its end: overwrite its later
 * turns, go on in a copy, or record no more (gamerecord.hpp). Asks nothing when no turn would be given up.
 */

/* \p save is loaded next if the player does not cancel.
 *
 * \return false when the game is not to be loaded
 */
[[nodiscard]] bool RecordChoiceMenu_AskForSave(const SaveFileInfo& save);

/* The same for \p save, which was unpacked from \p record and begins \p turn; \p note is added to the question. */
[[nodiscard]] bool RecordChoiceMenu_AskForRestart(const std::filesystem::path& save,
                                                  const std::filesystem::path& record, int32_t turn,
                                                  const std::string& note);

#endif /* RECORDCHOICEMENU_HPP */
