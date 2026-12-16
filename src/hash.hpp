/* Copyright (c) 2021 M.A.X. Port Team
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

#ifndef HASH_HPP
#define HASH_HPP

#include <deque>
#include <functional>
#include <vector>

#include "unitinfo.hpp"

class MapHashObject;

/* one unit on one square of the map hash */
struct MapHashEntry {
    uint16_t grid_x;
    uint16_t grid_y;
    SmartPointer<UnitInfo> unit;
};

class MapHash {
    uint16_t hash_size;
    uint16_t x_shift;
    SmartList<MapHashObject>* entry;

    void Init(uint16_t size);
    void AddEx(UnitInfo* unit, uint16_t grid_x, uint16_t grid_y, bool mode);
    void RemoveEx(UnitInfo* unit, uint16_t grid_x, uint16_t grid_y);

public:
    MapHash(uint16_t hash_size);
    ~MapHash();

    // clears the hash and sizes it for the map
    void SetMapSize(const Point& map_size);
    void Add(UnitInfo* unit, bool mode = false);
    void Remove(UnitInfo* unit);
    /* removes one entry of \p unit from the square, whatever the position of the unit says */
    void RemoveAt(UnitInfo* unit, uint16_t grid_x, uint16_t grid_y);
    /* every unit on every square, for consistency checks */
    [[nodiscard]] std::vector<MapHashEntry> GetEntries();
    void Clear();

    void FileLoad(SmartFileReader& file);
    void FileSave(SmartFileWriter& file);

    SmartList<UnitInfo>* operator[](const Point& key);
};

/* Item 297: while a MapHashIgnore lives, MapHash::operator[] leaves out the units it matches, so a site or path check
 * can see the map as if they were not there without taking them out of the map and putting them back (which broke the
 * map when two such steps were nested, bug reports 063/064). The map itself is never changed; lookups made inside the
 * scope get lists of their own, kept until the last scope ends. Scopes nest: a unit is left out when any of them
 * matches it. Only for checks: code inside the scope that adds or removes units works on the map as usual.
 */
class MapHashIgnore {
public:
    using Predicate = std::function<bool(const UnitInfo&)>;

    explicit MapHashIgnore(Predicate predicate);
    /* leaves out these units (null pointers are allowed and ignored) */
    MapHashIgnore(std::initializer_list<const UnitInfo*> units);
    ~MapHashIgnore();

    MapHashIgnore(const MapHashIgnore&) = delete;
    MapHashIgnore& operator=(const MapHashIgnore&) = delete;

    /* true while any scope is active */
    [[nodiscard]] static bool IsActive();
    /* true when an active scope leaves out \p unit */
    [[nodiscard]] static bool IsIgnored(const UnitInfo& unit);
};

class UnitHash {
    uint16_t hash_size;
    SmartList<UnitInfo>* list;

public:
    UnitHash(uint16_t hash_size);
    ~UnitHash();

    void PushBack(UnitInfo* unit);
    void Remove(UnitInfo* unit);
    void Clear();

    void FileLoad(SmartFileReader& file);
    void FileSave(SmartFileWriter& file);

    UnitInfo* operator[](const uint32_t& key);
};

extern UnitHash Hash_UnitHash;
extern MapHash Hash_MapHash;

void SmartList_UnitInfo_FileLoad(SmartList<UnitInfo>& list, SmartFileReader& file);
void SmartList_UnitInfo_FileSave(SmartList<UnitInfo>& list, SmartFileWriter& file);

#endif /* HASH_HPP */
