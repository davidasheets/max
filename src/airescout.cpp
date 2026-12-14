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

#include "airescout.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <vector>

#include "access.hpp"
#include "aiplayer.hpp"
#include "game_manager.hpp"
#include "heatmap.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "units_manager.hpp"

namespace {

struct AiRescoutTeam {
    int32_t turns{0};
    /* the turns autoplay set for the team (key "rescout"), -1 for the setting; Ai_Init keeps them, like the styles */
    int32_t configured{-1};
    /* watching enemy bases (step 4), and the value autoplay set ("watch"), -1 for the setting */
    AiRescoutWatchConfig watch;
    bool watch_configured{false};
    AiRescoutWatchConfig watch_config;
    int32_t watchers{0};
    /* the known bases at the last post search */
    int32_t bases{0};
    std::array<int32_t, AIRESCOUT_WATCH_COUNT> counts{};
    std::array<int32_t, AIRESCOUT_EXPLORE_COUNT> explore_counts{};
    /* the turn each square was last seen in (column major), 0 = not seen since the game started or was loaded */
    std::vector<uint16_t> last_seen;
};

std::array<AiRescoutTeam, PLAYER_TEAM_MAX> AiRescout_Teams;

}  // namespace

void AiRescout_Init() {
    const int32_t turns = std::max(0, ResourceManager_GetSettings()->GetNumericValue("ai_rescout_turns", 0));
    AiRescoutWatchConfig watch;
    const int32_t per_base = ResourceManager_GetSettings()->GetNumericValue("ai_watch_bases", 0);

    watch.on = per_base > 0;
    watch.per_base = std::max(1, per_base);
    watch.spacing = std::max(0, ResourceManager_GetSettings()->GetNumericValue("ai_watch_spacing", 0));
    watch.risky_path = ResourceManager_GetSettings()->GetNumericValue("ai_watch_risky_path", 0) > 0;
    watch.keep = ResourceManager_GetSettings()->GetNumericValue("ai_watch_keep", 0) > 0;
    watch.single_requests = ResourceManager_GetSettings()->GetNumericValue("ai_watch_single_requests", 0) > 0;

    for (auto& team : AiRescout_Teams) {
        team.turns = team.configured >= 0 ? team.configured : turns;
        team.watch = team.watch_configured ? team.watch_config : watch;
        team.watchers = 0;
        team.bases = 0;
        team.counts.fill(0);
        team.explore_counts.fill(0);
        team.last_seen.clear();
    }
}

void AiRescout_ClearConfigured() {
    for (auto& team : AiRescout_Teams) {
        team.configured = -1;
        team.watch_configured = false;
    }
}

void AiRescout_SetTurns(uint16_t team, int32_t turns) {
    if (team < PLAYER_TEAM_MAX) {
        AiRescout_Teams[team].configured = std::max(0, turns);
        AiRescout_Teams[team].turns = AiRescout_Teams[team].configured;
    }
}

int32_t AiRescout_GetTurns(uint16_t team) { return team < PLAYER_TEAM_MAX ? AiRescout_Teams[team].turns : 0; }

void AiRescout_Update(uint16_t team) {
    if (team >= PLAYER_TEAM_MAX || AiRescout_Teams[team].turns <= 0 || !UnitsManager_TeamInfo[team].heat_map) {
        return;
    }

    const int32_t width = ResourceManager_MapSize.x;
    const int32_t height = ResourceManager_MapSize.y;
    std::vector<uint16_t>& last_seen = AiRescout_Teams[team].last_seen;
    const HeatMap& heat_map = *UnitsManager_TeamInfo[team].heat_map;
    const uint16_t turn = static_cast<uint16_t>(std::clamp(static_cast<int32_t>(GameManager_TurnCounter), 1, 65535));

    if (last_seen.size() != static_cast<size_t>(width) * height) {
        last_seen.assign(static_cast<size_t>(width) * height, 0);
    }

    for (int32_t x = 0; x < width; ++x) {
        for (int32_t y = 0; y < height; ++y) {
            if (heat_map.GetComplete(x, y) > 0) {
                last_seen[static_cast<size_t>(x) * height + y] = turn;
            }
        }
    }
}

bool AiRescout_IsStale(uint16_t team, Point square) {
    if (team >= PLAYER_TEAM_MAX || AiRescout_Teams[team].turns <= 0) {
        return false;
    }

    const std::vector<uint16_t>& last_seen = AiRescout_Teams[team].last_seen;
    const size_t index = static_cast<size_t>(square.x) * ResourceManager_MapSize.y + square.y;

    if (index >= last_seen.size() || last_seen[index] == 0) {
        return true;
    }

    return static_cast<int32_t>(GameManager_TurnCounter) - last_seen[index] >= AiRescout_Teams[team].turns;
}

void AiRescout_SetWatch(uint16_t team, const AiRescoutWatchConfig& config) {
    if (team < PLAYER_TEAM_MAX) {
        AiRescout_Teams[team].watch_configured = true;
        AiRescout_Teams[team].watch_config = config;
        AiRescout_Teams[team].watch = config;
    }
}

AiRescoutWatchConfig AiRescout_GetWatchConfig(uint16_t team) {
    return team < PLAYER_TEAM_MAX ? AiRescout_Teams[team].watch : AiRescoutWatchConfig{};
}

int32_t AiRescout_GetWatchUnitsWanted(uint16_t team) {
    if (!AiRescout_IsWatching(team)) {
        return 1;
    }

    const AiRescoutTeam& entry = AiRescout_Teams[team];

    return std::min(AIRESCOUT_WATCH_UNITS_MAX, 1 + entry.watch.per_base * entry.bases);
}

void AiRescout_CountExplore(uint16_t team, AiRescoutExploreCount counter) {
    if (team < PLAYER_TEAM_MAX && counter < AIRESCOUT_EXPLORE_COUNT) {
        ++AiRescout_Teams[team].explore_counts[counter];
    }
}

int32_t AiRescout_GetExploreCount(uint16_t team, AiRescoutExploreCount counter) {
    return team < PLAYER_TEAM_MAX && counter < AIRESCOUT_EXPLORE_COUNT ? AiRescout_Teams[team].explore_counts[counter]
                                                                      : 0;
}

void AiRescout_Count(uint16_t team, AiRescoutWatchCount counter) {
    if (team < PLAYER_TEAM_MAX && counter < AIRESCOUT_WATCH_COUNT) {
        ++AiRescout_Teams[team].counts[counter];
    }
}

int32_t AiRescout_GetCount(uint16_t team, AiRescoutWatchCount counter) {
    return team < PLAYER_TEAM_MAX && counter < AIRESCOUT_WATCH_COUNT ? AiRescout_Teams[team].counts[counter] : 0;
}

bool AiRescout_IsWatching(uint16_t team) { return team < PLAYER_TEAM_MAX && AiRescout_Teams[team].watch.on; }

void AiRescout_SetWatcherCount(uint16_t team, int32_t count) {
    if (team < PLAYER_TEAM_MAX) {
        AiRescout_Teams[team].watchers = count;
    }
}

int32_t AiRescout_GetWatcherCount(uint16_t team) { return team < PLAYER_TEAM_MAX ? AiRescout_Teams[team].watchers : 0; }

namespace {

/* the known enemy buildings of the team (its records, not ground cover), grouped into bases */
std::vector<std::vector<Point>> AiRescout_FindBases(uint16_t team) {
    std::vector<Point> buildings;

    AiPlayer_Teams[team].GetSpottedUnits().ForEachRaw([&](SpottedUnit& record) {
        const UnitInfo* const unit = record.GetUnit();

        if (!record.IsArea() && unit && !(unit->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) &&
            !(unit->flags & GROUND_COVER)) {
            buildings.push_back(record.GetLastPosition());
        }
    });

    /* union find over the buildings closer than the gap */
    std::vector<size_t> parent(buildings.size());

    for (size_t i = 0; i < parent.size(); ++i) {
        parent[i] = i;
    }

    auto find = [&](size_t i) {
        while (parent[i] != i) {
            parent[i] = parent[parent[i]];
            i = parent[i];
        }

        return i;
    };

    for (size_t i = 0; i < buildings.size(); ++i) {
        for (size_t j = i + 1; j < buildings.size(); ++j) {
            if (std::max(std::abs(buildings[i].x - buildings[j].x), std::abs(buildings[i].y - buildings[j].y)) <=
                AIRESCOUT_BASE_GAP) {
                parent[find(i)] = find(j);
            }
        }
    }

    std::vector<std::vector<Point>> bases;
    std::vector<int32_t> base_of(buildings.size(), -1);

    for (size_t i = 0; i < buildings.size(); ++i) {
        const size_t root = find(i);

        if (base_of[root] < 0) {
            base_of[root] = static_cast<int32_t>(bases.size());
            bases.emplace_back();
        }

        bases[base_of[root]].push_back(buildings[i]);
    }

    return bases;
}

}  // namespace

bool AiRescout_FindWatchPost(UnitInfo& unit, const std::vector<AiRescoutWatcher>& watchers,
                             const std::vector<Point>& unreachable, Point& post) {
    const uint16_t team = unit.team;

    if (!AiRescout_IsWatching(team)) {
        return false;
    }

    const int32_t scan = unit.GetBaseValues()->GetAttribute(ATTRIB_SCAN);
    const int32_t scan_squared = scan * scan;
    int16_t** const damage_map = AiPlayer_Teams[team].GetDamagePotentialMap(&unit, CAUTION_LEVEL_AVOID_ALL_DAMAGE);
    const int32_t width = ResourceManager_MapSize.x;
    const int32_t height = ResourceManager_MapSize.y;
    const Point position(unit.grid_x, unit.grid_y);
    bool found = false;
    int32_t best_score = 0;
    int32_t uncovered_bases = 0;
    int32_t rejected_unsafe = 0;
    int32_t rejected_unreachable = 0;

    auto is_safe = [&](int32_t x, int32_t y) {
        if (!damage_map) {
            return true;
        }

        for (int32_t dx = -1; dx <= 1; ++dx) {
            for (int32_t dy = -1; dy <= 1; ++dy) {
                const int32_t nx = x + dx;
                const int32_t ny = y + dy;

                if (nx >= 0 && ny >= 0 && nx < width && ny < height && damage_map[nx][ny] > 0) {
                    return false;
                }
            }
        }

        return true;
    };

    const auto bases = AiRescout_FindBases(team);
    const AiRescoutWatchConfig& config = AiRescout_Teams[team].watch;

    AiRescout_Teams[team].bases = static_cast<int32_t>(bases.size());

    for (const auto& base : bases) {
        /* the watchers of the base: the other watchers that see one of its buildings */
        std::vector<const AiRescoutWatcher*> base_watchers;

        for (const auto& watcher : watchers) {
            if (std::any_of(base.begin(), base.end(), [&](const Point& building) {
                    return Access_GetSquaredDistance(watcher.post, building) <= watcher.scan * watcher.scan;
                })) {
                base_watchers.push_back(&watcher);
            }
        }

        if (static_cast<int32_t>(base_watchers.size()) >= config.per_base) {
            continue;
        }

        /* the buildings no watcher of the base sees yet */
        std::vector<bool> is_seen(base.size(), false);

        for (size_t i = 0; i < base.size(); ++i) {
            for (const auto* watcher : base_watchers) {
                if (Access_GetSquaredDistance(watcher->post, base[i]) <= watcher->scan * watcher->scan) {
                    is_seen[i] = true;
                    break;
                }
            }
        }

        ++uncovered_bases;

        int32_t min_x = width;
        int32_t min_y = height;
        int32_t max_x = 0;
        int32_t max_y = 0;

        for (const Point& building : base) {
            min_x = std::min(min_x, static_cast<int32_t>(building.x));
            min_y = std::min(min_y, static_cast<int32_t>(building.y));
            max_x = std::max(max_x, static_cast<int32_t>(building.x));
            max_y = std::max(max_y, static_cast<int32_t>(building.y));
        }

        min_x = std::max(0, min_x - scan);
        min_y = std::max(0, min_y - scan);
        max_x = std::min(width - 1, max_x + scan);
        max_y = std::min(height - 1, max_y + scan);

        for (int32_t x = min_x; x <= max_x; ++x) {
            for (int32_t y = min_y; y <= max_y; ++y) {
                const Point site(x, y);
                int32_t covered = 0;
                int32_t newly_covered = 0;

                for (size_t i = 0; i < base.size(); ++i) {
                    if (Access_GetSquaredDistance(site, base[i]) <= scan_squared) {
                        ++covered;

                        if (!is_seen[i]) {
                            ++newly_covered;
                        }
                    }
                }

                if (covered == 0) {
                    continue;
                }

                /* the base's other watchers keep their distance */
                if (config.spacing > 0 && std::any_of(base_watchers.begin(), base_watchers.end(), [&](const auto* w) {
                        return std::max(std::abs(x - w->post.x), std::abs(y - w->post.y)) < config.spacing;
                    })) {
                    continue;
                }

                /* buildings the base's watchers do not see yet count twice, then more buildings in sight, then the
                 * nearer post (with no other watcher of the base: the buildings in sight, then the nearer post)
                 */
                const int32_t distance = std::max(std::abs(x - position.x), std::abs(y - position.y));
                const int32_t score = (covered + newly_covered) * 4 - distance;

                if (found && score <= best_score) {
                    continue;
                }

                if (!is_safe(x, y)) {
                    ++rejected_unsafe;
                    continue;
                }

                if (std::any_of(unreachable.begin(), unreachable.end(), [&](const Point& blocked) {
                        return std::max(std::abs(x - blocked.x), std::abs(y - blocked.y)) <= AIRESCOUT_UNREACHABLE_RADIUS;
                    })) {
                    ++rejected_unreachable;
                    continue;
                }

                if ((x != position.x || y != position.y) &&
                    !Access_IsAccessible(unit.GetUnitType(), team, x, y, AccessModifier_EnemySameClassBlocks)) {
                    continue;
                }

                found = true;
                best_score = score;
                post = site;
            }
        }
    }

    AiRescout_Count(team, AIRESCOUT_WATCH_SEARCHES);

    if (rejected_unreachable > 0) {
        AiRescout_Count(team, AIRESCOUT_WATCH_SKIPPED_UNREACHABLE);
    }

    if (found) {
        AiRescout_Count(team, AIRESCOUT_WATCH_FOUND);

    } else if (bases.empty()) {
        AiRescout_Count(team, AIRESCOUT_WATCH_NO_BASE);

    } else if (uncovered_bases == 0) {
        AiRescout_Count(team, AIRESCOUT_WATCH_ALL_COVERED);

    } else if (rejected_unsafe > 0) {
        AiRescout_Count(team, AIRESCOUT_WATCH_NO_POST_UNSAFE);

    } else {
        AiRescout_Count(team, AIRESCOUT_WATCH_NO_POST_ACCESS);
    }

    return found;
}
