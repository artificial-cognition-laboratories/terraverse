# Sprint 153: the far view is the near world, coarser

Sprints 146–151 made far tiles fast, and each level its own picture of the land: a coarse cell is one column read
at its centre and drawn flat, its trees stood (levels 0–2) or painted (3 up, sprint 152's shaders). So the levels
disagree. From orbit the cells show as blurred squares (one sample each, neighbours far apart in what they hit); in
game the far boxes are big on screen, and the forest past the stamped levels is a flat painted ground beside 3D
crowns. Distant Horizons solved this: every level of detail is the real blocks, downsampled. **A far cell is what's
under it, averaged; a coarser level is made from the finer, by one rule; detail is kept until a cell is about a
pixel.**

## What's wrong, and where

| Seen | Why | Where |
|---|---|---|
| Blurred squares from orbit and continent | a cell's ground is one column's, read at its centre (aliasing); sprint 152's plant blend smooths over it | `Generator::made`, `cellOf` |
| Far boxes big on screen | a tile splits when its cells are `voxel_pixels` (3–8 px) wide | `tiles/choice.cpp` (`eye.split`) |
| Mid-distance forest flat, meets the 3D trees badly | past `Stands::STAMPED` trees are painted on the ground, no canopy height | `terrain.cpp`, the shaders' `plants()` |
| Each level a different pattern | levels are sampled independently, never made from each other | the whole pipeline |

## Decided

- **One rule between levels: `reduce`.** A level-k cell is the reduction of the four level-(k−1) cells under it:
  the ground's height and colour by area, the canopy as its own layer (how much of the cell it covers, its top, its
  colour), water by area. Colours averaged in linear light. Tested as a property: any built tile equals the
  reduction of its children, where they're built.
- **A cell has two layers, ground and canopy** (Distant Horizons keeps vertical spans; two is ours). A canopy
  covering more than half its cell draws raised to its top, in its leaves' colour, from above and from the side; less
  is a tint on the ground. So a forest has height at every level and meets the stood trees at the hand-over.
- **Level 0 is the real blocks:** the column's top and the stood trees' crowns (`Stands`), as the near world makes
  them. Levels 1–2 are made from it by `reduce`, no longer stamped at their own size.
- **At load, levels nest; at creation, they average** (phase 0's measure: supersampling at load doubles it). A
  cell reads its first block, not its middle, so every level reads a subset of the finer one's reads: a coarse level
  is the fine land thinned, and a tile's swap for its children keeps a quarter of its cells and changes none of the
  pattern (level 0 is unmoved: its cell is one block). The levels made at creation supersample their children and are
  kept; every level coarser is their exact reduction.
- **Detail by screen size, as the near world picks it:** a far cell is split till it's ~1–2 px (Distant Horizons'
  density), not `voxel_pixels`. The cost set by measuring, with a setting for low-end machines.
- **Coarse levels baked at creation** (the made-ahead levels, sprint 151: level 7, 8 194 tiles at radius 100k, 24 s of
  work once, kept) are made by supersampling and kept; everything coarser reduces from them exactly, so orbit is the
  true average of level 7. Creation's added time is said on the create screen.
- **Creation may take up to a minute** (it's ~8 s today on the developer's machine). At radius 100k on 8 cores,
  level 7 supersampled one level deep is ~96 s of work (~12 s); two deep, or level 6 one deep, ~380 s (~50 s).
  Phase 0 picks with measured numbers.
- **Cells carry colours.** A reduction averages colours, so the generator is given the palette, and kept tiles are
  keyed by the palette's hash too (a `bun palette` remakes them).
- **Nothing assumes the realistic generator.** Far tiles read land only through `terra::Columns`, so a fast noise
  generator (a world-code option the developer is weighing, its own sprint) gets the pyramid as it is, and with
  columns ~10× cheaper the exact-from-level-0 radius grows to match.
- **Far only, never exact land:** reductions are floats; the near world never reads them. The land (terragen,
  check:terragen, the goldens) doesn't change, so no world code bump.
- **Sprint 152's painted plants** are dropped where cells reach ~1 px (an average is what a pixel sees anyway). They
  may stay as close-up texture in the Planetarium's top-down view if phase 5 shows it still needs them.

## The cost (the numbers phase 0 starts from)

`perf:land` (Red Steppe, i7-9700K): a column read warm costs ~13–14 µs on a core, ~2–6 µs a column of wall time
on 8 (width 1–64).
A load now reads ~32² cells a tile and does ~23 s of work (sprint 151).

| Way to make a level-k cell | Reads a cell | A load (same tiles) |
|---|---|---|
| Now: its centre | 1 | 1× |
| Supersampled one level (its children's centres) | 4 | up to 4× the reads; a tile whose children are built reads none (reduced from them) |
| Supersampled two levels | 16 | up to 16×: only for baked levels |
| Exact from level 0 within r blocks | πr² | r = 512: 0.8 M columns, ~11 s of work (~1.4 s on 8 cores); r = 2 000: ~13 M, ~170 s: too slow to load, ok to fill in behind |

So: exact from level 0 near (where the stood trees are anyway), supersampled one level through the middle, and two
levels for what's baked. Phase 0 confirms or moves the lines.

## Phases

0. **Measure.** Today's load (TestFarPass settling, Red Steppe) split by level, and the same with one level of
   supersampling. Tile counts and GPU time at 1, 2 and 4 px a cell, standing and flying. How much a read could skip
   when it only feeds an average (the finest rivers' carving, the smoothing: ~half a column's cost). Sets the levels
   each way of making a cell is used at, and the creation budget.
1. **The cell and `reduce`.** `Cell` gains its canopy layer (cover, top, colour); `reduce` a value function in its
   own file, unit-tested (a forest half covered, a coast, a cliff, a river a cell wide). `FAR_FORMAT` and the
   TestFarFormat pin go up together.
2. **The pyramid.** Level 0 from columns and stood crowns; levels up from their children where built, else
   supersampled. A tile built later from its children replaces the supersampled one only if they differ (they
   mustn't: a test). Kept tiles as now. **TestFarPyramid:** every tile of a patch, at every level, equals its
   children reduced.
3. **Drawing two layers.** `far_globe_shader`'s boxes get a canopy span (the shape texture's rows); the Planetarium's
   mesh the same. Stood tree meshes kept only where a crown is several pixels (level 0, maybe 1); the hand-over to the
   near world's trees checked by eye and by check:far.
4. **Detail.** The split by screen size, the setting, the budget per frame. Flying at speed (sprint 148's detail by
   speed) re-measured.
5. **Baked coarse levels.** The made-ahead levels supersampled two deep at creation and kept; orbit and the
   Planetarium read them. Sprint 152's painted plants removed where not needed.
6. **check:far against the pyramid:** a level-0 cell against the chunk's top block, a level-k cell against the
   blocks under it averaged, not a threshold on crowns (it fails today at +23% and the bar was never chosen).

## Measures

- The cold and warm load (TestFarPass settling), wall and work, three runs a side, against sprint 151's 6.0 s warm.
- Creation's added time and bytes at radius 50k and 100k.
- Frame time and tiles drawn, standing and flying, at each density.
- The ladder (`--planetarium-ladder`, TF27.eHRqNGM3aHc…) every rung, and in game from the ground, a hill and the air.

## Targets

- No level shows a pattern the next doesn't: the ladder's rungs agree, and in game a tile's swap is invisible.
- Forests have height at every distance and meet the stood trees without a seam.
- A warm load no slower than today's; a cold one within 1.5× (to be set by phase 0).
- Far cells ~2 px or finer on a mid machine at 60 fps.

## Not this sprint

- More than two layers (overhangs, caves seen from afar).
- Sending baked tiles from a server.
- Changing the land, or the near world's renderer.
- A fast noise generator as a world-code option (its own sprint; this one only keeps the far view open to it).
- Animals, roads, anything built by players showing afar (later: built blocks reduced into level 0 the same way).

## Standards

`tiles/workers.cpp` is at 395 lines and `choice.cpp` at 363: neither takes the pyramid. `reduce` and the pyramid's
building are their own leaves under `far/land/`, and workers keep one call into them.

## Log

**9 Dec: phase 0, the load.** TestFarPass settling (Red Steppe, 4 workers, 2 px, an empty tile cache, the land kept),
with a temporary switch (`FAR_SUPERSAMPLE`, removed) surveying each built tile's four children too. Another session's
checks shared the machine for most runs (load 9–18); the clean pair, at load 1.9 and 4.1:

| | as now | children surveyed too |
|---|---|---|
| wall | 8.4 s | 17.2 s |
| the tiles' own surveys | 12.4 s (1 675 tiles) | 13.4 s |
| the children's | | 34.4 s (1 068 tiles, level 1 up) |

- A tile's children cost ~2.6× its own survey (not 4×: smooth ground is read sparsely either way). Supersampling at
  load doubles a cold load: **not at load.** Levels nest instead (Decided), and only creation's levels supersample.
- Tiles on screen standing (FAR_LEVELS, 900 px high, 72°): 925 at 4 px a cell, 2 142 at 2, 5 452 at 1; each halving
  ~2.5×. The presets are 8 (Performance) to 3 (Ultra), the slider's least 2.
- Not yet: the load at 1 px on a quiet machine; the GPU's cost at each density (in game, by the developer).

**9 Dec: levels nest.** `Tiling::cell` is a coarse cell's first block (was its middle); `Tiling::middle` still decides
whether a cell is there (in its grid, on the planet), as the seams are laid: by the first, a coarse cell at a seam
left a hole (TestFar's rays from above, radius 250k). `Stands` took a tile's first block as its first cell's less half
a cell: now the cell's own. Level 0 unmoved. FAR_FORMAT 4, pinned. testNearAndFarForestsAgree compared only a coarse
tile's first quarter, and the small planet's forests fell under its 5% bar with the reads moved: it now compares every
quarter with its stamped tile (three forests: 0.04/0.05, 0.16/0.30, 0.05/0.11). TestFar, TestFarFormat,
TestFarRelief, TestFarSurvey, TestFarAhead, TestFarCost, TestPlanetarium green. The ladder: the continent's squares
mostly gone; closer rungs the same land, half a cell over.

**9 Dec: the canopy (phase 3, first half).** Past `Stands::STAMPED` a cell is a canopy as often as crowns cover its
ground (`land/canopy.{h,cpp}`: `canopy::of`, rolled on the cell's first block, `rollOf`, so levels nest), its leaf
voxels from the first voxel over the ground's to the layer's top rounded to the voxel; where the layer's under that
(a cell much wider than a tree is tall) a shade of the ground instead (`Cell::canopy_share`). Its voxels are
`Tile::plants`, drawn as the stamped levels' are (game and Planetarium alike). The shaders' painted crowns are gone:
one painted layer, the undergrowth and the canopy's shade (`paintedPlants`, `Boxes::PLANTS` TILE rows, `PlantsTexture`
TILE²). FAR_FORMAT 5, the cache `TFT7`. **testCanopyIsTheCover**: canopies on 0.10/0.45/0.80 of cells at those covers
(±0.02), voxels over the ground and to the top, a shade on a 32-block cell, the roll the block's. TestFar's forests
0.16/0.33 and 0.05/0.09 (stamped/canopy). The ladder: the closer rungs a fine texture of crowns, no squares.
Not yet seen from the side (in game).

**The levels agree (phase 3, second half).** `TestFarLevels` builds a patch of land at every level, sees it from
above as the shaders and plant meshes draw it, and compares each level's mean over 16 parts with level 0's. Two
causes found:
- the canopy took its leaf colour from each lineage's reference footprint, greyer than the trees grown at their
  site; it now takes the plant's own (`Kinds::at`, as the stamped trees do);
- built tiles read their land where it changes and filled the rest from the nearest read, so coarse cells copied
  one read's materials and cover: the squares at orbit. Built tiles now read every cell (sketches still read
  crossings). Cold load at 2 px: 8.0 s → 9.5 s (survey 12.0 → 17.7 s of work).
Worst part off level 0: 0.081 → 0.039 (bar 0.05). The ladder's orbit and continent rungs show no squares.
FAR_FORMAT 6.

**The far land's own detail (phase 4, first half).** `voxel_pixels` also sets where the near world's whole blocks end
(camera.cpp), so finer than 2 px there is four times the near blocks. The far view now has `far_voxel_pixels` (1–16 px
by halves, default 2, never coarser than `voxel_pixels`; presets 8 / 4 / 2 / 1). Its level 0 meets the near world
either way. Measured (FAR_LEVELS, a 900 px screen): at 2 px cells are 1.7–3.2 px on screen, at 1 px 0.9–1.7 px; a cold
load 9.5 s → 23 s (1 675 → 3 746 tiles surveyed; machine loaded, ratio 2.4×).

**Sharper toward the horizon (phase 4, second half).** With one pixel rule the far cells stay the same few pixels out to
the horizon, and looked coarser than the near land. `Eye::hold`: a level-k tile splits nearer than split · hold^k, so
each coarser level starts further out and its cells shrink on screen as they go (`far_detail_hold`, %, default 15, Ultra
30; the Planetarium keeps 1). Measured at 2 px (FAR_LEVELS, FAR_HOLD; level 3's cells; cold load):

| hold | level 3 cells | cold load |
|---|---|---|
| 1 | 1.7–3.0 px | 9.1 s |
| 1.15 | 1.2–2.1 px | 13.5 s |
| 1.3 | 0.8–1.9 px | 17.7 s |

Cheaper than 1 px everywhere for the same sharpness out there (0.9–1.7 px, 23 s), since the levels nearest, already
fine, gain least.

**Shards of triangles, ground gone (seen in game, 9 Dec).** Far tiles and map blocks let go of their own copy once on
the card. The driver drops a buffer unused 1 500 frames (25 s at 60 fps, 5 s at 300); their owners touched theirs every
5 s of the clock, and at a high frame rate lost the race: drawn again, a buffer was uploaded from nothing (the shards),
and a lost block's mesh was made again later (ground missing meanwhile, the far boxes through it). Now the driver never
drops one that can't be uploaded again (`HWBuffer::reloadable`, irr; `ResidentVertices`, `NearVertices`). Not
reproduced here: to confirm in game, the log's `map: N block meshes' buffers let go by the driver` should be gone.

**Found on the way, not ours: natural blocks never decoded.** The pass check (now counting blocks held, meshed and
forgotten round the body, `Pace`) showed the server's land 75% unmade (3% on 4 Dec). Sprint 152's uncommitted
`blocks::Decoder::next` asks a land block's future `wait_for(0) == ready`, but `land::Lands::make` gives a deferred one,
never ready: a block the client makes itself is never decoded or acknowledged, and the server stops at 150 in flight.
Every remote player (`tf_client_generate = remote`) is hit; a game on this machine, sent blocks whole, isn't (measured:
15–60 m/s, nothing forgotten). The fix is the decoder's or `Lands::make`'s: a future whose readiness can be asked.
