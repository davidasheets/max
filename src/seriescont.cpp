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

#include "seriescont.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <optional>

#include "builderseries.hpp"
#include "constructorseries.hpp"
#include "cursor.hpp"
#include "game_manager.hpp"
#include "message_manager.hpp"
#include "pathchain.hpp"
#include "resource_manager.hpp"
#include "sound_manager.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

struct SeriesCont_Picking {
    uint32_t unit_id;
    /* engineer: the ends of the lines picked so far */
    std::vector<Point> ends;
    /* constructor: the sites of the lines picked so far, and how many sites each line has */
    std::vector<SeriesSite> sites;
    std::vector<size_t> counts;
    /* the line the mouse is on */
    std::vector<SeriesContFrame> hover;
};

std::optional<SeriesCont_Picking> SeriesCont_State;

void SeriesCont_Say(const UnitInfo* unit, const char* text) {
    if (unit->team == GameManager_PlayerTeam) {
        MessageManager_DrawMessage(text, MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);
    }
}

bool SeriesCont_IsOnMap(int32_t grid_x, int32_t grid_y) {
    return grid_x >= 0 && grid_y >= 0 && grid_x < ResourceManager_MapSize.x && grid_y < ResourceManager_MapSize.y;
}

/* where the next engineer line starts from: the end of the last line picked, or of the engineer's work */
std::optional<Point> SeriesCont_GetEngineerOrigin(const UnitInfo* unit) {
    if (!SeriesCont_State->ends.empty()) {
        return SeriesCont_State->ends.back();
    }

    return PathChain_GetLastEnd(unit);
}

/* the last site of the constructor's work, or of the lines picked */
std::optional<SeriesSite> SeriesCont_GetConstructorOrigin(const UnitInfo* unit) {
    if (!SeriesCont_State->sites.empty()) {
        return SeriesCont_State->sites.back();
    }

    return ConstructorSeries_GetLastSite(unit);
}

/* the end of the engineer line from \p origin that the mouse picks: along x or y, whichever the mouse is farther in */
Point SeriesCont_GetLineEnd(Point origin, int32_t grid_x, int32_t grid_y) {
    if (std::abs(grid_x - origin.x) >= std::abs(grid_y - origin.y)) {
        return Point(grid_x, origin.y);
    }

    return Point(origin.x, grid_y);
}

/* the line the mouse picks: the frames, empty when none can be picked there */
std::vector<SeriesContFrame> SeriesCont_GetLine(UnitInfo* unit, int32_t grid_x, int32_t grid_y,
                                                std::vector<SeriesSite>* sites, Point* end) {
    std::vector<SeriesContFrame> frames;

    if (!SeriesCont_IsOnMap(grid_x, grid_y)) {
        return frames;
    }

    if (unit->GetUnitType() == ENGINEER) {
        const std::optional<Point> origin = SeriesCont_GetEngineerOrigin(unit);

        if (origin) {
            const Point line_end = SeriesCont_GetLineEnd(*origin, grid_x, grid_y);

            for (const Point& square : SeriesCont_GetLineSquares(*origin, line_end)) {
                frames.push_back({square.x, square.y, 1, false});
            }

            if (end) {
                *end = line_end;
            }
        }

    } else {
        const std::optional<SeriesSite> origin = SeriesCont_GetConstructorOrigin(unit);

        if (origin) {
            const std::vector<SeriesSite> line = BuilderSeries_GetChainLine(*origin, grid_x, grid_y);

            if (!line.empty() && unit->GetBuildList().GetCount() > 0 &&
                ConstructorSeries_AreSitesFree(unit, *unit->GetBuildList()[0], line, true)) {
                for (const SeriesSite& site : line) {
                    frames.push_back({site.x, site.y, 2, false});
                }

                if (sites) {
                    *sites = line;
                }
            }
        }
    }

    return frames;
}

}  // namespace

std::vector<Point> SeriesCont_GetLineSquares(Point origin, Point end) {
    std::vector<Point> squares;

    if (end == origin || (end.x != origin.x && end.y != origin.y)) {
        return squares;
    }

    const int32_t dx = (end.x > origin.x) - (end.x < origin.x);
    const int32_t dy = (end.y > origin.y) - (end.y < origin.y);
    Point square = origin;

    do {
        square.x += dx;
        square.y += dy;
        squares.push_back(square);
    } while (square != end);

    return squares;
}

bool SeriesCont_IsButtonAvailable(const UnitInfo* unit) {
    if (!unit || unit->team != GameManager_PlayerTeam || unit->hits <= 0) {
        return false;
    }

    if (unit->GetUnitType() == ENGINEER) {
        return PathChain_IsAvailable(unit) && PathChain_GetLastEnd(unit).has_value();
    }

    return unit->GetUnitType() == CONSTRCT && ConstructorSeries_IsAvailable(unit) &&
           ConstructorSeries_GetLastSite(unit).has_value();
}

bool SeriesCont_IsPicking(const UnitInfo* unit) {
    return unit && SeriesCont_State && SeriesCont_State->unit_id == unit->GetId();
}

void SeriesCont_PopupClick(UnitInfo* unit) {
    if (SeriesCont_IsPicking(unit)) {
        SeriesCont_CancelPick(unit, true);

        return;
    }

    unit->targeting_mode = 0;
    unit->enter_mode = 0;
    unit->area_mode = false;
    unit->cursor = CURSOR_HIDDEN;

    SeriesCont_State = SeriesCont_Picking{unit->GetId(), {}, {}, {}, {}};

    SeriesCont_Say(unit, _(e242));

    GameManager_UpdateInfoDisplay(unit);
    GameManager_UpdateDrawBounds();
}

uint8_t SeriesCont_GetPickCursor(UnitInfo* unit, int32_t grid_x, int32_t grid_y) {
    if (!SeriesCont_IsPicking(unit)) {
        return CURSOR_UNIT_NO_GO;
    }

    std::vector<SeriesContFrame> hover = SeriesCont_GetLine(unit, grid_x, grid_y, nullptr, nullptr);

    const auto is_same = [](const SeriesContFrame& a, const SeriesContFrame& b) {
        return a.x == b.x && a.y == b.y && a.size == b.size;
    };

    if (!std::equal(hover.begin(), hover.end(), SeriesCont_State->hover.begin(), SeriesCont_State->hover.end(),
                    is_same)) {
        SeriesCont_State->hover = std::move(hover);
        GameManager_UpdateDrawBounds();
    }

    return SeriesCont_State->hover.empty() ? CURSOR_UNIT_NO_GO : CURSOR_UNIT_GO;
}

void SeriesCont_PickClick(UnitInfo* unit, int32_t grid_x, int32_t grid_y, bool is_shift) {
    if (!SeriesCont_IsPicking(unit)) {
        return;
    }

    /* a click again on the end of the last picked line takes it out (item 242) */
    if (unit->GetUnitType() == ENGINEER && !SeriesCont_State->ends.empty() &&
        SeriesCont_State->ends.back() == Point(grid_x, grid_y)) {
        SeriesCont_State->ends.pop_back();
        SeriesCont_State->hover.clear();
        ResourceManager_GetSoundManager().PlaySfx(NCANC0);
        GameManager_UpdateDrawBounds();

        return;
    }

    if (unit->GetUnitType() == CONSTRCT && !SeriesCont_State->sites.empty() &&
        BuilderSeries_Covers({SeriesCont_State->sites.back()}, grid_x, grid_y)) {
        const size_t count = SeriesCont_State->counts.empty()
                                 ? 1
                                 : std::min(SeriesCont_State->counts.back(), SeriesCont_State->sites.size());

        if (!SeriesCont_State->counts.empty()) {
            SeriesCont_State->counts.pop_back();
        }

        SeriesCont_State->sites.resize(SeriesCont_State->sites.size() - count);
        SeriesCont_State->hover.clear();
        ResourceManager_GetSoundManager().PlaySfx(NCANC0);
        GameManager_UpdateDrawBounds();

        return;
    }

    std::vector<SeriesSite> sites;
    Point end(0, 0);

    if (SeriesCont_GetLine(unit, grid_x, grid_y, &sites, &end).empty()) {
        ResourceManager_GetSoundManager().PlaySfx(NCANC0);

        return;
    }

    if (unit->GetUnitType() == ENGINEER) {
        SeriesCont_State->ends.push_back(end);

    } else {
        SeriesCont_State->counts.push_back(sites.size());
        SeriesCont_State->sites.insert(SeriesCont_State->sites.end(), sites.begin(), sites.end());
    }

    SeriesCont_State->hover.clear();

    if (is_shift) {
        ResourceManager_GetSoundManager().PlaySfx(KCARG0);
        GameManager_UpdateDrawBounds();

    } else {
        SeriesCont_Finish(unit);
    }
}

void SeriesCont_Finish(UnitInfo* unit) {
    if (!SeriesCont_IsPicking(unit)) {
        return;
    }

    const SeriesCont_Picking picking = *SeriesCont_State;
    int32_t lines = 0;

    SeriesCont_State.reset();

    if (unit->GetUnitType() == ENGINEER && !picking.ends.empty() && PathChain_GetLastEnd(unit)) {
        PathChain_Append(unit, picking.ends);
        lines = static_cast<int32_t>(picking.ends.size());

    } else if (unit->GetUnitType() == CONSTRCT && !picking.sites.empty() && ConstructorSeries_GetLastSite(unit)) {
        ConstructorSeries_Append(unit, picking.sites);
        lines = static_cast<int32_t>(std::max<size_t>(1, picking.counts.size()));
    }

    if (lines > 0) {
        char text[200];

        SDL_snprintf(text, sizeof(text), _(e243), lines);
        SeriesCont_Say(unit, text);
        ResourceManager_GetSoundManager().PlayVoice(V_M049, V_F050, -1);

    } else {
        SeriesCont_Say(unit, _(e244));
    }

    GameManager_UpdateInfoDisplay(unit);
    GameManager_UpdateDrawBounds();
}

void SeriesCont_EndTurn(UnitInfo* unit) {
    SeriesCont_Finish(unit);
    SeriesCont_Clear();
}

void SeriesCont_Clear() { SeriesCont_State.reset(); }

void SeriesCont_CancelPick(const UnitInfo* unit, bool show_message) {
    if (!SeriesCont_IsPicking(unit)) {
        return;
    }

    SeriesCont_State.reset();

    if (show_message) {
        SeriesCont_Say(unit, _(e244));
    }

    if (GameManager_SelectedUnit.Get() == unit) {
        GameManager_UpdateInfoDisplay(GameManager_SelectedUnit.Get());
    }

    GameManager_UpdateDrawBounds();
}

std::vector<SeriesContFrame> SeriesCont_GetFrames() {
    std::vector<SeriesContFrame> frames;

    if (!SeriesCont_State) {
        return frames;
    }

    const UnitInfo* const unit = GameManager_SelectedUnit.Get();

    if (!unit || unit->GetId() != SeriesCont_State->unit_id) {
        return frames;
    }

    int32_t line = 0;

    if (unit->GetUnitType() == ENGINEER) {
        std::optional<Point> origin = PathChain_GetLastEnd(unit);

        line = static_cast<int32_t>(SeriesCont_State->ends.size());

        for (size_t i = 0; i < SeriesCont_State->ends.size(); ++i) {
            const Point& end = SeriesCont_State->ends[i];

            if (origin) {
                for (const Point& square : SeriesCont_GetLineSquares(*origin, end)) {
                    frames.push_back({square.x, square.y, 1, true, static_cast<int32_t>(i)});
                }
            }

            origin = end;
        }

    } else {
        size_t line_end = SeriesCont_State->counts.empty() ? SIZE_MAX : SeriesCont_State->counts[0];

        for (size_t i = 0; i < SeriesCont_State->sites.size(); ++i) {
            const SeriesSite& site = SeriesCont_State->sites[i];

            if (i == line_end) {
                ++line;
                line_end += static_cast<size_t>(line) < SeriesCont_State->counts.size()
                                ? SeriesCont_State->counts[line]
                                : SeriesCont_State->sites.size();
            }

            frames.push_back({site.x, site.y, 2, true, line});
        }

        line += SeriesCont_State->sites.empty() ? 0 : 1;
    }

    for (SeriesContFrame frame : SeriesCont_State->hover) {
        frame.line = line;
        frames.push_back(frame);
    }

    return frames;
}
