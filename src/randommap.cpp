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

#include "randommap.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <numbers>
#include <numeric>
#include <set>

namespace RandomMap {

/* ------------------------------------------------------------------------------------------------------------ WRL */

static uint16_t ReadU16(const std::vector<uint8_t>& data, size_t offset) {
    return static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
}

static void WriteU16(std::vector<uint8_t>& out, uint16_t value) {
    out.push_back(static_cast<uint8_t>(value & 0xFF));
    out.push_back(static_cast<uint8_t>(value >> 8));
}

bool Wrl::Parse(const std::vector<uint8_t>& data) {
    size_t offset = 3;

    if (data.size() < 5) {
        return false;
    }

    const int32_t layers = ReadU16(data, offset);
    offset += 2;

    if (layers < 1 || layers > 12 || data.size() < offset + 4 * layers) {
        return false;
    }

    width = static_cast<int16_t>(ReadU16(data, offset));
    height = static_cast<int16_t>(ReadU16(data, offset + 2));
    offset += 4 * layers;

    if (width <= 0 || height <= 0) {
        return false;
    }

    const size_t cells = static_cast<size_t>(width) * height;

    if (data.size() < offset + 3 * cells + 2) {
        return false;
    }

    minimap.assign(data.begin() + offset, data.begin() + offset + cells);
    offset += cells;
    tile_map.resize(cells);

    for (size_t i = 0; i < cells; ++i) {
        tile_map[i] = ReadU16(data, offset + 2 * i);
    }

    offset += 2 * cells;

    const size_t tile_count = ReadU16(data, offset);
    offset += 2;

    if (data.size() != offset + tile_count * TileBytes + PaletteBytes + tile_count) {
        return false;
    }

    tiles.assign(data.begin() + offset, data.begin() + offset + tile_count * TileBytes);
    offset += tile_count * TileBytes;
    palette.assign(data.begin() + offset, data.begin() + offset + PaletteBytes);
    offset += PaletteBytes;
    pass_table.assign(data.begin() + offset, data.begin() + offset + tile_count);

    for (const auto tile : tile_map) {
        if (tile >= tile_count) {
            return false;
        }
    }

    for (const auto pass : pass_table) {
        if (pass > PASS_BLOCKED) {
            return false;
        }
    }

    return true;
}

std::vector<uint8_t> Wrl::Serialize() const {
    std::vector<uint8_t> out;

    out.reserve(9 + minimap.size() + 2 * tile_map.size() + 2 + tiles.size() + palette.size() + pass_table.size());
    out.insert(out.end(), {'W', 'R', 'L'});
    WriteU16(out, 1);
    WriteU16(out, static_cast<uint16_t>(width));
    WriteU16(out, static_cast<uint16_t>(height));
    out.insert(out.end(), minimap.begin(), minimap.end());

    for (const auto tile : tile_map) {
        WriteU16(out, tile);
    }

    WriteU16(out, static_cast<uint16_t>(pass_table.size()));
    out.insert(out.end(), tiles.begin(), tiles.end());
    out.insert(out.end(), palette.begin(), palette.end());
    out.insert(out.end(), pass_table.begin(), pass_table.end());

    return out;
}

bool Wrl::Save(const std::filesystem::path& path) const {
    const auto data = Serialize();
    auto temporary = path;

    temporary += ".tmp";

    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);

        if (!file) {
            return false;
        }

        file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));

        if (!file) {
            return false;
        }
    }

    std::error_code ec;

    std::filesystem::rename(temporary, path, ec);

    if (ec) {
        std::filesystem::remove(temporary, ec);

        return false;
    }

    return true;
}

/* ------------------------------------------------------------------------------------------------------------ RNG */

static uint64_t SplitMix64(uint64_t& x) {
    uint64_t z = (x += 0x9E3779B97F4A7C15ull);

    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;

    return z ^ (z >> 31);
}

Rng::Rng(uint64_t seed) {
    for (auto& state : m_state) {
        state = SplitMix64(seed);
    }
}

uint64_t Rng::Next() {
    const auto rotl = [](uint64_t x, int k) { return (x << k) | (x >> (64 - k)); };
    const uint64_t result = rotl(m_state[1] * 5, 7) * 9;
    const uint64_t t = m_state[1] << 17;

    m_state[2] ^= m_state[0];
    m_state[3] ^= m_state[1];
    m_state[1] ^= m_state[2];
    m_state[0] ^= m_state[3];
    m_state[2] ^= t;
    m_state[3] = rotl(m_state[3], 45);

    return result;
}

double Rng::Random() { return static_cast<double>(Next() >> 11) * (1.0 / 9007199254740992.0); }

int32_t Rng::Range(int32_t n) {
    if (n <= 1) {
        return 0;
    }

    const uint64_t bound = static_cast<uint64_t>(n);
    const uint64_t limit = UINT64_MAX - UINT64_MAX % bound;
    uint64_t value;

    do {
        value = Next();
    } while (value >= limit);

    return static_cast<int32_t>(value % bound);
}

int32_t Rng::Int(int32_t low, int32_t high) { return low + Range(high - low + 1); }

double Rng::Uniform(double low, double high) { return low + (high - low) * Random(); }

int32_t Rng::Choose(const std::vector<double>& weights) {
    double total = 0.0;

    for (const auto weight : weights) {
        total += weight;
    }

    if (!(total > 0.0)) {
        return -1;
    }

    const double target = Random() * total;
    double sum = 0.0;

    for (size_t i = 0; i < weights.size(); ++i) {
        sum += weights[i];

        if (target < sum) {
            return static_cast<int32_t>(i);
        }
    }

    for (size_t i = weights.size(); i-- > 0;) {
        if (weights[i] > 0.0) {
            return static_cast<int32_t>(i);
        }
    }

    return -1;
}

/* ------------------------------------------------------------------------------------------------------ tile sets */

static constexpr uint8_t WaterFirst = 96;
static constexpr uint8_t WaterLast = 109;
static constexpr int32_t CornerSize = 4;

static bool IsWater(uint8_t color) { return color >= WaterFirst && color <= WaterLast; }

static TileShape MakeShape(const uint8_t* pixels) {
    TileShape shape;
    const int32_t n = TileSize;

    const auto corner_land = [&](int32_t x0, int32_t y0) {
        int32_t water = 0;

        for (int32_t y = y0; y < y0 + CornerSize; ++y) {
            for (int32_t x = x0; x < x0 + CornerSize; ++x) {
                water += IsWater(pixels[y * n + x]);
            }
        }

        return water * 2 < CornerSize * CornerSize;
    };

    shape.pattern =
        static_cast<uint8_t>(8 * corner_land(0, 0) | 4 * corner_land(n - CornerSize, 0) |
                             2 * corner_land(0, n - CornerSize) | 1 * corner_land(n - CornerSize, n - CornerSize));

    int32_t water = 0;

    for (int32_t i = 0; i < TileBytes; ++i) {
        water += IsWater(pixels[i]);
    }

    shape.water_fraction = static_cast<float>(water) / TileBytes;

    for (int32_t i = 0; i < n; ++i) {
        shape.top[i] = IsWater(pixels[i]) + IsWater(pixels[n + i]);
        shape.bottom[i] = IsWater(pixels[(n - 1) * n + i]) + IsWater(pixels[(n - 2) * n + i]);
        shape.left[i] = IsWater(pixels[i * n]) + IsWater(pixels[i * n + 1]);
        shape.right[i] = IsWater(pixels[i * n + n - 1]) + IsWater(pixels[i * n + n - 2]);
    }

    return shape;
}

int32_t TileSet::AddPicture(const uint8_t* pixels) {
    std::string key(reinterpret_cast<const char*>(pixels), TileBytes);
    const auto it = m_picture_index.find(key);

    if (it != m_picture_index.end()) {
        return it->second;
    }

    const int32_t index = static_cast<int32_t>(m_pass_cells.size());

    m_picture_index.emplace(std::move(key), index);
    m_picture_data.insert(m_picture_data.end(), pixels, pixels + TileBytes);
    m_pass_cells.push_back({0, 0, 0, 0});

    return index;
}

void TileSet::AddMap(const Wrl& wrl, const std::string& label) {
    m_maps.push_back(label);

    std::vector<int32_t> local_to_library(wrl.TileCount());

    for (int32_t i = 0; i < wrl.TileCount(); ++i) {
        const int32_t picture = AddPicture(wrl.Tile(i));
        const int32_t key = picture * 4 + wrl.pass_table[i];
        auto it = m_tile_index.find(key);

        if (it == m_tile_index.end()) {
            LibraryTile tile;

            tile.picture = picture;
            tile.pass_value = wrl.pass_table[i];

            it = m_tile_index.emplace(key, static_cast<int32_t>(m_tiles.size())).first;
            m_tiles.push_back(tile);
            m_right.emplace_back();
            m_below.emplace_back();
        }

        local_to_library[i] = it->second;
    }

    const int32_t w = wrl.width;
    const int32_t h = wrl.height;
    Grid grid{w, h, std::vector<int32_t>(static_cast<size_t>(w) * h)};

    for (int32_t cell = 0; cell < w * h; ++cell) {
        const int32_t local = wrl.tile_map[cell];
        const int32_t tile = local_to_library[local];
        auto& library_tile = m_tiles[tile];

        grid.cells[cell] = tile;
        ++m_pass_cells[library_tile.picture][wrl.pass_table[local]];
        ++library_tile.minimap_votes[wrl.minimap[cell]];
        ++library_tile.uses;
    }

    for (int32_t y = 0; y < h; ++y) {
        for (int32_t x = 0; x < w; ++x) {
            const int32_t a = grid.cells[y * w + x];

            if (x + 1 < w) {
                ++m_right[a][grid.cells[y * w + x + 1]];
            }

            if (y + 1 < h) {
                ++m_below[a][grid.cells[(y + 1) * w + x]];
            }
        }
    }

    m_grids.push_back(std::move(grid));
}

int32_t TileSet::RightCount(int32_t a, int32_t b) const {
    const auto it = m_right[a].find(b);

    return it == m_right[a].end() ? 0 : it->second;
}

int32_t TileSet::BelowCount(int32_t a, int32_t b) const {
    const auto it = m_below[a].find(b);

    return it == m_below[a].end() ? 0 : it->second;
}

void TileSet::Finish() {
    if (m_finished) {
        return;
    }

    m_finished = true;

    /* majority terrain value per picture, counted by map cells; a tie keeps the tile's own value or else the lowest */
    m_majority.resize(m_tiles.size());

    for (size_t i = 0; i < m_tiles.size(); ++i) {
        const auto& counts = m_pass_cells[m_tiles[i].picture];
        const int32_t top = *std::max_element(counts.begin(), counts.end());
        int32_t want = -1;

        if (top > 0) {
            if (counts[m_tiles[i].pass_value] == top) {
                want = m_tiles[i].pass_value;

            } else {
                for (int32_t v = 0; v < 4; ++v) {
                    if (counts[v] == top) {
                        want = v;
                        break;
                    }
                }
            }
        }

        m_majority[i] = static_cast<int32_t>(i);

        if (want >= 0) {
            const auto it = m_tile_index.find(m_tiles[i].picture * 4 + want);

            if (it != m_tile_index.end()) {
                m_majority[i] = it->second;
            }
        }
    }

    for (auto& tile : m_tiles) {
        int32_t best = 0;

        for (int32_t c = 0; c < 256; ++c) {
            if (tile.minimap_votes[c] > best) {
                best = tile.minimap_votes[c];
                tile.minimap_color = c;
            }
        }
    }

    m_shapes.reserve(m_tiles.size());

    for (size_t i = 0; i < m_tiles.size(); ++i) {
        m_shapes.push_back(MakeShape(Pixels(static_cast<int32_t>(i))));
    }

    FindStamps();
}

int32_t TileSet::GetWorldType() const {
    static const char* const names[] = {"SNOW", "CRATER", "GREEN", "DESERT"};

    if (!m_maps.empty()) {
        for (int32_t i = 0; i < 4; ++i) {
            if (m_maps.front().rfind(names[i], 0) == 0) {
                return i;
            }
        }
    }

    return 2;
}

std::string TileSet::GetLabel() const {
    std::vector<std::string> numbers;

    for (const auto& name : m_maps) {
        const auto underscore = name.find('_');
        const auto dot = name.find('.');

        if (underscore != std::string::npos) {
            numbers.push_back(
                name.substr(underscore + 1, dot == std::string::npos ? std::string::npos : dot - underscore - 1));
        }
    }

    std::sort(numbers.begin(), numbers.end());

    std::string label;

    for (const auto& number : numbers) {
        label += (label.empty() ? "" : ", ") + number;
    }

    return label;
}

/* ------------------------------------------------------------------------------------------------------- stamps */

static constexpr double HaloShare = 0.6;
static constexpr double GlueShare = 0.85;
static constexpr int32_t MaxCluster = 8;
static constexpr int32_t Neighbours8[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
static constexpr int32_t Directions4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

void TileSet::FindStamps() {
    const int32_t tile_count = static_cast<int32_t>(m_tiles.size());
    std::vector<Grid> grids = m_grids;

    /* work on the majority terrain value of every picture so mostly-open pictures never become invisible walls */
    for (auto& grid : grids) {
        for (auto& cell : grid.cells) {
            cell = m_majority[cell];
        }
    }

    std::vector<uint8_t> blocked(tile_count, 0);

    for (int32_t i = 0; i < tile_count; ++i) {
        blocked[i] = m_tiles[i].pass_value == PASS_BLOCKED;
    }

    /* 1. feature tiles: blocked tiles plus tiles that mostly sit next to blocked cells */
    std::vector<int32_t> near(tile_count, 0);
    std::vector<int32_t> seen_uses(tile_count, 0);

    for (const auto& grid : grids) {
        for (int32_t y = 0; y < grid.height; ++y) {
            for (int32_t x = 0; x < grid.width; ++x) {
                const int32_t t = grid.cells[y * grid.width + x];

                if (blocked[t]) {
                    continue;
                }

                ++seen_uses[t];

                for (const auto& d : Neighbours8) {
                    const int32_t nx = x + d[0];
                    const int32_t ny = y + d[1];

                    if (nx >= 0 && nx < grid.width && ny >= 0 && ny < grid.height &&
                        blocked[grid.cells[ny * grid.width + nx]]) {
                        ++near[t];
                        break;
                    }
                }
            }
        }
    }

    std::vector<uint8_t> feature(blocked);

    for (int32_t t = 0; t < tile_count; ++t) {
        if (near[t] > 0 && near[t] >= HaloShare * seen_uses[t]) {
            feature[t] = 1;
        }
    }

    /* 2. glue between feature tiles */
    std::vector<std::array<std::unordered_map<int32_t, int32_t>, 4>> neighbours(tile_count);
    std::vector<int32_t> occurrences(tile_count, 0);

    for (const auto& grid : grids) {
        for (int32_t y = 0; y < grid.height; ++y) {
            for (int32_t x = 0; x < grid.width; ++x) {
                const int32_t t = grid.cells[y * grid.width + x];

                if (!feature[t]) {
                    continue;
                }

                ++occurrences[t];

                for (int32_t d = 0; d < 4; ++d) {
                    const int32_t nx = x + Directions4[d][0];
                    const int32_t ny = y + Directions4[d][1];
                    const int32_t n = (nx >= 0 && nx < grid.width && ny >= 0 && ny < grid.height)
                                          ? grid.cells[ny * grid.width + nx]
                                          : -1;

                    ++neighbours[t][d][n];
                }
            }
        }
    }

    const auto count_of = [&](int32_t a, int32_t d, int32_t b) {
        const auto it = neighbours[a][d].find(b);

        return it == neighbours[a][d].end() ? 0 : it->second;
    };

    const auto glued = [&](int32_t a, int32_t b, int32_t d) {
        if (!feature[b]) {
            return false;
        }

        const int32_t opposite = d ^ 1;

        return count_of(a, d, b) >= GlueShare * occurrences[a] &&
               count_of(b, opposite, a) >= GlueShare * occurrences[b];
    };

    struct Found {
        Stamp stamp;
        int32_t kind;
    };

    std::vector<Found> found;
    std::map<std::pair<std::vector<Stamp::Cell>, int32_t>, size_t> found_index;

    const auto add = [&](std::vector<Stamp::Cell> cells, int32_t kind, const Grid& grid) {
        int32_t x0 = INT32_MAX;
        int32_t y0 = INT32_MAX;

        for (const auto& c : cells) {
            x0 = std::min(x0, c.dx);
            y0 = std::min(y0, c.dy);
        }

        std::set<std::pair<int32_t, int32_t>> inside;

        for (const auto& c : cells) {
            inside.insert({c.dx, c.dy});
        }

        bool standalone = true;

        for (const auto& c : cells) {
            for (const auto& d : Neighbours8) {
                const int32_t nx = c.dx + d[0];
                const int32_t ny = c.dy + d[1];

                if (!inside.contains({nx, ny}) && nx >= 0 && nx < grid.width && ny >= 0 && ny < grid.height &&
                    feature[grid.cells[ny * grid.width + nx]]) {
                    standalone = false;
                }
            }
        }

        for (auto& c : cells) {
            c.dx -= x0;
            c.dy -= y0;
        }

        std::sort(cells.begin(), cells.end());

        auto key = std::make_pair(cells, kind);
        auto it = found_index.find(key);

        if (it == found_index.end()) {
            Found entry{Stamp{}, kind};

            entry.stamp.cells = cells;

            for (const auto& c : cells) {
                entry.stamp.width = std::max(entry.stamp.width, c.dx + 1);
                entry.stamp.height = std::max(entry.stamp.height, c.dy + 1);
            }

            it = found_index.emplace(std::move(key), found.size()).first;
            found.push_back(std::move(entry));
        }

        auto& stamp = found[it->second].stamp;

        ++stamp.count;

        if (standalone) {
            ++stamp.standalone;
        }
    };

    for (const auto& grid : grids) {
        const int32_t w = grid.width;
        const int32_t h = grid.height;

        /* pieces: glued neighbours */
        std::vector<uint8_t> done(static_cast<size_t>(w) * h, 0);

        for (int32_t y = 0; y < h; ++y) {
            for (int32_t x = 0; x < w; ++x) {
                if (done[y * w + x] || !feature[grid.cells[y * w + x]]) {
                    continue;
                }

                std::vector<std::pair<int32_t, int32_t>> stack{{x, y}};
                std::vector<Stamp::Cell> cells;
                bool has_blocked = false;

                done[y * w + x] = 1;

                while (!stack.empty()) {
                    const auto [cx, cy] = stack.back();
                    const int32_t t = grid.cells[cy * w + cx];

                    stack.pop_back();
                    cells.push_back({cx, cy, t});
                    has_blocked |= blocked[t] != 0;

                    for (int32_t d = 0; d < 4; ++d) {
                        const int32_t nx = cx + Directions4[d][0];
                        const int32_t ny = cy + Directions4[d][1];

                        if (nx < 0 || nx >= w || ny < 0 || ny >= h || done[ny * w + nx]) {
                            continue;
                        }

                        if (glued(t, grid.cells[ny * w + nx], d)) {
                            done[ny * w + nx] = 1;
                            stack.push_back({nx, ny});
                        }
                    }
                }

                if (has_blocked) {
                    add(std::move(cells), 0, grid);
                }
            }
        }

        /* clusters: whole connected feature areas */
        std::fill(done.begin(), done.end(), 0);

        for (int32_t y = 0; y < h; ++y) {
            for (int32_t x = 0; x < w; ++x) {
                if (done[y * w + x] || !feature[grid.cells[y * w + x]]) {
                    continue;
                }

                std::vector<std::pair<int32_t, int32_t>> stack{{x, y}};
                std::vector<Stamp::Cell> cells;
                bool has_blocked = false;
                int32_t min_x = x, max_x = x, min_y = y, max_y = y;

                done[y * w + x] = 1;

                while (!stack.empty()) {
                    const auto [cx, cy] = stack.back();
                    const int32_t t = grid.cells[cy * w + cx];

                    stack.pop_back();
                    cells.push_back({cx, cy, t});
                    has_blocked |= blocked[t] != 0;
                    min_x = std::min(min_x, cx);
                    max_x = std::max(max_x, cx);
                    min_y = std::min(min_y, cy);
                    max_y = std::max(max_y, cy);

                    for (const auto& d : Neighbours8) {
                        const int32_t nx = cx + d[0];
                        const int32_t ny = cy + d[1];

                        if (nx >= 0 && nx < w && ny >= 0 && ny < h && !done[ny * w + nx] &&
                            feature[grid.cells[ny * w + nx]]) {
                            done[ny * w + nx] = 1;
                            stack.push_back({nx, ny});
                        }
                    }
                }

                if (max_x - min_x < MaxCluster && max_y - min_y < MaxCluster && has_blocked) {
                    add(std::move(cells), 1, grid);
                }
            }
        }
    }

    /* keep groups that occurred on their own at least once so their edges blend into plain ground */
    std::set<std::vector<Stamp::Cell>> seen;

    m_stamps.clear();

    for (int32_t kind = 0; kind < 2; ++kind) {
        for (const auto& entry : found) {
            if (entry.kind == kind && entry.stamp.standalone && !seen.contains(entry.stamp.cells)) {
                seen.insert(entry.stamp.cells);
                m_stamps.push_back(entry.stamp);
            }
        }
    }

    std::stable_sort(m_stamps.begin(), m_stamps.end(), [](const Stamp& a, const Stamp& b) {
        const auto key_a = std::make_tuple(a.width * a.height, a.cells.size(), -a.count);
        const auto key_b = std::make_tuple(b.width * b.height, b.cells.size(), -b.count);

        return key_a < key_b;
    });
}

bool Library::AddMap(const std::vector<uint8_t>& data, const std::string& label) {
    Wrl wrl;

    if (!wrl.Parse(data)) {
        return false;
    }

    for (auto& set : m_sets) {
        if (set->m_palette == wrl.palette) {
            set->AddMap(wrl, label);

            return true;
        }
    }

    auto set = std::make_unique<TileSet>();

    set->m_palette = wrl.palette;
    set->AddMap(wrl, label);
    m_sets.push_back(std::move(set));

    return true;
}

void Library::Finish() {
    std::stable_sort(m_sets.begin(), m_sets.end(), [](const auto& a, const auto& b) {
        return std::make_pair(a->GetWorldType(), a->GetMaps().front()) <
               std::make_pair(b->GetWorldType(), b->GetMaps().front());
    });

    for (auto& set : m_sets) {
        set->Finish();
    }
}

/* -------------------------------------------------------------------------------------------------- map document */

static constexpr double Smoothing = 0.05;

/* The map being built: a library tile index per cell. */
/* The map being built or edited: a reference per cell. A reference >= 0 is a library tile of the tile set; tiles of
 * an opened map that are not in the tile set are "foreign" tiles, referenced as -2 - k (k indexes foreign_shapes and
 * the editor's own list of those tiles). -1 means no tile (outside the map).
 */
struct Change {
    int32_t cell;
    int32_t before;
    int32_t after;
};

struct Document {
    const TileSet& set;
    int32_t width;
    int32_t height;
    std::vector<int32_t> cells;
    std::vector<TileShape> foreign_shapes;
    std::vector<Change>* stroke{nullptr};

    [[nodiscard]] static bool IsForeign(int32_t ref) { return ref <= -2; }
    [[nodiscard]] static int32_t ForeignIndex(int32_t ref) { return -2 - ref; }

    [[nodiscard]] int32_t At(int32_t x, int32_t y) const {
        return (x >= 0 && x < width && y >= 0 && y < height) ? cells[y * width + x] : -1;
    }

    [[nodiscard]] const TileShape& Shape(int32_t ref) const {
        return ref >= 0 ? set.Shape(ref) : foreign_shapes[ForeignIndex(ref)];
    }

    /* paints a library tile with its majority terrain value; returns true if the cell changed */
    bool Paint(int32_t x, int32_t y, int32_t tile) {
        if (x < 0 || x >= width || y < 0 || y >= height) {
            return false;
        }

        const int32_t cell = y * width + x;
        const int32_t after = set.MajorityIndex(tile);

        if (cells[cell] == after) {
            return false;
        }

        if (stroke) {
            stroke->push_back({cell, cells[cell], after});
        }

        cells[cell] = after;

        return true;
    }
};

/* Varied plain land / open water that follows the originals' neighbour statistics. */
class TerrainSampler {
    const TileSet& m_set;
    std::vector<int32_t> m_candidates;
    std::vector<uint8_t> m_is_candidate;
    std::vector<double> m_prior;

    [[nodiscard]] double Weight(int32_t t, int32_t left, int32_t right, int32_t up, int32_t down) const {
        double w = 1.0;

        if (left >= 0) {
            w *= m_set.RightCount(left, t) + Smoothing;
        }

        if (right >= 0) {
            w *= m_set.RightCount(t, right) + Smoothing;
        }

        if (up >= 0) {
            w *= m_set.BelowCount(up, t) + Smoothing;
        }

        if (down >= 0) {
            w *= m_set.BelowCount(t, down) + Smoothing;
        }

        return w;
    }

public:
    TerrainSampler(const TileSet& set, const std::vector<int32_t>& candidates)
        : m_set(set), m_candidates(candidates), m_is_candidate(set.GetTileCount(), 0) {
        for (const auto t : m_candidates) {
            m_is_candidate[t] = 1;
            m_prior.push_back(std::max(1, set.Tile(t).uses));
        }
    }

    [[nodiscard]] bool Empty() const { return m_candidates.empty(); }
    [[nodiscard]] bool IsCandidate(int32_t t) const { return t >= 0 && m_is_candidate[t]; }

    int32_t Sample(Rng& rng, int32_t left, int32_t right, int32_t up, int32_t down) const {
        /* fast path: only tiles the originals placed after the left / upper neighbour can score well */
        std::vector<int32_t> pool;
        bool has_pool = false;

        const auto seen_after = [&](int32_t a, bool horizontal) {
            std::vector<int32_t> out;

            for (const auto t : m_candidates) {
                if ((horizontal ? m_set.RightCount(a, t) : m_set.BelowCount(a, t)) > 0) {
                    out.push_back(t);
                }
            }

            return out;
        };

        if (left >= 0) {
            pool = seen_after(left, true);
            has_pool = true;
        }

        if (up >= 0) {
            auto below = seen_after(up, false);

            if (!has_pool) {
                pool = std::move(below);

            } else {
                std::vector<int32_t> both;

                std::set_intersection(pool.begin(), pool.end(), below.begin(), below.end(), std::back_inserter(both));

                if (both.empty()) {
                    std::set_union(pool.begin(), pool.end(), below.begin(), below.end(), std::back_inserter(both));
                }

                pool = std::move(both);
            }
        }

        if (!pool.empty()) {
            std::vector<double> weights;

            weights.reserve(pool.size());

            for (const auto t : pool) {
                weights.push_back(Weight(t, left, right, up, down));
            }

            const int32_t pick = rng.Choose(weights);

            return pool[pick < 0 ? 0 : pick];
        }

        std::vector<double> weights;

        if (left < 0 && right < 0 && up < 0 && down < 0) {
            weights = m_prior;

        } else {
            for (const auto t : m_candidates) {
                weights.push_back(Weight(t, left, right, up, down));
            }
        }

        int32_t pick = rng.Choose(weights);

        if (pick < 0) {
            pick = rng.Choose(m_prior);
        }

        return m_candidates[pick < 0 ? 0 : pick];
    }
};

/* Coastlines: target corner patterns from the land cells, tiles chosen so that shorelines line up. */
class CoastBuilder {
    const TileSet& m_set;
    std::array<std::vector<int32_t>, 16> m_candidates;
    std::vector<float> m_cost_cache;
    int32_t m_tile_count;
    const Document* m_doc{nullptr};

public:
    explicit CoastBuilder(const TileSet& set) : m_set(set), m_tile_count(static_cast<int32_t>(set.GetTileCount())) {
        for (int32_t i = 0; i < m_tile_count; ++i) {
            const auto& shape = set.Shape(i);
            const auto& tile = set.Tile(i);

            if (shape.pattern == PatternLand) {
                if (shape.water_fraction > 0.0f || tile.pass_value != PASS_LAND) {
                    continue; /* plain land only: no lakes, rocks or cliffs */
                }

            } else if (shape.pattern == PatternWater) {
                if (shape.water_fraction < 0.98f || tile.pass_value != PASS_WATER) {
                    continue; /* open water only */
                }
            }

            m_candidates[shape.pattern].push_back(i);
        }

        for (auto& list : m_candidates) {
            std::stable_sort(list.begin(), list.end(),
                             [&set](int32_t a, int32_t b) { return set.Tile(a).uses > set.Tile(b).uses; });
        }

        m_cost_cache.assign(static_cast<size_t>(m_tile_count) * m_tile_count * 2, -1.0f);
    }

    [[nodiscard]] const std::vector<int32_t>& Candidates(uint8_t pattern) const { return m_candidates[pattern]; }
    [[nodiscard]] bool HasPattern(uint8_t pattern) const { return !m_candidates[pattern].empty(); }

    static float Mismatch(const TileShape& sa, const TileShape& sb, bool horizontal) {
        const auto& ea = horizontal ? sa.right : sa.bottom;
        const auto& eb = horizontal ? sb.left : sb.top;
        int32_t mismatch = 0;

        for (int32_t i = 0; i < TileSize; ++i) {
            mismatch += std::abs(ea[i] - eb[i]);
        }

        return 1.0f + mismatch;
    }

    /* cost of tile a left of (or above) tile b; foreign tiles of an opened map are compared by their edges only */
    float EdgeCost(int32_t a, int32_t b, bool horizontal) {
        if (a < 0 || b < 0) {
            return Mismatch(m_doc->Shape(a), m_doc->Shape(b), horizontal);
        }

        float& cached = m_cost_cache[(static_cast<size_t>(a) * m_tile_count + b) * 2 + horizontal];

        if (cached >= 0.0f) {
            return cached;
        }

        if ((horizontal ? m_set.RightCount(a, b) : m_set.BelowCount(a, b)) > 0) {
            cached = 0.0f;

            return cached;
        }

        cached = Mismatch(m_set.Shape(a), m_set.Shape(b), horizontal);

        return cached;
    }

    /* Gives land matching shorelines. With \p region only those cells may change (the editor's strokes), without it
     * the whole map. Returns the number of cells changed.
     */
    int32_t Build(Document& doc, uint32_t seed, const std::vector<uint8_t>* region = nullptr, int32_t restarts = 4);

private:
    struct Solver {
        CoastBuilder& builder;
        const Document& doc;
        const std::vector<uint8_t>& is_variable;
        const std::vector<uint8_t>& targets;
        std::vector<int32_t> assign;

        float CellCost(int32_t cell, int32_t tile) {
            const int32_t x = cell % doc.width;
            const int32_t y = cell / doc.width;
            float total = 0.0f;

            for (int32_t d = 0; d < 4; ++d) {
                const int32_t nx = x + Directions4[d][0];
                const int32_t ny = y + Directions4[d][1];

                if (nx < 0 || nx >= doc.width || ny < 0 || ny >= doc.height) {
                    continue;
                }

                const int32_t n = ny * doc.width + nx;
                const int32_t other = is_variable[n] ? assign[n] : doc.cells[n];

                if (other == -1) {
                    continue;
                }

                switch (d) {
                    case 0:
                        total += builder.EdgeCost(tile, other, true);
                        break;
                    case 1:
                        total += builder.EdgeCost(other, tile, true);
                        break;
                    case 2:
                        total += builder.EdgeCost(tile, other, false);
                        break;
                    default:
                        total += builder.EdgeCost(other, tile, false);
                        break;
                }
            }

            return total;
        }

        int32_t Pick(int32_t cell, Rng& rng, int32_t current) {
            const auto& candidates = builder.Candidates(targets[cell]);
            std::vector<float> scores(candidates.size());
            float low = std::numeric_limits<float>::max();

            for (size_t i = 0; i < candidates.size(); ++i) {
                scores[i] = CellCost(cell, candidates[i]);
                low = std::min(low, scores[i]);
            }

            if (current >= 0 && CellCost(cell, current) <= low) {
                return current;
            }

            std::vector<int32_t> near;
            std::vector<double> weights;

            for (size_t i = 0; i < candidates.size(); ++i) {
                if (scores[i] <= low + 0.5f) {
                    near.push_back(candidates[i]);
                    weights.push_back(1.0 + builder.m_set.Tile(candidates[i]).uses);
                }
            }

            const int32_t pick = rng.Choose(weights);

            return near[pick < 0 ? 0 : pick];
        }
    };
};

int32_t CoastBuilder::Build(Document& doc, uint32_t seed, const std::vector<uint8_t>* region, int32_t restarts) {
    const int32_t w = doc.width;
    const int32_t h = doc.height;
    const int32_t cells = w * h;
    std::vector<uint8_t> land(cells);

    m_doc = &doc;

    for (int32_t i = 0; i < cells; ++i) {
        land[i] = doc.Shape(doc.cells[i]).pattern == PatternLand;
    }

    /* a region grows by the neighbours of cells that the saddle fix turns into land, so that the shores around them
     * are fitted as well
     */
    std::vector<uint8_t> grown;

    if (region) {
        grown = *region;
    }

    const auto in_region = [&](int32_t i) { return !region || grown[i]; };

    const auto is_land = [&](int32_t x, int32_t y) { return x >= 0 && x < w && y >= 0 && y < h && land[y * w + x]; };

    const auto target_pattern = [&](int32_t x, int32_t y) {
        const auto corner = [&](int32_t vx, int32_t vy) {
            return is_land(vx - 1, vy - 1) || is_land(vx, vy - 1) || is_land(vx - 1, vy) || is_land(vx, vy);
        };

        return static_cast<uint8_t>(8 * corner(x, y) | 4 * corner(x + 1, y) | 2 * corner(x, y + 1) |
                                    1 * corner(x + 1, y + 1));
    };

    /* target patterns; cells needing a pattern no tile has (diagonal saddles) become land */
    std::vector<uint8_t> targets(cells);

    for (int32_t pass = 0; pass < 64; ++pass) {
        bool changed = false;

        for (int32_t y = 0; y < h; ++y) {
            for (int32_t x = 0; x < w; ++x) {
                if (in_region(y * w + x)) {
                    targets[y * w + x] = target_pattern(x, y);
                }
            }
        }

        for (int32_t i = 0; i < cells; ++i) {
            if (in_region(i) && !HasPattern(targets[i]) && !land[i]) {
                land[i] = 1;
                changed = true;

                if (region) {
                    for (int32_t dy = -1; dy <= 1; ++dy) {
                        for (int32_t dx = -1; dx <= 1; ++dx) {
                            const int32_t nx = i % w + dx;
                            const int32_t ny = i / w + dy;

                            if (nx >= 0 && nx < w && ny >= 0 && ny < h && !grown[ny * w + nx]) {
                                grown[ny * w + nx] = 1;
                                targets[ny * w + nx] = target_pattern(nx, ny);
                            }
                        }
                    }
                }
            }
        }

        if (!changed) {
            break;
        }
    }

    for (int32_t y = 0; y < h; ++y) {
        for (int32_t x = 0; x < w; ++x) {
            if (in_region(y * w + x)) {
                targets[y * w + x] = target_pattern(x, y);
            }
        }
    }

    /* cells that get new tiles; plain land / water keeps its tile, a fitting coast tile too */
    std::vector<int32_t> variables;
    std::vector<uint8_t> is_variable(cells, 0);

    for (int32_t i = 0; i < cells; ++i) {
        if (!in_region(i)) {
            continue;
        }

        const uint8_t target = targets[i];
        const uint8_t current = doc.Shape(doc.cells[i]).pattern;

        if (!HasPattern(target)) {
            continue;
        }

        if (target == current) {
            if (target == PatternLand || target == PatternWater) {
                continue;
            }

            bool fits = true;
            const int32_t x = i % w;
            const int32_t y = i / w;

            for (int32_t d = 0; d < 4 && fits; ++d) {
                const int32_t nx = x + Directions4[d][0];
                const int32_t ny = y + Directions4[d][1];

                if (nx < 0 || nx >= w || ny < 0 || ny >= h) {
                    continue;
                }

                const int32_t n = ny * w + nx;

                if (in_region(n) && targets[n] != doc.Shape(doc.cells[n]).pattern) {
                    fits = false;
                    break;
                }

                const float cost = d == 0   ? EdgeCost(doc.cells[i], doc.cells[n], true)
                                   : d == 1 ? EdgeCost(doc.cells[n], doc.cells[i], true)
                                   : d == 2 ? EdgeCost(doc.cells[i], doc.cells[n], false)
                                            : EdgeCost(doc.cells[n], doc.cells[i], false);

                fits = cost <= 1.0f;
            }

            if (fits) {
                continue;
            }
        }

        variables.push_back(i);
        is_variable[i] = 1;
    }

    if (variables.empty()) {
        return 0;
    }

    Rng rng(seed);
    std::vector<int32_t> best;
    float best_cost = 0.0f;

    for (int32_t attempt = 0; attempt < restarts; ++attempt) {
        Solver solver{*this, doc, is_variable, targets, std::vector<int32_t>(cells, -1)};
        std::vector<int32_t> order = variables;

        /* greedy along the scan lines, then improvement passes in random order */
        for (const auto c : order) {
            solver.assign[c] = solver.Pick(c, rng, -1);
        }

        for (int32_t pass = 0; pass < 8; ++pass) {
            rng.Shuffle(order);

            int32_t changed = 0;

            for (const auto c : order) {
                const int32_t t = solver.Pick(c, rng, solver.assign[c]);

                if (t != solver.assign[c]) {
                    solver.assign[c] = t;
                    ++changed;
                }
            }

            if (!changed) {
                break;
            }
        }

        float cost = 0.0f;

        for (const auto c : variables) {
            cost += solver.CellCost(c, solver.assign[c]);
        }

        if (best.empty() || cost < best_cost) {
            best = std::move(solver.assign);
            best_cost = cost;
        }
    }

    int32_t changed = 0;

    for (const auto c : variables) {
        changed += doc.Paint(c % w, c / w, best[c]);
    }

    return changed;
}

/* -------------------------------------------------------------------------------------------- land / water mask */

static constexpr int32_t BorderWidth = 2;
static constexpr int32_t Gap = 2;
static constexpr double Roughness = 2.2;
static constexpr double CloseLow = 5.0;
static constexpr double CloseHigh = 10.0;

struct LevelParams {
    double own_noise;
    double size_jitter;
    double position_jitter;
};

static constexpr LevelParams Levels[LEVEL_COUNT] = {
    {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.22, 0.03, 0.0}, {1.0, 0.06, 0.0}, {1.0, 0.35, 0.10}};

using Mask = std::vector<uint8_t>;

static bool MirrorX(int32_t symmetry) { return symmetry == SYMMETRY_LEFT_RIGHT || symmetry == SYMMETRY_QUAD; }
static bool MirrorY(int32_t symmetry) { return symmetry == SYMMETRY_TOP_BOTTOM || symmetry == SYMMETRY_QUAD; }

static std::vector<double> ValueNoise(int32_t width, int32_t height, Rng& rng) {
    static constexpr std::pair<int32_t, double> scales[] = {{14, 1.0}, {7, 0.55}, {3, 0.3}};
    std::vector<double> field(static_cast<size_t>(width) * height, 0.0);
    double total = 0.0;

    for (const auto& [step, weight] : scales) {
        const int32_t gw = width / step + 2;
        const int32_t gh = height / step + 2;
        std::vector<double> grid(static_cast<size_t>(gw) * gh);

        total += weight;

        for (auto& value : grid) {
            value = rng.Random();
        }

        for (int32_t y = 0; y < height; ++y) {
            const int32_t gy = y / step;
            const double fy = static_cast<double>(y) / step - gy;

            for (int32_t x = 0; x < width; ++x) {
                const int32_t gx = x / step;
                const double fx = static_cast<double>(x) / step - gx;
                const double a = grid[gy * gw + gx];
                const double b = grid[gy * gw + gx + 1];
                const double c = grid[(gy + 1) * gw + gx];
                const double d = grid[(gy + 1) * gw + gx + 1];
                const double top = a + (b - a) * fx;
                const double bottom = c + (d - c) * fx;

                field[y * width + x] += (top + (bottom - top) * fy) * weight;
            }
        }
    }

    for (auto& value : field) {
        value /= total;
    }

    return field;
}

static std::vector<std::vector<int32_t>> Components(const Mask& mask, int32_t w, int32_t h, uint8_t value) {
    std::vector<uint8_t> seen(mask.size(), 0);
    std::vector<std::vector<int32_t>> out;

    for (int32_t i = 0; i < w * h; ++i) {
        if (mask[i] != value || seen[i]) {
            continue;
        }

        std::vector<int32_t> stack{i};
        std::vector<int32_t> component;

        seen[i] = 1;

        while (!stack.empty()) {
            const int32_t j = stack.back();
            const int32_t x = j % w;
            const int32_t y = j / w;

            stack.pop_back();
            component.push_back(j);

            for (const auto& d : Directions4) {
                const int32_t nx = x + d[0];
                const int32_t ny = y + d[1];

                if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                    const int32_t k = ny * w + nx;

                    if (!seen[k] && mask[k] == value) {
                        seen[k] = 1;
                        stack.push_back(k);
                    }
                }
            }
        }

        out.push_back(std::move(component));
    }

    return out;
}

static void Smooth(Mask& mask, int32_t w, int32_t h, int32_t outside, int32_t passes = 2) {
    for (int32_t pass = 0; pass < passes; ++pass) {
        const Mask old = mask;

        for (int32_t y = 0; y < h; ++y) {
            for (int32_t x = 0; x < w; ++x) {
                int32_t n = 0;

                for (int32_t dy = -1; dy <= 1; ++dy) {
                    for (int32_t dx = -1; dx <= 1; ++dx) {
                        if (dx || dy) {
                            const int32_t nx = x + dx;
                            const int32_t ny = y + dy;

                            if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                                n += old[ny * w + nx];

                            } else {
                                n += outside < 0 ? old[y * w + x] : outside;
                            }
                        }
                    }
                }

                if (n >= 5) {
                    mask[y * w + x] = 1;

                } else if (n <= 3) {
                    mask[y * w + x] = 0;
                }
            }
        }
    }
}

static void RemoveSpecks(Mask& mask, int32_t w, int32_t h, size_t min_size) {
    for (const uint8_t value : {uint8_t{1}, uint8_t{0}}) {
        for (const auto& component : Components(mask, w, h, value)) {
            if (component.size() < min_size) {
                for (const auto i : component) {
                    mask[i] = !value;
                }
            }
        }
    }
}

static double Asymmetry(const Mask& mask, int32_t w, int32_t h, int32_t symmetry) {
    const int32_t land = std::accumulate(mask.begin(), mask.end(), 0);

    if (!land || symmetry == SYMMETRY_NONE) {
        return 0.0;
    }

    double sum = 0.0;
    int32_t axes = 0;

    for (int32_t axis = 0; axis < 2; ++axis) {
        if ((axis == 0 && !MirrorX(symmetry)) || (axis == 1 && !MirrorY(symmetry))) {
            continue;
        }

        int32_t bad = 0;

        for (int32_t y = 0; y < h; ++y) {
            for (int32_t x = 0; x < w; ++x) {
                if (mask[y * w + x]) {
                    const int32_t mx = axis == 0 ? w - 1 - x : x;
                    const int32_t my = axis == 0 ? y : h - 1 - y;

                    bad += !mask[my * w + mx];
                }
            }
        }

        sum += 100.0 * bad / land;
        ++axes;
    }

    return sum / axes;
}

static void CountIslandsAndLakes(const Mask& mask, int32_t w, int32_t h, int32_t& islands, int32_t& lakes) {
    islands = static_cast<int32_t>(Components(mask, w, h, 1).size());
    lakes = 0;

    for (const auto& component : Components(mask, w, h, 0)) {
        bool edge = false;

        for (const auto i : component) {
            const int32_t x = i % w;
            const int32_t y = i / w;

            if (x == 0 || x == w - 1 || y == 0 || y == h - 1) {
                edge = true;
                break;
            }
        }

        lakes += !edge;
    }
}

static Mask GenerateMaskOnce(const Settings& s, Rng& rng, double own_noise_override) {
    const int32_t w = s.width;
    const int32_t h = s.height;
    const double land_share = std::clamp(s.land_percent, 0, 100) / 100.0;
    const bool minority_is_land = land_share < 0.5;
    const double minority_share = minority_is_land ? land_share : 1.0 - land_share;
    const uint8_t majority = !minority_is_land;
    const int32_t forced = s.border == BORDER_MIXED ? -1 : (s.border == BORDER_LAND ? 1 : 0);
    const bool mirror_x = MirrorX(s.symmetry);
    const bool mirror_y = MirrorY(s.symmetry);
    const int32_t dw = mirror_x ? (w + 1) / 2 : w;
    const int32_t dh = mirror_y ? (h + 1) / 2 : h;

    const auto border_cell = [&](int32_t x, int32_t y) {
        return x < BorderWidth || y < BorderWidth || x >= w - BorderWidth || y >= h - BorderWidth;
    };

    /* blobs keep clear of a border of the background terrain so they stay separate */
    const int32_t keep_off = (forced >= 0 && forced == majority) ? BorderWidth + Gap : 0;

    const auto base = ValueNoise(w, h, rng);

    const auto fold = [&](int32_t x, int32_t y) {
        const int32_t fx = mirror_x ? std::min(x, w - 1 - x) : x;
        const int32_t fy = mirror_y ? std::min(y, h - 1 - y) : y;

        return fy * w + fx;
    };

    const auto blob_noise = [&](int32_t ox, int32_t oy) {
        std::vector<double> out(static_cast<size_t>(w) * h);

        for (int32_t i = 0; i < w * h; ++i) {
            const int32_t j = fold(i % w, i / w);
            const int32_t fx = (j % w + ox) % w;
            const int32_t fy = (j / w + oy) % h;

            out[i] = base[fy * w + fx];
        }

        return out;
    };

    /* blob plan: free blobs repeat in every mirrored copy, axis blobs join their own reflection */
    const int32_t requested = std::max(1, s.blobs);
    std::vector<std::pair<bool, bool>> plan; /* crosses the vertical / horizontal axis */

    if (s.symmetry == SYMMETRY_NONE) {
        plan.assign(requested, {false, false});

    } else if (s.symmetry == SYMMETRY_LEFT_RIGHT) {
        plan.assign(requested / 2, {false, false});
        plan.insert(plan.end(), requested % 2, {true, false});

    } else if (s.symmetry == SYMMETRY_TOP_BOTTOM) {
        plan.assign(requested / 2, {false, false});
        plan.insert(plan.end(), requested % 2, {false, true});

    } else {
        plan.assign(requested / 4, {false, false});

        switch (requested % 4) {
            case 1:
                plan.push_back({true, true});
                break;
            case 2:
                plan.push_back({true, false});
                break;
            case 3:
                plan.push_back({true, true});
                plan.push_back({true, false});
                break;
        }
    }

    if (plan.empty()) {
        plan.push_back({true, true});
    }

    std::stable_sort(plan.begin(), plan.end(), [](const auto& a, const auto& b) { return a > b; });

    const int32_t margin = keep_off + 3;
    const int32_t lo_x = std::min(margin, dw - 1);
    const int32_t lo_y = std::min(margin, dh - 1);
    const int32_t hi_x = std::max(lo_x, mirror_x ? dw - 1 - 3 : w - 1 - margin);
    const int32_t hi_y = std::max(lo_y, mirror_y ? dh - 1 - 3 : h - 1 - margin);

    int32_t n_islands = 0;

    for (const auto& [axis_x, axis_y] : plan) {
        n_islands += (axis_x || !mirror_x ? 1 : 2) * (axis_y || !mirror_y ? 1 : 2);
    }

    struct Blob {
        int32_t x;
        int32_t y;
        bool axis_x;
        bool axis_y;
    };

    std::vector<Blob> blobs;
    const double spacing = std::sqrt(static_cast<double>(dw) * dh / plan.size()) * 0.8;

    for (const auto& [axis_x, axis_y] : plan) {
        int32_t best_x = lo_x;
        int32_t best_y = lo_y;
        double best_d = -1.0;

        for (int32_t attempt = 0; attempt < 300; ++attempt) {
            const int32_t x = (axis_x && mirror_x) ? dw - 1 : rng.Int(lo_x, hi_x);
            const int32_t y = (axis_y && mirror_y) ? dh - 1 : rng.Int(lo_y, hi_y);
            double d = 1e9;

            for (const auto& blob : blobs) {
                d = std::min(d, std::hypot(x - blob.x, y - blob.y));
            }

            if (d > best_d) {
                best_x = x;
                best_y = y;
                best_d = d;
            }

            if (d >= spacing) {
                break;
            }
        }

        blobs.push_back({best_x, best_y, axis_x, axis_y});
    }

    struct Centre {
        double x;
        double y;
        int32_t id;
        double radius;
        int32_t blob;
        int32_t ox;
        int32_t oy;
    };

    std::vector<Centre> centres;
    std::vector<double> sizes;
    const double island_area = minority_share * w * h / std::max(1, n_islands);
    int32_t next_id = 0;

    for (size_t b = 0; b < blobs.size(); ++b) {
        sizes.push_back(rng.Uniform(0.6, 1.4));
    }

    for (size_t b = 0; b < blobs.size(); ++b) {
        const auto& blob = blobs[b];
        const double radius = std::sqrt(island_area * sizes[b] / std::numbers::pi);
        std::set<std::pair<int32_t, int32_t>> points{{blob.x, blob.y}};

        if (mirror_x) {
            for (const auto& [x, y] : std::set(points)) {
                points.insert({w - 1 - x, y});
            }
        }

        if (mirror_y) {
            for (const auto& [x, y] : std::set(points)) {
                points.insert({x, h - 1 - y});
            }
        }

        std::map<std::pair<int32_t, int32_t>, int32_t> ids;

        for (const auto& [x, y] : points) {
            const int32_t gx = (blob.axis_x || !mirror_x) ? 0 : (x >= w / 2.0);
            const int32_t gy = (blob.axis_y || !mirror_y) ? 0 : (y >= h / 2.0);

            if (!ids.contains({gx, gy})) {
                ids[{gx, gy}] = next_id++;
            }

            const double scale =
                std::sqrt((blob.axis_x && mirror_x) ? 2.0 : 1.0) * std::sqrt((blob.axis_y && mirror_y) ? 2.0 : 1.0);

            centres.push_back({static_cast<double>(x), static_cast<double>(y), ids[{gx, gy}], radius * scale,
                               static_cast<int32_t>(b), 0, 0});
        }
    }

    std::vector<std::vector<double>> noises;

    for (size_t b = 0; b < blobs.size(); ++b) {
        const int32_t ox = rng.Range(w);
        const int32_t oy = rng.Range(h);

        noises.push_back(blob_noise(ox, oy));
    }

    /* loosened symmetry: every mirrored copy gets noise of its own, a different size and a shifted position */
    const auto& level = Levels[std::clamp(s.symmetry_level, 0, LEVEL_COUNT - 1)];
    double own_noise = own_noise_override >= 0.0 ? own_noise_override : level.own_noise;
    double size_jitter = level.size_jitter;
    double position_jitter = level.position_jitter;

    if (s.symmetry == SYMMETRY_NONE) {
        own_noise = size_jitter = position_jitter = 0.0;
    }

    std::vector<double> base2;

    if (own_noise > 0.0 || size_jitter > 0.0 || position_jitter > 0.0) {
        base2 = ValueNoise(w, h, rng);

        const double shift = position_jitter * std::min(w, h);

        for (auto& centre : centres) {
            centre.x += rng.Uniform(-shift, shift);
            centre.y += rng.Uniform(-shift, shift);
            centre.radius *= 1.0 + rng.Uniform(-size_jitter, size_jitter);
            centre.ox = rng.Range(w);
            centre.oy = rng.Range(h);
        }
    }

    /* scores: best and second best blob per cell */
    std::vector<double> best_score(static_cast<size_t>(w) * h, -9.0);
    std::vector<int32_t> best_id(static_cast<size_t>(w) * h, -1);
    std::vector<double> second(static_cast<size_t>(w) * h, -9.0);
    std::vector<double> per_id(next_id);

    for (int32_t y = 0; y < h; ++y) {
        for (int32_t x = 0; x < w; ++x) {
            const int32_t i = y * w + x;
            double edge_penalty = 0.0;

            if (keep_off) {
                const int32_t edge = std::min({x, y, w - 1 - x, h - 1 - y}) - keep_off;

                edge_penalty = std::max(0.0, 6.0 - edge) * 0.12;
            }

            std::fill(per_id.begin(), per_id.end(), -1e18);

            for (const auto& c : centres) {
                double rough = noises[c.blob][i];

                if (own_noise > 0.0) {
                    rough = rough * (1.0 - own_noise) + base2[((y + c.oy) % h) * w + (x + c.ox) % w] * own_noise;
                }

                const double v =
                    1.0 - std::hypot(x - c.x, y - c.y) / c.radius + (rough - 0.5) * Roughness - edge_penalty;

                per_id[c.id] = std::max(per_id[c.id], v);
            }

            for (int32_t id = 0; id < next_id; ++id) {
                const double v = per_id[id];

                if (v > best_score[i] || best_id[i] < 0) {
                    if (best_id[i] >= 0) {
                        second[i] = best_score[i];
                    }

                    best_score[i] = v;
                    best_id[i] = id;

                } else if (v > second[i]) {
                    second[i] = v;
                }
            }
        }
    }

    const auto blocked = [&](int32_t i) {
        const int32_t x = i % w;
        const int32_t y = i / w;

        return x < keep_off || y < keep_off || x >= w - keep_off || y >= h - keep_off;
    };

    constexpr double strait = 0.45; /* score margin between neighbouring blobs that stays background terrain */

    const auto layout = [&](double t) {
        std::vector<int32_t> out(static_cast<size_t>(w) * h, -1);

        for (int32_t i = 0; i < w * h; ++i) {
            if (best_score[i] > t && best_score[i] - second[i] >= strait && !blocked(i)) {
                out[i] = best_id[i];
            }
        }

        return out;
    };

    double target = minority_share * w * h;

    if (forced >= 0 && forced != majority) {
        for (int32_t y = 0; y < h; ++y) {
            for (int32_t x = 0; x < w; ++x) {
                target -= border_cell(x, y);
            }
        }
    }

    target = std::max(0.0, target);

    double lo = -2.0;
    double hi = 2.0;

    for (int32_t iteration = 0; iteration < 18; ++iteration) {
        const double mid = (lo + hi) / 2;
        const auto ids = layout(mid);
        const auto area = std::count_if(ids.begin(), ids.end(), [](int32_t v) { return v >= 0; });

        if (area > target) {
            lo = mid;

        } else {
            hi = mid;
        }
    }

    const auto ids = layout((lo + hi) / 2);

    /* hard gap: no cell may touch a different blob within Gap cells */
    Mask mask(static_cast<size_t>(w) * h, majority);

    for (int32_t i = 0; i < w * h; ++i) {
        const int32_t id = ids[i];

        if (id < 0) {
            continue;
        }

        const int32_t x = i % w;
        const int32_t y = i / w;
        bool ok = true;

        for (int32_t dy = -Gap; dy <= Gap && ok; ++dy) {
            for (int32_t dx = -Gap; dx <= Gap; ++dx) {
                const int32_t nx = x + dx;
                const int32_t ny = y + dy;

                if (nx >= 0 && nx < w && ny >= 0 && ny < h && ids[ny * w + nx] >= 0 && ids[ny * w + nx] != id) {
                    ok = false;
                    break;
                }
            }
        }

        if (ok) {
            mask[i] = !majority;
        }
    }

    const auto apply_border = [&]() {
        if (forced < 0) {
            return;
        }

        for (int32_t y = 0; y < h; ++y) {
            for (int32_t x = 0; x < w; ++x) {
                if (border_cell(x, y)) {
                    mask[y * w + x] = static_cast<uint8_t>(forced);
                }
            }
        }
    };

    apply_border();
    Smooth(mask, w, h, forced);
    apply_border();

    /* specks, and fragments far smaller than a planned island or lake */
    RemoveSpecks(mask, w, h, 4);

    for (const auto& component : Components(mask, w, h, !majority)) {
        if (component.size() < island_area * 0.12) {
            for (const auto i : component) {
                mask[i] = majority;
            }
        }
    }

    apply_border();

    return mask;
}

static Mask GenerateMask(const Settings& s, Rng& rng) {
    if (s.land_percent <= 0 || s.land_percent >= 100) {
        return Mask(static_cast<size_t>(s.width) * s.height, s.land_percent >= 100);
    }

    if (s.symmetry == SYMMETRY_NONE || s.symmetry_level != LEVEL_CLOSE) {
        return GenerateMaskOnce(s, rng, -1.0);
    }

    /* search the share of per-copy noise (same random draws each try) so 5-10% of the land is off-mirror */
    const Rng start = rng;
    double lo = 0.02;
    double hi = 0.9;
    double noise_share = Levels[LEVEL_CLOSE].own_noise;
    const double target = (CloseLow + CloseHigh) / 2;
    double best_share = noise_share;
    double best_difference = -1.0;

    for (int32_t attempt = 0; attempt < 7; ++attempt) {
        rng = start;

        auto mask = GenerateMaskOnce(s, rng, noise_share);
        const double d = Asymmetry(mask, s.width, s.height, s.symmetry);

        if (best_difference < 0.0 || std::abs(d - target) < std::abs(best_difference - target)) {
            best_share = noise_share;
            best_difference = d;
        }

        if (d >= CloseLow && d <= CloseHigh) {
            return mask;
        }

        if (d < CloseLow) {
            lo = noise_share;

        } else {
            hi = noise_share;
        }

        noise_share = (lo + hi) / 2;
    }

    rng = start;

    return GenerateMaskOnce(s, rng, best_share);
}

/* ---------------------------------------------------------------------------------------------------- blockers */

static void MirrorOrigins(int32_t ox, int32_t oy, const Stamp& stamp, int32_t w, int32_t h, int32_t symmetry,
                          std::vector<std::pair<int32_t, int32_t>>& out) {
    std::set<std::pair<int32_t, int32_t>> origins{{ox, oy}};

    if (MirrorX(symmetry)) {
        for (const auto& [x, y] : std::set(origins)) {
            origins.insert({w - x - stamp.width, y});
        }
    }

    if (MirrorY(symmetry)) {
        for (const auto& [x, y] : std::set(origins)) {
            origins.insert({x, h - y - stamp.height});
        }
    }

    out.assign(origins.begin(), origins.end());
}

static void PlaceBlockers(Document& doc, const Mask& mask, const Settings& s, Rng& rng, int32_t& placed,
                          int32_t& covered) {
    const int32_t w = s.width;
    const int32_t h = s.height;
    const auto& stamps = doc.set.Stamps();
    const int32_t land_total = std::accumulate(mask.begin(), mask.end(), 0);
    const double target = land_total * std::clamp(s.blocker_percent, 0, 100) / 100.0;

    placed = 0;
    covered = 0;

    if (stamps.empty() || target <= 0.0) {
        return;
    }

    const auto inland = [&](int32_t x, int32_t y) {
        for (int32_t dy = -1; dy <= 1; ++dy) {
            for (int32_t dx = -1; dx <= 1; ++dx) {
                const int32_t nx = x + dx;
                const int32_t ny = y + dy;

                if (nx < 0 || nx >= w || ny < 0 || ny >= h || !mask[ny * w + nx]) {
                    return false;
                }
            }
        }

        return true;
    };

    /* rock groups follow the symmetry only at the exact level */
    const int32_t symmetry = s.symmetry_level == LEVEL_EXACT ? s.symmetry : SYMMETRY_NONE;
    const int32_t dw = MirrorX(symmetry) ? (w + 1) / 2 : w;
    const int32_t dh = MirrorY(symmetry) ? (h + 1) / 2 : h;
    std::vector<uint8_t> used(static_cast<size_t>(w) * h, 0);
    std::vector<double> weights;

    for (const auto& stamp : stamps) {
        weights.push_back(std::sqrt(static_cast<double>(stamp.count)));
    }

    int32_t failures = 0;
    std::vector<std::pair<int32_t, int32_t>> origins;
    std::vector<int32_t> group_cells;

    while (covered < target && failures < 400) {
        const auto& stamp = stamps[std::max(0, rng.Choose(weights))];

        if (stamp.width > dw || stamp.height > dh) {
            ++failures;
            continue;
        }

        const int32_t ox = rng.Range(dw - stamp.width + 1);
        const int32_t oy = rng.Range(dh - stamp.height + 1);

        MirrorOrigins(ox, oy, stamp, w, h, symmetry, origins);

        /* every copy must sit on free inland cells, apart from the groups already placed */
        bool ok = true;

        group_cells.clear();

        for (const auto& [px, py] : origins) {
            for (const auto& cell : stamp.cells) {
                const int32_t x = px + cell.dx;
                const int32_t y = py + cell.dy;

                if (!inland(x, y)) {
                    ok = false;
                    break;
                }

                group_cells.push_back(y * w + x);
            }

            if (!ok) {
                break;
            }
        }

        if (ok) {
            auto sorted = group_cells;

            std::sort(sorted.begin(), sorted.end());
            ok = std::adjacent_find(sorted.begin(), sorted.end()) == sorted.end();
        }

        for (size_t i = 0; ok && i < group_cells.size(); ++i) {
            const int32_t x = group_cells[i] % w;
            const int32_t y = group_cells[i] / w;

            for (int32_t dy = -1; dy <= 1 && ok; ++dy) {
                for (int32_t dx = -1; dx <= 1; ++dx) {
                    const int32_t nx = x + dx;
                    const int32_t ny = y + dy;

                    if (nx >= 0 && nx < w && ny >= 0 && ny < h && used[ny * w + nx]) {
                        ok = false;
                        break;
                    }
                }
            }
        }

        if (!ok) {
            ++failures;
            continue;
        }

        failures = 0;

        for (const auto& [px, py] : origins) {
            for (const auto& cell : stamp.cells) {
                doc.Paint(px + cell.dx, py + cell.dy, cell.tile);
            }
        }

        for (const auto cell : group_cells) {
            used[cell] = 1;
        }

        covered += static_cast<int32_t>(group_cells.size());
        placed += static_cast<int32_t>(origins.size());
    }
}

/* ------------------------------------------------------------------------------------------------------ output */

static int32_t AverageColorIndex(const uint8_t* pixels, const std::vector<uint8_t>& palette) {
    int64_t r = 0;
    int64_t g = 0;
    int64_t b = 0;

    for (int32_t i = 0; i < TileBytes; ++i) {
        r += palette[pixels[i] * 3];
        g += palette[pixels[i] * 3 + 1];
        b += palette[pixels[i] * 3 + 2];
    }

    r /= TileBytes;
    g /= TileBytes;
    b /= TileBytes;

    /* only the map's own colour range (64-159) exists on every map */
    int32_t best = 64;
    int64_t best_distance = INT64_MAX;

    for (int32_t i = 64; i < 160; ++i) {
        const int64_t dr = palette[i * 3] - r;
        const int64_t dg = palette[i * 3 + 1] - g;
        const int64_t db = palette[i * 3 + 2] - b;
        const int64_t distance = dr * dr + dg * dg + db * db;

        if (distance < best_distance) {
            best = i;
            best_distance = distance;
        }
    }

    return best;
}

struct ForeignTile {
    std::vector<uint8_t> pixels;
    uint8_t pass_value;
    uint8_t minimap_color;
};

static void BuildWrl(const Document& doc, Wrl& out, const std::vector<ForeignTile>* foreign = nullptr) {
    const auto& set = doc.set;
    std::vector<int32_t> used(doc.cells);

    std::sort(used.begin(), used.end());
    used.erase(std::unique(used.begin(), used.end()), used.end());

    std::unordered_map<int32_t, int32_t> remap;
    std::vector<uint8_t> colors;

    out.width = doc.width;
    out.height = doc.height;
    out.palette = set.GetPalette();
    out.tiles.clear();
    out.pass_table.clear();

    for (size_t i = 0; i < used.size(); ++i) {
        const int32_t tile = used[i];

        remap[tile] = static_cast<int32_t>(i);

        if (Document::IsForeign(tile)) {
            const auto& foreign_tile = (*foreign)[Document::ForeignIndex(tile)];

            out.tiles.insert(out.tiles.end(), foreign_tile.pixels.begin(), foreign_tile.pixels.end());
            out.pass_table.push_back(foreign_tile.pass_value);
            colors.push_back(foreign_tile.minimap_color);

            continue;
        }

        const auto& library_tile = set.Tile(tile);
        const uint8_t* pixels = set.Pixels(tile);

        out.tiles.insert(out.tiles.end(), pixels, pixels + TileBytes);
        out.pass_table.push_back(library_tile.pass_value);
        colors.push_back(static_cast<uint8_t>(
            library_tile.minimap_color >= 0 ? library_tile.minimap_color : AverageColorIndex(pixels, out.palette)));
    }

    out.tile_map.resize(doc.cells.size());
    out.minimap.resize(doc.cells.size());

    for (size_t i = 0; i < doc.cells.size(); ++i) {
        const int32_t local = remap[doc.cells[i]];

        out.tile_map[i] = static_cast<uint16_t>(local);
        out.minimap[i] = colors[local];
    }
}

/* -------------------------------------------------------------------------------------------------- generation */

static void RefineTerrain(Document& doc, const TerrainSampler& sampler, const std::vector<int32_t>& cells, Rng& rng,
                          int32_t sweeps);

static void FillTerrain(Document& doc, const TerrainSampler& sampler, const std::vector<int32_t>& cells, Rng& rng,
                        int32_t sweeps) {
    const auto paint = [&](int32_t cell) {
        const int32_t x = cell % doc.width;
        const int32_t y = cell / doc.width;
        const int32_t tile =
            sampler.Sample(rng, doc.At(x - 1, y), doc.At(x + 1, y), doc.At(x, y - 1), doc.At(x, y + 1));

        doc.Paint(x, y, tile);
    };

    for (const auto cell : cells) {
        paint(cell);
    }

    RefineTerrain(doc, sampler, cells, rng, sweeps);
}

/* re-draws the cells with all neighbours known so the patch settles into combinations the originals used */
static void RefineTerrain(Document& doc, const TerrainSampler& sampler, const std::vector<int32_t>& cells, Rng& rng,
                          int32_t sweeps) {
    const auto paint = [&](int32_t cell) {
        const int32_t x = cell % doc.width;
        const int32_t y = cell / doc.width;
        const int32_t tile =
            sampler.Sample(rng, doc.At(x - 1, y), doc.At(x + 1, y), doc.At(x, y - 1), doc.At(x, y + 1));

        doc.Paint(x, y, tile);
    };

    std::vector<int32_t> refine;

    for (const auto cell : cells) {
        if (sampler.IsCandidate(doc.cells[cell])) {
            refine.push_back(cell);
        }
    }

    for (int32_t sweep = 0; sweep < sweeps; ++sweep) {
        rng.Shuffle(refine);

        for (const auto cell : refine) {
            paint(cell);
        }
    }
}

bool Generate(const TileSet& set, const Settings& settings, Wrl& out, Report& report) {
    Settings s = settings;

    s.width = std::clamp(s.width, MinSize, MaxSize);
    s.height = std::clamp(s.height, MinSize, MaxSize);
    s.symmetry = std::clamp(s.symmetry, 0, SYMMETRY_COUNT - 1);
    s.symmetry_level = std::clamp(s.symmetry_level, 0, LEVEL_COUNT - 1);
    s.border = std::clamp(s.border, 0, BORDER_COUNT - 1);
    s.blobs = std::clamp(s.blobs, 1, 40);
    s.land_percent = std::clamp(s.land_percent, 0, 100);
    s.blocker_percent = std::clamp(s.blocker_percent, 0, 40);

    CoastBuilder coast(set);

    if (coast.Candidates(PatternLand).empty() || coast.Candidates(PatternWater).empty()) {
        return false;
    }

    const int32_t w = s.width;
    const int32_t h = s.height;
    Rng rng(s.seed);

    const Mask mask = GenerateMask(s, rng);

    Document doc{set, w,
                 h,   std::vector<int32_t>(static_cast<size_t>(w) * h, coast.Candidates(PatternWater).front()),
                 {},  nullptr};
    const TerrainSampler water(set, coast.Candidates(PatternWater));
    const TerrainSampler land(set, coast.Candidates(PatternLand));
    std::vector<int32_t> cells(static_cast<size_t>(w) * h);

    std::iota(cells.begin(), cells.end(), 0);
    FillTerrain(doc, water, cells, rng, 1);

    cells.clear();

    for (int32_t i = 0; i < w * h; ++i) {
        if (mask[i]) {
            cells.push_back(i);
        }
    }

    if (!cells.empty()) {
        FillTerrain(doc, land, cells, rng, 1);
    }

    coast.Build(doc, static_cast<uint32_t>(rng.Range(1000000000)));

    int32_t placed = 0;
    int32_t covered = 0;

    PlaceBlockers(doc, mask, s, rng, placed, covered);

    BuildWrl(doc, out);

    /* report on the finished map; coast tiles count as water */
    Mask final_land(static_cast<size_t>(w) * h);

    for (int32_t i = 0; i < w * h; ++i) {
        final_land[i] = set.Shape(doc.cells[i]).pattern == PatternLand;
    }

    const int32_t land_total = std::accumulate(final_land.begin(), final_land.end(), 0);

    report = Report{};
    report.land_percent = 100.0 * land_total / (w * h);
    CountIslandsAndLakes(final_land, w, h, report.islands, report.lakes);
    report.blocker_percent = land_total ? 100.0 * covered / land_total : 0.0;
    report.groups_placed = placed;
    report.seed = s.seed;
    report.mirror_difference = s.symmetry == SYMMETRY_NONE ? -1.0 : Asymmetry(mask, w, h, s.symmetry);

    return true;
}

std::string FileStem(const std::string& title) {
    std::string stem;
    bool separator = false;

    for (const char c : title) {
        const auto u = static_cast<unsigned char>(c);

        if (std::isalnum(u) && u < 128) {
            if (separator && !stem.empty()) {
                stem += '_';
            }

            stem += static_cast<char>(std::toupper(u));
            separator = false;

        } else {
            separator = true;
        }
    }

    if (stem.empty()) {
        stem = "CUSTOM_MAP";
    }

    return stem.substr(0, 40);
}

/* ------------------------------------------------------------------------------------------------------- editing */

int32_t TileSet::Find(const uint8_t* pixels, uint8_t pass_value) const {
    const auto picture = m_picture_index.find(std::string(reinterpret_cast<const char*>(pixels), TileBytes));

    if (picture == m_picture_index.end()) {
        return -1;
    }

    const auto tile = m_tile_index.find(picture->second * 4 + pass_value);

    return tile == m_tile_index.end() ? -1 : tile->second;
}

int32_t GetStampCategory(const Stamp& stamp) {
    const int32_t a = std::min(stamp.width, stamp.height);
    const int32_t b = std::max(stamp.width, stamp.height);

    if (b > 3) {
        return STAMP_LARGER;
    }

    static constexpr int32_t categories[3][3] = {
        {STAMP_1X1, STAMP_1X2, STAMP_1X3}, {STAMP_1X2, STAMP_2X2, STAMP_2X3}, {STAMP_1X3, STAMP_2X3, STAMP_3X3}};

    return categories[a - 1][b - 1];
}

int32_t Library::FindByPalette(const std::vector<uint8_t>& palette) const {
    for (size_t i = 0; i < m_sets.size(); ++i) {
        if (m_sets[i]->GetPalette() == palette) {
            return static_cast<int32_t>(i);
        }
    }

    return -1;
}

Editor::Editor(const TileSet& set, const Wrl& map, uint64_t seed)
    : m_set(set),
      m_doc(std::make_unique<Document>(
          Document{set, map.width, map.height, std::vector<int32_t>(map.tile_map.size()), {}, nullptr})),
      m_coast(std::make_unique<CoastBuilder>(set)),
      m_rng(seed) {
    m_land = std::make_unique<TerrainSampler>(set, m_coast->Candidates(PatternLand));
    m_water = std::make_unique<TerrainSampler>(set, m_coast->Candidates(PatternWater));

    /* each map tile becomes the library tile with the same picture and terrain value, or stays a tile of its own */
    std::vector<int32_t> refs(map.TileCount());
    std::vector<int32_t> first_cell(map.TileCount(), -1);

    for (size_t cell = 0; cell < map.tile_map.size(); ++cell) {
        if (first_cell[map.tile_map[cell]] < 0) {
            first_cell[map.tile_map[cell]] = static_cast<int32_t>(cell);
        }
    }

    for (int32_t i = 0; i < map.TileCount(); ++i) {
        refs[i] = set.Find(map.Tile(i), map.pass_table[i]);

        if (refs[i] < 0) {
            ForeignTile tile;

            tile.pixels.assign(map.Tile(i), map.Tile(i) + TileBytes);
            tile.pass_value = map.pass_table[i];
            tile.minimap_color = first_cell[i] >= 0 ? map.minimap[first_cell[i]]
                                                    : static_cast<uint8_t>(AverageColorIndex(map.Tile(i), map.palette));

            refs[i] = -2 - static_cast<int32_t>(m_foreign.size());
            m_doc->foreign_shapes.push_back(MakeShape(map.Tile(i)));
            m_foreign.push_back(std::move(tile));
        }
    }

    for (size_t cell = 0; cell < map.tile_map.size(); ++cell) {
        m_doc->cells[cell] = refs[map.tile_map[cell]];
    }

    m_original = m_doc->cells;
    m_touched.assign(m_doc->cells.size(), 0);
}

Editor::~Editor() = default;

int32_t Editor::Width() const { return m_doc->width; }

int32_t Editor::Height() const { return m_doc->height; }

int32_t Editor::TileAt(int32_t x, int32_t y) const { return m_doc->At(x, y); }

const uint8_t* Editor::TilePixels(int32_t ref) const {
    return ref >= 0 ? m_set.Pixels(ref) : m_foreign[Document::ForeignIndex(ref)].pixels.data();
}

uint8_t Editor::TilePass(int32_t ref) const {
    return ref >= 0 ? m_set.Tile(ref).pass_value : m_foreign[Document::ForeignIndex(ref)].pass_value;
}

bool Editor::IsLand(int32_t x, int32_t y) const {
    const int32_t ref = m_doc->At(x, y);

    return ref != -1 && m_doc->Shape(ref).pattern == PatternLand;
}

const TerrainSampler& Editor::Sampler(bool land) const { return land ? *m_land : *m_water; }

void Editor::BeginStroke() {
    m_stroke.clear();
    m_touched_cells.clear();
    m_doc->stroke = &m_stroke;
    m_in_stroke = true;
}

void Editor::TouchCell(int32_t cell) {
    if (!m_touched[cell]) {
        m_touched[cell] = 1;
        m_touched_cells.push_back(cell);
    }
}

void Editor::PaintPencil(int32_t x, int32_t y, int32_t size, bool land) {
    const auto& sampler = Sampler(land);
    const int32_t x0 = x - (size - 1) / 2;
    const int32_t y0 = y - (size - 1) / 2;

    for (int32_t cy = y0; cy < y0 + size; ++cy) {
        for (int32_t cx = x0; cx < x0 + size; ++cx) {
            if (cx < 0 || cx >= Width() || cy < 0 || cy >= Height() || m_touched[cy * Width() + cx]) {
                continue;
            }

            TouchCell(cy * Width() + cx);

            const int32_t tile = sampler.Sample(m_rng, m_doc->At(cx - 1, cy), m_doc->At(cx + 1, cy),
                                                m_doc->At(cx, cy - 1), m_doc->At(cx, cy + 1));

            m_doc->Paint(cx, cy, tile);
        }
    }
}

void Editor::PaintBox(int32_t x0, int32_t y0, int32_t x1, int32_t y1, bool land) {
    std::vector<int32_t> cells;

    if (x0 > x1) {
        std::swap(x0, x1);
    }

    if (y0 > y1) {
        std::swap(y0, y1);
    }

    for (int32_t y = std::max(0, y0); y <= std::min(Height() - 1, y1); ++y) {
        for (int32_t x = std::max(0, x0); x <= std::min(Width() - 1, x1); ++x) {
            cells.push_back(y * Width() + x);
        }
    }

    FillTerrain(*m_doc, Sampler(land), cells, m_rng, 3);
}

void Editor::PaintFill(int32_t x, int32_t y, bool land) {
    const int32_t start = m_doc->At(x, y);

    if (start == -1) {
        return;
    }

    /* plain land or open water spreads over all connected plain land or water, whichever tiles it uses */
    const TerrainSampler* pool = nullptr;

    if (m_land->IsCandidate(start)) {
        pool = m_land.get();

    } else if (m_water->IsCandidate(start)) {
        pool = m_water.get();
    }

    const auto same = [&](int32_t ref) { return pool ? pool->IsCandidate(ref) : ref == start; };

    std::vector<uint8_t> seen(m_doc->cells.size(), 0);
    std::vector<int32_t> stack{y * Width() + x};
    std::vector<int32_t> cells;

    seen[stack.front()] = 1;

    while (!stack.empty()) {
        const int32_t cell = stack.back();
        const int32_t cx = cell % Width();
        const int32_t cy = cell / Width();

        stack.pop_back();
        cells.push_back(cell);

        for (const auto& d : Directions4) {
            const int32_t nx = cx + d[0];
            const int32_t ny = cy + d[1];

            if (nx >= 0 && nx < Width() && ny >= 0 && ny < Height() && !seen[ny * Width() + nx] &&
                same(m_doc->cells[ny * Width() + nx])) {
                seen[ny * Width() + nx] = 1;
                stack.push_back(ny * Width() + nx);
            }
        }
    }

    FillTerrain(*m_doc, Sampler(land), cells, m_rng, 3);
}

bool Editor::CanPlaceStamp(const Stamp& stamp, int32_t ox, int32_t oy) const {
    for (const auto& cell : stamp.cells) {
        const int32_t ref = m_doc->At(ox + cell.dx, oy + cell.dy);

        if (ref == -1 || m_doc->Shape(ref).pattern != PatternLand) {
            return false;
        }

        const uint8_t pass = TilePass(ref);

        if (pass != PASS_LAND && pass != PASS_BLOCKED) {
            return false;
        }
    }

    return !stamp.cells.empty();
}

bool Editor::PlaceStamp(const Stamp& stamp, int32_t ox, int32_t oy) {
    if (!CanPlaceStamp(stamp, ox, oy)) {
        return false;
    }

    for (const auto& cell : stamp.cells) {
        m_doc->Paint(ox + cell.dx, oy + cell.dy, cell.tile);
    }

    return true;
}

int32_t Editor::EndStroke(bool coast, int32_t* painted) {
    int32_t coast_changes = 0;

    if (!m_in_stroke) {
        return 0;
    }

    /* pencil strokes: the cells settle into combinations the originals used once all neighbours are known */
    if (!m_touched_cells.empty()) {
        std::vector<int32_t> land_cells;
        std::vector<int32_t> water_cells;

        for (const auto cell : m_touched_cells) {
            if (m_land->IsCandidate(m_doc->cells[cell])) {
                land_cells.push_back(cell);

            } else if (m_water->IsCandidate(m_doc->cells[cell])) {
                water_cells.push_back(cell);
            }
        }

        RefineTerrain(*m_doc, *m_land, land_cells, m_rng, 3);
        RefineTerrain(*m_doc, *m_water, water_cells, m_rng, 3);

        for (const auto cell : m_touched_cells) {
            m_touched[cell] = 0;
        }

        m_touched_cells.clear();
    }

    const size_t painted_changes = m_stroke.size();

    /* coastline: the cells whose land / water corners changed and their neighbours (stroke_neighbourhood) */
    if (coast && !m_stroke.empty()) {
        std::vector<uint8_t> region(m_doc->cells.size(), 0);
        bool any = false;

        for (const auto& change : m_stroke) {
            if (m_doc->Shape(change.before).pattern == m_doc->Shape(change.after).pattern) {
                continue;
            }

            const int32_t x = change.cell % Width();
            const int32_t y = change.cell / Width();

            for (int32_t dy = -1; dy <= 1; ++dy) {
                for (int32_t dx = -1; dx <= 1; ++dx) {
                    if (x + dx >= 0 && x + dx < Width() && y + dy >= 0 && y + dy < Height()) {
                        region[(y + dy) * Width() + x + dx] = 1;
                        any = true;
                    }
                }
            }
        }

        if (any) {
            coast_changes = m_coast->Build(*m_doc, static_cast<uint32_t>(m_rng.Range(1000000000)), &region);
        }
    }

    m_doc->stroke = nullptr;
    m_in_stroke = false;

    /* one undo step; cells changed back and forth are kept as their first and last state */
    std::unordered_map<int32_t, size_t> index;
    std::vector<Change> merged;

    for (const auto& change : m_stroke) {
        const auto it = index.find(change.cell);

        if (it == index.end()) {
            index.emplace(change.cell, merged.size());
            merged.push_back(change);

        } else {
            merged[it->second].after = change.after;
        }
    }

    std::erase_if(merged, [](const Change& change) { return change.before == change.after; });

    m_bounds[0] = INT32_MAX;
    m_bounds[1] = INT32_MAX;
    m_bounds[2] = -1;
    m_bounds[3] = -1;

    for (const auto& change : merged) {
        m_bounds[0] = std::min(m_bounds[0], change.cell % Width());
        m_bounds[1] = std::min(m_bounds[1], change.cell / Width());
        m_bounds[2] = std::max(m_bounds[2], change.cell % Width());
        m_bounds[3] = std::max(m_bounds[3], change.cell / Width());
    }

    if (painted) {
        std::unordered_map<int32_t, bool> painted_cells;

        for (size_t i = 0; i < painted_changes; ++i) {
            painted_cells[m_stroke[i].cell] = true;
        }

        *painted = static_cast<int32_t>(painted_cells.size());
    }

    m_stroke.clear();

    if (!merged.empty()) {
        m_undo.push_back(std::move(merged));
        m_redo.clear();

        if (m_undo.size() > 100) {
            m_undo.erase(m_undo.begin());
        }
    }

    return coast_changes;
}

void Editor::GetChangedBounds(int32_t& x0, int32_t& y0, int32_t& x1, int32_t& y1) const {
    x0 = m_bounds[0];
    y0 = m_bounds[1];
    x1 = m_bounds[2];
    y1 = m_bounds[3];
}

bool Editor::Undo() {
    if (m_undo.empty() || m_in_stroke) {
        return false;
    }

    auto changes = std::move(m_undo.back());

    m_undo.pop_back();

    m_bounds[0] = INT32_MAX;
    m_bounds[1] = INT32_MAX;
    m_bounds[2] = -1;
    m_bounds[3] = -1;

    for (auto it = changes.rbegin(); it != changes.rend(); ++it) {
        m_doc->cells[it->cell] = it->before;
        m_bounds[0] = std::min(m_bounds[0], it->cell % Width());
        m_bounds[1] = std::min(m_bounds[1], it->cell / Width());
        m_bounds[2] = std::max(m_bounds[2], it->cell % Width());
        m_bounds[3] = std::max(m_bounds[3], it->cell / Width());
    }

    m_redo.push_back(std::move(changes));

    return true;
}

bool Editor::Redo() {
    if (m_redo.empty() || m_in_stroke) {
        return false;
    }

    auto changes = std::move(m_redo.back());

    m_redo.pop_back();

    m_bounds[0] = INT32_MAX;
    m_bounds[1] = INT32_MAX;
    m_bounds[2] = -1;
    m_bounds[3] = -1;

    for (const auto& change : changes) {
        m_doc->cells[change.cell] = change.after;
        m_bounds[0] = std::min(m_bounds[0], change.cell % Width());
        m_bounds[1] = std::min(m_bounds[1], change.cell / Width());
        m_bounds[2] = std::max(m_bounds[2], change.cell % Width());
        m_bounds[3] = std::max(m_bounds[3], change.cell / Width());
    }

    m_undo.push_back(std::move(changes));

    return true;
}

bool Editor::IsChanged() const { return m_doc->cells != m_original; }

Wrl Editor::Build() const {
    Wrl out;

    BuildWrl(*m_doc, out, &m_foreign);

    return out;
}

}  // namespace RandomMap
