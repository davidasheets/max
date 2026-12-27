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

#ifndef ECONOMYREPORT_HPP
#define ECONOMYREPORT_HPP

#include <array>
#include <cstdint>
#include <string>
#include <vector>

class Complex;

/* The numbers of the Economy tab of the Reports screen and their per-turn history. Nothing in here draws, the
 * functions can be called for any team at any time.
 *
 * "Now" values are what the buildings do at this moment (as the allocation and complex screens show it), "max" values
 * are what the buildings could do: every consumer on, every mine at its maximum, every generator and habitat on. The
 * three mined materials each have their own maximum, they do not add up to the limit of one mine.
 */

enum EconomyMetric : int32_t {
    ECONOMY_WORKERS_AVAILABLE,
    ECONOMY_WORKERS_USED,
    ECONOMY_WORKERS_MAX_AVAILABLE,
    ECONOMY_WORKERS_NEEDED,
    ECONOMY_RAW_MINED,
    ECONOMY_RAW_USED,
    ECONOMY_RAW_MAX_MINED,
    ECONOMY_RAW_MAX_USED,
    ECONOMY_FUEL_MINED,
    ECONOMY_FUEL_USED,
    ECONOMY_FUEL_MAX_MINED,
    ECONOMY_FUEL_MAX_USED,
    ECONOMY_GOLD_MINED,
    ECONOMY_GOLD_USED,
    ECONOMY_GOLD_MAX_MINED,
    ECONOMY_GOLD_MAX_USED,
    ECONOMY_POWER_GENERATED,
    ECONOMY_POWER_USED,
    ECONOMY_POWER_MAX_GENERATED,
    ECONOMY_POWER_MAX_USED,
    ECONOMY_TURRETS,
    ECONOMY_COMBAT_UNITS,
    ECONOMY_BUILDERS,
    ECONOMY_SUPPORT_UNITS,
    ECONOMY_AIR_UNITS,
    ECONOMY_SEA_UNITS,
    /* item 342: what the turn left unused, added last: the saved histories keep their meaning. They are part of the
     * history, EconomyReport_GetTeamStats leaves them 0
     */
    ECONOMY_IDLE_BUILDERS,
    ECONOMY_IDLE_FACTORIES,
    ECONOMY_RAW_LOST,
    ECONOMY_FUEL_LOST,
    ECONOMY_METRIC_COUNT
};

using EconomyStats = std::array<int32_t, ECONOMY_METRIC_COUNT>;

/* the turns kept in the history of a team, as many as the score graph */
constexpr int32_t ECONOMY_HISTORY_DEPTH = 50;

struct EconomyHistoryEntry {
    int32_t turn{0};
    EconomyStats stats{};
};

/* all complexes of the team and its unit counts */
[[nodiscard]] EconomyStats EconomyReport_GetTeamStats(uint16_t team);

/* what the mines of \p team produce compared to their mining values, in quarters: 4 (the same), 5 for a Master and 6
 * for a God computer player (the level of the team, see aidifficulty.hpp)
 */
[[nodiscard]] int32_t EconomyReport_GetDifficultyFactor(uint16_t team);

/* one complex of the team, the unit counts stay 0 */
[[nodiscard]] EconomyStats EconomyReport_GetComplexStats(uint16_t team, Complex* complex);

/* the complexes of the team, the one with the most buildings first */
[[nodiscard]] std::vector<Complex*> EconomyReport_GetComplexes(uint16_t team);

/* the finished buildings of a complex (connectors do not count) */
[[nodiscard]] int32_t EconomyReport_GetBuildingCount(uint16_t team, Complex* complex);

/* The numbers of the team as its history keeps them: the stats, the idle builders and factories of now, and the losses
 * of the last recorded turn.
 */
[[nodiscard]] EconomyStats EconomyReport_GetCurrentStats(uint16_t team);

/* The material and fuel of the turn \p turn that no store had room for. They are known once the production of the turn
 * is stored, which is after the turn was recorded; without a record of that turn they are dropped.
 */
void EconomyReport_SetLoss(uint16_t team, int32_t turn, int32_t raw, int32_t fuel);

/* Called once at the end of every game turn, stores the stats of every team in play. */
void EconomyReport_RecordTurn(int32_t turn);

/* The history is empty, new games start with this. */
void EconomyReport_ClearHistory();

/* the recorded turns of a team, oldest first, at most ECONOMY_HISTORY_DEPTH */
[[nodiscard]] const std::vector<EconomyHistoryEntry>& EconomyReport_GetHistory(uint16_t team);

/* The history as JSON text, to be saved with the game. Loading tolerates a different number of metrics and damaged
 * text (the history is empty then). */
[[nodiscard]] std::string EconomyReport_SaveState();
bool EconomyReport_LoadState(const std::string& text);

#endif /* ECONOMYREPORT_HPP */
