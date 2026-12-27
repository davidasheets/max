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

#include "supplyrules.hpp"

#include <algorithm>

/* the store gives in the last turns only, before that the material is of more use to the others */
static constexpr int32_t SupplyRules_FillTurns{2};
/* smaller amounts are not worth an order */
static constexpr int32_t SupplyRules_FillAmountMin{5};
static constexpr int32_t SupplyRules_BuildersPerTruck{6};
static constexpr int32_t SupplyRules_TrucksMax{4};

int32_t SupplyRules_GetFillAmount(const SupplyBuilder& builder, int32_t stock, bool is_store_full) {
    if (builder.turns_left > SupplyRules_FillTurns) {
        return 0;
    }

    const int32_t room = builder.capacity - builder.storage;
    const int32_t amount = std::min(room, is_store_full ? stock : stock / 2);

    return amount >= SupplyRules_FillAmountMin ? amount : 0;
}

bool SupplyRules_NeedsTruck(const SupplyBuilder& builder, int32_t truck_turns) {
    /* half a load is enough for the usual next item */
    return builder.turns_left >= truck_turns && (builder.storage - builder.reserve) * 2 < builder.capacity;
}

int32_t SupplyRules_GetWantedTrucks(int32_t builders) {
    return std::min(builders / SupplyRules_BuildersPerTruck, SupplyRules_TrucksMax);
}
