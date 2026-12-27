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


#include <gtest/gtest.h>

#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

/* The texts of the game: src/assets/scripts/language.json and the ids that the sources use. */

namespace {

const std::filesystem::path Sources = std::filesystem::path(MAX_TESTS_SOURCE_DIR) / "src";

std::string ReadFile(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);

    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

const nlohmann::json& GetTexts() {
    static const nlohmann::json texts =
        nlohmann::json::parse(ReadFile(Sources / "assets/scripts/language.json"))["language"];

    return texts;
}

/* the conversions of a printf text in their order: "%s at %2i" has "si" */
std::string GetConversions(const std::string& text) {
    std::string result;

    for (size_t i = text.find('%'); i != std::string::npos && i + 1 < text.size(); i = text.find('%', i)) {
        ++i;

        while (i < text.size() && (std::isdigit(static_cast<unsigned char>(text[i])) || text[i] == '-' ||
                                   text[i] == '+' || text[i] == '.' || text[i] == '#' || text[i] == 'l')) {
            ++i;
        }

        if (i < text.size() && std::string("sdiucfxX%").find(text[i]) != std::string::npos) {
            result += text[i];
            ++i;
        }
    }

    return result;
}

TEST(TextsTest, EveryTextExistsInSixLanguages) {
    ASSERT_GT(GetTexts().size(), 1000u);

    for (const auto& [id, text] : GetTexts().items()) {
        for (const char* language : {"en-US", "fr-FR", "de-DE", "it-IT", "es-ES", "ru-RU"}) {
            ASSERT_TRUE(text.contains(language)) << id << " " << language;

            /* a text that is empty in English is empty on purpose */
            if (!text["en-US"].get<std::string>().empty()) {
                EXPECT_FALSE(text[language].get<std::string>().empty()) << id << " " << language;
            }
        }
    }
}

/* another order or kind of the values than in English prints nonsense or crashes the game */
TEST(TextsTest, TranslationsHaveTheValuesOfTheEnglishText) {
    /* texts of the original game that swap two parts or leave out the last values */
    const std::set<std::string> known{"8576 fr-FR", "b8d3 fr-FR", "d599 fr-FR", "b4dc fr-FR",
                                      "1b93 it-IT", "5a01 it-IT", "eb57 it-IT"};

    for (const auto& [id, text] : GetTexts().items()) {
        const std::string expected = GetConversions(text["en-US"].get<std::string>());

        for (const auto& [language, translation] : text.items()) {
            if (!known.contains(id + " " + language)) {
                EXPECT_EQ(GetConversions(translation.get<std::string>()), expected) << id << " " << language;
            }
        }
    }
}

/* a text that is missing shows as "<missing string 1184>" in the game */
TEST(TextsTest, EveryTextOfTheSourcesExists) {
    size_t count = 0;

    for (const auto& entry : std::filesystem::directory_iterator(Sources)) {
        const std::string extension = entry.path().extension().string();

        if (extension != ".cpp" && extension != ".hpp") {
            continue;
        }

        const std::string code = ReadFile(entry.path());

        for (size_t i = code.find("_("); i != std::string::npos; i = code.find("_(", i + 2)) {
            const bool is_name = i > 0 && (std::isalnum(static_cast<unsigned char>(code[i - 1])) || code[i - 1] == '_');

            if (is_name || i + 6 >= code.size() || code[i + 6] != ')') {
                continue;
            }

            const std::string id = code.substr(i + 2, 4);

            if (id.find_first_not_of("0123456789abcdef") == std::string::npos && id != "ffff") {
                ++count;
                EXPECT_TRUE(GetTexts().contains(id)) << id << " in " << entry.path().filename().string();
            }
        }
    }

    EXPECT_GT(count, 1000u);
}

}  // namespace
