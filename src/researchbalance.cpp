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

#include "researchbalance.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>
#include <vector>

constexpr int32_t RESEARCH_BALANCE_TEAM_COUNT = 9;

struct ResearchBalanceTeam {
    int32_t default_topic{-1};
    ResearchBalanceMode mode{RESEARCH_BALANCE_OFF};
    std::set<uint16_t> new_centers;
};

static std::array<ResearchBalanceTeam, RESEARCH_BALANCE_TEAM_COUNT> ResearchBalance_Teams;

static bool ResearchBalance_IsTeam(int32_t team) { return team >= 0 && team < RESEARCH_BALANCE_TEAM_COUNT; }

int32_t ResearchBalance_GetTurns(int32_t turns_left, int32_t centers) {
    if (centers <= 0) {
        return 0;
    }

    /* the expression of the Research Topics screen */
    return (centers + turns_left - 1) / centers;
}

static std::vector<int32_t> ResearchBalance_GetTopics(const ResearchBalance_Allocation& current, int32_t& total) {
    std::vector<int32_t> topics;

    total = 0;

    for (int32_t topic = 0; topic < RESEARCH_BALANCE_TOPIC_COUNT; ++topic) {
        if (current[topic] > 0) {
            topics.push_back(topic);
            total += current[topic];
        }
    }

    return topics;
}

ResearchBalance_Allocation ResearchBalance_Points(const ResearchBalance_Allocation& current) {
    int32_t total;
    const auto topics = ResearchBalance_GetTopics(current, total);
    const int32_t count = static_cast<int32_t>(topics.size());

    if (count == 0 || total < count) {
        return current;
    }

    ResearchBalance_Allocation result{};

    for (int32_t i = 0; i < count; ++i) {
        result[topics[i]] = total / count + (i < total % count ? 1 : 0);
    }

    return result;
}

ResearchBalance_Allocation ResearchBalance_Turns(const ResearchBalance_Allocation& current,
                                                 const ResearchBalance_Allocation& turns_left) {
    int32_t total;
    const auto topics = ResearchBalance_GetTopics(current, total);
    const int32_t count = static_cast<int32_t>(topics.size());

    if (count == 0 || total < count) {
        return current;
    }

    /* a topic gets at least one center, so none gets more than this */
    const int32_t most = total - (count - 1);

    /* the turns of every topic with 1 to most centers; they do not rise with the centers */
    std::vector<std::vector<int32_t>> turns(count, std::vector<int32_t>(most + 1, 0));
    std::vector<int32_t> candidates;

    for (int32_t i = 0; i < count; ++i) {
        for (int32_t centers = 1; centers <= most; ++centers) {
            turns[i][centers] = ResearchBalance_GetTurns(turns_left[topics[i]], centers);
            candidates.push_back(turns[i][centers]);
        }
    }

    std::sort(candidates.begin(), candidates.end());
    candidates.erase(std::unique(candidates.begin(), candidates.end()), candidates.end());

    /* the fewest centers with which topic i is done within \p latest turns, 0 if it cannot be done in so few */
    const auto fewest = [&](int32_t i, int32_t latest) {
        for (int32_t centers = 1; centers <= most; ++centers) {
            if (turns[i][centers] <= latest) {
                return centers;
            }
        }

        return 0;
    };

    /* the most centers with which topic i still needs \p earliest turns, 0 if it is done sooner even with one */
    const auto most_centers = [&](int32_t i, int32_t earliest) {
        int32_t result = 0;

        for (int32_t centers = 1; centers <= most && turns[i][centers] >= earliest; ++centers) {
            result = centers;
        }

        return result;
    };

    ResearchBalance_Allocation best = current;
    int32_t best_spread = -1;
    int32_t best_latest = 0;

    /* The topics finish between the turns \p first and \p last: every topic has a range of centers that does it, the
     * centers must be enough for the smallest numbers and not more than the largest allow.
     */
    for (const int32_t first : candidates) {
        for (const int32_t last : candidates) {
            if (last < first) {
                continue;
            }

            if (best_spread >= 0 && last - first > best_spread) {
                break;
            }

            std::vector<int32_t> low(count);
            std::vector<int32_t> high(count);
            int32_t low_sum = 0;
            int32_t high_sum = 0;
            bool possible = true;

            for (int32_t i = 0; i < count && possible; ++i) {
                low[i] = fewest(i, last);
                high[i] = most_centers(i, first);
                possible = low[i] > 0 && low[i] <= high[i];
                low_sum += low[i];
                high_sum += high[i];
            }

            if (!possible || low_sum > total || high_sum < total) {
                continue;
            }

            /* the centers that are left go to the topic that finishes last, as long as it gains from them */
            std::vector<int32_t> centers = low;

            for (int32_t left = total - low_sum; left > 0; --left) {
                int32_t pick = -1;

                for (int32_t i = 0; i < count; ++i) {
                    if (centers[i] < high[i] && (pick < 0 || turns[i][centers[i]] > turns[pick][centers[pick]])) {
                        pick = i;
                    }
                }

                ++centers[pick];
            }

            int32_t earliest = INT32_MAX;
            int32_t latest = 0;

            for (int32_t i = 0; i < count; ++i) {
                earliest = std::min(earliest, turns[i][centers[i]]);
                latest = std::max(latest, turns[i][centers[i]]);
            }

            if (best_spread < 0 || latest - earliest < best_spread ||
                (latest - earliest == best_spread && latest < best_latest)) {
                best_spread = latest - earliest;
                best_latest = latest;
                best = {};

                for (int32_t i = 0; i < count; ++i) {
                    best[topics[i]] = centers[i];
                }
            }
        }
    }

    return best;
}

void ResearchBalance_Clear() {
    for (auto& team : ResearchBalance_Teams) {
        team = ResearchBalanceTeam{};
    }
}

int32_t ResearchBalance_GetDefaultTopic(int32_t team) {
    return ResearchBalance_IsTeam(team) ? ResearchBalance_Teams[team].default_topic : -1;
}

void ResearchBalance_SetDefaultTopic(int32_t team, int32_t topic) {
    if (ResearchBalance_IsTeam(team)) {
        ResearchBalance_Teams[team].default_topic = (topic >= 0 && topic < RESEARCH_BALANCE_TOPIC_COUNT) ? topic : -1;
    }
}

ResearchBalanceMode ResearchBalance_GetMode(int32_t team) {
    return ResearchBalance_IsTeam(team) ? ResearchBalance_Teams[team].mode : RESEARCH_BALANCE_OFF;
}

void ResearchBalance_SetMode(int32_t team, ResearchBalanceMode mode) {
    if (ResearchBalance_IsTeam(team)) {
        ResearchBalance_Teams[team].mode =
            (mode == RESEARCH_BALANCE_POINTS || mode == RESEARCH_BALANCE_TURNS) ? mode : RESEARCH_BALANCE_OFF;
    }
}

void ResearchBalance_MarkNew(int32_t team, uint16_t unit_id) {
    if (ResearchBalance_IsTeam(team)) {
        ResearchBalance_Teams[team].new_centers.insert(unit_id);
    }
}

bool ResearchBalance_IsNew(int32_t team, uint16_t unit_id) {
    return ResearchBalance_IsTeam(team) && ResearchBalance_Teams[team].new_centers.count(unit_id) > 0;
}

void ResearchBalance_ForgetNew(int32_t team, uint16_t unit_id) {
    if (ResearchBalance_IsTeam(team)) {
        ResearchBalance_Teams[team].new_centers.erase(unit_id);
    }
}

std::string ResearchBalance_SaveState() {
    nlohmann::json state = nlohmann::json::array();

    for (int32_t team = 0; team < RESEARCH_BALANCE_TEAM_COUNT; ++team) {
        const auto& info = ResearchBalance_Teams[team];

        if (info.default_topic >= 0 || info.mode != RESEARCH_BALANCE_OFF || !info.new_centers.empty()) {
            state.push_back({{"team", team},
                             {"default_topic", info.default_topic},
                             {"mode", static_cast<int32_t>(info.mode)},
                             {"new_centers", info.new_centers}});
        }
    }

    return state.dump();
}

void ResearchBalance_LoadState(const std::string& text) {
    ResearchBalance_Clear();

    try {
        const auto json = nlohmann::json::parse(text);

        for (const auto& entry : json) {
            const int32_t team = entry.at("team").get<int32_t>();

            if (!ResearchBalance_IsTeam(team)) {
                continue;
            }

            ResearchBalance_SetDefaultTopic(team, entry.at("default_topic").get<int32_t>());
            ResearchBalance_SetMode(team, static_cast<ResearchBalanceMode>(entry.at("mode").get<int32_t>()));

            for (const auto& unit_id : entry.at("new_centers")) {
                ResearchBalance_MarkNew(team, unit_id.get<uint16_t>());
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("Research balance: the choices in the save file are damaged (%s).", e.what());

        ResearchBalance_Clear();
    }
}
