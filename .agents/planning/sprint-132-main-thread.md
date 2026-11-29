# Sprint 132: a main thread that only draws

Sprint 131 got the world loading as fast as you move and the frame to ~17 ms (48 fps) in jungle. The GPU
needs ~5 ms of that: the rest is the main thread doing work that could wait or be done elsewhere. This
sprint makes the main thread draw, and take in finished results, and little else, so a slow system shows
up late, never as a dropped frame.

## The rule

**The main thread sends draw calls and adopts results.** Everything else runs elsewhere, handed what it
needs and handing back what it made:

- **Snapshots in, results out.** `ClientMap` and the scene are the main thread's (Luanti's). A worker never
  reads them: it's handed the blocks it needs, held as they were (`MapBlock` grabbed, its shapes shared and
  copied only when written, `shape::Shapes::held`), and hands back what it made. The mesh threads, the
  water's thread (`liquids::Runner`) and the far tiles already work this way.
- **What must stay is budgeted.** Draw calls (one GL context) and uploads (meshes, textures) stay on the
  main thread. Uploads take a share of each frame's time; sending draws is made cheap, not moved.
- **A frame budget.** Every main-thread job that can wait has a share of the frame, and backs off when the
  frame's over. This is what holds 60 fps when something heavy arrives.

## Where the frame goes (perf-1795988751, jungle, debugger open)

| Main thread | ms | |
|---|---|---|
| Draw world | 9.3 | plants 3.95 (~650 draws), map 2.3, far view 1.3, space 0.9, water 0.55 |
| Plants update | 2.3 | bend 1.2, placing 0.5 |
| Client step | 2.0 | p99 17: press ground (piles), adopting meshes |
| Water | 1.8 | scan 0.4 |
| Scene update | 1.6 | |
| Present | 1.5 | |
| UI + debugger | 2.4 | the debugger's own, while open |
| Far view update, space bodies | 1.4 | |

## Steps

1. **Plants off the main thread** (~2.3 → 0.3 ms). Finding a block's plants, placing them (their light,
   the ground under them) and choosing what's drawn run on a worker, from block snapshots; it hands over
   the chosen list. Bending's springs run there too, handing over poses.
2. **Draw lists made off the main thread** (~9 → 4 ms). Culling, choosing and sorting for the map, the far
   view and plants made on a worker; the main thread runs the list. Plants in fewer, larger draws.
3. **Client step budgeted.** Pressing ground into piles off the main thread; adopting meshes within a time
   budget (the 17 ms spikes).
4. **Water's scan on its thread**, from block snapshots.
5. **The frame budget**: one place every deferrable job asks for its share.

Target: the main thread ~8–9 ms in jungle with the debugger closed, 60 fps held while flying.

## Status

- Step 1 started.
  - `jobs::Runner` (`src/client/world/jobs`): a system's own thread, one job a frame; water's moved onto it.
  - Bending: who's bent is decided on the main thread (it reads the map and the catalogue); every bent plant's
    springs step on `Plants bend`'s thread while the frame's drawn, their poses collected the next frame and
    written to each one's texture. Bending itself is on the GPU (`USE_PLANT_BONES`, sprint 131).
  - Placing: the scan (four times a second) only finds stale blocks and queues them; `Plants placed`'s thread
    places the nearest 32 at a time (`plants::Place`) from the blocks round each held (`plants::Blocks`: grabbed
    and let go on the main thread, their shapes held, their rises copied), taken in whenever it's done, used only
    as of the mesh its block still has.
  - Choosing what's drawn: made a little a frame (1 ms), the last list drawn meanwhile (was 6–8 ms the frames it ran);
    at once only when the scene's origin moves. Kept on the main thread: the catalogue's its.
  - Found by profile (DWARF stacks: `perf record --call-graph dwarf -t <main tid>`): Irrlicht's hardware buffers
    expired a sixteenth a frame; the far view's tile places hashed and their boxes placed once; the catalogue's
    meshes aged and flat water's blocks checked twice a second.
  - Item icons: one at a time in a frame with room, written as one frame at most 128 px (water's 512×16384 strip
    took 1.4 s). Adopting meshes: 2 ms a frame at most.
- Step 2: `renderMap`'s grouping is ~0.2% (its cost is the draw calls themselves): fewer, larger draws (blocks'
  buffers merged) is the lever, held for now.
