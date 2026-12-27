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


#include "complex.hpp"
#include "gametest.hpp"
#include "maxmaterial.hpp"
#include "remote.hpp"

/* Keep Max Material of a complex without mines: whether the allocation is looked at. What it allocates is tested in
 * test/maxmaterial.cpp.
 */

namespace {

class MaxMaterialKeptTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        complex = new (std::nothrow) Complex(1);
    }

    SmartPointer<Complex> complex;
};

TEST_F(MaxMaterialKeptTest, OnlyAComplexThatKeepsItIsLookedAt) {
    EXPECT_FALSE(MaxMaterial_IsKept(complex.Get()));
    MaxMaterial_Maintain(complex.Get());
    EXPECT_EQ(complex->max_material_signature, -1);

    MaxMaterial_SetKept(complex.Get(), true);
    EXPECT_TRUE(MaxMaterial_IsKept(complex.Get()));
    MaxMaterial_Maintain(complex.Get());
    EXPECT_NE(complex->max_material_signature, -1);

    /* switched off it starts anew */
    MaxMaterial_SetKept(complex.Get(), false);
    EXPECT_FALSE(MaxMaterial_IsKept(complex.Get()));
    EXPECT_EQ(complex->max_material_signature, -1);
}

TEST_F(MaxMaterialKeptTest, NotInNetworkGames) {
    MaxMaterial_SetKept(complex.Get(), true);
    Remote_IsNetworkGame = true;
    MaxMaterial_Maintain(complex.Get());
    Remote_IsNetworkGame = false;
    EXPECT_EQ(complex->max_material_signature, -1);
}

TEST_F(MaxMaterialKeptTest, NoComplexDoesNoHarm) {
    MaxMaterial_SetKept(nullptr, true);
    MaxMaterial_Maintain(nullptr);
    EXPECT_FALSE(MaxMaterial_IsKept(nullptr));
}

}  // namespace
