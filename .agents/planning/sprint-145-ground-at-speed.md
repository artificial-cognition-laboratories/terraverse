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

- Map blocks: emerged by the server round each player, sent by distance, a few each step.
- Meshes: each block at sixteenth detail, uploaded on the main thread as they come.
- Collision: from the client's map blocks (`GroundSnapshot`), built on workers. Since sprint 144 it's
  read 0.75 s ahead along a machine's velocity. Before that, every block was built in the step.
- A driven machine whose ground isn't there runs on into it.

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

(as it lands)
