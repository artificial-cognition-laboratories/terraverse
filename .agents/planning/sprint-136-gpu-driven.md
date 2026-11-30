# Sprints 136–138: nothing breaks the frame

The goal: move over low land at speed at a steady frame, things loading in as they should. On an 8-core i7-9700K the
frame was 12.7 ms when settled and 35 ms while running onto new land (perf-1796044989). The GPU did 5–7 ms. In the slow
frames the main thread drew less yet took longer, and ~13 ms of each was in no zone: it waited for a core among ~20
workers (generation, meshing, far tiles, plants, water, decoding, ground physics, Chromium). The wall is CPU work per
new block, and the main thread doing work the GPU could do.

## The rule

**The main thread only issues the frame; what's drawn is chosen on the GPU; what's built is built once, off it.** A
frame never waits for loading: what isn't ready is drawn as it was, or by the far view.

## Steps, in order (re-ordered as the numbers come in)

0. **The main thread protected** (done, to be measured): every worker pool below the frame's thread
   (`terragen::background()`: plants' mesh workers, block decoding and the job runner (water, plants) too now). Per
   frame, `Main thread: CPU time` and `Main thread: preempted`: a slow frame of little CPU was waiting for a core.
   If it's still starved, the pools are sized so their sum leaves the main thread and the driver a core each.

1. **Plants chosen and culled on the GPU** (136). Each map block's plants as a list on the GPU (where, which plant,
   its light), written once when the block's plants are found. Each frame a compute pass culls them by the frustum,
   picks each one's detail by the ground's sight rule (`detail::Sight`), and writes the instances and the multi-draw
   commands (drawNear's, indirect). No scan four times a second, no choose, no per-plant loop on the CPU: the CPU
   says only which blocks have plants. The plant meshes stay in the near arena, made by the workers as now (asked
   for by what the GPU picked, read back a frame late, or made for every detail a species has).

2. **Blocks culled on the GPU** (137). Every drawn block's bounds and transform in a buffer; a compute pass culls by
   frustum and range and writes each material's multi-draw commands and the marched ground's list (one draw: the
   blocks' heights in a texture array, a block's layer an instance). No draw list (DrawListBuild), no per-block
   transform or frustum on the CPU each frame; ~180 marched draws to one.

3. **Near ground from the world's heights** (138). Natural ground drawn, near as far, from the generator's own
   heightfield, streamed to the GPU by column (as the far view's tiles are), its heights at sixteenths worked out on
   the GPU from the same function's samples (compute), not from blocks. A block overrides it only where it differs
   (dug, built, a cave's second floor, water): the march's `taken`. Visible ground never waits on a block's
   generation, sending, decoding or meshing. Ground heights from a block's nodes on the GPU (compute, the node data
   uploaded) for blocks that differ: `Mesh: ground heights` off the mesh threads.

Later, and only if the numbers ask: singleplayer's blocks handed across in memory, not sent (no compress, send,
decode); the far view batched as the blocks are.

## Measures

A trace flying low and fast over new land, read per second (not the average): every second at 60 fps or better, the
worst frame under 25 ms. Per step: `Main thread: CPU time` and `preempted`; `Plants render`/`update`; `renderMap`;
`CM::updateDrawList`; GPU `frame`.

## Status

- 2026-11-30: planned. Step 0 built (pools lowered, the main thread's CPU measured). Traced (perf-1796045893): slow
  frames 42.5 ms, the main thread on a core 23.6 of them (6.4 in a smooth one), preempted ~25 times: both more work
  and waiting.
- Step 1 built, not yet seen in game: the driver's compute (`addGpuBuffer`, `addCompute`, `runCompute`,
  `drawNearIndirect`: through its program cache, its states reset after); `plants::GpuDraw` and `plants_cull`
  (three passes: choose, lay, place); each block's plants' meshes asked a few times a second by the details its
  distance spans; bent plants left out and drawn by Touch as before. The CPU chooser stays where the driver can't.
- Seen in game: plants drawn scrambled, differently each frame, then gone. A read-back check (removed since) found the
  choices right and the commands' counts piling up: `ClearBufferData` didn't take. The counts are zeroed by the shader
  now (pass 0); buffers made with zeros written. Then right, the detail snappy (perf-1796048091).
- Tied off: the plants' upload ~13 ms → a lookup per block and species change, not per plant; buffers written from
  their start orphaned first (no wait on the GPU); the plant scan a share a frame (1 ms); plant meshes' buffers and
  packing made on the workers, only the upload the main thread's (400 k vertices a frame: a crown's million were
  100–200 ms there).
- The upload, again (perf-1796049048): writing was 0.3 ms of its 11.5; the rest rebuilding every plant whenever one
  block's changed, and Found flattening them all (`Plants update` spikes to 17 ms). Now each block's plants are a run
  of slots on the GPU (`Spans`), held again only when they change (Found stamps each block's generation), a free
  slot skipped by the shader; Found's flat list made only for the CPU's draw; Touch given only the blocks near a body.
  Not yet seen in game.
- 137 begun (perf-1796049406: `renderMap` 3.1 ms a pass on ~1 000 drawn blocks, ~3 µs each on the CPU for 84 draws;
  the transparent pass as dear, drawing nothing). Step A built, not yet seen in game: `GpuBlocks` holds each draw-list
  block whose opaque buffers are all in the arena (no animation) as its middle, its ball and a command a buffer by
  material; `blocks_cull` works each one's transform out from the eye's (`place(anchor)` moved by the block's middle:
  every block shares the eye's turn), culls it, and turns its commands on or off; a call a material. The CPU's loop
  walks only the blocks with something left for it (transparent, the marched ground, animated, not in the arena), and
  the transparent pass only those with transparent triangles. `map_gpu = false` draws as before.
  Next: the marched ground in one draw (its heights in a texture array), then the draw list itself on the GPU.

## 138, re-planned by the numbers (perf-1796050014)

The far view already draws every column a block isn't meshed in, so the ground seen never waits: what 138 as planned
saved is the workers' time, and that's the wall now. The main thread loses its core ~16 times a frame because the
workers fill all 8: block meshing 6 × 70% (8.5 ms a block: ground heights 3, generate 3), plant meshes 3 × 80%
(371 meshes, 33 s of CPU in 40 s; a crown at sixteenths up to 2.6 s, ~a million vertices), water flat 36%.

1. **Plant meshes** (begun). `BenchFloraMesh` times every lineage at each grain and fingerprints every quad.
   Coarsening made order-free (of two parts as high, the lowest fine cell's bone: was whichever the hash met first),
   then the cells kept in `CellMap` (open addressing, a packed key) and `shell`'s planes hashed, a rod's step laying
   only what its last didn't: 16.2 s → 8.6 s, the worst 7.9 → 3.3 s, the same quads. What's left is inherent to a big
   crown at sixteenths (millions of leaf cells laid): the finest grain for crowns capped, or meshes kept on disk.
2. **Block meshes**: ground heights on the GPU (compute, from the block's nodes), off the mesh threads.
3. **The pools sized** so the workers leave the main thread and the driver a core each.
- Workers under SCHED_IDLE (`terragen::background`): a core the frame's thread or the driver wants is theirs at once
  (perf-1796051637: preempted 18 → 12 a frame, frame p50 15.6 ms, p95 29.8).
- Water's scan off the main thread: the main thread marks the tiles, chooses the nearest and holds the blocks under
  them (`liquids::Region`, over `blocks::Around::box`; flat water's Snapshot is one too); the water's thread looks at
  them before it moves the grid, its handover drawn flat a frame later. RiverSurface's asks locked (the scan asks from
  the water's thread). Not yet seen in game.
- Since (all built, seen in game as traced): the mesh queue indexed and held asks looked at again only when asked;
  flat water's take-ins on its thread (`water/take`); the decoder and plants' bend no longer SCHED_IDLE (the main
  thread waits for them: 20–100 ms stalls); the frame budget from the frame's slack, uploads, adoption, plant meshes,
  far tiles, water's takes and builds and the plant scan all drawing on it; plants' wanted meshes found by the cull
  shader and read back without waiting; drawAll's steps zoned. The debugger's session: inspectors only for the tab
  shown, item icons' first frame only, the trace ring lock-free. Frames p50 13.2 ms, 1 in 6 over 16.7 ms
  (perf-1796060172), from ~35 ms.
- Pinned: moving out of an area faster than it loads, the old area's meshes, tiles and generation still run first;
  the queues should follow the camera and drop what's out of range.
