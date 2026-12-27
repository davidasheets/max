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

#include "aistores.hpp"

int32_t AiStores_GetOrders(int32_t stored, int32_t income, int32_t turns, int32_t room, int32_t limit,
                           int32_t store_size) {
    int32_t result = 0;

    if (income > 0 && store_size > 0) {
        while (result < AI_STORES_ORDERS && room < limit && stored + income * turns > room) {
            room += store_size;
            ++result;
        }
    }

    return result;
}

int32_t AiStores_GetSpendRate(int32_t stored, int32_t room, int32_t x2_percent, int32_t x4_percent) {
    if (room <= 0) {
        return 1;
    }

    if (stored * 100 > room * x4_percent) {
        return 4;
    }

    return stored * 100 > room * x2_percent ? 2 : 1;
}

bool AiStores_IsOverflowing(int32_t stored, int32_t income, int32_t room) { return stored + income > room; }
