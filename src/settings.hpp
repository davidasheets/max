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

#ifndef SETTINGS_HPP
#define SETTINGS_HPP

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

/// Transparent string hash, so a map keyed by std::string can be searched with a string_view or a literal without
/// building a temporary std::string.
struct SettingsStringHash {
    using is_transparent = void;

    [[nodiscard]] size_t operator()(std::string_view key) const noexcept { return std::hash<std::string_view>{}(key); }
};

class Settings {
public:
    using SettingValue = std::variant<int32_t, std::string>;
    using LoadedSettings = std::unordered_map<std::string, SettingValue, SettingsStringHash, std::equal_to<>>;

    struct SettingDefinition {
        SettingValue default_value;
        std::string section;
    };

    Settings();
    ~Settings();

    [[nodiscard]] bool Load();
    [[nodiscard]] bool Save();

    [[nodiscard]] int32_t GetNumericValue(const std::string& key, int32_t default_value = 0) const;
    // a lookup by string literal, kept per thread until the settings change
    [[nodiscard]] int32_t GetNumericValue(const char* key, int32_t default_value = 0) const;
    [[nodiscard]] std::string GetStringValue(const std::string& key, const std::string& default_value = "") const;

    void SetNumericValue(const std::string& key, int32_t value);
    void SetStringValue(const std::string& key, const std::string& value);

private:
    [[nodiscard]] std::string LoadSchema();
    [[nodiscard]] bool LoadScript(const std::string& script);
    void ValidateNames();

    std::filesystem::path m_filepath;
    std::unique_ptr<LoadedSettings> m_loaded_settings;
    std::unique_ptr<std::vector<std::pair<std::string, SettingDefinition>>> m_setting_definitions;
    // changes whenever a setting changes, so cached lookups know they are stale
    std::atomic<uint32_t> m_revision{0};
};

#endif /* SETTINGS_HPP */
