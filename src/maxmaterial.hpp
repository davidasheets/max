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

#ifndef MAXMATERIAL_HPP
#define MAXMATERIAL_HPP

#include <cstdint>
#include <string>
#include <vector>

class Complex;

/* Max Material: the mining allocation of a complex that
 * 1. mines exactly the fuel its buildings burn (all the fuel there is when that is less),
 * 2. then as much material as possible without less fuel,
 * 3. then as much gold as possible without less fuel or material,
 * 4. then more fuel with the capacity that is still free.
 * Each mine can mine 16 a turn in all and at most what lies under it of each kind. The allocation is the
 * lexicographic optimum over all mines, found as a min cost flow, so a mine with both fuel and material gives its fuel
 * only when no other mine can.
 */

/* What one mine can give and what it gets. */
struct MaxMaterialMine {
    int32_t raw_max{0};
    int32_t fuel_max{0};
    int32_t gold_max{0};
    int32_t raw{0};
    int32_t fuel{0};
    int32_t gold{0};
};

/* The allocation for \p mines (raw, fuel and gold are written) with \p fuel_needed fuel wanted. Pure, for tests. */
void MaxMaterial_Solve(std::vector<MaxMaterialMine>& mines, int32_t fuel_needed);

/* Applies the allocation to the working mines of \p complex. \return true if any mine changed. */
bool MaxMaterial_Allocate(Complex* complex);

/* "Keep Max Material" of a complex: the allocation is done again whenever the fuel the complex burns or its mines
 * change. Not in network games. */
[[nodiscard]] bool MaxMaterial_IsKept(const Complex* complex);
void MaxMaterial_SetKept(Complex* complex, bool kept);

/* Called when the buildings or the power of a complex changed: allocates again if the complex keeps Max Material and
 * its fuel need or its mines differ from the last allocation. */
void MaxMaterial_Maintain(Complex* complex);

/* the kept complexes of all teams, for the save file extensions */
[[nodiscard]] std::string MaxMaterial_SaveState();
void MaxMaterial_LoadState(const std::string& state);
void MaxMaterial_Clear();

#endif /* MAXMATERIAL_HPP */
