# Sprint 168: far trees as the near's

The far land is lit now (sprint 167), but its trees don't read as trees (the developer, 11 Dec: "not much shading,
all blocks are unicolor, many blocks blending together, barely recognisable as a tree"). Seen from above a forest's a
carpet of grey-green cubes; the near world's beside it is separate crowns, teal, purple, in flower, with ground
between. The far view should be the near world, further away: the same trees, as coarse as a pixel needs.

## Why, as the code stands

1. **Crowns swell and merge.** A tile at level k stamps its trees into voxels 2ᵏ blocks across (`far/land/stands.cpp`);
   one's solid where leaves fill a quarter of it (`Stands::FILL`). Every crown grows to the grid, its gaps fill, and
   crowns side by side touch and fuse.
2. **Detail falls early.** A tile's plants are its land's level, chosen by the land's pixels (`far_voxel_pixels`,
   `voxel_pixels`: sharpness). Turned down for frame rate, the trees past the near world are 2–4 block voxels where
   a block is still several pixels.
3. **One tint, not the near's look.** A voxel's colour is its species' leaf colour (`shape.leaf`), the last stamped
   into it. The near colours each part its own (leaf, vein, bloom, fruit): the far crowns lost their blossom.
4. **(Later: sprint 169)** Light as foliage (wrap, through), corner occlusion inside a crown, self-shadow, leaf
   grain. Not here: shape and colour first, so the light's judged on the right trees.

## Plan

1. **Near against far, measured.** One spot, the same trees drawn twice: by the near world, and by the far view (a
   short `viewing_range`, the far land drawn from the eye's feet). A sheet side by side, and per region the mean colour
   and its spread (`bun shots:pair`). Every step after is judged on it.
2. **Colour.** Each plant's crown colour as the near draws it: each part its own colour (the near's plants are
   untextured: a quad's its part's, `flora::colourOf`), its flowers by their share. A coarse voxel's colour the mean of what fills it, by count, not the last stamped.
3. **Shape.** A coarse voxel's a crown's only where leaves fill most of it, so crowns keep their gaps and outlines;
   and a tile's plants a level finer than its land, so a tree's voxels are a block or two where a block's still a few
   pixels. Measured: mesh size, worker time, frame time, against sprint 166's.
4. **Checks.** The pair at the wood's edge and the developer's forest; `bun run test far`; the engine's modules.

## Log

**11 Dec.**
- **1. `bun shots:pair`** (`tests/checks/look/pair.ts`): the look twice, `viewing_range` NEAR then FAR, a sheet side
  by side, each view's regions' mean colour, saturation and luma spread near → far. On the meadow world (granite_mid:
  the TF27 spawn's near hills never finish meshing headless, 300+ blocks held for neighbours, and a seam's jumble
  there). Not a test anyone gates on: a measure.
- **Its first finding wasn't the trees: the far land was lit facing the wrong way.** Ground ~40% darker than the
  near beside it (#839967 → #49573a), the same colour unlit (141 vs 141), its light 0.57 of the near's. Every far
  normal (boxes', smooth corners', meshes') is the planet's frame, and a tile's drawn by `AtlasView::place`, the
  planet's frame turned into the eye's grid; `sunWay` is the scene's. The far shader lit the unturned normal: right
  only where the two frames agree. Now `mWorld` turns every normal (and `faceUp`), and the sun's turned back into the
  planet's frame for the horizon and crowns (`sunInTile`). After: near and far within a point or two in every region.
  Likely most of "the far view has not much shading". Sprint 167's shadows and sky were judged on it lit wrong.
- **2. Colour.** A far plant voxel was its kind's leaf colour, the last stamped. Now `Stands::Shape` keeps each
  voxel's flora part and the plant's colours (`flora::colourOf`, as the near's catalogue colours a quad), a merged
  reference shape its leaf by tone, and a voxel's colour is the mean of what fills it, each by how much. Shapes kept
  as FSH3; FAR_FORMAT 7, TestFarFormat pinned anew. The far shrubs now carry their red berries and orange blossom.
- **3. Shape.** At the wood's edge the far forest is level 0 (`far_view_debug_levels`: red): its voxels are the near's
  own, a block. What made it a carpet was light: the near's crowns are flora's shade (`Quad::shade`, each corner by the
  plant over it: lit tops, dark hearts and undersides), the far's flat. Now each far plant face's corner is shaded by
  the tile's plant voxels over it, flora's rule and tuning (`plant_faces`' `Shade`). Crowns read one by one. Tile
  builds ~+20% on the workers (one run, 766 → 911 ms over 61 tiles); GPU the same.
  Not done: coarse voxels (level ≥ 1) still swell (`FILL`), and plants a level finer than their land; to weigh after
  the developer's look, at their sharpness.
- Far tests 10/10, engine modules 110/110.
- **The developer's look** (in game, 11 Dec): "very nice", "much better than it was"; left: a stepwise change between
  levels, pixelated further out, and "at a certain point we lose all colour in some lods". That point's level 3, past
  `STAMPED`: the averaged canopy (`Kinds`), its colour each kind's leaf alone (no blossom) and the kinds' mean (a
  purple, a teal and a green averaged grey). Now a kind's colour is its crown's from above (`Footprint::seen`: its
  columns' top voxels by tone, in each tree's own colours, `Stands::seenColour`), and a mix keeps its main kinds
  (`Kinds::Mix::kinds`, four) so a canopy column's one of them by its roll (`pick`), never their mean. Seen headless
  at `voxel_pixels` 48 (level 3 over the wood): cubes of several greens and a kind in bloom. Format 7 re-pinned (not
  shipped). Far tests, engine modules green.
