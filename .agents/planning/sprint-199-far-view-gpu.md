# Sprint 199: the far view under a millisecond of GPU

**Why.** The far view is the biggest thing the GPU does: in a forest (trace perf-1798055083, RTX 2080 Ti, the game
2160×1440 beside the debugger) 5.2 ms of a 9.3 ms GPU frame, its land alone 4.2 ms. Nearly all of it changes no pixel.
Batching and culling (`far-batching.md`, commit bc41311b1) took its CPU cost down; this sprint is its GPU cost.

**The goal.** The far view's GPU time (`GPU: Far view`) under 1 ms, in the forest and in the open, at 2560×1440, with
the horizon looking the same. Measured by `bun perf:frames` (open ground and a forest leg) and the person's traces.

## What it does now (2026-12-23)

Counted by the GPU itself (`gpu::Count::Pipeline`, `client/render/gputime`: pipeline statistics and samples passed,
per part), medians of the frames at full size:

**Forest** (trace perf-1798055083, 3.1M pixels, MSAA ×2: a sample is half a pixel)

| Part | GPU ms | Triangles submitted | in view | Fragments shaded | Samples kept |
|---|---|---|---|---|---|
| Far view: land | 4.20 | 5.55M | 4.26M | 13.7M | 1.39M |
| Far view: under | 0.58 | 133k | 73k | 3.95M | 3.81M |
| Far view: culling (3 passes) | 0.28 | | | | |
| Plants (near trees) | 1.08 | 2.60M | 1.83M | 8.94M | 6.85M |
| Herbs | 0.65 | 54k | 51k | 15.9M | 6.59M |
| Map: solid | 0.43 | 1.69M | 1.36M | 1.48M | 0.99M |
| Space (the sky) | 0.24 | 241k | 51k | 6.50M | 12.8M |

The far land asks for 7.1M triangles (5.66M of them crowns, the far trees; 1.47M boxes); the GPU's cull drops 22%.
What's left, 4.26M triangles in view, makes ~0.7M visible pixels: **about 6 triangles and 20 fragments for every pixel
that shows.** The near trees and herbs cover most of the screen, and they're drawn after the far view.

**Open ground** (`bun perf:frames`, TF30 at the origin, 2560×1410, no trees in sight): the land 1.76 ms, 754k
triangles in view for 1.74M pixels (2.3 pixels a triangle: too fine to shade well), 3.53M fragments for those 1.74M;
the under pass 0.70 ms shading 3.31M fragments for the cracks of the near world.

## Where the work goes that changes no pixel

1. **Drawn before what covers it.** The far view draws in the sky box pass, first; the near world, its trees and herbs
   draw over it after. Everything the far land shades behind them is thrown away. (`far_view_round` draws it after
   the near world's solids, by stencil, but not after the plants, and is off.)
2. **Culled by too little.** The cull's near depth (`batch/cull.h`, `Depth::Near`) is the near world's solids only,
   taken before the plants draw; a command is a whole tile's crowns, so a tile half seen draws whole.
3. **Too fine at distance.** Crowns stay quads per leaf block out to the range; the ground's boxes and smooth grid
   reach ~2 pixels a triangle. Triangles under a few pixels cost their vertices and rasterising, and shade in 2×2
   quads mostly empty.
4. **Shaded more than once.** The land's shader discards (the mask, the range), so the GPU can't reject hidden pixels
   before shading them: 2× in the open, worse behind the forest.
5. **The under pass shades a whole screen** for land that shows through cracks between near blocks.
6. **The sky shades the screen twice** (6.5M fragments for 3.1M pixels), every sample kept, under everything.

## The order of work, each step measured before and after

Every step: `bun perf:frames` (both legs) before and after, its numbers in this file; the look compared by
screenshot (`terral view --render` where it applies, else the person's eye); `test_far_*`, a headless boot.

0. **Measuring, honest.** A forest leg in `perf:frames` (a spot in TF30 under trees, found once and kept in the
   scenario), so the benchmark has the case that costs. The counters read per frame of the game only (the trace's
   last 432 frames were of a 190k-pixel target: `Screen: pixels` says which). The summary's table shows the
   pipeline counts per part and the ratios that matter: triangles in view per kept sample, fragments per kept sample.
1. **Draw the far view after what covers it.** The near world's solids, plants and herbs first, depth written; the far
   view after, depth-tested, so the early depth test rejects what's behind them before it's shaded. The far land's own
   depth range (its projection's near plane) and the near world's must still meet: `far_view_round`'s stencil does
   that for solids today; plants and herbs join it. Expect the land's fragments 13.7M → ~2M in the forest.
2. **Cull against what this frame covers.** The near depth pyramid taken after plants and herbs, and the crowns'
   commands split finer than a tile (a command a crown run per quarter tile, or per cluster), so what's behind the
   near forest is never submitted. Expect triangles in view 4.26M → under 1M in the forest.
3. **Detail by pixels.** Crowns and ground coarser as they go: a budget of about one triangle per 8–16 pixels. Far
   crowns as a few boxes or a billboard shell past a distance; the ground's finest boxes level held nearer. Expect
   the open land 754k → ~200k triangles in view, the land under 0.8 ms in the open.
4. **Shade once.** Discards out of the land's shader where a cheaper test will do (the range by the projection's far
   plane, the mask by stencil or the near world's depth), so early depth holds for all of it; a depth pre-pass only
   if it still pays after 1–3 (`far_view_depth_first`).
5. **The under pass only in the cracks.** Drawn after the near world, where it left no depth (stencil), or dropped
   where the near world is whole. Expect 0.6–0.7 ms → under 0.1.
6. **The sky last, depth-tested**, its 240k triangles a sphere of a few thousand. Expect 0.24 ms → ~0.03. (Not the
   far view; cheap, and the same mistake.)

## Not this sprint

- Herbs shade 16M fragments for 54k triangles (alpha-tested cards, 5× the screen): the same draw-order fix helps; its
  own overdraw is the herbs' work.
- The near trees (Plants, 1.08 ms, 2.6M triangles) and the creatures' CPU meshes: next.
- Hitches (meshes adopted, the far mask's textures rebuilt, a 52 ms receive): their own sprint.

## Done when

- `GPU: Far view` under 1 ms median in both `perf:frames` legs at 2560×1440, and in the person's forest trace.
- Triangles in view per kept sample under 0.2, fragments per kept sample under 2, for the far land.
- The horizon looks as it did: no new holes, seams or popping the person sees.

## Built so far (2026-12-23)

The GPU is thermally throttled on this machine (83 °C idle, 300–780 MHz under load), so its ms move ±2× between
runs; judge by counts, which don't. All with `far_view_round = true` at the reference, 2560×1440.

- **Seen** (`far/batch/seen.h`, the driver's `addProbe`/`runProbe`, irr `OpenGL/Probe.cpp`): after the near world's
  solids, each command's box drawn against this frame's depth and stencil (depth clamped, no writes, early tests,
  back faces culled, a 14-corner strip); a fragment that passes marks it, and every command unmarked is set to none.
  Exact to the pixel, so a forest's gaps keep what shows through them. Each command has its own box (`Batch`): a
  tile's ground an 8 × 8 block at a time (`Boxes::block`, `blockBox`), its crowns a quarter at a time. Run after the
  cull, skipping what that hid.
- **The pixel counter compiled in only when asked** (`FAR_COUNT`): a shader writing a buffer runs even where its
  stencil fails, so every discarding pass was shaded whole under the near world.
- **Crowns in planted columns dropped in the vertex shader** (`dropped`): a voxel's cell is one column's at cells of
  16 blocks or less, so the whole voxel goes before a pixel of it's shaded; the fragment test stays for coarser.
- **Under after land, in the cracks only**: the land marks a second stencil bit as it's drawn
  (`stencilOnlyUnmarkedMarking`); the under pass after tests both. Its tiles have no discards (no mask, no plants,
  within range), so they use the early-tested shader.

| Forest, still | before | now |
|---|---|---|
| land, crowns, early: triangles in view | 5.69M | 1.57M |
| land, boxes, early: triangles in view | 1.39M | 21k |
| land, crowns: fragments (samples kept ~10k) | 16.01M | 1.70M |
| under: fragments | 4.71M | 0 |
| the test itself: fragments | | 849k |

| Open, still | before | now |
|---|---|---|
| under: fragments (samples kept) | 2.54M (2.06M) | 0 |
| the test itself: fragments | | 24.6M (boxes over flat land stand into the sky) |

The look: `bun shots:look` round off and on, five views; the only differing pixels are near grass swaying.

**Left:** forest crowns that pass their quarter's box but show nothing (1.57M triangles for 34 samples: a box's
sky over the crowns): finer crown boxes, or last frame's per-command visibility. Ground boxes in the mask region,
still late-tested by their discards (3.49M fragments for 207 samples). The open's early boxes at 1.6 triangles a
sample (step 3). The test's fragments in the open. Steps 3, 6 untouched; `far_view_round` not yet the default.

## Built, second pass (2026-12-23, evening)

- **`far_view_round` on by default** (falls back to the old order without stencil bits).
- **Step 3, by merging, not coarsening** (the look's voxel size is the player's setting): level box tops merged into
  rectangles up to a block (8 × 8 cells), and walls and skirts in runs along a side with the same top and neighbour
  (`Boxes::listed`); the size rides on the face's code, the vertex shader stretches the face, and a box top's colour,
  water, grain and tint are read per pixel by the cell under it (as a smooth tile's). Capped where a flat face would
  sag off the planet's curve by a tenth of a cell (`spanOf`).
- **Crowns built, merged and tested a block at a time** (`land/faces.h`: `blockOf`; a quarter its four blocks, packed
  contiguous, so stand-ins still draw a quarter). `test_far_merge` pins it.
- **Round mode drops two passes**: the depth reset before the under pass (the cracks' depth is still the frame's
  clear) and last frame's near pyramid (`keep(Near)`: the exact test replaces it).
- **Step 6 not done**: the sky's fragments are a screen each for the galaxy and the air, and its 234k triangles are
  star quads (51k in view). Drawing it last means reworking space's per-body depth clears and the transparent order,
  for ~0.1 ms at full clock, outside the far view's budget.

| | before the sprint | now |
|---|---|---|
| Open: far view's triangles asked (boxes) | 1.24M | 53k |
| Open: early boxes, triangles in view | 717k | 24k (0.05 a kept sample) |
| Open: under pass, fragments | 2.54M | 0 |
| Forest: boxes asked | 2.30M | 762k |
| Forest: early crowns, triangles in view | 5.69M | 939k |
| Forest: crowns' fragments (late) | 16.0M | 1.26M |
| Far view's share of the GPU frame, forest / open | 61% / 59% | 28–31% / ~40% |

**Left:** the exact test's own fragments in the open (30M: distant blocks' boxes stacked along the horizon; only boxes
that could be behind the near world need asking), and in the forest its zone likely carries the solid pass's drain.
Crowns that pass a block's box but show nothing (939k triangles for ~34 samples): needs per-draw visibility from
last frame. Ground under the near world's mask still late-tested (its discards).
