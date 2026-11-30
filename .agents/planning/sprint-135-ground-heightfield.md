# Sprint 135: ground drawn from its heights

Loading is what's slow now (sprint 133 fixed the frame). A block of natural ground on a slope is ~38 000 quads at
sixteenths: the CPU works out each one's shape, light and four vertices (15 ms a block), uploads them (36 bytes a
vertex), and does it again each time the block's detail ring changes. What it carries is a grid of column heights.
The GPU sits near idle.

## The rule

**Natural ground is a heightfield the GPU draws; everything else is meshed as now.** A block's mesh thread writes
its smoothed ground's column heights (a sixteenth each, 256 × 256 a block) and what each wears; the GPU draws the
block's box and steps each pixel's ray across the columns to the first it hits (its top, or its side: the stepped
sixteenths exactly). Cut ground, whole nodes, buildings, caves' second floors, plants and water stay meshes.
Ray-marching only here: not a new renderer.

## Steps

1. **Heights instead of faces**: `ground::Field` made beside the mesh: each column's top and how low its sides go,
   its top and side tiles (one array texture a block, else meshed as before), its light. The mesher leaves those
   tops and risers out.
2. **The shader** (`ground_march`): the box drawn, the ray stepped column to column, a top or side hit textured as
   the mesher does (a gentle riser wears the top), depth written, fogged.
3. **Light**: smooth light and its occlusion from a light texture; shadows traced in the shadow pass.
4. **Detail in the shader**: coarser heights (each the highest under it) skip open air, and a level picked by
   distance and the LOD setting: no remeshing as detail rings are crossed.
5. **Edges and changes**: block seams and the atlas's turned grids; neighbours not here yet; a dig (the cut part
   meshed, heights rewritten); the selection box and crack; water meeting it.
6. **Switched over**: the old ground-top meshing gone; reports in jungle and on slopes.

Then, alongside: compact vertices (a quad 8 bytes, expanded in the vertex shader) for what's still meshed; and an
OpenGL 4.3 core context (macOS isn't a constraint), for GPU-driven drawing later.

Target: a block's CPU work under 1 ms; jogging stays at full detail.

## Status

- Started 2026-11-30, the spike skipped (decided; reset if it fails).
- Steps 1 and 2 built, not yet seen in game:
  - `march::Builder` (`client/render/map/march/field.*`), on the mesh thread, beside the mesher (`MapblockMeshGenerator`:
    `groundTopAt`, `groundLight`, `leave`): each column's top (the highest surface in the block; a node held only if
    all its surface is), its sides' foot (the lowest beside, no lower than its node's floor), its tiles as layers of
    one array texture, its node column's flat light. On a planet the block's chart is read off four points into one
    matrix (`place`); a seam's block isn't held.
  - `march::Drawn`: the field as three textures (heights RG16, looks, light), made in the mesh's upload.
  - `march::Pass` (ClientMap's solid pass): each block's box, inside faces, shaded by `ground_march`
    (registry/shaders): the 2D DDA, top or side hit, textured as the mesher (gentle risers wear the top), the node
    shader's light and fog, depth written. Setting `ground_march` (on).
  - Not yet: smooth light and its occlusion (flat light only), shadows (the ground casts none), empty-space skipping
    and detail (full sixteenths everywhere), the crack, a dig's partial node.
- Seen in game: drawn faster flying, no visible faults. Then (perf-1796036996): far ground at full sixteenths (moiré, the
  GPU 7.6 ms a frame), beside fallen-back blocks meshed coarse; the heights 4.9 ms a block.
- Detail as the meshes had it, in the shader (step 4): every level made (the mesher's coarsen, now `detail::coarsen`,
  shared), side by side in one texture (`LEVEL_AT`); each pixel's level picked by `detail::Sight` (the uniform
  `sightRatio`) by the distance to where its ray comes into the block; a level's stepped in its own columns. A mesh
  whose ground's all heights and has no cut node (`MapBlockMesh::detailFree`) isn't made again for its detail
  (`Remaking`).
- Cheaper heights (step 1's cost): ground's columns searched once each (`Ground::top`'s `columns` memo), and a top's
  cells built in exact integers (768 M checked equal to the floats). A slope block's ground shape 4.3 → 2.0 ms
  (BenchGroundMesh). Fallbacks counted (`Ground march: nodes meshed, …`).
- Batching blocks (built, not yet seen in game): per perf-1796038741 the main thread spent ~8.6 ms a frame issuing
  ~1 800 draws (the GPU done in ~4.3). Each opaque packed block buffer is put in the driver's near arena at upload
  (irr `OpenGL/NearArena.*`: one vertex and one index buffer, grown by doubling; `putNear`/`freeNear`/`drawNear` by
  MultiDrawElementsIndirect, EVDF_NEAR_ARENA at GL 4.3, else the old path) and drawn by `NearDraws` (ClientMap's solid
  and shadow passes): one call a material, each block's transform its instance, by the shader's instanced twin
  (`IShaderSource::instanced`; USE_INSTANCING in nodes_shader and shadow/pass1). Counters `Map: batches`,
  `Map: buffers batched`.
- Heights' levels made from each other (`detail::eachLevel`, exact sums; 2 000 random tops checked equal to
  `detail::coarsen`): no Top copied and coarsened four times a node. The rest of "Mesh: ground heights" is the
  ground's shape (~2.1 ms a slope block), which the mesher needs anyway.
- Flying (perf-1796040916): 1 386 block buffers in 3 calls, renderMap 3.65 → 2.28 ms; adopting meshes ~1.1 ms a
  frame, most of it uploads within their budget (left as is). Plants batched too: each plant mesh also kept in the arena
  (`NearHeld`, its texture coordinates dropped: one colour), all plants of a winding drawn in one drawNear of runs (a
  mesh's instances from its first); `drawNear` now takes runs and their instances. Not yet: the far view (per-tile
  uniforms and texture: they'd need to be instance data, far_globe_shader reworked); the marched ground's ~180 draws.
- Cheaper again (after perf-1796042130: plants 2 calls; the GPU ~12 ms a frame, the marched ground 4.7 of it):
  - each block's box only as tall as its ground (`Field::low`/`high`, the uniform `span`): a ray through the air over
    it is never stepped;
  - the draw list a vector sorted once (no map inserts and frees), and its atlas places kept for the frame's draw
    (`AtlasView::where` through `transform`);
  - the plant loop: no bent lookup when none's bent, its lists kept between frames;
  - zones for the shadow pass (`Map: shadows`, `Shadows: update`), to place Draw3D's unaccounted time.
- perf-1796044046: main thread 21.4 → 12.5 ms (median), GPU 13.5 → 5.1 ms (marched ground 4.7 → 1.4). Then the draw
  list (14 ms a run, up to 22) made a share a frame (`DrawListBuild`, 2 ms a frame; the last list drawn till the new one's
  taken whole); the BFS culler's off a planet still in one go (`updateDrawListWalked`). Its atlas places no longer kept
  for every block it asks of (dearer than placing again).
