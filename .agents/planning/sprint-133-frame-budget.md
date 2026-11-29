# Sprint 133: a frame budget

Sprint 132 got the median frame to 15 ms, but perf-1795991776 (jungle, flying) has p95 at 40 ms and 411 of
1200 frames over 20 ms of main-thread work. The steady frame is fine; the spikes are what's felt. They come
when things arrive while moving: meshes adopted, far tiles installed, plants chosen, the draw list rebuilt,
buffers uploaded inside the draw. Each system budgets itself, if at all, and none knows the frame's already full.

## The rule

**One pool of time a frame for everything that can wait.** A frame's work that can be deferred (adopting
meshes, installing far tiles, choosing plants, later uploads and the draw list) asks `frame::Budget` for a
slice and stops when it's spent. Each job always makes a little progress (one unit), so nothing starves; the
pool shrinks when the last frame ran long and grows back when frames have room.

## Steps

1. **`frame::Budget`** (`src/client/world/frame`): the pool, begun each frame, sliced per job; its spend and
   what was left waiting counted for the debugger. Wired: mesh adoption, far tile installs, plant choosing.
2. **Uploads by bytes**: meshes, far tiles and plant instances uploaded within the frame's slice, not
   inside the draw (Present's 40 ms stalls).
3. **The draw list** (`CM::updateDrawList`, up to 19 ms) made incrementally or on a worker.
4. **Fewer draws**: map blocks' buffers merged per region; plants fully instanced.

Target: p95 under 20 ms flying in jungle, debugger closed.

## Status

- Step 1 built.
  - `frame::Budget` is owned by `Client` (`client.budget()`), begun after the frame's wait and ended before it, so
    it follows work time, never vsync. The pool is 1–4 ms: ×0.6 after a frame worked over 16.7 ms, +0.25 ms
    after one with room.
  - A `Slice` learns what one unit of its job costs and stops when the next won't fit (as the far view's own
    budget did). One unit always goes.
  - Drawing from it: mesh adoption (2 ms at most, plus its old caps on count and vertices), plant choosing (1 ms
    at most), and far tile installs and paints (`far::Budget` keeps its own limits, and the game's also asks the
    frame's).
  - Debugger: a Budget tab with the pool, what was spent, and each job's share.
- Next found (perf-1795993323, flying: p95 31.6 ms):
  - Water was waited for every frame, its thread's jobs running to 16 ms. Now it's never waited for: a frame it's
    still busy, water runs a frame behind and what changed meanwhile is kept (`Water: frames behind`).
  - Reading the ground for piles (`Client: piles read`, up to 12 ms): each node is classed empty, whole or partly
    filled once, and empty air skipped a node at a time.
  - The debugger's page is begun every other frame (30 a second), instead of repainting and uploading every frame.
  - Still open: `Client: environment` (to 12 ms), `Client: adopt meshes` (one always goes: 18 ms max), the draw list.
- Then (perf-1795993684: p50 13.75, p95 23.5):
  - Old block meshes are freed a few a frame within the budget (`RetiredMeshes`), no longer during adoption.
    Uploading the new mesh has its own zone (`Client: upload mesh`), to show whether it's the rest of the 18 ms.
  - Still open: `core:water_source`'s icon takes 90 ms once a session (the texture source builds the whole
    animation strip before a frame of it is cropped); the debugger's first open (205 ms).
- perf-1795993846 (p95 23.4) and -871 (p95 40.7, walking sand by water):
  - Pile reads still 8–16 ms on loose ground (sand: partly filled cells). Now each row of 16 sixteenths is read
    as one word, and every top along it is found in one pass down.
  - `Water: flat` reaches 24 ms although its rebuild stops at 1.5 ms: counters for its slowest block and what's
    waiting, to find which.
  - Also seen: `CM::updateDrawList` 48 ms once (step 3).
- Uploads (perf-1795994427): new block meshes queue in `MeshUploads`, sent a buffer at a time in the frame's
  budget and taken by their block only once all there. `Client: upload mesh` max 7 ms (was 18); the queue
  drains (max 178 waiting). Next: flat water built on a worker from a snapshot (one block's build to 11 ms).
- Flat water: the cost was `Map::solidShape`, smoothed ground worked out from scratch per call (ShapesDown), asked
  ~10 times a fill (its own, above, below, four sides twice). `ColumnShapes` walks each column of a block (and the
  ring round it) once per build and keeps them. Still on the main thread; a worker from a snapshot is next if a
  block still shows in `Water: flat slowest block`.
- perf-1795995235 (p50 14.84, p95 25.6): `ColumnShapes` made it worse (a whole column walked for any node in it;
  slowest block 26 ms): gone. A 90 s profile found flat water's walk over its blocks a fifth of the main thread:
  every arriving block was kept, dry or not. Now:
  - Dry blocks are let go (`Flat::forgetIfDry`).
  - Flat water's meshes are built on `Water flat`'s thread from a `liquids::Snapshot` (the blocks round it held:
    `blocks::Around`, moved from plants; the grid's ownership and the rivers near copied; ground surfaces and solid
    shapes memoised), a frame behind. `ShapesDownOf<World>` reads the map or a snapshot.
  - Blocks the server sends are decoded on `Blocks decode` (`blocks::Decoder`) and taken in place
    (`MapBlock::takeContents`, nodes copied into the block's own array, as a grabbed block's read on other threads).
    A packet that reads the map (`Client::readsMap`) takes in what's decoded first.
