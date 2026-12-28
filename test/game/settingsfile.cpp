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


#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <string>

#include "gametest.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"

namespace {

class SettingsFileTest : public GameTest {
protected:
    void Write(const std::string& text) const {
        std::ofstream file(folder / "settings.json", std::ios::binary);

        file << text;
    }
};

/* The schema of the settings file has the settings of the original port: each of them is known and its default value
 * is allowed. A default outside of it would make the game refuse its own settings file.
 */
TEST_F(SettingsFileTest, DefaultsFitTheSchema) {
    std::ifstream file(std::filesystem::path(MAX_TESTS_SOURCE_DIR) / "src/assets/scripts/schemas/settings.schema.json");
    const auto schema = nlohmann::json::parse(file);
    const auto settings = ResourceManager_GetSettings();
    size_t count = 0;

    for (const auto& [section, content] : schema["properties"]["settings"]["properties"].items()) {
        for (const auto& [key, rule] : content["properties"].items()) {
            if (rule.value("type", "") != "integer") {
                continue;
            }

            constexpr int32_t unknown = -987654;
            const int32_t value = settings->GetNumericValue(key, unknown);

            ++count;
            EXPECT_NE(value, unknown) << key << " is in the schema but not in the game";
            EXPECT_GE(value, rule.value("minimum", INT64_MIN)) << key;
            EXPECT_LE(value, rule.value("maximum", INT64_MAX)) << key;
        }
    }

    EXPECT_GT(count, 100u);
}

/* Upgradable buildings and units had one color: the units start with the one the player chose. */
TEST_F(SettingsFileTest, UpgradableUnitsTakeTheSharedColor) {
    LoadGameData();

    /* one object like in the game, a second one at the same address would get the remembered values of the first */
    Settings settings;

    const auto load = [this, &settings](const std::string& colors) {
        Write(R"({"$schema": "http://json-schema.org/draft-07/schema#", "author": "a", "copyright": "c", "license": "l",
                  "settings": {"PREFERENCES": {)" +
              colors + "}}}");
        EXPECT_TRUE(settings.Load());

        return settings.GetNumericValue("color_upgradable_units");
    };

    EXPECT_EQ(load(R"("color_upgradable": 45)"), 45);
    EXPECT_EQ(load(R"("color_upgradable": 45, "color_upgradable_units": 7)"), 7);
    EXPECT_EQ(load(R"("color_upgradable_units": 7, "color_upgradable": 45)"), 7);
}

TEST_F(SettingsFileTest, SettingsSurviveARestart) {
    LoadGameData();

    Settings settings;

    ASSERT_TRUE(settings.Load());
    settings.SetNumericValue("shift_waypoints", 0);
    settings.SetNumericValue("eliminate_units", 3);
    settings.SetStringValue("build_hotkeys", "[{\"key\": 90, \"unit\": \"RADAR\"}]");
    ASSERT_TRUE(settings.Save());

    Settings loaded;

    ASSERT_TRUE(loaded.Load());
    EXPECT_EQ(loaded.GetNumericValue("shift_waypoints", 5), 0);
    EXPECT_EQ(loaded.GetNumericValue("eliminate_units", 5), 3);
    EXPECT_EQ(loaded.GetStringValue("build_hotkeys"), "[{\"key\": 90, \"unit\": \"RADAR\"}]");
}

/* a file of another version of the game: what is not known does no harm */
TEST_F(SettingsFileTest, UnknownSettingsAreIgnored) {
    LoadGameData();
    Write(R"({"$schema": "http://json-schema.org/draft-07/schema#", "author": "a", "copyright": "c", "license": "l",
              "settings": {"OPTIONS": {"no_such_setting": 7, "eliminate_units": 4}}})");

    Settings settings;

    ASSERT_TRUE(settings.Load());
    EXPECT_EQ(settings.GetNumericValue("eliminate_units"), 4);
}

TEST_F(SettingsFileTest, ADamagedFileIsKeptAside) {
    LoadGameData();
    Write("{broken");

    Settings settings;

    EXPECT_FALSE(settings.Load());
    EXPECT_TRUE(std::filesystem::exists(folder / "settings.json.broken"));
}

}  // namespace
