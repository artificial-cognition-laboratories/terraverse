# Sprint 145: Ground at speed

A jet's takeoff roll, a car flat out, a low pass over a valley: near the ground at 90 m/s, smooth.
Luanti is built for walking. The world arrives as stored blocks, sent nearest first, meshed at full
detail, and collided with once it's there. At 90 m/s a jet crosses a 16-node block every 0.18 s, and
every one of those stages becomes a wall (sprint 144: the Sabre's roll dropped frames, ran into
ground not read yet, and was thrown out of it when it came).

What we have that Luanti doesn't: **the land is a pure function of the world code.** terragen is
fixed point and the same on any machine. The client can make the world it's about to reach itself,
with no round trip, and the server only has to say what's different. Everything here follows from
that, and from one rule: **work is ordered by when you'll get there, not how far away it is.**

## Where it starts

- Map blocks: emerged by the server round each player. Since sprint 141 the queue is ranked by
  where players are going, 1.5 s ahead (`server/world/load/focus.h`), and `perf:flight` times each
  block from asked to made. Emerge makes about 170–210 chunks (2³ blocks) a second on the
  developer's machine. Trees are the biggest share, then terrain, then light. Sending is still by
  distance, a few blocks each step.
- Meshes: each block at sixteenth detail, uploaded on the main thread as they come.
- Collision: from the client's map blocks (`GroundSnapshot`), built on workers. Since sprint 144 it's
  read 0.75 s ahead along a machine's velocity. Before that, every block was built in the step.
- A driven machine whose ground isn't there runs on into it.

## Decided

- **The whole sprint is done**, every phase, whatever phase 0 shows: each one is a win on its own.
  Phase 0 decides the order of work inside phases, not whether they happen.
- **Phase 3 counts any block matter changes as changed**, sent in full.
- **A world setting turns client generation off**, `tf_client_generate`, for a server that doesn't
  want to share its generator.
- **The developer's machine isn't the baseline.** Budgets are set in milliseconds per stage, not in
  frame rate. The probe also runs on a constrained machine, pinned to 2 cores with workers to
  match (`taskset`), standing in for the low end we support.

## Phase 0: measure

Before changing anything, know what a fast pass costs and where.

- **A pass probe** (`--probe pass`): a machine driven at 30, 60 and 90 m/s, 2 m over natural
  ground, on a real planet code, for 20 s each. With a headless client (`--body`) alongside, so the
  client's stages are measured too.
- What's measured, each stage, both ends:
  - map blocks: time from first needed to generated, sent, received and meshed;
  - collision: blocks built in the step against blocks built ahead;
  - worst frame;
  - corrections, and how far off each was;
  - how many times the ground wasn't there when the machine reached it.
- The same probe at walking pace is the baseline that must not get worse.
- **Exit:** a report (`summary.md` plus `*.jsonl`, the debugger's format) for each speed, saying
  which stage is late first. It decides how deep the later phases go.

## Phase 1: everything along the velocity

Scheduling changes only; no new formats.

- **Interest:** the server and the client each keep a *reach* for every player: the blocks they'll
  be in over the next few seconds, from position, velocity and what they're driving. Walking, a
  ball round them; at speed, a cone ahead. One leaf, used by every stage below.
- **Emerge:** the server generates by time to reach, out to about 3 s ahead.
- **Send:** blocks go by time to reach, with the per-step budget spent ahead before behind.
- **Mesh:** queued by time to reach. Uploads get a per-frame budget measured in milliseconds,
  spread over frames, not landing all in one.
- **Collision:** the machine read-ahead from sprint 144 (`World::lookAhead`) uses the same reach.
- **Getting out of the ground:** a body found inside ground comes out no faster than a set speed,
  not thrown (Jolt's maximum depenetration velocity).
- **Exit:**
  - the pass probe at 90 m/s: no block reached before it's built;
  - no frame over budget from map work;
  - the walking baseline unchanged.

## Phase 2: collision from terragen

Natural ground's collision comes straight from the terrain function, not from map blocks.

- **Ground from the field:** physics asks for a block's ground and gets:
  - for a natural block, its `ground::Top` corners and the solid below, made from terragen on a
    worker. No map read; nothing to wait for; never missing.
  - for an edited block, its map nodes as now, layered over the natural ground (a block built on
    is the map's; one never touched is terragen's).
- **The same on both ends:** client and server collide with identical natural ground, worked out
  in fixed point, so ground stops being a reason for them to part.
- **What decides "edited":** a block the map has as modified since generation. Untouched blocks
  never need reading.
- **Caves and overhangs:** whatever terragen carves comes from the same function. Trees and
  sprigs (`flora/`, `sprig/`) are pure too, and collide as their parts do now.
- **A check, `check:ground-field`:** for sampled blocks of a few codes, collision from the field
  equals collision from the generated map block, exactly.
- **Exit:**
  - the pass probe's collision is never late, at any speed;
  - corrections over natural ground at 90 m/s are rare, under a node;
  - a driven machine never runs into ground that isn't there.

## Phase 3: the client makes the land

The client generates untouched blocks itself, and the server only sends what differs.

- **On the wire:** a block the server would send is either:
  - *untouched*: a few bytes (its position, and the generator's version); or
  - *changed*: the block as now.
  The client makes untouched ones from the world code, on workers, ahead along its reach.
- **Who knows it's untouched:** the server, by the block's modified state since generation, kept
  with the map (a flag, not a diff). Matter that changes a block (water settling, snow, ice, a
  fire's ash) makes it changed, so it's sent.
- **The generator on the client:** `mapgen_terra` runs on the client as on the server. The client
  needs everything that decides a block: the world code, the generator version, the biome and
  block tables (the server's registry, already sent as content), and lakes (made once per code and
  kept: worked out by the client, or sent once at join).
- **Lighting:** worked out where the block's made, as the server does now.
- **Trust:** the server stays the authority. A client's untouched block is only ever the
  generator's output for that code. The check below holds client and server generation identical,
  and a version mismatch makes the server send the block in full.
- **Joining a world:** the client gets the world code at join (it already does, for the far view
  and planetarium). A server can turn client generation off (`tf_client_generate = false`) for
  worlds whose generation it doesn't want to share.
- **A check, `check:client-land`:** the same blocks made by a headless client and by the server
  are byte-identical, for several codes and bodies, across seams.
- **Exit:**
  - the pass probe at 90 m/s with network latency added (100 ms): no block late;
  - bytes sent while flying over untouched land fall by an order of magnitude.

## Phase 4: detail by speed

What isn't near doesn't need sixteenths.

- **The far view comes in closer:** `far/` already draws terrain to the horizon from terragen.
  Its near edge moves in to meet a bubble of full-detail blocks round the player.
- **A bubble sized by speed:** walking, today's near range at full detail. At speed:
  - full meshes only in a strip under and just ahead of the vehicle;
  - far-view tiles beyond, at their normal resolution.
- **The seam between the two:** no gaps or cracks where full meshes meet tiles, and no popping as
  the bubble shrinks and grows. Blocks change detail with hysteresis, never every frame.
- **Exit:**
  - the pass probe at 90 m/s holds a steady frame on the reference machine;
  - walking looks exactly as it does now.

## Not in this sprint

- **Server-side simulation by reach:** active block modifiers, matter and weather at a distance.
  Those stay as they are.
- **Flight above the ground:** at altitude the far view already covers what's seen. This sprint is
  about near the ground.
- **Aircraft stability:** the Sabre's yaw, from sprint 144, is its own work.

## Built

### Phase 0 (4 Dec, in progress)

- `--probe pass` (`tests/probe/pass.cpp`) and `tests/checks/pass.sh`: a headless server carries a
  body east over the land, 2 nodes over the ground, at each of PASS_SPEEDS. The body rides an
  entity the probe moves, as a passenger rides a vehicle. The body is joined by a run secret
  (`--body --pace`, `PASS_VISION=WxH` to draw). `LOW=1` pins both to 2 cores. Lines go to
  `.output/perf/pass.txt`.
- `headless::Pace` (`--pace`): each second, the body's step time (mean, worst, steps over 16.7 ms),
  and for its own block and the block a second on, whether each is missing, has come, or is meshed.
- First numbers (developer's machine, TF27.dGVycmE, a body seeing 160×90, 10 s a speed):

  | | 30 m/s | 90 m/s |
  |---|---|---|
  | server: the block a second on not generated | 3–6% of steps | 86–91% |
  | server: its own block not generated | 1–3% | 8–10% |
  | client: the block a second on missing | 5–15% | 75–97% |
  | client: its own block come, not meshed | ~0% | up to 45% |
  | client: step mean / worst | 4 / 15 ms | 4–5 / 13 ms |

  **Generation is late first.** At 90 m/s the server hasn't made the block a second ahead most of
  the time, so neither sending nor meshing gets a chance. Meshing is late second. The step time
  isn't the problem in a body; in the real game the cost of drawing and uploading has to be measured
  separately.
- On 2 cores (`LOW=1`), before phase 1: the server missed the block a second ahead 22% of steps at
  30 m/s and 87% at 90 m/s.
- Not measured: collision built in the step against ahead, and corrections. The client's speed
  wobbles because the carrier (an item entity) has physics of its own; a kinematic carrier would
  fix that.

### Phase 1 (4 Dec)

- `Reach` (`server/world/load/reach.h`): the blocks along a player's way, 3 s on (at most the
  generate distance), a block either side, two under and one over, soonest first.
  `RemoteClient::GetNextBlocks` generates and sends those before the shells. They're sent with a
  priority of their time to reach, so they go ahead of everything else.
- pass at 90 m/s, the block a second on: on the client, meshed 90–97% of steps (it was 2–25%); on
  the server, not generated 19% (it was 86–91%). On 2 cores the server misses it 26% (it was 87%).
- Mesh uploads already had a per-frame budget (`MeshUploads`, sprint 133); meshing keeps up once
  blocks arrive in order.
- Getting out of the ground: nothing to change. Jolt's solver moves bodies out by position alone
  and adds no velocity, so the throws came from client and server correcting each other over ground
  one had and the other didn't. Phase 2 and 3 remove that.

### Phase 3, with phase 2's core (4 Dec)

Collision from terragen needs a block's nodes as the generator makes them, so phases 2 and 3 share
one piece: the client generating land.

- **Land is the same whatever order it's made in.** `check:land-order` (`tests/checks/land-order.sh`,
  `--probe land-order`) makes a square of blocks one at a time in two fresh worlds, in two orders,
  and compares each inner block's hash as generated. Before: 21 of 196 differed. Three causes,
  fixed:
  - A chunk wrote its margin into neighbours not yet made, and they kept it: a chunk now writes
    only its own blocks (`MMVManip::blitBackWithin`), and its cut shapes, sprigs and rises only into
    those.
  - A chunk read its neighbours' finished nodes (a rise was kept or dropped by a trunk over it in
    the chunk above): every chunk now starts blank, margin too (`ServerMap::initBlockMake`).
  - Sprigs, shapes and fills were written in hash-map order: they now write in key order.
  - `check:atlas-land` (0 wrong, 0 misplaced rises) and `check:far` (100% ground and water) still
    pass.
- **A block's natural hash** (`shared/map/natural`): FNV-1a over the bytes a block is sent as,
  taken by emerge as each chunk's finished (`MapBlock::natural`), before the server's own
  after-steps (shore water, matter). In memory only: blocks loaded from disk after a restart go
  whole.
- **The generator standing alone**, `Maker` (`server/world/generate/maker`). It makes the chunk
  holding a block as emerge does, into a scratch map, given node definitions, the atlas and the
  generator's settings (`Maker::settingsOf`). Biomes are read by one function both sides use
  (`generate/biomes.h`). `check:land-order`'s first run also remakes every block with a Maker:
  0 of 196 differ, byte for byte.
- **On the wire** (protocol 115):
  - `TOCLIENT_GENERATOR` on join;
  - `TOCLIENT_NATURAL {pos, hash}` in place of a block that still hashes as generated
    (`NaturalSends`, a leaf the server holds);
  - `TOSERVER_NATURAL_MISS` when the client makes one differently, after which it's sent whole.
  - `tf_client_generate = false` in world.mt keeps the generator to the server.
- **The client** (`client/world/land/Lands`): Makers on up to 4 workers, chunks made as they're
  announced, and also ahead along the player's (or their vehicle's) way. A natural block goes into
  the decoder as a promise of its bytes, in its place in the order. Packets that touch the map are
  held, without waiting, until the blocks sent before them are in (`Client::m_after_blocks`;
  waiting made the worst step 35–220 ms).
- pass at 90 m/s: 3 407 blocks sent as hashes, 31 whole (99%); client steps mean 6–8 ms, worst
  14–32 ms; the block a second on meshed 92–98% of steps.
- Open:
  - **The spawn block** is made differently by the client, every run, so it's asked for whole.
    It's the block the server generates at start-up; generated normally, the same block matches.
  - **The client's atlas window** is read by its land workers while the main thread may change it.
  - **The server still has to generate a block** before it can call it natural. Never-generated
    land is natural by definition, so it could be announced without generating it; that would
    remove the server's generation from the client's path.
  - **The natural hash isn't kept on disk.**

### After phase 3 (4 Dec, afternoon)

- **Land made once in a local game.** `tf_client_generate` is now `remote` (the default),
  `always` or `never`. With `remote`, a client on this machine is sent every block whole: the
  server's made it already and the wire's free, so making it again only doubled the work. The pass
  check sets `always` (`PASS_CLIENT_GENERATE`).
- **Never-made land announced before the server makes it.** Along a player's way, the server first
  looks on disk without generating (an emerge with no generation, `EMERGE_UNMADE` when it isn't
  there). A block never made goes as `TOCLIENT_UNMADE {pos}` (protocol 116), and the client makes
  it and takes it as made. The server still generates it, for what of its own goes there: tried
  without, the pass's carrier ran into unloaded blocks and the server stored it away. When the
  server's made it, the block goes again, natural (14 bytes) or whole. `NaturalSends` keeps the
  never-made set, cleared as the server's chunks finish.
- pass at 90 m/s: 809 blocks announced before the server made them, 2 992 natural, 31 whole.

### Phase 4 (4 Dec)

- **Measured first:** `TestFarPass` (FAR_PASS=1, `tests/unit/test_far_pass.cpp`) flies the far
  view's tiles 30 m over the pass's planet, in real time, a frame at a time. At 90 m/s no tile near
  the eye is ever a stand-in. At 200 m/s there are some only in the first two seconds. An update
  costs 0.3 ms. The far tiles keep up; what doesn't is the near world.
- **Full detail sized by speed** already existed for the body's own flight (`FLIGHT_TIERS`: 64
  blocks from 100 m/s, 16 from 400), but riding skipped it, so a jet low at 200 m/s still asked
  for the whole near world. Riding now takes the tier from its vehicle's speed (not its height:
  `Body::ride` doesn't ask the land below). Where the near world stops, the far view already
  draws every column it doesn't (`far/mask.h`), so a smaller near world leaves no gap.
- Not seen in a window: how it looks at the near world's edge as the tier changes.

### Open items closed (4 Dec, evening)

- **The atlas window and the land workers.** The atlas was already safe to read across threads (a
  window change builds a new layout and swaps it in; old ones are kept while in use). What wasn't:
  a chunk made across a change could mix two windows, and `Lands` kept chunks by position alone, so
  after a change it served the old window's land (wrong, and trusted, for a never-made block).
  `Maker::chunk` now makes a chunk again if the window changed meanwhile, and `Lands` lets go of
  what it kept when the window changes.
- **The spawn block.** Its flags byte differed: the start-up spawn search left a placeholder, and
  `initBlockMake` set `is_underground` only on blocks it created. Every block of the chunk being
  made now gets it by the same rule. The pass: 0 made differently.
- **The natural hash on disk:** block format 34 keeps it after the node timers, on disk only
  (TestMapBlock round-trips it). Not yet seen end to end across a server restart.
- **`Reach`** moved to `shared/map/` (both sides use it). The path-ahead pick is a leaf of its own,
  `Ahead` (`server/app/network/ahead.h`). `clientiface.cpp` is 1001 lines, 14 over where it
  was before the sprint: the call into `Ahead`, and the shells passing over what it picked.
- **The near world by height, riding too.** How much of the near world a body in the air needs is
  its own leaf, `Aloft` (`client/world/player/aloft.h`), out of `Body` (885 → 865 lines): it looks
  at the land below on a worker and picks the tier. `Body` asks it `flying` (on its own power, and
  only clear of the land, as before) or `riding` (now by height as well as speed). So a plane
  cruising slowly, 64 to 200 m up, no longer loads a circle of ground the far view already draws.
  Not seen in a window.
