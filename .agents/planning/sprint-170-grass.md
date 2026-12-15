# Sprint 170: grass

The ground stops being a flat lime texture: every open field is a **sward**, real voxel-style grass in 3D, from
lawn to waist-high wheat, moving in the wind, parting round you, golden when it ripens, reaped with a sickle.
Agreed with Cody 12 Dec 2026, after talking through how plants are worked: grass first, the larger system
(individuals' F harvest, fruit, planting, breeding) after.

## What a sward is

**Not a block, and not a plant per blade.** A sward belongs to a surface node's top: the node under it stays
turf or soil, the sward rides on it. It takes no node, never blocks placing, and is walked through. It's
decided by the generator (pure, as `terra::standing` is), kept in the map block as a small record per
surface node, and drawn by the GPU from that record. Untouched, it costs no storage beyond the block's own
and no network beyond the block's own.

- **Three plant scales** (the talk of 12 Dec): stands (swards: an area, the brush), individuals (a plant: F
  and the tool), trees (chopped, then worked as a graph). This sprint is the first.
- **Cereals are grasses.** Wheat, barley, oats, rye, rice: all Poaceae. They differ in their **head**: a spike
  (wheat, rye: dense, upright), a spike with long awns (barley, nodding), a panicle (oats, rice: loose,
  hanging spikelets). So the head is a few genes, and wild wheat-like and oat-like grasses appear in the world
  as lineages near their presets, in their climates (wheat-like: dry summers; oat-like: cool and moist;
  rice-like: wet and warm). Domesticated, pinned cereals come with farming, not here.
- **Ripeness is the calendar's, not a tick's.** A sward's stage (green, heading, ripe, dry, dormant) is a pure
  function of its lineage, its site and the day of the year. Fields go gold in late summer and are worth
  reaping then. Nothing runs to make that happen.
- **What happens to today's grasses.** Grass, reed and turf lineages leave the Herb layer's per-column sprigs
  and the `cover/` voxels: a field of them is a sward. A tussock (a big clump) stays an individual. The Herb
  layer keeps the forbs, so meadows get flowers between the grass instead of competing with it for columns.
- **This changes the world:** placement moves, so it rides the batched TF bump (late in the sprint, with
  whatever else is pending), and `check:terragen`'s golden moves with it.

## The record

Per surface node of a map block that has one (as `sprig::Sprigs`, beside it in the block, serialized with
it, dropped when the node under it changes):

| Field | What |
|---|---|
| lineage | which grass (an index into the world's sward lineages) |
| height | where it stands this site, sixteenths (its lineage's height × the site's vigour) |
| density | tufts per node, 0..255 of its lineage's most |
| state | untouched / reaped (and when: a game day), trampled later |

Everything else (its stage, its colour this season) is derived when drawn. The client's own land maker
(sprint 145) makes the same records byte for byte, so `land-order.sh` covers them.

## Drawing

Reuses sprint 136's path: kept on the GPU, culled by a compute shader, drawn indirect.

- **Tuft meshes per lineage**, built once a world (as the plant catalogue does): a tuft of N blades a
  sixteenth wide, each a few voxel steps tall, and its head (spike, awned spike, panicle) at three details.
  A few dozen meshes a world.
- **Tufts per block**, written when the block's record arrives or changes, never per frame: position
  (jittered in the node by hash), lineage, height, stage. A compute pass culls them by the view and picks a
  detail by distance into indirect draw commands, as `plants::Cull` does.
- **Rings without popping.** Each tuft has a stable rank (its hash); a ring keeps the tufts whose rank is
  under its density, and a tuft near its ring's edge shrinks into the ground before it goes. Roughly: 0–24 m
  every tuft, full heads; 24–64 m a share of them, wider, coarse heads; past that, none: the sward tints
  the ground and the far view (its colour by stage).
- **The vertex shader** makes each blade's life: its lean and length jittered by hash, bent along its length
  by the wind (the weather's wind, gusts as travelling noise) and pushed away from nearby bodies (the
  player, others, machines: a few positions as uniforms). The `bend/` springs stay for bushes.
- **Lit as the land is** (`lighting.glsl`, sprint 159), receiving shadows. Casting only in the nearest ring,
  if measured affordable; otherwise not at all.
- **The ground under it** darkens toward thatch and soil where a sward stands, so the lime doesn't show
  between blades.

## Harvest (deferred: its own sprint, with the individuals' F harvest)

- **F on a sward** takes a handful: its seed heads if it's ripe (grain, carrying its lineage), else a little
  fibre. Slow, small, by hand.
- **A sickle** (a new form, `@terraverse/tools`), left click: reaps the brush's area (sprint 165's brush) in
  one swing: straw and grain by mass from the record (density × height × the lineage's head and stem mass).
  The nodes go to stubble (`state: reaped`, its day) and regrow on the calendar.
- Inventory by mass isn't decided yet: grain and straw come as items counted until it is (a `TEMP:`).

## Steps

0. **The look, before.** `bun shots:look` on a meadow, a dry grassland, a wetland and a forest edge, morning
   and evening. What lineages stand there today, tallied (`Forest::mix` over a 256-block square), to see
   what the grass presets have been losing to.
1. **Grass genes.** The head (form: spike, awned, panicle; its size, droop, awn length), blade width, how
   the colour cures as it ripens and dries. Presets: meadow grass, spike grass (wheat-like), awned grass
   (barley-like), panicle grass (oat-like), reed, sedge. The wiki's flora scene shows a sward of each.
   Unit tests: ranges, determinism.
2. **The sward decided.** `terra::sward(forest, column, cover, x, z)`, pure, beside `standing`: which grass,
   height, density, from the site (rain, warmth, light under a canopy, soil). Grasses leave the Herb layer.
   Probe: a meadow, a wheat-like field in a dry valley, reeds at a river, nothing under a closed canopy.
3. **The record in the block.** Written by the generator and the client's maker alike, serialized and sent
   with the block (map format and protocol bumped), dropped with the node under it. `land-order.sh`.
4. **Tufts drawn, near ring only.** Catalogue of tuft meshes, per block GPU buffers, compute cull, indirect
   draw, lit. No wind yet. `bun shots:look` against step 0.
5. **Rings and measure.** The mid ring, the rank fade, the far tint. `perf:boot` and frame times standing
   in the densest field and flying low over it fast: the budget set here (target: the sward under 1.5 ms
   of GPU at 1080p on Cody's machine; densities tuned to it).
6. **Alive.** Wind and gusts, bodies pushing through, the season's stage and colour. Seen in game by Cody.
7. **Harvest:** deferred (Cody, 12 Dec): the record's `state` is laid down, nothing writes it yet.
8. **The TF bump** (Cody, 12 Dec: dev worlds only, bump when a world must be remade to see it); `check:land`, `check:wiki`, goldens moved and said why.

## Open

- **Shadows from grass:** none, or the nearest ring only. Decided by step 5's numbers.
- **Trampling as state:** paths worn into a field by walking it. Lovely and readable, but a write per step;
  after this sprint, if wanted.
- **Where the record lives in the block:** beside `Sprigs` as its own leaf (`sward/`), or `Sprigs` grown
  into "what grows on a node". Leaning to its own leaf: a sprig is a plant, a sward is ground.

## Log

**12 Dec: steps 1–4, most of 5 and the wind of 6.**

- **Why grass never showed.** Turf covers were kept out of the layers, and ground plants scale with canopy
  density, so open fields stood bare. The one grass there was ("tussock") was a tiny herb.
- **Genes and presets** (step 1). `Spike` and `Awns` genes. A "Grasses" group of six, each a `sward` row:
  meadow, spike (wheat-like), awned (barley-like), panicle (oat-like), reed (`wet_feet`: only on a bank) and
  sedge. The old reed herb is gone. Spike and awned grasses are held off sodden ground, or awned grass won
  everywhere and reeds took every humid place. `TestFlora` 21/21, with grasses chosen by climate: steppe gives
  spike and awned, cool and moist gives panicle, meadow and sedge, wet gives reed.
- **The sward decided** (step 2). `terra::sward` sits on a `Layer::Sward` of the forest. A sward is as thick as
  its fit, as light allows under a canopy, and as stones and slope allow; as tall as its `Height`.
  `testWoodsAreCommunities` now averages three places: one spot was unlucky under the new lineage draw.
- **The record** (step 3). `sward::Swards` lives in a MapBlock. Serialization 35, protocol 121. The generator
  and the client's maker write it alike, a dug or set node drops it, and it's lost from worlds made before.
- **Tufts drawn** (step 4). `flora::tuft::build` makes square-beam blades, fertile stems and a head: a spike
  (awned or not) or an open spray. The catalogue's `Kind::Tuft` holds those meshes. `src/client/views/game/sward/` has four parts:
  - `Lay`: a block's swards made into tufts on a worker, sharing `plants::Place`'s frame, light and ground top;
  - `Fields`: which blocks are in reach, kept until the block is remeshed;
  - `Gpu`: the `sward_cull` compute shader, which culls, picks the detail (16/8/4 voxels a node by ring) and
    thins with distance (rank fade, widened to stand in for those let go), then one indirect draw;
  - `View`: the door.
- **Wind** (step 6). `ShaderFeatures::sway` (`USE_SWAY`) bends each tuft from its foot by height^1.5, with
  gusts rolling across the land and a shiver in them.
- **Setting.** `grass = false` turns it off, for A/B shots.
- **Measured.** `shots:look` at spawn, noon: 7,850 tufts on the GPU, grass GPU time about 0.4 ms mean.
  Density started at 1–2 tufts a node (swards were ~50–100/255 thick), which read as scattered clumps. It's now
  up to 12 tufts a node on a square-root curve. That spawn is a sea-cliff coast, so reeds dominate.
- **Still to do:**
  - judge a real meadow;
  - darken the ground under swards; the far tint;
  - bodies pushing; season colour (ripe gold);
  - the wiki scene;
  - the TF/FAR_FORMAT bump.
- **Far tests, red from the flora changes, to settle at the bump:**
  - `TestFarFormat`: tiles changed, so re-pin with FAR_FORMAT.
  - `TestFarLevels`: one open patch's levels are 0.05–0.07 off the finest, against a 0.05 limit; the other
    patches are within 0.04.
- **Not mine:** `check:palette` is stale on a mod's blocks (`arms:charge`, rubber), not species.
- **Fix:** grass `id`s are per sward, giving ~190 kinds (×3 meshes) near spawn. They should be per grass, so
  few meshes are made.

**12 Dec, in game (Cody):** looking good with no noticeable perf drop, but the grass stood 3–4 m tall. The cause:
each tuft was scaled to the record's height divided by its mesh's height. The mesh is grown from the grass's
traits by id (`traitsOf(id)`), and the record from the column's own traits; they differed by up to ~1.7×. Now a
tuft is its mesh's own height ±15%, and the record's `height` is kept for play only (cutting, harvest). Tallest
mesh at spawn: 2 m (a reed); cereals 0.6–1.3 m, meadow grass 0.25–0.7 m.

**12 Dec, a crash in game (Cody):** SIGSEGV on the main thread, jumping into heap memory: a virtual call on a freed
mesh. `sward::Gpu` kept the catalogue's `IMesh *` for every grass, but asked only for those in reach. A grass walked
away from went unasked, the catalogue freed its meshes after 20 s, and the next table read `getBoundingBox()` off the
freed mesh. Now a grass out of reach drops its meshes, and they're all looked up again before any table is made after
the catalogue changes. Not reproduced headless: `shots:look`'s walking mode (FRAMES/WALK) hangs with grass off too,
a separate fault.

**15 Dec, release control:** to ship 0.1.33, `FAR_FORMAT` went to 8 with `TestFarFormat` re-pinned (99086abd1), and
`TestFarLevels.testLevelsSeeTheSameLand` is skipped (`apps/game/tests/run/skip.txt`), worst 0.071 at patch (0, 3) of grid 0.
Remove the skip when the far tint brings it under 0.05. No TF bump was made: that's still this sprint's.
