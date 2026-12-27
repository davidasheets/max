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

#ifndef AISTORES_HPP
#define AISTORES_HPP

#include <cstdint>

/* Item 372: computer players lost about a tenth of the material and half of the gold they mined because no store had
 * room for it. A store was ordered one at a time, when the others were three quarters full, never beyond 500 units of
 * room, and no gold store at all while a gold refinery was on order. These rules spend the material before the stores
 * are full and order stores in time. This file knows nothing of the game state.
 */

/* The rules, added up. Every computer player plays by all of them (test plan 45); the test switch full_stores goes over
 * it.
 */
enum AiStoresRule : int32_t {
    /* everything is built at x2 while the stores for material are more than half full, at x4 above three quarters */
    AI_STORES_SPEND = 0x01,
    /* stores for the material of the next turns, first in line and at full speed when the next turn has no room */
    AI_STORES_MATERIAL = 0x02,
    /* stores for the gold of the next turns, also while a refinery is on order, and gold refineries at x2 */
    AI_STORES_GOLD = 0x04,

    /* the rules before AI version 66 */
    AI_STORES_NONE = 0x00,
    AI_STORES_ALL = 0x07,
};

/* the stores have room for what the mines bring in so many turns */
constexpr int32_t AI_STORES_MATERIAL_TURNS{3};
constexpr int32_t AI_STORES_GOLD_TURNS{6};

/* AI_STORES_SPEND: how full (percent) the stores for material must be for x2 and for x4; the test switches spend_x2 and
 * spend_x4 go over them
 */
constexpr int32_t AI_STORES_SPEND_X2{50};
constexpr int32_t AI_STORES_SPEND_X4{75};

/* the most stores of a kind ordered in one turn */
constexpr int32_t AI_STORES_ORDERS{2};

/* The stores to order now, each with room for \p store_size: until \p room, which counts those on order, takes what is
 * \p stored and \p income a turn for \p turns turns. None from \p limit on.
 */
[[nodiscard]] int32_t AiStores_GetOrders(int32_t stored, int32_t income, int32_t turns, int32_t room, int32_t limit,
                                         int32_t store_size);

/* The speed the stores ask for: 4 when more than \p x4_percent of \p room is filled, 2 above \p x2_percent, else 1. */
[[nodiscard]] int32_t AiStores_GetSpendRate(int32_t stored, int32_t room, int32_t x2_percent, int32_t x4_percent);

/* some of the income of the next turn finds no room in the stores that stand */
[[nodiscard]] bool AiStores_IsOverflowing(int32_t stored, int32_t income, int32_t room);

#endif /* AISTORES_HPP */
