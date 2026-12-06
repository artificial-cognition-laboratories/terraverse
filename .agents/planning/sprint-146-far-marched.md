# Sprint 146: the far view, marched

The near ground is ray-marched on the GPU since sprint 135 (`render/map/march`, `ground_march`): each
pixel steps across a block's column heights and picks its own level by `voxel_pixels`. It's fast and
reads smooth. The far view is still CPU-built box meshes (`views/game/far`): a tile's cells sampled,
its trees stood, a top and up to four walls a cell meshed, uploaded a few a frame. So it's slow to
gain detail as you close in, its terraces read blocky and twice as tall, its walls show soil bands
the smoothed near ground never does, and the seam with the near world is plain to see.

**Goal:** the far view on the near ground's bar. A far tile is a heightmap, marched by the same rule,
so near and far are one ladder on screen and the seam goes.

## Decisions

- The far view makes its own heightmaps from terragen columns, as it samples them now. The near
  `Field` comes from loaded blocks (the client's, made on mesh threads), so it can't serve the far.
  What's shared is the method: the layout of levels, and the shader's stepping.
- A far cell: its height over a base per tile (16-bit sixteenths can't span a mountain), its colour
  from the palette (tiles are under a pixel out there), its light (the sun, or what water lets
  through). Levels by halving, so each pixel picks its own.
- Heights go through the near ground's smoothing (a call into it, never a copy), so slopes meet at
  the hand-over.
- The quadtree, budget and workers stay; what a tile carries changes from a mesh to a texture.
- Trees stay voxel meshes over the marched land this sprint; making them one model across levels is
  its own pass later.
- The Planetarium draws the far meshes too: it keeps the mesh path until it's moved.
- Behind a setting until it's at least as good everywhere, then the meshes go.

## Phases

1. **Split `far/tiles/tiles.cpp`** (767 lines, limit ~400) into leaves before building on it:
   choosing tiles, installing them, letting them go.
2. **The far heightmap:** a leaf making a tile's cells (height over its base, colour, light, every
   level) from the columns the generator already gives, on the workers. Unit-tested against the
   columns.
3. **The shader:** `ground_march`'s stepping shared with a far sibling (a tile 64 cells across, placed
   on its chart, water seen through, the near world cut out, fog, daylight, the far view's depth
   range). Drawn beside the meshes behind a setting, compared in game.
4. **One ground:** the near smoothing applied to far heights, and a check that the two meet at the
   seam (heights and colours either side of it).
5. **Switch over:** marched far land by default, trees on meshes over it; the far land's meshing
   (walls, skirts, topsoil colours) removed; TestFar, `check:far` and TestFarPass on the new path.

## Not this sprint

Trees as one model across levels; the Planetarium on the march; near-world loading speed.

## Log

- **Phase 1 done.** `tiles.cpp` (767 lines) split: `Held` (the tiles built and held on the card: taken,
  painted, uploaded, let go; 393), `Choice` (which tiles an eye sees, and what to build; 301), `Places`
  (each tile's middle, kept), `Key`, `Eye` (its own header); `Tiles` wires them and runs a frame (155).
  Its public surface is unchanged. TestFar, TestFarPalette, TestPlanetarium pass. check:far fails on
  one world, on code the split didn't touch (its probe doesn't use Tiles; not rerun on the old code): the averaged crowns cover 7578
  columns where the stamped trees cover 6188, 22% against a 20% limit. The tree mismatch; the later
  tree pass.
- **Phase 2 done.** `land/relief`: a built tile as heights, top and side colours at six levels (32 cells to 1), laid
  out as the near Field's; coarser levels the mean of four rounded to their voxel; water at its own level; a rim of
  the neighbours past each edge. TestFarRelief: the layout, every finest cell against its column, coarser on their
  voxel grid.
- **Phase 3 (B, chosen over a ray march: the planet's curve, rays across tiles, grazing rays' cost).** The land stood
  as boxes on the GPU behind `far_view_boxes` (off; on rejoin). `Tiling::corners`: each cell corner's place and its
  up (the atlas's rows are rounded: up isn't toward the centre; TestFarRelief holds it to the mesh's bending, 0.0007
  blocks). `tiles/boxes`: a tile's relief and corners as two textures, held with the tile; one shared buffer of
  32² boxes (top, walls, skirts) every tile's drawn with; `far_globe_shader` stands them (`farBoxes`) and draws the
  mesh's plants only after (`farPlantsOnly`). The workers make reliefs only with boxes on. (A run that took 13× as long, blamed on
  making them always, was more likely the tile cache rebuilding: it's keyed by the far sources' hash, so every
  change to them starts it cold. A warm rerun is the measure.) `view.cpp` was 469 lines: its draw state and uniforms moved to
  `draw_state`. Not yet seen in a window. Meshes are still built beside the boxes (phase 5 drops them).
- **view.cpp split** (469 → 375): its draw state and uniforms to `draw_state`, where the near world ends (`openFrom`,
  `nearShare`) to the `edge` bag.
- **Phase 5 done (before 4, at the user's word).** The game's far land is boxes only: no setting, its workers mesh a
  tile's plants alone (`plantMesh`) and make its relief and corners; a tile's bounds for culling are its boxes'
  (`Boxes::box`). The Planetarium and the sky keep whole meshes (their Tiles have no boxes), so the mesh path stays
  for them; TestFar and TestFarPass still test it. Phase 4 (the near smoothing on far heights, the seam check) is
  still to do. To watch in game: region seams (a mesh's cell reached half a cell across one, a box doesn't),
  tile edges between levels (skirts), the under-pass in the near world's cracks.
- **Phase 4 done.** A far cell keeps its column's rise (the world model's sixteenth, `terra::Column::rise`; the
  tile cache keeps it). A tile of blocks' tops are the near ground's: each corner by `ground::corner` (the near
  world's own call), the mean of the field through them; a coarser tile's corners the plain mean of the four cells
  there. Tops stand on block faces (a block's y + ½), where the near ground's do; they were at block middles, half a
  block low. TestFarRelief's seam test builds the near ground's own Top from those corners and coarsens it to a node
  as the near Field does: 4127 of 4144 finest tops the same, 17 a block off (the field's mean rounded the other way).
  Colours aren't held there (the near world's are its tiles').
- **Far trees' colour (after the sprint, from the planetarium).** A coarse plant voxel was wood wherever a run of it
  went through, so a crown's branches made its voxels brown at levels 1 to 3 (most at 3, the coarsest stamped). Now
  wood only where the crowns' leaves don't outnumber it (undergrowth never counts against it; at a block across the
  world's block, wood always). Trunks 100% in check:far; its one failure is the crown cover it had before.
  Confirmed in game.
- **Block textures on far cells: tried and taken out.** Sampling the near ground's tile array (its layer by the
  block, grain as texel over mean) gave grass a see-through overlay's black and blue (palette-coloured blocks pass a
  definition's test, not a node's), neon tints, and with it in, a freeze and the GPU's state wrecked (shards; the
  near ground holed too). Not proven the cause; removed. A tile's colours stay folded into its shape texture (one
  texture a tile). The proper way, later: the palette bakes the far view's own small textures, tinted and opaque,
  in an array of its own.
- **Each far cell a touch lighter or darker**, as the near ground's columns (`ground_voxel_tint`, its own hash and
  fade: full from 4 px a cell, none under 1.5), keyed by the cell's place on its level's grid so it runs on across
  tiles.
- **The far view's own grain** (`far/grain`): each block's top and side texture read once as the near world draws it
  (its overlay over it), baked as its texels' brightness over its mean (16², grey, halved), a layer each of an array
  the far view owns, mipmapped. The shader multiplies a cell's colour by it, so the colour (and tint) stays the
  palette's; a see-through texel is 1. A cell's layers ride in its shape texel's alpha (finest level only).
