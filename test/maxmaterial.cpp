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

#include "maxmaterial.hpp"

#include <gtest/gtest.h>

#include <random>

namespace {

MaxMaterialMine Mine(int32_t raw, int32_t fuel, int32_t gold) {
    MaxMaterialMine mine;

    mine.raw_max = raw;
    mine.fuel_max = fuel;
    mine.gold_max = gold;

    return mine;
}

struct Totals {
    int32_t raw{0};
    int32_t fuel{0};
    int32_t gold{0};
};

Totals Sum(const std::vector<MaxMaterialMine>& mines) {
    Totals totals;

    for (const auto& mine : mines) {
        EXPECT_LE(mine.raw, mine.raw_max);
        EXPECT_LE(mine.fuel, mine.fuel_max);
        EXPECT_LE(mine.gold, mine.gold_max);
        EXPECT_LE(mine.raw + mine.fuel + mine.gold, 16);
        EXPECT_GE(mine.raw, 0);
        EXPECT_GE(mine.fuel, 0);
        EXPECT_GE(mine.gold, 0);

        totals.raw += mine.raw;
        totals.fuel += mine.fuel;
        totals.gold += mine.gold;
    }

    return totals;
}

/* the best allocation by trying every split of two mines: the needed fuel first, then material, then gold, then
 * fuel beyond the need
 */
Totals BruteForce(const std::vector<MaxMaterialMine>& mines, int32_t fuel_needed) {
    Totals best{-1, -1, -1};
    int64_t best_key{-1};
    const auto& a = mines[0];
    const auto& b = mines[1];
    constexpr int64_t base = 64;

    for (int32_t af = 0; af <= a.fuel_max; ++af) {
        for (int32_t ar = 0; ar <= a.raw_max && af + ar <= 16; ++ar) {
            for (int32_t ag = 0; ag <= a.gold_max && af + ar + ag <= 16; ++ag) {
                for (int32_t bf = 0; bf <= b.fuel_max; ++bf) {
                    for (int32_t br = 0; br <= b.raw_max && bf + br <= 16; ++br) {
                        for (int32_t bg = 0; bg <= b.gold_max && bf + br + bg <= 16; ++bg) {
                            const Totals t{ar + br, af + bf, ag + bg};
                            const int64_t key =
                                ((std::min(t.fuel, fuel_needed) * base + t.raw) * base + t.gold) * base + t.fuel;

                            if (key > best_key) {
                                best_key = key;
                                best = t;
                            }
                        }
                    }
                }
            }
        }
    }

    return best;
}

}  // namespace

TEST(MaxMaterialTest, FuelExactlyThenMaterialThenGold) {
    std::vector<MaxMaterialMine> mines{Mine(10, 10, 10)};

    MaxMaterial_Solve(mines, 4);

    const Totals totals = Sum(mines);

    EXPECT_EQ(totals.fuel, 4);
    EXPECT_EQ(totals.raw, 10);
    EXPECT_EQ(totals.gold, 2);
}

TEST(MaxMaterialTest, FuelFromTheMineThatCostsNoMaterial) {
    /* the first mine has the material, the fuel must come from the second one */
    std::vector<MaxMaterialMine> mines{Mine(16, 6, 0), Mine(0, 6, 5)};

    MaxMaterial_Solve(mines, 6);

    const Totals totals = Sum(mines);

    EXPECT_EQ(totals.fuel, 6);
    EXPECT_EQ(totals.raw, 16);
    EXPECT_EQ(totals.gold, 5);
    EXPECT_EQ(mines[0].fuel, 0);
}

TEST(MaxMaterialTest, FreeCapacityGoesToFuelLast) {
    std::vector<MaxMaterialMine> mines{Mine(5, 10, 3)};

    MaxMaterial_Solve(mines, 2);

    const Totals totals = Sum(mines);

    EXPECT_EQ(totals.raw, 5);
    EXPECT_EQ(totals.gold, 3);
    EXPECT_EQ(totals.fuel, 8);
}

TEST(MaxMaterialTest, NotEnoughFuel) {
    std::vector<MaxMaterialMine> mines{Mine(8, 3, 2)};

    MaxMaterial_Solve(mines, 12);

    const Totals totals = Sum(mines);

    EXPECT_EQ(totals.fuel, 3);
    EXPECT_EQ(totals.raw, 8);
    EXPECT_EQ(totals.gold, 2);
}

TEST(MaxMaterialTest, NoFuelNeeded) {
    std::vector<MaxMaterialMine> mines{Mine(5, 9, 9)};

    MaxMaterial_Solve(mines, 0);

    const Totals totals = Sum(mines);

    /* the 2 left after material and gold go to fuel */
    EXPECT_EQ(totals.fuel, 2);
    EXPECT_EQ(totals.raw, 5);
    EXPECT_EQ(totals.gold, 9);
}

TEST(MaxMaterialTest, MatchesBruteForceOnTwoMines) {
    std::mt19937 random(1234);
    std::uniform_int_distribution<int32_t> amount(0, 9);
    std::uniform_int_distribution<int32_t> need(0, 16);

    for (int32_t round = 0; round < 200; ++round) {
        std::vector<MaxMaterialMine> mines{Mine(amount(random), amount(random), amount(random)),
                                           Mine(amount(random), amount(random), amount(random))};
        const int32_t fuel_needed = need(random);
        const Totals expected = BruteForce(mines, fuel_needed);

        MaxMaterial_Solve(mines, fuel_needed);

        const Totals totals = Sum(mines);

        ASSERT_EQ(totals.fuel, expected.fuel) << "round " << round;
        ASSERT_EQ(totals.raw, expected.raw) << "round " << round;
        ASSERT_EQ(totals.gold, expected.gold) << "round " << round;
    }
}
