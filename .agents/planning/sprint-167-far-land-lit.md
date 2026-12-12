# Sprint 167: the far land lit as the near

The near world reads as real now (sprints 159–164: sun and sky light, shadows, canopy shade, AO, grain, drift).
Past it the far land is flat: the same `lightOn` (lighting.glsl), but given nothing. No shadow (`visible` 1), no
canopy (`covered` 0), lit at its vertices, its grain gone a few hundred blocks out. Since sprint 166 it's cheap and
smooth enough to spend on. The near world's light is the reference: where they meet, the far land is its
continuation, and a level's change shows nothing.

First, a bug the developer sees on plain snow, near: bands, sharp steps of light and dark across a slope, and dark
blotches in the open, since the moiré fix of 3 Dec (ground_march's `litNormal`: a slope's light from the whole
nodes' heights, blended).

## What the far land lacks, and how each stays cheap

Most of it is the shape of the land: it changes only when a tile's rebuilt, so it's worked out on the tile's
worker, once, and the shader reads a texel. Only what moves with the sun or the eye is worked out in a frame.

| Effect | Near | Far, cheaply |
|---|---|---|
| Light by slope | per pixel, the node's slope | per pixel from the smooth tile's corners' normals (now per vertex: a coarse cell's whole slope is one gradient) |
| Sky light, ambient occlusion | the column's light, AO | baked per corner on the worker: how much sky a corner sees from the heightfield round it (valleys, gullies darker) |
| Shadows from terrain | shadow map | **horizon map**: per corner, the land's horizon angle in 8 directions, baked once (it doesn't change with the sun); a pixel's sun is hidden when the sun's lower than the horizon its way. A mountain shades its valley at dusk, for one texel read |
| Shadows from forests | shadow map of the crowns | canopy cover (`covered`) from the tile's crown share, as the near ground under trees; its crowns' tops lit, their sides darker |
| Grain, colour variation | textures, drift | drift and per-cell tint carried as far as they read; grain faded by footprint (it already is) |
| Haze | fog | kept; checked against the near world's at the seam |

**LOD of effects:** each fades with what a pixel covers. A horizon map reaches as far as the tile's surroundings were
sampled; past a cell's few pixels the grain's mean is the colour; the shadow map stays the near world's. Nothing new
runs per tile per frame on the CPU (it's still ~1.7 µs a tile to draw: batching tiles is sprint 166's next step,
and drawing the far land into a shadow map waits on it).

**What's hard:**
- **The horizon past a tile's edge.** A mountain in the next tile shades this one. The worker samples the land round
  the tile at a coarser level (the tiles' own levels nest: the parent's heights are a quarter's cost), out to a few
  tiles. Cost on the worker is the risk; measured first.
- **The seam with the near world.** Its shadows are a shadow map, the far's a horizon: at the edge the two disagree
  in a band. The horizon map can also feed the near ground past the shadow map's reach, so both use one rule there.
- **Forests.** The far crowns are a cell's boxes, flat-coloured, and from above (the developer's picture) a forest
  reads as scattered planks. Crowns lit by their tops and sides, and the ground under them shaded, as the near.
- **Boxes still at level 0.** They keep their faces' light; the new terms apply to them too, from their cell.

## Plan

0. **The snow's bands.** Reproduce headless on a plain snow slope (`bun shots:look`, the developer's world).
   Suspects: each node's slope from whole sixteenths (a gentle slope's node-to-node steps 3, 4, 3: its light
   steps with them; blended linearly between node middles it still kinks); slopes one-sided at a block's edge (a
   line every 16 nodes); the dark blotches perhaps the shadow map on open ground. Find which by turning each off;
   fix so a smooth slope is evenly lit, without bringing the moiré back.
1. **Per-pixel light on the far land.** Normals interpolated, lit in the fragment as the near is (`lightOn` per
   pixel), so a slope's light runs across a coarse cell.
2. **Sky and AO baked.** Per corner on the worker, from the tile's heights and its ring; in the SMOOTH texel's spare
   room (or a second row). `lightOn`'s sky term by it.
3. **Horizon shadows.** 8 directions per corner, the land round the tile sampled at coarser levels; the fragment
   takes the sun's azimuth and elevation; soft by the angle. Measure the worker's cost and the look at dusk.
4. **Forests from afar.** Canopy cover on the ground (`covered`), the crowns' sides and tops lit.
5. **The seam.** The near world's edge against the far land's at morning, noon, dusk: pictures, and a check of their
   mean light either side.
6. **Checks.** `bun shots:look` at several times of day, GPU and CPU timings beside sprint 166's; `bun run test
   far`; the worker's build time per tile.

Later: far tiles drawn into one coarse shadow cascade, once tiles are batched (sprint 166's next).

## Log

**11 Dec.**
- **0. The bands.** Everywhere, not only snow (the developer): snow shows it without plants. Headless on the look's
  meadow: not the shadow map (the same without it), not the column's light texel; the slope `litNormal` lights by.
  Painting each node's height step: flat everywhere, then a whole block at contour lines. The slope came from each
  node's level-4 column, rounded to its voxel, a whole node: a gentle slope read as terraces, lit flat, then 45° for
  a node at each step, blended to a band with a hard edge at the riser. Each node's mean top of its finest columns
  now rides in the NODE_MOST texel's spare channel (`march::MEAN_STEPS`: a sixteenth's sixteenths), and the slope's
  from that: the meadow evenly lit, its real rises showing. (Tried first and dropped: leaving out neighbours a
  step away; with rounded heights every neighbour is one.) Engine modules green.
- **1. Per-pixel light.** The far shader's `lightOn` moved from vertex to fragment (`varNormal`); the vertex
  still eases its normal to the eye's up near the near world. A smooth tile's slope now shades across its cells.
- **2. Sky light.** `far/tiles/smooth.{h,cpp}` (a bag, on the tile's worker): each smooth corner is now two texels,
  the second its horizon (8 ways, a byte each, 3 to a float) and openness (the land round it over its own slope,
  REACH 16 cells, in the tile). `Boxes::upload` copies them (its `smoothed` moved there); FACES 154 → 177. `varOpen`
  feeds `lightOn`'s open. Valleys a little softer; subtle, as it should be.
- **3. Horizon shadows.** `sunOver` in the far vertex: the star against the corner's horizon its way (between the
  two ways either side, the tile's i and j from its corners), eased ±2°, into `lightOn`'s visible. Seen A/B at
  6800: ridges throw shadows across the ground behind them. Limit: the horizon's looked for only within the tile
  (a tile's edge is open), so a mountain in the next tile shades nothing; the next step if it shows.
  Cost: relief and texels 0.94 ms a tile made, on a worker (the mesh is ~2 ms). Far tests 10/10, modules 110/110.
- **0b. The block edges** (the developer: "splits between large square segments", on snow). The slope's blend
  reached a node past the block and got none, the last half node at every block edge drifting flat. The node means
  now sit in their own grid (`march::MEAN_AT`, the block and two nodes round it, read from the neighbours' ground by
  `Builder::meanTop`), so every slope's a central difference and the same either side of an edge. Seen gone on the
  meadow.
- **4. Forests from afar.** `paintedPlants`' spare third float is each cell's crown voxels' span over its ground
  (`CROWN_SPAN`). The far fragment's `crownsOver`: its ground under crowns covered from the sky (`covered`, blended
  between cells), and in their shadow where the star's ray through it, tried at five heights, meets a crown
  (`varSun`, the star in the tile's frame, from the vertex's `sunInTile`). Painted plants lit by their ground's
  light (were flat daylight: no slope, no shadow). A crown's voxels each ±12% (`plant_faces`' `shade`), and a smooth
  tile's crowns in its land's shadow (their cell's corner's horizon). Checked by a debug paint at the look's spot
  (cover under each tree, its shadow one way, away from the sun); no forest found to look at headless (the
  developer's own spot is the snow mountain). Far tests 10/10, modules 110/110.
