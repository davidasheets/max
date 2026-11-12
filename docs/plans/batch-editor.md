# Batch Editor: edit maps in the game (follow-up to item 38)

Status: DONE 2026-11-12 (see ROADMAP Done table). Built as planned except: Edit is a button under the planet
(40,288) per David, colors are mapped to the menu palette (no palette swap), status separators ' | '.
Original status: PLAN. Decisions so far (2026-11-12):
- Tools in the first version: land / water brush with automatic coastlines, pencil sizes, rectangle, flood fill,
  undo / redo, and rock / feature group stamps with a thumbnail strip plus a Random switch (1.4). Not in v1: single
  tiles from the library, terrain override.
- Opened from the Random Map screen (Edit button). "Any custom map" comes in through an Open button on the same
  screen (see 2.1), not through a new button on the Custom Maps screen.
- An edited custom map is saved as a new copy by default ("<title> (edited)"); replacing the original file is
  possible but asks first, because saved games find their map by its contents.
- Plan first, then build; test in the harness.

## 1. What the player sees

### 1.1 Random Map screen changes (src/randommapmenu.cpp)

The screen keeps one *current map*: either generated from the options (as today) or opened from the custom maps.

| Button / slot | Today | New |
|---|---|---|
| 132,438 (free) | - | **Open** (MNUBTN4U): custom map picker (2.1); the picked map becomes the current map |
| 243,438 | New Map | New Map (unchanged: back to generating, new seed) |
| preview panel (392,44-592,244) | preview | preview; **click it = Edit** as well |
| new button | - | **Edit**: there is no free bottom slot, so the preview panel is the Edit button and the info panel's last line says "Click the preview to edit" (dd key). Keyboard: E |

- After an edit or an Open, the option rows are drawn disabled (the map no longer comes from them) and the info
  panel shows "Edited" / "Opened: FILE.WRL". Changing any option (or New Map) asks first when there are unsaved
  edits: "Discard your changes to the map?" (OKCancelMenu_Menu); OK regenerates from the options.
- Tile set row: an opened map whose palette matches no tile set shows "(none)" and Edit says it cannot be edited
  ("This map's colors do not match an original tile set, so the brushes cannot paint on it.").
- Name: Open fills "<title> (edited)", still editable. Done saves as today (never overwrites) unless the name was
  changed back to exactly the opened map's title: then it asks "Replace FILE.WRL? Saved games on the old map will not
  load any more." OK writes over the file (and its .json, keeping extra keys like translations), Cancel goes back.
- The json sidecar of an edited map keeps the generator block only if the map was generated here, plus
  `"edited": true`.

### 1.2 Map Editor screen (new src/mapeditormenu.cpp)

Same background and stone cover as the Custom Maps / Random Map screens, but the cover and a black map view take
the whole right side:

```
 x:0          178                                                         630
 +------------+------------------------------------------------------------+
 | [title]    |  MAP VIEW 186,36 - 630,412  (444 x 376 px; title box above) |
 | name field |   tiles at 8 / 16 / 32 / 64 px, brush outline in white     |
 | minimap    |                                                            |
 | 15,87-     |                                                            |
 | 165,236    |                                                            |
 | [-] [+]    |  (zoom arrows reuse 60,248 / 92,248)                       |
 | TOOLS      |                                                            |
 | 16,284-    +------------------------------------------------------------+
 | 165,412    |  status line 186,418-630,432: cell x,y, terrain, message   |
 +------------+------------------------------------------------------------+
   [Undo 132] [Redo 243] [Cancel 354] [? 465] [Done 514]
```

- Title "Map Editor" in the usual title box (230,6-410,26); the map view starts below it at y 36. Check the stone frame of PLANETSE at x 600-630 in the harness; if the
  picture has a frame there, the view ends at 600.
- Minimap (15,87-165,236): the whole map scaled (CustomMaps_DrawMinimapData), a white rectangle for the visible
  part; click or drag in it to move the view.
- Tools panel (black, 16,284-165,412), text rows like the Random Map options (`<` value `>` or clickable words,
  selected one boxed):
  - Brush: Land | Water | Rocks
  - Tool: Pencil | Box | Fill
  - Size: < 1 > (1-6; even sizes extend right and down from the cursor, like the Python editor). With the Rocks
    brush this row is the group filter: All, 1x1, 1x2, 2x2, 1x3, 2x3, 3x3, Larger (stamps.size_category)
  - Random: On | Off (Rocks brush only, see 1.4); the Tool row is greyed with Rocks (a click places one group)
  - Coast: On | Off (automatic coastlines after each stroke; default On)
- Keys: L / W brush, P / B / F tool, [ and ] size, + / - zoom, arrows and the mouse wheel scroll (Shift+wheel
  sideways), Ctrl+Z / Ctrl+Y undo / redo, Escape = Cancel, Return = Done, ? help.
- Mouse in the view: left drag paints (Pencil: cells along the mouse path, Bresenham between samples; Box: outline
  while dragging, fill on release; Fill: click). Right drag pans. The brush outline follows the cursor.
- Status line: "x 34, y 77: land" (terrain of the tile under the cursor) and after a stroke "Painted 42 cells,
  coastline adjusted on 18".
- Done returns the edited map to the Random Map screen (preview and info updated, "Edited"); Cancel asks
  "Discard your changes?" when there are any, then returns without them.

### 1.4 Rock / feature groups (stamps)

Decided 2026-11-12: thumbnail strip (option 2 of the options looked at) plus the Random switch of option 1.

- Data: TileSet::Stamps() as the generator uses them (Green 130, Crater 118, Desert 25 / 35, Snow 17 / 22 groups;
  most are larger than 3x3, up to 8x8). Cells use MajorityIndex like the generator and the Python editor.
- Strip: while the Rocks brush is selected, a black strip covers the bottom of the map view, 186,340-630,412
  (444 x 72; the view above it shrinks to 186,36-630,334). Six 64 px thumbnails (each group scaled to fit, tile size
  = min(32, 64 / max(width, height)), drawn over black so the outline is visible), `<` and `>` at the ends page through
  the groups of the current filter, a page counter "7-12 of 82" under them in small text if it fits, else in the status
  line. Click a thumbnail to pick it (red box). Mouse wheel over the strip pages. The order is the stamps order
  (size, cells, then most used first).
- Thumbnails are made once per tile set and filter (scale the 64x64 tile pixels like the view's scaled tiles) and
  kept until the screen closes.
- Placing: the cursor outline is the group's exact cell shape (not a box), centred like stamp_origin
  (x - (w-1)/2, y - (h-1)/2). Left click places it as one stroke (Undo removes the whole group). Every cell must be
  inside the map and plain land (corner pattern all land, pass value land or blocked); otherwise the outline is red
  and the click does nothing (status line: "Rocks only go on land."). No automatic coastline runs after a group.
  Dragging does not repeat placements (one per click).
- Random On: after each placement the next group is drawn at random from the current filter, weighted by sqrt(count)
  like the generator's _place_blockers; the strip pages to it and boxes it; R draws another without placing. Random
  Off keeps the picked group.
- Removing rocks: paint with the Land brush (plain land over them); no separate eraser.
- Keys: K selects the Rocks brush (R is "another random group"), `<` / `>` (comma / period) page the strip.
- Core (2.2): `Document::PlaceStamp(const Stamp&, int32_t ox, int32_t oy)` (one stroke) and
  `bool Document::CanPlaceStamp(const Stamp&, ox, oy)`; `TileSet::StampCategory(i)`; tests: placing on land paints
  exactly the stamp cells with the majority tiles, placing over water is refused, undo restores.
- Help hot spots: the strip, the filter row, the Random row. Settings: `map_editor_stamp_filter` (All),
  `map_editor_stamp_random` (1).
- Effort: about a third on top of the editor; most of it is the strip drawing / paging and the shaped outline.

### 1.3 Colors

The view shows the map in its own colors: on entering, copy palette entries 64-159 of the map into the system
palette exactly as World does (src/world.cpp ~353: `WindowManager_ColorPalette[i] = palette[i] / 4` then
`Color_SetSystemPaletteEntry`), and restore the saved 64-159 entries when the screen closes. The UI ranges are the
same in all original palettes, so buttons and text keep their colors. Water color cycling: not in v1 (static water).
If the palette swap gives trouble in the menu, fall back to Color_MapColor per tile (like the minimap).

## 2. Code

### 2.1 Open: pick a custom map

`CustomMapMenu_Menu` gets a picker mode (`CustomMapMenu_Pick(int32_t& world)`): the same list without the Generate
button, Done = pick. The Random Map screen loads the picked file (RandomMap::Wrl::Parse) and finds the tile set with
the same palette (Library::FindByPalette, new).

### 2.2 Editing core (src/mapedit.cpp/.hpp, no game dependencies, unit tested)

Port of mapeditor/document.py, the stroke part of maxmapedit.py and the region form of coast.py. Builds on
src/randommap.* (TileSet, TerrainSampler, CoastBuilder, Rng), which move the needed classes into the header or a
small internal header (randommap_internal.hpp) so mapedit.cpp can use them.

```cpp
class MapEdit::Document {
  Document(Wrl map, const TileSet* set);           // set may be null: view only
  int32_t Width(), Height();
  int32_t TileAt(x, y);                            // map tile index
  int32_t LibraryIndex(map_tile);                  // cached; -1 for tiles that are not in the tile set
  // strokes
  void BeginStroke(); void EndStroke(bool auto_coast, std::string* message);
  void PaintTerrain(x, y, Brush brush, Rng&);      // LAND / WATER sampler, majority index, like paint_terrain
  void PaintCells(cells, brush, Rng&, sweeps = 3); // fill_terrain: paint, then refine sweeps
  std::vector<Point> PencilCells(x, y, size);
  std::vector<Point> FloodCells(x, y);             // flood_cells(by_class=True): spreads over all plain land or
                                                   // all open water when the clicked cell is one, else same tile
  bool Undo(); bool Redo(); bool CanUndo(); bool CanRedo(); bool Changed();
  Wrl BuildOutput();                               // compact unused tiles, regenerate minimap (tile colors)
  Rect LastStrokeBounds();                         // for redraw
};
```

- Tiles: the document's Wrl keeps its own tile list; painting a library tile appends it if missing
  (`add_tile`: same pixels and pass value -> reuse), minimap color from the library tile or AverageColorIndex.
- Undo / redo: list of strokes, each a vector of (cell, old tile, new tile); the automatic coastline of a stroke is
  part of the same stroke (EndStroke runs it before pushing). Limit 100 strokes.
- Automatic coastline after a stroke (maxmapedit.finish_stroke + document.stroke_neighbourhood): the cells whose
  land/water corner pattern changed, plus their neighbours (radius 1), clipped to the stroke bounds grown by 1;
  then CoastBuilder::Build on that rectangle with only those cells as the region.
- CoastBuilder::Build gets the region form of coast.py `build(x0, y0, x1, y1, cells)`:
  - `is_land` outside the region reads the map as it is; targets only for region cells; the saddle fix only turns
    region cells into land;
  - variables: as in coast.py (keep plain land / water with the right pattern, keep an existing coast tile with the
    right pattern that already fits its neighbours, `_fits`);
  - neighbours that are not in the tile set (custom tiles) use their pixel shape for the edge cost (no "placed next
    to each other in the originals" shortcut): TileShape from the map's own pixels, cached per map tile;
  - the whole-map form used by the generator stays as it is (same results for the same seed: the generator test
    must still pass).
- Rng for brushes: one Rng per document seeded from SDL_rand at open (not the game RNG).
- Tests (test/mapedit.cpp, MAX_DATA like the generator test):
  open GREEN_2, paint a 6x6 land block into open water, EndStroke with coast: no cell has a saddle pattern, every
  changed cell is inside the grown stroke bounds, Undo restores the original tile map exactly, Redo re-applies it;
  BuildOutput of an unchanged original equals the original bytes after Parse/Serialize; flood fill on open water
  covers the whole connected sea.

### 2.3 Screen (src/mapeditormenu.cpp/.hpp)

`bool MapEditorMenu_Menu(MapEdit::Document& doc)` (true = Done with changes).
- View rendering: a scaled copy of every map tile per zoom level, made on demand
  (`cscale` of the 64x64 tile to 8/16/32 px, 64 = as is); draw the visible cells into the window buffer, then the
  brush outline / box outline with draw_box; only redraw the cells of a stroke while painting (stroke bounds) and the
  whole view on scroll / zoom / undo.
- Input loop like CustomMapMenu::Run, plus polling `mouse_get_position` / `mouse_get_buttons` every pass while a
  button is down inside the view (GNW gives no drag events for an area without a button). The view itself is one
  invisible Button for the press, polling does the rest.
- Settings (section RANDOM_MAP): `map_editor_zoom` (16), `map_editor_brush` (land), `map_editor_size` (1),
  `map_editor_coast` (1); `map_editor_button` (1) hides Open and the click-to-edit (design rule: every new UI element
  can be switched off).
- Help: `MAP_EDITOR_SETUP` in help.json (title, name, minimap, zoom arrows, tools panel, view, status, Undo, Redo,
  Cancel, Done, ?) and new hot spots on RANDOM_MAP_SETUP for Open and the preview (= Edit).
- Language keys from **dd37** on (check each with grep, dd95 exists).
- README: "Editing maps" paragraph under Random maps; mapeditor README: the game has a basic editor, the Python one
  has more tools (groups, single tiles, terrain override).

## 3. Work split and order

| Step | What | Who |
|---|---|---|
| E1 | 2.2 editing core + region coast + stamp placement + tests | Opus (algorithm port, same as the generator) |
| E2 | 2.3 Map Editor screen incl. the stamp strip (1.4) | Sonnet with this plan + the E1 header, or Opus |
| E3 | 1.1 Random Map screen: Open (2.1), Edit, discard prompts, replace prompt, json | same as E2 |
| E4 | harness tests (below), help/README, deliver | Opus |

## 4. Harness tests

1. Random Map > generate > click preview: editor opens with the map, colors right (compare a crop with the game's
   map view of the same file after landing), zoom 8/16/32/64, scroll by keys / wheel / minimap.
2. Land brush size 3 drag across open water: island with coastline, no hard edges; Undo removes island and coast in
   one step; Redo brings it back.
3. Water brush Box over land: lake with shore; Fill on the sea with Land: all connected sea becomes land.
3b. Rocks: strip shows Green groups, filter 2x2 pages correctly, pick one and place it on land (outline matches,
   one Undo removes it), red outline and no placement over water; Random On places a different group each click;
   Land brush paints over a group.
4. Done > preview shows the edit, "Edited"; change an option > discard prompt; Cancel keeps the edit.
5. Open TWIN_ISLES_2 (custom), edit, Done, Done: saved as TWIN_ISLES_2_EDITED.WRL, original untouched (sha256);
   rename to the original title > replace prompt > OK replaces.
6. Land and play turn 1 on the edited map; load a save made on it.
7. 256 x 256 map: painting and redraw stay responsive in the debug build (note timings).
8. `map_editor_button` 0: no Open, preview click does nothing.

## 5. Open questions for David

- Edit button placement: the preview doubles as the Edit button because the bottom row is full (Open takes the free
  slot at 132). Alternative: Open in the free slot and Edit replacing New Map while a map is opened/edited.
- Is static water (no color cycling) in the editor view fine for v1?
