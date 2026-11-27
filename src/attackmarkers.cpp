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

#include "attackmarkers.hpp"

#include <algorithm>
#include <cstdlib>

std::array<AttackMarkerList, ATTACK_MARKER_TEAM_COUNT> AttackMarkers_Teams;

void AttackMarkerList::Add(int32_t x, int32_t y, AttackMarkerKind kind) {
    const AttackMarker marker{static_cast<int16_t>(x), static_cast<int16_t>(y), kind, 0};
    size_t best = markers.size();
    int32_t best_distance = MERGE_DISTANCE + 1;

    for (size_t i = 0; i < markers.size(); ++i) {
        if (markers[i].kind == kind) {
            const int32_t distance = std::max(std::abs(markers[i].x - x), std::abs(markers[i].y - y));

            if (distance < best_distance) {
                best_distance = distance;
                best = i;
            }
        }
    }

    if (best < markers.size()) {
        /* the newest point of a spot goes to the end, where the points that are dropped last are */
        markers.erase(markers.begin() + static_cast<std::ptrdiff_t>(best));
    }

    markers.push_back(marker);

    if (markers.size() > MAX_MARKERS) {
        markers.erase(markers.begin());
    }

    ++version;
}

void AttackMarkerList::StartTurn() {
    markers.erase(
        std::remove_if(markers.begin(), markers.end(), [](const AttackMarker& marker) { return marker.age > 0; }),
        markers.end());

    for (auto& marker : markers) {
        marker.age = 1;
    }

    ++version;
}

void AttackMarkerList::Clear() {
    markers.clear();
    ++version;
}

void AttackMarkers_ClearAll() {
    for (auto& list : AttackMarkers_Teams) {
        list.Clear();
    }
}

void AttackMarkers_Plot(const AttackMarkerList& list, uint8_t* image, int32_t width, int32_t height, uint8_t color) {
    const auto put = [&](int32_t x, int32_t y) {
        if (x >= 0 && y >= 0 && x < width && y < height) {
            image[y * width + x] = color;
        }
    };

    /* the attackers first, so that what was hit stays visible where the two meet */
    for (const AttackMarkerKind kind : {ATTACK_MARKER_ATTACKER, ATTACK_MARKER_HIT, ATTACK_MARKER_DESTROYED}) {
        for (const auto& marker : list.GetMarkers()) {
            if (marker.kind != kind) {
                continue;
            }

            switch (kind) {
                case ATTACK_MARKER_ATTACKER: {
                    for (int32_t dy = -1; dy <= 1; ++dy) {
                        for (int32_t dx = -1; dx <= 1; ++dx) {
                            if (dx != 0 || dy != 0) {
                                put(marker.x + dx, marker.y + dy);
                            }
                        }
                    }
                } break;

                case ATTACK_MARKER_HIT: {
                    put(marker.x, marker.y);
                    put(marker.x - 1, marker.y);
                    put(marker.x + 1, marker.y);
                    put(marker.x, marker.y - 1);
                    put(marker.x, marker.y + 1);
                } break;

                case ATTACK_MARKER_DESTROYED: {
                    put(marker.x, marker.y);
                    put(marker.x - 1, marker.y - 1);
                    put(marker.x + 1, marker.y - 1);
                    put(marker.x - 1, marker.y + 1);
                    put(marker.x + 1, marker.y + 1);
                } break;
            }
        }
    }
}
