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

#ifndef RANDOMMAP_HPP
#define RANDOMMAP_HPP

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

/* Random map generator, a C++ port of the map editor's generator (mapeditor/generator.py and the modules it uses:
 * tilelib.py, texture.py, coast.py, stamps.py).
 *
 * The tile sets are the original maps grouped by palette (maps with the same palette can share tiles). From each
 * group the generator learns which tiles are plain land and open water, which tiles the originals put next to each
 * other, the coastline tiles by corner pattern, and the multi-tile rock / feature groups. A map is made in three
 * steps:
 *
 * 1. Land / water layout: islands (land under half the map) or lakes (land half or more) are blobs with a centre and
 *    a size; every cell scores each blob by distance roughened with smooth noise and joins the best one if the score
 *    clears a threshold searched to give the requested amount of land. Symmetry mirrors centres and noise; looser
 *    symmetry levels mix in noise of each copy's own, size and position jitter. Border ring, smoothing, speck removal.
 * 2. Tiles: varied plain water everywhere, varied plain land on the land cells (tiles drawn by how often the
 *    originals put them next to their neighbours), then coastlines (target corner patterns from the land cells,
 *    tiles chosen so their shorelines line up, a few randomised restarts).
 * 3. Rock / feature groups from the originals on inland cells until the requested share of the land is covered.
 *
 * Everything is deterministic for a given tile set, settings and seed on every platform (own random number
 * generator, no std distributions). Seeds do not give the same maps as the Python editor.
 */

namespace RandomMap {

constexpr int32_t TileSize = 64;
constexpr int32_t TileBytes = TileSize * TileSize;
constexpr int32_t PaletteBytes = 768;
constexpr int32_t MinSize = 32;
constexpr int32_t MaxSize = 256;

enum PassValue : uint8_t { PASS_LAND = 0, PASS_WATER = 1, PASS_COAST = 2, PASS_BLOCKED = 3 };

enum Symmetry : int32_t { SYMMETRY_NONE, SYMMETRY_LEFT_RIGHT, SYMMETRY_TOP_BOTTOM, SYMMETRY_QUAD, SYMMETRY_COUNT };

/* how strictly a symmetric map is mirrored */
enum SymmetryLevel : int32_t {
    LEVEL_EXACT,   /* land, water and rock groups are mirror images */
    LEVEL_LAND,    /* land and water mirrored, rock groups placed at random */
    LEVEL_CLOSE,   /* each mirrored copy gets some coastline noise of its own; 5-10% of the land differs */
    LEVEL_SIMILAR, /* blobs keep mirrored positions and sizes, every copy has its own shape */
    LEVEL_VAGUE,   /* positions and sizes shift too */
    LEVEL_COUNT
};

enum Border : int32_t { BORDER_WATER, BORDER_LAND, BORDER_MIXED, BORDER_COUNT };

struct Settings {
    int32_t width{112};
    int32_t height{112};
    int32_t symmetry{SYMMETRY_NONE};
    int32_t symmetry_level{LEVEL_EXACT};
    int32_t land_percent{40};
    int32_t border{BORDER_WATER};
    int32_t blobs{5}; /* islands (land under 50%) or lakes (land 50% or more), 1-40 */
    int32_t blocker_percent{8};
    uint32_t seed{1};
};

struct Report {
    double land_percent{0.0};
    int32_t islands{0};
    int32_t lakes{0};
    double blocker_percent{0.0};
    int32_t groups_placed{0};
    uint32_t seed{0};
    double mirror_difference{-1.0}; /* % of land without a mirrored counterpart, -1 without symmetry */
};

/* A WRL map file in memory. */
struct Wrl {
    int32_t width{0};
    int32_t height{0};
    std::vector<uint8_t> minimap;    /* palette index per cell */
    std::vector<uint16_t> tile_map;  /* tile per cell */
    std::vector<uint8_t> tiles;      /* TileBytes per tile */
    std::vector<uint8_t> palette;    /* 256 RGB triplets */
    std::vector<uint8_t> pass_table; /* PassValue per tile */

    [[nodiscard]] int32_t TileCount() const { return static_cast<int32_t>(pass_table.size()); }
    [[nodiscard]] const uint8_t* Tile(int32_t index) const { return &tiles[static_cast<size_t>(index) * TileBytes]; }

    /* Parses a WRL file image; returns false (and leaves the object undefined) if it is malformed. */
    bool Parse(const std::vector<uint8_t>& data);
    [[nodiscard]] std::vector<uint8_t> Serialize() const;
    bool Save(const std::filesystem::path& path) const;
};

/* Small portable random number generator (xoshiro256** seeded through splitmix64). */
class Rng {
    uint64_t m_state[4];

public:
    explicit Rng(uint64_t seed);

    uint64_t Next();
    double Random();                                    /* [0, 1) */
    int32_t Range(int32_t n);                           /* [0, n) */
    int32_t Int(int32_t low, int32_t high);             /* [low, high] */
    double Uniform(double low, double high);            /* [low, high) */
    int32_t Choose(const std::vector<double>& weights); /* index drawn by weight, -1 if all weights are 0 */
    template <typename T>
    void Shuffle(std::vector<T>& items) {
        for (int32_t i = static_cast<int32_t>(items.size()) - 1; i > 0; --i) {
            std::swap(items[i], items[Range(i + 1)]);
        }
    }
};

struct TileShape {
    uint8_t pattern{0}; /* corner land bits: TL 8, TR 4, BL 2, BR 1 */
    float water_fraction{0.0f};
    std::array<uint8_t, TileSize> top{};
    std::array<uint8_t, TileSize> bottom{};
    std::array<uint8_t, TileSize> left{};
    std::array<uint8_t, TileSize> right{};
};

constexpr uint8_t PatternLand = 0x0F;
constexpr uint8_t PatternWater = 0x00;

struct LibraryTile {
    int32_t picture{0}; /* index into TileSet::pictures */
    uint8_t pass_value{PASS_LAND};
    int32_t uses{0};
    int32_t minimap_color{-1};
    std::array<int32_t, 256> minimap_votes{};
};

struct Stamp {
    struct Cell {
        int32_t dx;
        int32_t dy;
        int32_t tile; /* library index */
        bool operator==(const Cell& other) const = default;
        auto operator<=>(const Cell& other) const = default;
    };

    std::vector<Cell> cells; /* sorted, top-left of the bounding box at 0, 0 */
    int32_t width{0};
    int32_t height{0};
    int32_t count{0};
    int32_t standalone{0};
};

/* Tile set: all original maps with one palette. */
class TileSet {
    friend class Library;
    friend class Generator;
    friend class CoastBuilder;

    std::vector<uint8_t> m_palette;
    std::vector<std::string> m_maps;
    std::vector<uint8_t> m_picture_data; /* TileBytes per distinct picture */
    std::unordered_map<std::string, int32_t> m_picture_index;
    std::vector<std::array<int32_t, 4>> m_pass_cells; /* per picture: map cells using it with each pass value */
    std::vector<LibraryTile> m_tiles;
    std::unordered_map<int32_t, int32_t> m_tile_index;         /* picture * 4 + pass -> library index */
    std::vector<std::unordered_map<int32_t, int32_t>> m_right; /* tile -> tile to its right -> count */
    std::vector<std::unordered_map<int32_t, int32_t>> m_below;
    struct Grid {
        int32_t width;
        int32_t height;
        std::vector<int32_t> cells;
    };
    std::vector<Grid> m_grids;
    std::vector<int32_t> m_majority;
    std::vector<TileShape> m_shapes;
    std::vector<Stamp> m_stamps;
    bool m_finished{false};

    int32_t AddPicture(const uint8_t* pixels);
    void AddMap(const Wrl& wrl, const std::string& label);
    void Finish();
    void FindStamps();

public:
    [[nodiscard]] const std::vector<uint8_t>& GetPalette() const { return m_palette; }
    [[nodiscard]] const std::vector<std::string>& GetMaps() const { return m_maps; }
    [[nodiscard]] int32_t GetWorldType() const; /* 0 snow, 1 crater, 2 green, 3 desert */
    [[nodiscard]] std::string GetLabel() const; /* e.g. "SNOW 2, 3, 4, 6" */
    [[nodiscard]] size_t GetTileCount() const { return m_tiles.size(); }
    [[nodiscard]] size_t GetStampCount() const { return m_stamps.size(); }
    [[nodiscard]] const uint8_t* Pixels(int32_t tile) const {
        return &m_picture_data[static_cast<size_t>(m_tiles[tile].picture) * TileBytes];
    }
    [[nodiscard]] int32_t RightCount(int32_t a, int32_t b) const;
    [[nodiscard]] int32_t BelowCount(int32_t a, int32_t b) const;
    [[nodiscard]] int32_t MajorityIndex(int32_t tile) const { return m_majority[tile]; }
    [[nodiscard]] const TileShape& Shape(int32_t tile) const { return m_shapes[tile]; }
    [[nodiscard]] const LibraryTile& Tile(int32_t tile) const { return m_tiles[tile]; }
    [[nodiscard]] const std::vector<Stamp>& Stamps() const { return m_stamps; }
    /* library index of a picture with a terrain value, -1 if the tile set does not have it */
    [[nodiscard]] int32_t Find(const uint8_t* pixels, uint8_t pass_value) const;
};

/* Size classes of the groups, as in the map editor: 1x1, 1x2, 2x2, 1x3, 2x3, 3x3 and larger. */
enum StampCategory : int32_t {
    STAMP_ALL,
    STAMP_1X1,
    STAMP_1X2,
    STAMP_2X2,
    STAMP_1X3,
    STAMP_2X3,
    STAMP_3X3,
    STAMP_LARGER,
    STAMP_CATEGORY_COUNT
};

[[nodiscard]] int32_t GetStampCategory(const Stamp& stamp);

class Library {
    std::vector<std::unique_ptr<TileSet>> m_sets;

public:
    /* Adds an original map (\p label is its file name, e.g. "GREEN_3.WRL"). Returns false if it cannot be parsed. */
    bool AddMap(const std::vector<uint8_t>& data, const std::string& label);
    /* Sorts the tile sets by name and prepares them. Call once after the last AddMap. */
    void Finish();

    [[nodiscard]] size_t GetCount() const { return m_sets.size(); }
    [[nodiscard]] const TileSet* Get(size_t index) const {
        return index < m_sets.size() ? m_sets[index].get() : nullptr;
    }
    /* the tile set with this palette, -1 if none */
    [[nodiscard]] int32_t FindByPalette(const std::vector<uint8_t>& palette) const;
};

struct Document;
class CoastBuilder;
class TerrainSampler;
struct ForeignTile;
struct Change;

/* Editing a map with the tile set it was made from (a port of the map editor's brushes, document.py). Cells refer to
 * library tiles of the tile set; tiles of an opened map that the tile set does not have are kept as they are.
 * Painting happens in strokes; EndStroke adds the automatic coastline and makes the stroke one undo step.
 */
class Editor {
    const TileSet& m_set;
    std::unique_ptr<Document> m_doc;
    std::unique_ptr<CoastBuilder> m_coast;
    std::unique_ptr<TerrainSampler> m_land;
    std::unique_ptr<TerrainSampler> m_water;
    std::vector<ForeignTile> m_foreign;
    std::vector<int32_t> m_original;
    std::vector<std::vector<Change>> m_undo;
    std::vector<std::vector<Change>> m_redo;
    std::vector<Change> m_stroke;
    std::vector<uint8_t> m_touched;
    std::vector<int32_t> m_touched_cells;
    bool m_in_stroke{false};
    Rng m_rng;
    int32_t m_bounds[4]{0, 0, -1, -1};

    [[nodiscard]] const TerrainSampler& Sampler(bool land) const;
    void TouchCell(int32_t cell);

public:
    Editor(const TileSet& set, const Wrl& map, uint64_t seed);
    ~Editor();

    [[nodiscard]] int32_t Width() const;
    [[nodiscard]] int32_t Height() const;
    [[nodiscard]] const TileSet& GetTileSet() const { return m_set; }
    /* tile of a cell as a reference: >= 0 library tile, <= -2 a tile of the opened map, -1 outside */
    [[nodiscard]] int32_t TileAt(int32_t x, int32_t y) const;
    [[nodiscard]] const uint8_t* TilePixels(int32_t ref) const;
    [[nodiscard]] uint8_t TilePass(int32_t ref) const;
    [[nodiscard]] bool IsLand(int32_t x, int32_t y) const; /* all four corners land */

    void BeginStroke();
    /* the pencil footprint (size 1-6, even sizes extend right and down) at x, y; each cell is painted once a stroke */
    void PaintPencil(int32_t x, int32_t y, int32_t size, bool land);
    void PaintBox(int32_t x0, int32_t y0, int32_t x1, int32_t y1, bool land);
    /* the connected plain land or open water around x, y (or the area of identical tiles) */
    void PaintFill(int32_t x, int32_t y, bool land);
    [[nodiscard]] bool CanPlaceStamp(const Stamp& stamp, int32_t ox, int32_t oy) const;
    bool PlaceStamp(const Stamp& stamp, int32_t ox, int32_t oy);
    /* ends the stroke: pencil strokes are refined, then the coastline is fitted around the changed land when
     * \p coast. Returns the number of cells the coastline changed; *painted gets the cells the stroke changed.
     */
    int32_t EndStroke(bool coast, int32_t* painted = nullptr);
    /* cells changed by the last stroke, undo or redo: x0, y0, x1, y1 (x1 < x0 if none) */
    void GetChangedBounds(int32_t& x0, int32_t& y0, int32_t& x1, int32_t& y1) const;

    [[nodiscard]] bool CanUndo() const { return !m_undo.empty(); }
    [[nodiscard]] bool CanRedo() const { return !m_redo.empty(); }
    bool Undo();
    bool Redo();
    [[nodiscard]] bool IsChanged() const;

    /* the map for saving: tiles nobody uses dropped, minimap made from the tiles */
    [[nodiscard]] Wrl Build() const;
};

/* Makes a map. Returns false if the tile set has no plain land or water tiles. */
bool Generate(const TileSet& set, const Settings& settings, Wrl& out, Report& report);

/* Turns a title into a file name stem made of A-Z, 0-9 and underscores, like the originals ("CUSTOM_MAP" if empty). */
std::string FileStem(const std::string& title);

}  // namespace RandomMap

#endif /* RANDOMMAP_HPP */
