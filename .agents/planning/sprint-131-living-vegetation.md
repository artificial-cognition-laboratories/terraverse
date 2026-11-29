# Sprint 131: living vegetation

Sprint 130 made plants objects: a graph per plant, the trunk the map's wood, the crown drawn on its own,
bodies brushing through, forests in the far view. It's a prototype that looks right. This sprint makes it
real: vegetation that reads as ecology (stands, understories, grass, plants on cliffs), drawn at jungle
scale on the GPU, touchable, harvestable and burnable, on code built to last.

## The model

**The world stores rules, not plants.** Vegetation is a pure function: site → community → which plants,
where, from what seed. The world keeps only what changed: a sparse ledger per map block (cut, stripped,
burned, felled, each with its regrowth clock). Everything drawn, pushed, harvested or burned asks the
same function, then the ledger.

**Three tiers, one function:**

| Tier | What | In frame | Drawn | Touched |
|---|---|---|---|---|
| Cover | grass, moss, herbs | 100k–1M blades | GPU scatter from a density field over the true surface; one draw per blade kind | the push field, in the shader |
| Understorey | ferns, shrubs, waist-high plants | 1k–10k | instanced meshes per (lineage, variant, detail); bones in a texture, skinned in the vertex shader | push field; the spring skeleton for the few actually touched |
| Trees | trunk (map wood), crown (object) | hundreds | as now, instanced; boxes far; canopy in the far view | the spring skeleton |

**Fields over everything.** Push (bodies, explosions) and wind are textures round the camera that every
tier's shader reads, scaled by each bone's stiffness. Fire and fuel belong to matter: fuel per area from
density × substance, burned ground a ledger entry.

**Budgets** (mid GPU, 60 fps): cover ≤ 1M blades within ~48 m, fading to a ground tint; understorey
≤ 10k instances in ≤ 64 draws; trees ≤ 500 crowns. No per-plant CPU work for anything not touched.

## Phases

Each phase ships playable and leaves the code at standard. Restructuring happens in the phase whose work
it's in the way of, first.

### Phase 0: foundations (restructure before building)

- **Globals out.** `forestFor()` and `terragen::worldFor()` become owned: a `Vegetation` module on the
  client's world (and the server's generator) holds the `Forest`, handed down through `Opts`.
- **One placement function.** `flora::place` (pure): (site, community, block) → the plants in it, each
  `{lineage, seed, foot (sixteenths), pose}`. Used by the generator, the client's views, the far view and
  harvest alike, so nothing re-derives placement its own way. Retires the per-view scans for sprigs.
- **`mapgen_terra.cpp` under 400 lines.** Flora's part moves to `place/terra_flora`, ground fit with it.
- **Dead data out.** The old `species` table, the horizon's species list and `core:sprig` go (protocol bump).
- **The client's plant module.** `client/views/game/plants` becomes a module with a door: `Catalogue`
  (meshes per lineage × variant × detail, the worker), `Instances` (what's in view, by mesh), `Touch`
  (the live skeletons), `Draw`. The view orchestrates and does no work.
- **Measurement first.** Trace zones and counters for every tier (instances, draws, vertices, skinned,
  live skeletons) and a `perf:flora` scene: a fixed jungle flythrough, its frame time the sprint's gate.

### Phase 1: generation that reads as real

- **Communities.** Each region picks 1–3 dominant lineages from slow noise and the site (founder effects);
  an understorey and cover chosen to go with its canopy (shade-tolerant under closed canopy). Within a
  stand, lineages come in clumps (a parent seeds round it), not chosen per spot. The far view reads the
  same communities, so its patches and the near forest agree.
- **Leaf grain by the leaf.** A leaf gets at least ~6 voxels along it; big leaves go merged, never coarser.
  The budget picks detail levels, not a lineage's look.
- **Crowns that end in leaves.** An axis past its last leaf is cut back, or ends in a terminal cluster:
  no bare spikes over the crown.
- **True ground fit.** Every foot on the true sixteenth surface (cut ground included), its stem sunk a
  sixteenth; no floating, nothing hovering on the 1 m grid.
- **Cliffs.** A foot on steep ground sets its stem off along the ground's normal and bends it toward
  light; each lineage its steepest ground. Trees out of banks, ferns out of walls.
- **Variants.** A lineage grows a handful of seeds per site band, so instancing shares meshes while a
  stand still varies (turn, mirror, scale, tint on top).
- Checked by a wiki page per lineage (look at it from every side) and `check:terragen` goldens.

### Phase 2: the understorey on the GPU

- **Instancing.** One buffer per (lineage, variant, detail): position, turn, scale, tint, light. Draws
  grouped by mesh; a few dozen in a dense jungle.
- **Bones in a texture.** Each instance's bone poses; the vertex shader skins. A plant at rest writes
  nothing; only touched ones update.
- **Bending reworked.** Contact per leaf cluster, not one ball a bone; pushed from the tips in, each bone
  taking what it can before passing the rest up; stiffness by thickness, the base nearly still; faster
  springs on thin bones. Tuned in the wiki first.
- **Detail with hysteresis**, the old mesh kept until the new is in, fading between levels: no popping.
- **The server's slowdown** in brush, from the stiffness pushed (the body's, slight).

### Phase 3: cover

- **Density field** per map block from the site, canopy shade and the ledger.
- **Blades** as voxel strips (2–6 quads) of a few kinds per community, scattered on the GPU over the true
  surface from the field, fading to a ground tint with distance.
- **Push field** round the camera: bodies write it, every tier reads it.
- **Harvest.** A ray finds the blade or branch from the placement function; the ledger records it; regrowth
  is Scheduled. Hands take leaves, grass and green stems; a knife a stick; the trunk is mined as now.
  Mass from the graph and its substance.

### Phase 4: wind and fire

- **Wind** from the weather as a field; sway by stiffness, gusts travelling across a stand.
- **Fire.** Fuel per area from density and substance into matter's heat; burning writes the ledger
  (density to zero, the ground darkened, trees charred then felled); regrowth Scheduled.
- **Explosions** a pulse in the push field, and fire where hot enough.

## Phase 0: where it stands

Done:
- `flora::forestFor` gone: each owner holds its own `Forest` (the generator one per body, the far view one,
  the plant catalogue one per world seed); `Forest::grown` is const over a mutable cache.
- `terra::standing` / `terra::treeAt` (`place/terra_standing`): the one decision of what stands on a column,
  used by the generator and the far view's canopy. `terra::siteOf` lives there too.
- The generator's planting is its own leaf, `terra::Planting` (`place/terra_planting`); `mapgen_terra.cpp`
  is 397 lines.
- The old tree species are gone: `species.json`, `terra_species`, their registration, the horizon's list
  (protocol 109), the baked palette's (version 4, which now carries the leaf block); `core:sprig` too.
- `client/views/game/plants` is a module: `View` (the door, wiring only), `Catalogue` (meshes), `Found`
  (what stands in view), `Touch` (the bent ones), `Draw`.

Left:
- `perf:flora`: a fixed flythrough of a jungle with a window, its frame time the gate (as
  `perf:planetarium` drives the engine).
- `terragen::worldFor` stays a process-wide cache for now: a World takes seconds to build and the
  server and client of one process share it. Making it owned means threading one `Worlds` through
  `Game` → `Server` → `EmergeManager` → each mapgen, and the client's far view and planetarium.
  Worth doing, but it's a world-wide change, not a vegetation one: its own task.

## Phase 1: where it stands

Done:
- Communities (`Forest::choose`): fit squared × how strongly its community holds the ground: a region ~192
  blocks across where it dominates (cubed, so few at once) and clumps of it within (~24); ground plants at
  96 / 10. Tie-break jitter cut to 2% (it speckled every edge between woods). `testWoodsAreCommunities`:
  the two commonest lineages hold most of 62–64 of 64 windows, with 5–19 lineages over the area.
- Leaf grain by the leaf (`mesh::build`): a shaped plant's leaves never coarser than 6 voxels long; over its
  budget there they're merged instead; crowns (merged already) coarsen by budget. Small plants' budget 4000.
- Crowns end in leaves (`grow`): axes grow breadth first (MOST_AXES trims the finest twigs everywhere, not
  the top of the crown), and every tip ends in a cluster, the leader's too.
- True ground fit (client, `plants::Found`): a small plant stands on the ground as it's drawn
  (`Map::groundTop`, the lowest of five points round its middle), sunk a sixteenth.
- Cliffs: slope is in a plant's id (4 steps; soil depth now in pairs), its stems set off square to the
  ground downhill and the upright pull turns them up (`Traits::slope`); the generator turns a plant on a
  slope to face down it (`terra::Planting::downhill`).
- Variants: already there (6 individuals a lineage and rounded site, turned and mirrored).

Left:
- Each lineage's steepest ground (a gene: what roots hold on a slope).
- Seen in game and in the wiki: not yet.

## Phase 2: where it stands (performance, so far)

Done:
- Instancing: `IVideoDriver::drawInstanced` (the vendored GL3 driver, `EVDF_INSTANCING`: GL 3.3 / ES 3), the
  object shader's `USE_INSTANCING`; plants a draw per mesh (fallback: one by one). Culled to the frustum.
- Finding plants incremental: a block's plants worked out once per mesh it's given, a little a frame (1.5 ms),
  only relit when the plants are the same; small plants only for blocks near enough to draw them.
- A plant waiting for its mesh at a new detail draws the nearest one made (no blinking); coarse made first.
- Engine: remeshing for detail by time (1 ms), mesh asks queued once each per frame (`MeshAsks`, 2 ms), the
  receive budget 4 ms, collision boxes kept while the map's unchanged (`ShapedBoxes`, `Map::changes`).
- Measured: zones for block data, mesh queueing, water's steps, collision boxes; plants' counters.

Left: bones in a texture, the bending rework, the server's slowdown; water's grid move; mesh queueing reading
blocks once a frame; the plants' draw list kept between frames.

### Phase 2b: plants that look right (next)

The world is voxels of one size; plants are drawn as the ground is.
1. **One voxel for every plant.** Every plant is the world's grid, sixteenths of a block: stems, leaves and
   flowers laid in one grid (`flora::mesh::Leaves::Voxels`), whatever the plant's size. Coarser levels are the
   same plant at 8, 4, 2, 1 to a block, so near and far are one plant. (Done; the old far lumps are gone.)
2. **Detail by pixels**, the ground's rule (`detail::Sight`, `voxel_pixels`): a plant's grain is the ground's at
   its distance. (Done.) Then hysteresis at each step and a fade between levels.
3. **Leaves and crowns** that read at sixteenths: leaf shapes and sizes, crown density and gaps, no bare stalks.
4. **Ground fit** at every level: the foot on the true surface.
5. **The far view's canopy** in the near plants' colours and density.
6. **A wiki page per lineage**, every level side by side.
7. Bones in a texture and the bending rework, on the new meshes.

Where it stands:
- Plants as the world's voxels, detail by pixels, undergrowth out to the near world's edge: done.
- The far view is the next rungs (`far/land/stands`): every tree in the finest four levels stamped as the
  generator plants it (`terra::standing` by `planet::Atlas::Spot`, its trunk the generator's own cut,
  `terra::woodNodes`, turned downhill as it is), coarser levels the crowns' real coverage (half or more a
  canopy at their mean height, less a shade), undergrowth a shade of the ground, tall undergrowth stamped
  at level 0. Colours the plants' own (`Palette::plant`).
- `check:far` holds it to the world: the far view's finest trunks against the generator's, in woods found
  by cover (88–99% each way on every world with trees). It found the generator planting almost no trees
  near chunk edges (`Planting::Land` held a dangling column; fixed) and small plants taking trunks' feet
  (trees now planted first).
- Phase 2c, the far view's plants as voxels: a tile's finer levels hold its plants as cube voxels a cell across
  (`Tile::plants`), counted from every plant's whole-block voxels (a tree's wood the generator's cut, its
  leaves the near view's coarsest grain; small plants all drawn): wood where a run goes through, leaves where a
  quarter's filled (`FILL`). Meshed face by face (`far/land/faces.h`, `plant_faces.cpp`); a plant's voxels are
  dropped by the shader in any column the near world has, at any height (the hand-over: no gap, no sky).
  `check:far`: 99–100% of trunks both ways on every world with trees (held at 98%).
- The averaged levels are voxels too (`Generator::canopy`: the crowns' layer where they fill a FILLth of a voxel,
  else a shade): no column runs left in the far view. Plant voxels are wood, crown or undergrowth; `check:far`
  holds the average's crowns to the stamped trees' (within a fifth; the sparse-wood gap was the check counting
  undergrowth as crowns).
- Plants' shapes are kept between sessions beside the kept tiles (`Stands::kept`), and the far cache's key
  now hashes all of flora and the far view's plants (it missed them: tiles went stale silently).
- Left: far tiles are slow to build (a tree's shape grown and voxelled once per id); the slope gap (a
  trunk a node over the ground below its foot); the hand-over canopy test at level 0.

### Phase 2d: the near world loading as fast as you move (2026-11-29)

The debugger's Live tab has a row of groups (`debugger/perf/tabs.ts`), a sort (most time, worst spikes, most
volatile) and Spikes (what ran over its usual in each slow frame); the report adds SPIKE/BLAME, GZONE (each zone a
frame, by group) and FAR (far tile builds by level). Plants drew 4.6 M vertices (GPU ~7 ms): now one instance upload
a frame, budgets for crowns and small plants (`plants/draw.h`), and crowns are their outside alone, merged
(`flora/derive/shell`): a crown ~1.4 k quads, its workers 2% busy.

What's left is the near world's blocks (perf-1795983053/074):

1. **Neighbour remeshes only of blocks with a mesh.** A block arriving asked 45 neighbours again (the smoothed
   ground's seams), most not yet there: ~1000 waiting, the mesh threads 44% busy. Skipped now when the neighbour's
   never been meshed and isn't coming (`MeshUpdateManager::takeAsked`); the queue's nearest first. Measure: "Mesh asks:
   waiting", "skipped".
2. **Block meshing, inside.** 8 ms a block at the median, 100 ms at p95: each kind of node timed ("Meshing: cut
   ground", solid, liquid, …). Then the dear kind made cheaper.
3. **Chunk generation, inside.** makeChunk 75 ms median, 600 ms p95, 2.2 s worst: each step zoned ("Server:
   generate …"). Then the dear step.
4. **The server asking for more.** Emerge threads 10–14% busy: counted ("Send: emerges queued", "shell reached",
   "blocks in flight"); then the send loop's limits (2 shells a pass, the view narrowed at speed).
5. **Holes while moving.** The far view already shows where a block isn't drawn (`far/tiles/coverage.h`): the holes
   are likely blocks not yet sent (4).
6. Far tiles' level 3 (106 s of 197 s of builds) averaged rather than stamped: parked till 1–5.

## Decided

- Voxel styled throughout: square beams, voxel leaves, voxel blades.
- No grass blocks: cover is drawn, not stored; only changes are stored.
- Placement is one pure function; the ledger is the only vegetation state.
- Bending is the client's; resistance (slowdown) is the server's.
- Fire is matter's; vegetation only supplies fuel and takes the damage.

## Open

- Ledger format and where it lives (map block metadata, or its own store beside the map).
- How cover is found by a harvest ray without per-blade state (hash of cell and blade index).
- Whether trees' crowns join the instanced path in phase 2 or stay per-plant meshes with boxes far.
- GL level: instancing and texture fetch in the vertex shader need GL 3.3 / GLES 3; check the targets.

## Gate

`perf:flora` at 60 fps on the reference machine with cover on; every lineage's wiki page looked at;
`check:land`, `check:wiki`, TestFlora green; nothing floating, nothing sideways, no popping, sky clear.
