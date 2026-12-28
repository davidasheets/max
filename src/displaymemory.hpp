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

#ifndef DISPLAYMEMORY_HPP
#define DISPLAYMEMORY_HPP

#include <cstdint>
#include <optional>
#include <string>

/* The display buttons of the panel (Survey, Hits, Scan, Status, Ammo, Grid, Colors, Range, Names, the minimap 2x and
 * TNT and Lock) and the zoom level, remembered from game to game (item 132, switch "remember_display_buttons" of the
 * Displays dialog). The states are kept in the settings (`display_buttons`, `display_zoom`), saved in the extension
 * "display_buttons" of save files, and applied to a new game and to the load of a save. This file knows nothing of the
 * game state: the game reads and sets the buttons and passes the states in a DisplayMemoryState.
 */

enum DisplayMemoryButton : int32_t {
    DISPLAY_MEMORY_SURVEY = 1 << 0,
    DISPLAY_MEMORY_HITS = 1 << 1,
    DISPLAY_MEMORY_SCAN = 1 << 2,
    DISPLAY_MEMORY_STATUS = 1 << 3,
    DISPLAY_MEMORY_AMMO = 1 << 4,
    DISPLAY_MEMORY_GRID = 1 << 5,
    DISPLAY_MEMORY_COLORS = 1 << 6,
    DISPLAY_MEMORY_RANGE = 1 << 7,
    /* until 2026-12 the Names button, which was in the place of Paths */
    DISPLAY_MEMORY_PATHS = 1 << 8,
    DISPLAY_MEMORY_MINIMAP_2X = 1 << 9,
    DISPLAY_MEMORY_MINIMAP_TNT = 1 << 10,
    DISPLAY_MEMORY_LOCK = 1 << 11,
    DISPLAY_MEMORY_ALL = (1 << 12) - 1
};

struct DisplayMemoryState {
    /* the buttons that are on, DisplayMemoryButton bits */
    int32_t buttons{0};
    /* the zoom level of the map, 0 when it is not known (the zoom of the game is left as it is) */
    int32_t zoom{0};

    [[nodiscard]] bool operator==(const DisplayMemoryState& other) const {
        return buttons == other.buttons && zoom == other.zoom;
    }
};

/* the state with the values cut to what is valid (unknown button bits dropped, the zoom 0 or 4 to 64) */
[[nodiscard]] DisplayMemoryState DisplayMemory_Clamp(const DisplayMemoryState& state);

/* the text of the extension block of a save file */
[[nodiscard]] std::string DisplayMemory_SaveState(const DisplayMemoryState& state);

/* The state of the extension block; empty when the text is damaged. */
[[nodiscard]] std::optional<DisplayMemoryState> DisplayMemory_ParseState(const std::string& text);

/* The state a load applies to the panel: set by the load of a save (from its extension block, or from the settings
 * when the save has none), taken once by the panel update that follows the load.
 */
void DisplayMemory_SetPending(const DisplayMemoryState& state);
void DisplayMemory_ClearPending();
[[nodiscard]] std::optional<DisplayMemoryState> DisplayMemory_TakePending();

#endif /* DISPLAYMEMORY_HPP */
