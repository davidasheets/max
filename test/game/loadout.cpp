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

#include "loadout.hpp"

#include <fstream>

#include "gametest.hpp"
#include "unitvalues.hpp"

namespace {

class LoadoutTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        std::filesystem::create_directories(Loadout_GetFolder());
    }

    static std::string Read(const std::string& text) {
        const auto path = Loadout_GetFolder() / "test.json";
        Loadout loadout;
        std::string error;

        std::ofstream(path) << text;

        return Loadout_Load(path, loadout, error) ? std::string() : error;
    }
};

TEST_F(LoadoutTest, SaveAndLoad) {
    Loadout saved;
    Loadout loaded;
    std::string error;

    saved.name = "Tank rush!";
    saved.start_gold = 200;
    saved.cost = 196;
    saved.units = {{CONSTRCT, 40, true}, {TANK, 0, false}};
    saved.upgrades = {{TANK, ATTRIB_ATTACK, 22}};

    const auto path = Loadout_GetPath(saved.name);

    EXPECT_EQ(path.filename().string(), "Tank_rush.json");
    ASSERT_TRUE(Loadout_Save(path, saved, error)) << error;
    ASSERT_TRUE(Loadout_Load(path, loaded, error)) << error;

    EXPECT_EQ(loaded.name, saved.name);
    EXPECT_EQ(loaded.start_gold, 200);
    EXPECT_EQ(loaded.cost, 196);
    ASSERT_EQ(loaded.units.size(), 2u);
    EXPECT_EQ(loaded.units[0].type, CONSTRCT);
    EXPECT_EQ(loaded.units[0].cargo, 40);
    EXPECT_TRUE(loaded.units[0].free);
    EXPECT_FALSE(loaded.units[1].free);
    ASSERT_EQ(loaded.upgrades.size(), 1u);
    EXPECT_EQ(loaded.upgrades[0].attribute, ATTRIB_ATTACK);
    EXPECT_EQ(loaded.upgrades[0].value, 22);

    /* the same name in another case is the same file */
    EXPECT_EQ(Loadout_GetPath("TANK RUSH"), path);
    ASSERT_EQ(Loadout_List().size(), 1u);
    EXPECT_EQ(Loadout_List()[0].name, "Tank rush!");
}

TEST_F(LoadoutTest, FileNamesOfOddNames) {
    EXPECT_EQ(Loadout_GetPath("../../x").filename().string(), "x.json");
    EXPECT_EQ(Loadout_GetPath("???").filename().string(), "loadout.json");
    EXPECT_EQ(Loadout_GetPath("../../x").parent_path(), Loadout_GetFolder());
}

TEST_F(LoadoutTest, DamagedFilesAreRefused) {
    EXPECT_EQ(Read(R"({"version": 1})"), "");
    EXPECT_NE(Read("{broken"), "");
    EXPECT_NE(Read("[]"), "");
    EXPECT_NE(Read(R"({"version": 99})"), "");
    EXPECT_NE(Read(R"({"version": 1, "units": {}})"), "");
    EXPECT_NE(Read(R"({"version": 1, "units": [{"type": "NOSUCHUNIT"}]})"), "");
    EXPECT_NE(Read(R"({"version": 1, "upgrades": {"TANK": {"color": 3}}})"), "");
    EXPECT_NE(Read(R"({"version": 1, "upgrades": {"TANK": {"attack": "high"}}})"), "");
}

}  // namespace
