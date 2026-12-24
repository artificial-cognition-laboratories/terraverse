# Sprint 202: Building at quarters, cheap and quick

**Why.** The quarter has converged as the grain things are built at (sixteenths were too fine to build with), and
building now follows the land: the 1 m selector's rows start at your feet, and furniture sits on whatever's under
it. It feels right. But a part costs far more than a block, and a place by parts takes a visible moment to show:
both get worse exactly where building on the land is meant to be natural, since a camp half a metre off the grid
is all parts.

**The test.** Standing on ground half a metre off the grid, flatten a 16 × 16 camp with the 1 m selector and lay a
stone floor on it, holding the button: every dig and place shows the frame it's made, the server agreeing a step
later with nothing changing, and no flicker of a whole block before its shape. The floor costs the server, the wire
and the save within 2× what the same floor on the grid does, and meshing it is no slower than whole blocks.

## Where it stands (measured from the code, 24 Dec)

A place by parts today:
1. **Client:** `cut.place` sent as a UI event (JSON), **not predicted**: nothing shows until the server answers.
   (A carve is predicted; furniture placed whole is predicted by Luanti's path.)
2. **Server:** applied as it's received, but its map edits are queued and sent only on the next
   `AsyncRunStep`, every `dedicated_server_step` (90 ms).
3. **Wire, per node it's in:** TOCLIENT_ADDNODE (the node, whole), then TOCLIENT_SHAPE (512 bytes), then its
   metadata: `cut:members`, a text record of every part in it, sent apart. The client draws the node whole until
   its shape comes.
4. **Client again:** the shape remeshes its block and every block round it that the smoothing reaches, the next
   frame (`Client::flushGround`), and rebuilds the body's physics for that block (`m_body_ground`).

What a part keeps: a 16³ shape (512 bytes) in its block, and the `cut:members` text in the metadata of every node
it's in, read and parsed wherever a place checks what's near (`near`, `fits`, `riseAt`, the server's `members`).
A whole block is 4 bytes.

## Decisions

- **The quarter is the grain of what's built.** A node's parts are a 4 × 4 × 4 mask, 64 bits. Sixteenth shapes stay
  only where something is genuinely finer (smoothed natural ground as the field makes it, which is quarters already
  at GRAIN 4; carved logs, if anything still cuts at sixteenths: to check).
- **Predicted, then confirmed.** Every build action (carve, place by parts, place whole) shows at once on the
  client by the same rules the server judges by (`cut/blocks.h`), and the server's answer only corrects.
- **One change, one message.** A node changed by a build goes to clients as one packet: its node, its mask and its
  parts together, never the whole block first.
- **Sent when it's done, not on the next step.** A player's build action flushes its map edits as it's applied.
- **Optimise only what's measured.** Phase A's numbers decide B and C's order; anything that doesn't move them waits.

## Phases

### 0. Building follows the land (done, 24 Dec)
- The 1 m selector's rows start at the level you stand on (to the quarter, kept while airborne); across, the world's
  metre. On the grid it's Luanti's whole block as before; off it, a metre by parts across the two nodes it's in.
  What's built lines up with itself; furniture and what's drawn as itself is never carved.
- Furniture (a block drawn from a shape) sits on the ground under it, sunk by quarters into a cut block's empty top:
  its mesh, boxes and seat with it (`engine/build/define/content/sunk.h`, param2 bits 4–5).
- Tests: `tests/game/placing.cpp` (a metre off the grid), `tests/game/furnishing.cpp` (sitting on cut ground).

### A. Measure
- A trace of one place and one carve, end to end: input → sent → received → applied → sent back → received →
  meshed → drawn, each a `trace` zone, so the debugger's Performance report shows where the time goes.
- `bun perf:build` (a TestGame and a body, or `--body`): lays the test's floor off the grid and on it, and reports
  latency per action (median, worst), bytes on the wire and in the save, server time per action, mesh time per
  block, and the body's physics rebuild.
- The baseline written into this plan before B starts.

### B. Quick
- Predict a place by parts on the client (as carving is): the node and its shape set at once, the server's echo a
  no-op when it agrees (`handleCommand_Shape` already skips a shape it has).
- Flush a build action's map edits when it's applied, not on the next server step.
- One packet for a built node: content, param2, mask, parts (protocol bump). No whole-block flash.
- Remesh only what a built change reaches: its block and the blocks it touches, not the smoothing's reach (a built
  node isn't natural ground: the field doesn't run into it).
- The body's physics for a changed block updated by the node, not rebuilt whole, if A shows it matters.

### C. Cheap
- `Quarters`: a node's parts as 64 bits, in its block beside the nodes, as `Shape` is now; drawn, boxed, collided
  and pointed at from it. `Shape` kept for what's finer (see decisions), or retired if nothing is.
- What's placed recorded in binary in the block (a part's box in quarters and its item), not as text in node
  metadata; read without parsing. Or no record at all: see questions.
- The map format bumped; old worlds' shapes read and turned to quarters where they're whole quarters.
- Sent as 8 bytes, not 512.

### D. Checks
- The test's floor, as `tests/game/placing.cpp` cases, on and off the grid: what's placed, dug, given back.
- A client-side test of prediction matching the server (the same `blocks.h` rules, the same result).
- `bun check:land` (ground shapes are touched), the map format and protocol bumps, `bun perf:build` against A's
  baseline.

## Answers (24 Dec)
All three recommendations taken: keep a compact record of what's placed (by volume waits for mass); two materials in
a node next sprint; sixteenths stay only where something cut finer needs them (snow melting, a shovel's scoop, a
strike), so `Shape` holds quarters and turns to sixteenths only when cut finer.

## Built (24 Dec)

**Measured first** (`tests/game/building.cpp`: a 16 × 16 stone floor, on the grid as whole blocks and half a metre up
by parts; `tests/benchmarks/client/bench_build_mesh.cpp`: that block meshed):

| | baseline | now |
|---|---:|---:|
| Server time a place, off the grid (median) | 12.6 µs | 8 µs |
| Packets a place, off the grid (on: 1) | 6 | 4 |
| Bytes on the wire a place, off the grid (on: 14) | 702 | 109 |
| The floor's block saved, off the grid (on: 196) | 2797 B | 1402 B |
| Meshing the off-grid block (whole: 0.84 ms) | 3.6 ms | 1.15 ms |
| What the placer waits to see it | a server step (≤ 90 ms) + a round trip + a remesh | the frame they click |

Server CPU never was the latency: no prediction, waiting for the step, three packets a node with a frame of it whole,
and the mesh.

- **Predicted.** `Cutting::predict(Laying)` writes the node and its shape the frame they click, from the same rule
  the server places by (`blocks::laid`, beside `blocks::carved`); the server's echo is a no-op when it agrees (an
  ADDNODE the client already has is skipped). A refused place sends the blocks back as they are (`Cuts::resend`),
  so a wrong guess corrects itself; so does a carve out of reach.
- **Sent as done.** `Server::sendMapEdits` (the step's loop, moved out) runs at the end of every player packet too:
  what a player does goes out at once, not at the next step.
- **One packet a node.** TOCLIENT_ADDNODE carries the node's shape (protocol 132), applied with it and remeshed once,
  so no client draws it whole for a frame; the separate shape isn't sent again.
- **Quarters.** `shape::Shape` holds a 64-bit mask while it's whole quarters, every sixteenth (shared, copied on
  write) only once cut finer, and settles back as it's kept. 9 bytes saved and sent, not 512 (map format 37; formats
  30–36 read, their shapes settled to quarters). Its library has tests now (`library/universe/form/shape/tests`).
- **The record in the block.** `record::Placed` (library `cut`), by node, a few bytes a member, saved with the block
  and sent as TOCLIENT_PLACED; an old block's text records (`cut:members` metadata) read into it on load. Aiming
  read the text about a thousand times a frame (`between` along the ray); it's a lookup now.
- **The mesher.** A cut node at quarters is drawn on the 4³ grid where what's across is at quarters too; rows read
  once; the light's cut-node lookups by index, not a hash (the cut floor's light was most of it); a whole block
  under a cut node that fills its side draws no hidden face; far detail no longer coarsens quarters into sixteenths.
- **Tests.** `tests/game/placing.cpp`: the client's prediction is what the server places, case by case, and a refusal
  sends the blocks back. `tests/game/building.cpp`: the floor's budgets (packets, bytes, save, time).
  `test_shape.cpp`: quarters and the record kept with the block, and read from format 36. `test_content_mapblock`:
  quarters draw exactly what sixteenths draw; no hidden face under a cut floor. `bun perf` budgets for
  `build.mesh.*` and `build.copy.*`.

**Left, not measured:** remeshing only the touched blocks for a built node (the smoothing's reach is queued behind
the urgent near blocks, so it shouldn't delay what's seen, but it's mesh work); the body's physics by node (it's
rebuilt at most four times a second already). An end-to-end latency check through a body (`--body`) isn't written:
the server and client halves are each tested, the wire between them isn't.

## Not this sprint
Amounts by mass in the inventory; two materials in a node; structural strength; far view of parts (it draws nodes
whole).
