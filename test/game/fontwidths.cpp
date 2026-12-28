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

#include "fontwidths.hpp"

#include <gtest/gtest.h>

#include <SDL3/SDL.h>

#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>

static std::map<uint32_t, int32_t> FontWidths_Glyphs;

void FontWidths_Load(const char* font, int32_t pixels) {
    /* the ascent and the descent of the fonts together */
    constexpr double units{4096.0};
    std::ifstream file(std::filesystem::path(MAX_TESTS_SOURCE_DIR) / "src/assets/fonts" / font);
    std::string line;
    int32_t glyph{-1};

    FontWidths_Glyphs.clear();

    while (std::getline(file, line)) {
        if (line.starts_with("Encoding: ") && std::isdigit(static_cast<unsigned char>(line[10]))) {
            glyph = std::stoi(line.substr(line.find(' ', 10)));

        } else if (line.starts_with("Width: ") && glyph >= 0) {
            FontWidths_Glyphs[glyph] = static_cast<int32_t>(std::lround(std::stoi(line.substr(7)) * pixels / units));
        }
    }

    ASSERT_GT(FontWidths_Glyphs.size(), 200u) << font;
}

int32_t FontWidths_GetGlyphWidth(uint32_t glyph) {
    const auto it = FontWidths_Glyphs.find(glyph);

    return it != FontWidths_Glyphs.end() ? it->second : FontWidths_Glyphs['?'];
}

int32_t FontWidths_GetWidth(const char* str) {
    int32_t result{0};

    while (const uint32_t glyph = SDL_StepUTF8(&str, nullptr)) {
        result += FontWidths_GetGlyphWidth(glyph);
    }

    return result;
}
