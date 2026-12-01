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

#include "displaymemory.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <nlohmann/json.hpp>

static std::optional<DisplayMemoryState> DisplayMemory_Pending;

DisplayMemoryState DisplayMemory_Clamp(const DisplayMemoryState& state) {
    DisplayMemoryState result;

    result.buttons = state.buttons & DISPLAY_MEMORY_ALL;
    result.zoom = (state.zoom >= 4 && state.zoom <= 64) ? state.zoom : 0;

    return result;
}

std::string DisplayMemory_SaveState(const DisplayMemoryState& state) {
    const DisplayMemoryState clamped = DisplayMemory_Clamp(state);
    nlohmann::json json;

    json["buttons"] = clamped.buttons;
    json["zoom"] = clamped.zoom;

    return json.dump();
}

std::optional<DisplayMemoryState> DisplayMemory_ParseState(const std::string& text) {
    try {
        const auto json = nlohmann::json::parse(text);
        DisplayMemoryState state;

        state.buttons = json.at("buttons").get<int32_t>();
        state.zoom = json.at("zoom").get<int32_t>();

        return DisplayMemory_Clamp(state);

    } catch (const std::exception& e) {
        SDL_Log("Display buttons: the state in the save file is damaged (%s).", e.what());

        return std::nullopt;
    }
}

void DisplayMemory_SetPending(const DisplayMemoryState& state) { DisplayMemory_Pending = DisplayMemory_Clamp(state); }

void DisplayMemory_ClearPending() { DisplayMemory_Pending.reset(); }

std::optional<DisplayMemoryState> DisplayMemory_TakePending() {
    const auto result = DisplayMemory_Pending;

    DisplayMemory_Pending.reset();

    return result;
}
