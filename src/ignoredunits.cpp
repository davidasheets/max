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


#include "ignoredunits.hpp"

#include <SDL3/SDL.h>

#include <nlohmann/json.hpp>
#include <set>

#include "unitinfo.hpp"

namespace {

/* the ids of the ignored units */
std::set<uint32_t> IgnoredUnits_Ids;

}  // namespace

bool IgnoredUnits_IsIgnored(const UnitInfo* unit) {
    return unit && !IgnoredUnits_Ids.empty() && IgnoredUnits_Ids.contains(unit->GetId());
}

bool IgnoredUnits_Toggle(const UnitInfo* unit) {
    if (!unit) {
        return false;
    }

    if (IgnoredUnits_Ids.erase(unit->GetId()) > 0) {
        return false;
    }

    IgnoredUnits_Ids.insert(unit->GetId());

    return true;
}

void IgnoredUnits_Clear() { IgnoredUnits_Ids.clear(); }

std::string IgnoredUnits_SaveState() {
    nlohmann::json json;

    json["ids"] = IgnoredUnits_Ids;

    return json.dump();
}

void IgnoredUnits_LoadState(const std::string& text) {
    IgnoredUnits_Clear();

    try {
        const nlohmann::json json = nlohmann::json::parse(text);
        const auto ids = json.find("ids");

        if (ids != json.end() && ids->is_array()) {
            for (const auto& id : *ids) {
                if (id.is_number_integer()) {
                    IgnoredUnits_Ids.insert(id.get<uint32_t>());
                }
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("IgnoredUnits: the saved list is damaged (%s).", e.what());
    }
}
