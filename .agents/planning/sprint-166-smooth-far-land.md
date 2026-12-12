# Sprint 166: the far land, smooth

The near ground already reads as smooth past ten metres (marched at its voxels, a couple of pixels each), yet the far
land is boxes: a coarse tile's box twice as wide as its finer neighbour's is a step on the skyline, so
`far_detail_hold` has to stay high for the levels not to show (the developer's 75: ~9 200 tiles, sprint 164 item 7).
Boxes are also what a tile costs: after sprint 164 a tile is ~12 000 vertices of tops, walls and skirts.

A smooth surface is a grid of a tile's 33 × 33 corners, ~1 100 vertices, and a coarser level reads as a softer one,
not a bigger step: fewer tiles for the same look, each cheaper.

## Plan

1. **A setting.** `far_smooth` (off by default while it's judged): the settings' far view group, the bridge.
2. **Smooth tiles.** Each corner's height from its four cells' ground, as the near ground makes its corners (the
   tile holds its neighbours' cells, so two tiles agree on their shared edge); water where any of them is wet, so
   the sea stays flat and the shore runs down to it. One shared grid of corners for every tile, and skirts along its
   edges for the seams between levels. The finest level stays boxes (the near world's neighbour), and so does a
   stand-in over a hole, and a tile with cells missing (a seam's).
3. **Shaded by slope.** Each pixel its cell's colours: the top's, giving way to the side's (rock) as it steepens;
   its grain the same, and its plants painted only where it's not steep. Lit by the corners' normals.
4. **Checks.** The developer's spot both ways (`bun shots:look`, `WORLD=`), and the far view's GPU and CPU at
   `far_detail_hold` 0, 30 and 75; `bun run test far`; seams by the level tint (`far_view_debug_levels`).

Then: tiles drawn many to a call (the ~2 us of CPU a tile), easy once every tile is the same grid; and the near view
a level coarser at long view distances.

## Log

**11 Dec.**
- **1.** `far_smooth` (default off): settings' LOD group ("Smooth distant land"), the bridge, View.
- **2.** `Relief::smooth`: a tile's (TILE + 1)² corners, the mean of the four cells' ground round each (unrounded:
  the columns' fine heights, as `surface`'s corners), or the highest water's where any's wet; the tile's ring of
  neighbours' cells makes two tiles agree. `Boxes` keeps them a texel a corner with each corner's way out, worked
  on the CPU (its SMOOTH rows: at first the shader read ~37 texels a vertex for its corners and normal, and a smooth
  tile cost what a box tile did); `Boxes::smooth()` the one grid for every tile, its edges' skirts behind. Drawn so
  past level 0, unless a stand-in over a hole or a tile with cells missing (`Boxes::whole`).
- **3.** The fragment colours a smooth tile by its cell: top to side colour over ~28°–45° (`STEEP_FROM`, `TO`), its
  grain the same, its plants painted where it's not steep, each cell's tint as a box's. A tile's plant voxels carry
  their cell (`Builder::cell_at`, the first texture coords' y) and stand on the smooth ground (a coarse cell's top is
  rounded to its size: up to half of 32 blocks off).
- **4.** The developer's spot (`voxel_pixels` 2), 90 s in, 1280×720:

  | | tiles | far land, CPU | far land, GPU | fps |
  |---|---|---|---|---|
  | boxes, hold 75 | 11 255 | 18.6 ms | 22.6 ms | 22 |
  | smooth, hold 75 | 11 142 | 18.9 ms | 18.2 ms | 24 |
  | smooth, hold 30 | 4 676 | 7.7 ms | 7.3 ms | 43 |
  | smooth, hold 0 | 1 285 | 2.3 ms | 2.6 ms | 51 |

  At the same hold smooth saves little: a tile's now its draw call (~1.7 us on the CPU, the GPU waiting on it), so
  the gain is in needing fewer tiles. Seen side on, a smooth hill is lighter than boxes': the boxes' was mostly
  walls, lit as walls (checked: not their colour, nor the crowns). Same shapes and levels (`far_view_debug_levels`).
  `bun run test far`, the engine's 110 modules, the UI's types: green. Not yet seen in game.
- **Black forests** (the developer, in game: far land near black, mountain tops right). Its crowns: a smooth tile's
  plants are drawn with `farSmooth` still set (so they stand on its ground), and the fragment coloured them as its
  land too, their colour times a cell's: near black, the painted plants on the ground showing green between. The
  land's colouring is the land's alone now (`varPlant`). Seen headless at render distance 80: the black crowns gone.
- The look's `WORLD=` copy doesn't stand where the developer stood: the game joins as `singleplayer` and its place is
  `player_metadata`'s `planet_cell` too (copying the developer's put it somewhere half loaded). To fix in the tool.
