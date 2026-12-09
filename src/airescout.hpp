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

#ifndef AIRESCOUT_HPP
#define AIRESCOUT_HPP

#include <cstdint>
#include <vector>

#include "point.hpp"

class UnitInfo;

/* Re-scouting of computer players (item 232). Since the klei1984/max merge computer players attack only what their
 * records hold, and records of units out of sight are forgotten; their exploring (TaskExplore) only visits squares
 * never explored, so once the map is explored their scouts stop and what they know of the enemy fades.
 *
 * With rescout turns N > 0 the explore task first explores as in the original game; when its search finds nothing
 * left to explore it keeps the unit and re-scouts: a square then counts as visited only if the team saw it (its heat
 * map, the squares in scan range) in the last N turns, so the task keeps sending its scouts to the nearest squares not
 * seen for N turns (TaskSearchDestination spirals out from the scout and keeps out of known enemy fire), and asks for
 * a scout again every turn it has none. N = 0 is the explore task of the original game.
 *
 * N is per team: the autoplay key "rescout" of an entry, otherwise the setting "ai_rescout_turns" (0). The last seen
 * turns are not saved; a loaded game counts the explored squares as not seen.
 */

void AiRescout_Init();

/* the turns autoplay set for a team (AiRescout_SetTurns) stay through AiRescout_Init until they are cleared here */
void AiRescout_ClearConfigured();
void AiRescout_SetTurns(uint16_t team, int32_t turns);
[[nodiscard]] int32_t AiRescout_GetTurns(uint16_t team);

/* marks the squares the team sees now as seen in this turn */
void AiRescout_Update(uint16_t team);

/* re-scouting is on for the team and the square was not seen in the last rescout turns */
[[nodiscard]] bool AiRescout_IsStale(uint16_t team, Point square);

/* Watching enemy bases (item 232, step 4). With watching on, the explore task parks its scouts and AWACs at watch
 * posts: squares out of reach of all known enemy fire (the damage potential map of the unit with the caution level
 * that avoids all damage, also on the squares next to the post) from which the unit's scan covers known enemy
 * buildings. The known enemy buildings (the team's records) are grouped into bases (buildings within
 * AIRESCOUT_BASE_GAP squares of each other), each base gets one watcher, the nearest free unit; a unit with no base
 * left to watch explores (and re-scouts) as before. A watcher that comes under threat retreats like any explorer and
 * looks for a post again on its next orders.
 *
 * On per team: the autoplay key "watch" of an entry, otherwise the setting "ai_watch_bases" (0 = off). Off is the
 * explore task of the original game.
 */

constexpr int32_t AIRESCOUT_BASE_GAP = 10;

struct AiRescoutWatcher {
    Point post;
    int32_t scan;
};

/* counters of the watching for the vision metrics ("watch_counts", in this order), from the start of the game */
enum AiRescoutWatchCount {
    /* post searches: none needed (no known base), every base covered, no post (squares rejected for enemy reach,
     * squares rejected only for access), a post found */
    AIRESCOUT_WATCH_SEARCHES,
    AIRESCOUT_WATCH_NO_BASE,
    AIRESCOUT_WATCH_ALL_COVERED,
    AIRESCOUT_WATCH_NO_POST_UNSAFE,
    AIRESCOUT_WATCH_NO_POST_ACCESS,
    AIRESCOUT_WATCH_FOUND,
    /* what the watchers did: moves to a post, moves blocked or cancelled, retreats from danger, orders at the post
     * (stayed), a watcher at its post sent to another post or back to exploring
     */
    AIRESCOUT_WATCH_MOVES,
    AIRESCOUT_WATCH_BLOCKED,
    AIRESCOUT_WATCH_RETREATS,
    AIRESCOUT_WATCH_STAYED,
    AIRESCOUT_WATCH_LEFT_POST,
    AIRESCOUT_WATCH_COUNT
};

void AiRescout_Count(uint16_t team, AiRescoutWatchCount counter);
[[nodiscard]] int32_t AiRescout_GetCount(uint16_t team, AiRescoutWatchCount counter);

void AiRescout_SetWatch(uint16_t team, bool watch);
[[nodiscard]] bool AiRescout_IsWatching(uint16_t team);

/* the best watch post for the unit at a base none of the other watchers covers, false for none */
[[nodiscard]] bool AiRescout_FindWatchPost(UnitInfo& unit, const std::vector<AiRescoutWatcher>& watchers, Point& post);

/* the watchers of the team at their posts this turn (for the vision metrics) */
void AiRescout_SetWatcherCount(uint16_t team, int32_t count);
[[nodiscard]] int32_t AiRescout_GetWatcherCount(uint16_t team);

#endif /* AIRESCOUT_HPP */
