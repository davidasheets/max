/* Copyright (c) 2025 M.A.X. Port Team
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

#include "randommap.hpp"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace RandomMap;

namespace {

/* the folder with the original maps SNOW_1.WRL ... DESERT_6.WRL: MAX_DATA or test/original-maps, empty when none */
std::string GetOriginalMapFolder() {
    if (const char* folder = std::getenv("MAX_DATA")) {
        return folder;
    }

    return std::filesystem::exists(MAX_TESTS_ORIGINAL_MAPS "/SNOW_1.WRL") ? MAX_TESTS_ORIGINAL_MAPS : "";
}

}  // namespace

TEST(RandomMapTest, RngIsDeterministicAndInRange) {
    Rng a(12345);
    Rng b(12345);

    for (int32_t i = 0; i < 1000; ++i) {
        const int32_t value = a.Range(7);

        EXPECT_EQ(value, b.Range(7));
        EXPECT_GE(value, 0);
        EXPECT_LT(value, 7);

        const double r = a.Random();

        EXPECT_EQ(r, b.Random());
        EXPECT_GE(r, 0.0);
        EXPECT_LT(r, 1.0);
    }

    Rng c(1);

    EXPECT_EQ(c.Choose({0.0, 0.0}), -1);
    EXPECT_EQ(c.Choose({0.0, 2.0, 0.0}), 1);
}

TEST(RandomMapTest, FileStem) {
    EXPECT_EQ(FileStem("Random Green 4821"), "RANDOM_GREEN_4821");
    EXPECT_EQ(FileStem("  twin -- isles!  "), "TWIN_ISLES");
    EXPECT_EQ(FileStem("\xC3\xA9\xC3\xA9"), "CUSTOM_MAP");
    EXPECT_EQ(FileStem(std::string(60, 'a')).size(), 40u);
}

static Wrl RandomMapTest_MakeWrl() {
    Wrl wrl;

    wrl.width = 3;
    wrl.height = 2;
    wrl.minimap = {1, 2, 3, 4, 5, 6};
    wrl.tile_map = {0, 1, 1, 0, 1, 0};
    wrl.tiles.assign(2 * TileBytes, 0);
    wrl.tiles[TileBytes] = 100;
    wrl.palette.assign(PaletteBytes, 7);
    wrl.pass_table = {PASS_LAND, PASS_WATER};

    return wrl;
}

TEST(RandomMapTest, WrlRoundTrip) {
    const Wrl wrl = RandomMapTest_MakeWrl();
    const auto data = wrl.Serialize();
    Wrl parsed;

    ASSERT_TRUE(parsed.Parse(data));
    EXPECT_EQ(parsed.width, 3);
    EXPECT_EQ(parsed.height, 2);
    EXPECT_EQ(parsed.minimap, wrl.minimap);
    EXPECT_EQ(parsed.tile_map, wrl.tile_map);
    EXPECT_EQ(parsed.tiles, wrl.tiles);
    EXPECT_EQ(parsed.pass_table, wrl.pass_table);
    EXPECT_EQ(parsed.Serialize(), data);

    auto truncated = data;

    truncated.pop_back();
    EXPECT_FALSE(parsed.Parse(truncated));
}

/* Needs the original maps. */
TEST(RandomMapTest, GeneratesFromOriginalMaps) {
    const std::string folder = GetOriginalMapFolder();

    if (folder.empty()) {
        GTEST_SKIP() << "no original maps in MAX_DATA or test/original-maps";
    }

    Library library;
    const char* names[] = {"SNOW", "CRATER", "GREEN", "DESERT"};

    for (int32_t i = 0; i < 24; ++i) {
        const std::string label = std::string(names[i / 6]) + "_" + std::to_string(i % 6 + 1) + ".WRL";
        std::ifstream file(folder + "/" + label, std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

        ASSERT_TRUE(library.AddMap(data, label)) << label;
    }

    library.Finish();
    ASSERT_EQ(library.GetCount(), 6u);

    /* same groups as the map editor finds (stamps.py) */
    const size_t stamps[] = {17, 22, 118, 130, 25, 35};

    for (size_t i = 0; i < library.GetCount(); ++i) {
        EXPECT_EQ(library.Get(i)->GetStampCount(), stamps[i]) << i;
    }

    Settings settings;

    settings.symmetry = SYMMETRY_LEFT_RIGHT;
    settings.seed = 42;

    for (size_t i = 0; i < library.GetCount(); ++i) {
        Wrl first;
        Wrl second;
        Report report;

        ASSERT_TRUE(Generate(*library.Get(i), settings, first, report));
        ASSERT_TRUE(Generate(*library.Get(i), settings, second, report));
        EXPECT_EQ(first.Serialize(), second.Serialize());

        Wrl parsed;

        ASSERT_TRUE(parsed.Parse(first.Serialize()));
        EXPECT_EQ(parsed.width, 112);
        EXPECT_NEAR(report.land_percent, 40.0, 6.0);
        EXPECT_EQ(report.mirror_difference, 0.0);
        EXPECT_GT(report.groups_placed, 0);
    }

    settings.land_percent = 0;

    Wrl water;
    Report report;

    ASSERT_TRUE(Generate(*library.Get(3), settings, water, report));
    EXPECT_EQ(report.land_percent, 0.0);
    EXPECT_EQ(report.groups_placed, 0);
}

/* Needs the original maps: painting, coastline, stamps and undo of the map editor. */
TEST(RandomMapTest, EditorStrokesCoastAndUndo) {
    const std::string folder = GetOriginalMapFolder();

    if (folder.empty()) {
        GTEST_SKIP() << "no original maps in MAX_DATA or test/original-maps";
    }

    const auto read = [&folder](const std::string& name) {
        std::ifstream file(folder + "/" + name, std::ios::binary);

        return std::vector<uint8_t>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    };

    Library library;
    const char* names[] = {"SNOW", "CRATER", "GREEN", "DESERT"};

    for (int32_t i = 0; i < 24; ++i) {
        const std::string label = std::string(names[i / 6]) + "_" + std::to_string(i % 6 + 1) + ".WRL";

        ASSERT_TRUE(library.AddMap(read(label), label));
    }

    library.Finish();

    Wrl map;

    ASSERT_TRUE(map.Parse(read("GREEN_2.WRL")));

    const int32_t set = library.FindByPalette(map.palette);

    ASSERT_GE(set, 0);

    Editor editor(*library.Get(set), map, 7);
    const auto is_water = [&](int32_t x, int32_t y) { return editor.TilePass(editor.TileAt(x, y)) == PASS_WATER; };

    /* a 12 x 12 block of open water */
    int32_t bx = -1;
    int32_t by = -1;

    for (int32_t y = 2; y < editor.Height() - 14 && bx < 0; ++y) {
        for (int32_t x = 2; x < editor.Width() - 14 && bx < 0; ++x) {
            bool water = true;

            for (int32_t dy = 0; dy < 12 && water; ++dy) {
                for (int32_t dx = 0; dx < 12 && water; ++dx) {
                    water = is_water(x + dx, y + dy);
                }
            }

            if (water) {
                bx = x;
                by = y;
            }
        }
    }

    ASSERT_GE(bx, 0);

    const auto before = editor.Build().Serialize();

    editor.BeginStroke();
    editor.PaintBox(bx + 3, by + 3, bx + 8, by + 8, true);

    int32_t painted = 0;
    const int32_t coast = editor.EndStroke(true, &painted);

    EXPECT_EQ(painted, 36);
    EXPECT_GT(coast, 0);
    EXPECT_TRUE(editor.IsChanged());

    int32_t x0, y0, x1, y1;

    editor.GetChangedBounds(x0, y0, x1, y1);
    EXPECT_GE(x0, bx + 2);
    EXPECT_LE(x1, bx + 9);

    /* the new island: land inside, coast tiles (neither land nor water) around it */
    EXPECT_TRUE(editor.IsLand(bx + 5, by + 5));
    EXPECT_FALSE(editor.IsLand(bx + 2, by + 5));
    EXPECT_FALSE(is_water(bx + 2, by + 5));
    EXPECT_TRUE(is_water(bx, by));

    /* a rock group goes on land only */
    const auto& stamps = library.Get(set)->Stamps();

    EXPECT_FALSE(editor.CanPlaceStamp(stamps.front(), bx, by));

    const Stamp* small = nullptr;

    for (const auto& stamp : stamps) {
        if (stamp.width <= 2 && stamp.height <= 2) {
            small = &stamp;
            break;
        }
    }

    ASSERT_NE(small, nullptr);
    ASSERT_TRUE(editor.CanPlaceStamp(*small, bx + 5, by + 5));

    editor.BeginStroke();
    EXPECT_TRUE(editor.PlaceStamp(*small, bx + 5, by + 5));
    editor.EndStroke(false);

    for (const auto& cell : small->cells) {
        EXPECT_EQ(editor.TileAt(bx + 5 + cell.dx, by + 5 + cell.dy), library.Get(set)->MajorityIndex(cell.tile));
    }

    /* undo both strokes: the map is the original again; redo brings the island back */
    EXPECT_TRUE(editor.Undo());
    EXPECT_TRUE(editor.Undo());
    EXPECT_FALSE(editor.CanUndo());
    EXPECT_FALSE(editor.IsChanged());
    EXPECT_EQ(editor.Build().Serialize(), before);
    EXPECT_TRUE(editor.Redo());
    EXPECT_TRUE(editor.IsLand(bx + 5, by + 5));

    /* fill spreads over the whole connected sea */
    editor.BeginStroke();
    editor.PaintFill(bx, by, true);
    editor.EndStroke(true);
    EXPECT_TRUE(editor.IsLand(bx, by));
    EXPECT_FALSE(is_water(bx + 11, by + 11));

    Wrl saved;

    ASSERT_TRUE(saved.Parse(editor.Build().Serialize()));
    EXPECT_EQ(saved.width, map.width);
}
