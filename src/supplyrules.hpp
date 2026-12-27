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

#ifndef SUPPLYRULES_HPP
#define SUPPLYRULES_HPP

#include <cstdint>

/* The rules by which a computer player supplies its builders while they work (item 366), without the game so that they
 * can be tested alone; the task that uses them is tasksupplybuilders.hpp.
 */

/* a builder at work, as the rules see it */
struct SupplyBuilder {
    /* what it holds and what of that the item it builds still takes */
    int32_t storage;
    int32_t reserve;
    int32_t capacity;
    /* the turns until the item is ready */
    int32_t turns_left;
};

/* What a store next to the builder gives it now, 0 for nothing: in the last turns of the item, what a builder that
 * comes to a store between two items takes as well (up to half of the \p stock, a full store fills it up).
 */
[[nodiscard]] int32_t SupplyRules_GetFillAmount(const SupplyBuilder& builder, int32_t stock, bool is_store_full);

/* The builder would go for material after its item, and a truck that takes \p truck_turns still finds it at work. */
[[nodiscard]] bool SupplyRules_NeedsTruck(const SupplyBuilder& builder, int32_t truck_turns);

/* the supply trucks a team wants for this many builders */
[[nodiscard]] int32_t SupplyRules_GetWantedTrucks(int32_t builders);

#endif /* SUPPLYRULES_HPP */
