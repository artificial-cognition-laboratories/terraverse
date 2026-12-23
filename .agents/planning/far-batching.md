# The far view in a few draws (2026-12-23)

The far view's CPU cost is its draw calls: ~2 300 a frame at native resolution, ~3–4 µs each through Irrlicht
(buffers bound, attributes pointed, every uniform setter run), 9–11 ms of the frame. Making each cheaper is spent
(the uniform lookup by name, fixed in `irr/src/OpenGL/MaterialRenderer`, was 10–15%). The target is 90 fps at
2560×1440, ~11 ms a frame for everything, so the far land pass must go to ~1 ms: a few draws a frame, not one a tile.

Measured (perf traces 1798029049, 1798029463; the TEMP `Far view CPU: …` counters in `far/view.cpp`):

| Share of the land pass | ms a frame | Draws | Each |
|---|---|---|---|
| Ground boxes (`View::boxes`) | 4.5–5.5 | ~1 100 | ~4.2 µs |
| Crowns (a tile's `parts`) | 3.2–3.7 | ~1 000 | ~3.1 µs |
| Mask, placing, culling's material | 0.3 | | |

## What's there to build on

The near world already draws this way (sprints 137–139): `GpuBlocks` holds blocks' meshes in the driver's near
arena (`putNear`/`freeNear`/`writeNear`), each frame one indirect multi-draw a material (`drawNearIndirect`), each
block's transform an instance's (`SInstance`, `EVA_INSTANCE*`, the shader's instanced twin), compute on GL 4.3
(`addCompute`, `runCompute`, `addGpuBuffer`). macOS isn't a constraint, so GL 4.3 is the floor.

What's different in the far view:
- **Every tile binds its own shape texture** (texture2: relief, corners, ups, rim, crown spans, smooth heights,
  faces; `Boxes`). Every read of it is a `texelFetch`, none filtered, so it can be one shared buffer.
- **A region binds its mask** (texture0, the near world's columns; texture1, its planted columns): a handful of
  regions in sight, so draws group by region.
- **Per-tile uniforms**: the world transform, `farOrigin`, `farBlocks`, `farCell`, `farFirst`, `farHole`,
  `farSmooth`, `farLevel`, the mask's shift, and the side culled (a mirrored grid).
- **Crown vertices are `S3DVertexPacked`** (24 bytes), not the arena's `S3DVertexNear`.

## The design

1. **Shapes in one buffer.** A texture buffer (`samplerBuffer`, RGBA32F) the size of what's held, each tile's shape
   a range of it, allocated and freed as tiles are installed and let go of (`Held`): a free list of ranges, grown by
   doubling and copied on the card. The shader's `texelFetch(texture2, ivec2(x, y))` becomes
   `fetchShape(base + y * SHAPE_W + x)`: one function, every read through it. A tile's `Boxes` keeps its range,
   not a texture.
2. **A table of tiles, each frame.** One record a tile in sight (its transform; origin, level, region; blocks;
   cell, first, smooth, hole; its shape's base; its mask's shift; which side to cull), written once a frame into one
   buffer (~1 200 × ~160 bytes). Each draw command's `baseInstance` is its tile's record, read by the instance
   attribute the near world's twin already reads; every per-tile uniform becomes a read of it.
3. **Crowns in a far arena.** The crown meshes put in an arena of the driver's as tiles are installed (the near
   arena's machinery, a second instance for the far view's vertex), freed as they go. Each frame, for each region
   and each side culled, one indirect multi-draw: a command a tile's part, nearest first (a multi-draw runs its
   commands in order, so the depth test still rejects early).
4. **Boxes the same way.** Every tile's boxes are slots of the one faces buffer, so a tile's runs are commands on
   it (`firstIndex` its first face's, `farFirst` gone); smooth tiles' commands on the smooth grid. One multi-draw a
   region and kind (boxes, smooth) a pass.
5. **Then cull on the GPU** (the near world's `blocks_cull`): a compute pass over the table, frustum and the near
   world's covered columns (a fine tile the near world has whole draws no crowns), writing the commands. That's the
   step that makes crowns under the near world free, and the CPU's work a frame nothing but the table.

What's drawn per frame then: about two calls a region a pass for crowns, two for land, under and behind as now:
tens of draws, not thousands.

## Order of work, each step shippable and checked

1. Shapes in one buffer, the draw loop unchanged (a uniform `farShapeBase` a tile): the shaders' reads through
   `fetchShape`, the textures gone. Check: the far view's look unchanged, `test_far_*`, a headless boot.
2. The table, and per-tile uniforms read from it (still a draw a tile). Check as 1.
3. Crowns in the arena, one multi-draw a region and side. Check: a trace's crown draws ~10, the look unchanged.
4. Boxes in multi-draws. Check: the land pass's draws tens, its CPU under ~1.5 ms.
5. GPU culling, covered crowns dropped.

## What's owed and what to watch

- The Planetarium draws far tiles too (`Shading::Baked`, its own shader): it keeps the per-tile path, or follows.
- `Held`'s memory accounting (`trace::owned`) moves to the arena and the shape buffer.
- A tile's repaint (`tint`, the Planetarium's overlay) writes its range again.
- Releasing a tile's RAM copy once it's on the card stays (the arena's `writeNear` path uploads it once).
- The TEMP timers in `View::render` go when step 4 lands.
