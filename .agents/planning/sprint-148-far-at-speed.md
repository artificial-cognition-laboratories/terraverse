# Sprint 148: the far land at flying speed

Sprint 147 made far tiles cheaper and their order smarter, and at 200 m/s low the far view keeps up. In creative the
player flies at ~500 blocks a second, and there it doesn't: tiles come in empty under and ahead of the eye.
The flight measure at 500 (Red Steppe, low, 8 s, 6 Dec, after sprint 147):

| | at 500 b/s |
|---|---|
| tiles wanted | 275 → 1 300 by the eighth second: still climbing, never caught up |
| near stand-ins | 23–30 a frame in seconds 2–3, then 0 (but holes aren't counted: below) |
| work | 97 s of tile building in the run's ~10 s: level 0 43 s of it (1 672 tiles), L3 16, L2 13, L1 9 |
| a tile | L0 24 ms p50 (columns 17 of it), L1 24, L2 38, L3 66 |
| main thread | update 2.2 ms mean, worst 7.7 |

**Why level 0 decides it.** At every level the eye wants a band of tiles about the same number across, so the
tiles a level wants each second go as speed ÷ the tile's span: halve the span, double the tiles. Level 0's tiles are
32 blocks, so at 500 b/s a band ~8 across wants ~125 a second, level 1 ~60, level 2 ~30: about 250 a second in all,
mostly levels 0 and 1. At 24 ms that's 6 s of work every second, when the far view has 4–5 workers. And from 400 b/s
the near world shrinks to 16 blocks (movement's `FLIGHT_TIERS`), so the far view *is* the ground under the player.

**Why it shows as empty.** Where a tile isn't built yet, its parent stands in, but not within `fits()` of the eye: a
coarse cell's heights there stood as a slab against the sky, so the hole was left "for the near world to fill". At
speed the near world fills nothing, so the holes stay empty. And the flight measure counts stand-ins, not holes, so
it reported 0 while the player saw gaps.

**Goal:** fly low at 500 b/s, and 1 000, and never see an empty tile; detail catches up as soon as you slow down.

## The heading

1. **Never empty.** What's held always stands in, however coarse. Since sprint 147 levels 6+ are always on disk, so
   something always is. The slab look gets fixed where it's drawn, not by leaving a hole.
2. **Want less at speed.** Moving at 500 b/s a block crosses the screen in a few milliseconds: there's no per-block
   detail to see. The split threshold rises with speed, so level 0 is wanted only where the eye can still resolve
   it. That cuts most of the demand, because level 0 *is* most of the demand.
3. **Build in the order it's needed.** Rank wanted tiles by when they come on screen along the velocity, not by
   distance with a lean. Drop a tile once it's passed. When the queue is behind, sketch first (a quarter of the cost),
   build after.
4. **Make level 0 cheap.** A tile's 34² columns are a regular grid. Read them as one batch, with the work that's the
   same for the whole tile (regions, river candidates, plates, the smoothing kernel) done once, byte for byte the
   same result.

More workers is still not a lever.

## Measures

- **TestFarPass** at `FAR_PASS_SPEEDS="200 500 1000"`, Red Steppe, low. It gains **holes near the eye** (no tile
  at all drawn there: `Choice::holes()` within NEAR), per second, beside stand-ins. Also **tiles wanted and built
  each second by level**, so demand and supply sit side by side.
- **Work per second of flight** against workers × 1 s: the one number that says whether it can keep up.
- `bun perf:land` gains a grid mode (a tile's 34² at its cell size), for phase 5's columns.
- Each number logged here with what it was taken at.

## Phases

1. **Measure what the player sees.** Holes near the eye and demand by level in TestFarPass. Rerun the 500 baseline
   with them. Expected: holes in most frames at 500, demand ~250 tiles/s.
2. **Never empty.** Over a hole the near world won't fill (it never will, beyond its range or at tier 2), the
   finest held tile stands in whatever its level: no `fits()` refusal, no `Held::BELOW` limit for holes. Fix the
   slab against the sky some other way. To be decided in the phase, with screenshots from the probe: skirts down
   only, or heights pulled to the nearest finer tile's. Measure: no holes near the eye after the first second, at
   any speed. Seen in game.
3. **Order by time to need.** Each wanted tile ranked by when it comes on screen (its distance along the velocity ÷
   speed, and across it, the frustum's spread). Passed tiles are cancelled. A tile that can't be built before it's
   needed is sketched first (`Generator::sketch`, already there for roots), then built. Measure: wanted flat after the
   first two seconds at 500.
4. **Detail by speed.** The split threshold (`Eye::split`, from voxel_pixels) scaled by speed over the ground: at
   500 b/s level 0 only under the eye, eased in and out so slowing doesn't pop. A look decision: seen in game before
   it's kept. Measure: demand at 500 down by half or more, level 0's share of it most of that.
5. **Columns in batches** (terragen). `Columns` reads a tile's grid at once: each place's region and river candidates
   found for the tile, plates and smoothing for the tile, the per-column work only what differs. The result must be
   the same byte for byte: a unit test holds a batch to the columns read one by one, plus `bun check:terragen` and
   the goldens. Target level-0 columns 17 → 5 ms. The biggest phase, and it can run beside 2–4.
6. **Trees at levels 2 and 3.** L3 66 ms and L2 38, mostly finding where trees stand (visit, cover, standing per
   spot). Spots found once per coarse cell, not per tree. Target L3 under 25 ms, nothing over 50.
7. **The main thread.** 2.2 ms mean at 500, worst 7.7: the walk visits ~2 400 tiles a frame. Re-walk only below
   where the split line moved since last frame (the rest kept from the frame before). Also the tile under the eye
   split across idle workers (sprint 147's option a), for latency where it's most seen. Target under 1 ms mean.

Order: 1, 2 (what you see, quickly), 3, 4, then 5 (longest), 6, 7. Phase 5 can start early beside 2–4: it's
terragen, a different folder.

## Targets

At 500 b/s low, after the first second: no hole near the eye in any frame, wanted flat, a level-0 tile p50 under
8 ms and p95 under 15, L3 under 25, the far view's main thread under 1 ms mean. At 1 000 b/s: still no hole (coarser
land is fine).

## Not this sprint

- **Sharing columns with the near world** (sprint 147's phase 5). It only helps where the near world is loading,
  which is slow flight and walking, and those already keep up. At speed the near world is 16 blocks and makes
  nothing to share.
- More far workers.
- The near world itself at speed (`FLIGHT_TIERS`).
- check:far's old crowns failure (7578 vs 6188), unless a phase here touches it.

## Log
- **Phase 1, the measure (7 Dec).** TestFarPass made the game's: the eye's cut 0 (as View passes it, not 96), the near
  world's range by movement's flight tier at each speed (16 blocks from 400 b/s), the coarse levels made ahead in its
  settling. New: the share of the ground within 192 blocks of the eye that stand-ins cover (each stand-in's hole split
  down to the pieces near the eye and in its region's grid), and holes near the eye (Choice records where they are:
  Tiles::holes()). What it found: the old count read 0 stand-ins at 200 b/s while the ground near the eye wasn't built
  at all; those were holes fits() refused, which the old test's near world (96 blocks, always loaded) hid.
- **Phase 2, never empty (7 Dec).** fits() is gone. A built tile stands in over the exact tiles missing under it (the
  finest; a tile with nothing at all drawn under it stands for itself), however coarse: far_globe_shader takes the
  hole as a rectangle in the stand-in's cells (`farHole`), draws only the cells meeting it and pulls their corners in
  to its edge (corners interpolated), so a coarse stand-in never shows past its hole against the sky. Drawn per hole
  from the box grid in 8 × 8-cell blocks (Boxes::block), only those under the hole. A ready tile with nothing finer
  drawn under it is drawn whole. Without boxes (the Planetarium) stand-ins keep to whole quarters. Level-0 tiles
  the near world has count as there. Baseline after (Red Steppe, low, 5 s each): holes near the eye 0 at every speed;
  near ground stood in 0% at 200, 25–35% at 500, ~88% at 1000; wanted 440 / 1 000 / 1 145; update 1.1 / 1.7 / 1.9 ms.
- **Phases 3 and 4, wanting less and in order (7 Dec).** Eye::speed. Detail by speed: past DETAIL_SPEED (150 b/s) a
  tile splits as many times nearer as it's faster (splitAt; View eases the speed down over a second so detail
  returns as it's built). The lean toward what's ahead grows with speed (0.3 → 0.8 by 500 b/s). Wanted at 500:
  1 000 → ~150; at 1000: 1 145 → ~105; the main thread's update 1.7 → 0.6 ms, 1.9 → 0.5.
- **Stand-ins read from the kept levels (7 Dec).** Every wanted tile's ancestor at the levels made ahead (order::of's
  kept_from) is put just before it: read from disk in microseconds. At 1000 b/s the stand-ins near the eye went from
  level ~10 (roots, 1 024-block cells) to ~7.
- **Sketched first, moving fast (7 Dec).** Past SKETCH_FASTER (300 b/s) a wanted tile's sketched first
  (Generator::sketch, a quarter of its columns), the tile itself wanted after all that isn't there at all; a sketch
  finishing after its tile is dropped (Held::take). Near ground stood in at 500: 25–30% (level 2) → ~1% (level 1.2);
  at 1000: ~88% (level 7) → 5–21% (level 2). TestFarPalette's stand-in test now holds the new rule: no hole in the
  eye's view, the coarse planet built (testNeverEmpty).
- **Sketched trees (7 Dec).** A sketch's trees are a coarse tile's (Generator::canopy, averaged), each read cell's plants
  copied to the cells that copy it: standing each tree was most of a fine tile's sketch.
- **Phase 5, cheaper columns, the same land (7 Dec).** Each change held byte for byte: terragen's hot tests (goldens),
  `check:terragen` (43/43), and for what they don't cover an A/B of old against new code. Sphere::onFace tries the
  thread's last face first (only strictly inside it; on an edge the loop's order decides, as ever). Amplifier::smooth
  keeps each thread's last few neighbourhoods (the cells two rings round a place's three, found in the same order),
  rejects cells out of reach by squares before the root, and weighs two fields at once (its field reads the surface and
  steepness at one place). Craters::height keeps each class's last box of lattice cells and their craters per thread.
  The fixed point's CORDIC (sincos, atan2) and log2 without branches (masks; the same sums: sincos checked on every
  seventh int32 and every angle within four turns, atan2 on 111M pairs, log2 on 430M values; sincos 2.1× faster).
  Flora's Forest::choose: each lattice's cell and smoothing worked out once a spot, not once a lineage, and the draw's
  −log₂ from a table of every value it can take (A/B: the same choices over 1.2M spots; 31% faster). Tried and
  reverted: skipping a stream segment by its box (exact, but slower: most segments never divide). A column, one thread,
  Red Steppe (perf_land): 12.5 → 11.4 µs warm, 20.7 → 18.3 cold; craters 1.6 → 0.5, smooth 3.4 → 2.3 cold.
  Flight at 500: tiles L0 23 → 19.3 ms p50, L1 25 → 20.5, L2 38 → 28.7, L3 66 → 51; sketch 8.1 → 6.8.
- **Phase 6, found otherwise (7 Dec).** Profiled in flight (perf, the made-ahead levels done first), Stands::into is
  ~5% of the work, and most of that is growing new trees' shapes, not visiting blocks: the 65k visits an L3 tile
  were cheap beside its trees. What made the profile look otherwise was the made-ahead levels' canopy growing every
  lineage's reference crown, inside the measured flight when the forehand was off. Workers asking for a shape another is
  growing now wait for it (Stands::shapeOf), rather than each grow it.
- **Builds (7 Dec).** A bare `-j` to build.sh was make's "no limit": a full rebuild ran hundreds of compilers at once and
  took the desktop down. Bare, it's one a core now.
