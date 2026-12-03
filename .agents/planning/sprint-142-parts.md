# Sprint 142: parts, and a buggy to drive

**Goal:** a mod declares parts and machines made of them, drawn with `shape` and `art`. The proof is
a late-game buggy in the creative menu that you place, get into and drive over the land. It's a
development vehicle and the start of refining vehicles, not part of a survival loop.

**Status:** built 3 Dec 2026, uncommitted. Not yet judged in game.

## Built, and where it differs from the plan below
- The API is `apps/site/content/docs/mods/api/content.md`: named `parts` and a list of `joints`, not `root` and nested
  parts. No `front` or `facing`: everything faces +x. Wheels on springs need a hub part.
- A catalogue part is a `piece::Object` with a `form`, its text `TFO2`; the machine's stays TFM6.
  The wire is `PROTOCOL` 7, the network protocol 112.
- **A part's cells are its definition's**, so changing its shape changes every machine placed with it.
- Drive checks are `bun check:vehicle`, on a live server with the real mod, not `check:moves` scenes.
- Measured: 443 kg, 10 m/s in 3 s, up 1 in 4, the frame 137 collision boxes.
- **Left:** a form part doesn't crumble; the seat's cover is rubber until there's a cloth substance (TEMP in `looks.ts`);
  the hold of a big part is its icon; saving and reloading a world with one in it is checked only through its text.

## Decisions
- **The part is the primitive.** A vehicle is only parts already joined, as a player will later join them.
- **A part is fixed:** placed and joined, never sculpted. Block-built parts stay carvable, and one
  machine can hold both. (Assumed: proposed to Cody, not answered separately.)
- **Buggy first, motorbike next** (sprint 143). Four wheels drive on the physics we have; a bike also
  needs balance, steering rake and a straddling rider.
- **No cart.**

## The API (names open)
```ts
const wheel = content.parts.create("vehicles:wheel", { shape: wheelShape, mass: 14 })
const engine = content.parts.create("vehicles:engine", { shape: engineShape, mass: 90, engine: { kW: 75, rpm: 7000 } })
const frame = content.parts.create("vehicles:buggy_frame", { shape: frameShape, mass: 260 })
const seat = content.parts.create("vehicles:seat", { shape: seatShape, mass: 12, seat: { at: [4, 5, 4], facing: "x" } })

content.machines.create("vehicles:buggy", {
    root: frame,
    joints: [
        { part: engine, at: [6, 10, 0], joint: "fixed" },
        { part: seat, at: [18, 8, 0], joint: "fixed" },
        { part: wheel, at: [38, 6, 14], axis: "z", joint: "steered", spring: { travel: "long", firmness: "soft" } },
        // … the other three
    ],
})
```
- Sixteenths of a metre, in the shape's own axes. Joint kinds and spring steps are the engine's (`piece::JOINTS`, `TRAVELS`, `FIRMNESSES`).
- **`mass` is stated**, as the seat's and engine's are now (`_machine.mass`). At a sixteenth's grain
  a tube is a solid bar: a 2 × 2 cell steel one weighs about 120 kg a metre. The cells' substances
  share the mass out, so the balance is still derived.
- A bad part or machine fails in `terral check`, naming the field.

## Phases
### 0. Make room
`library/physics/world.cpp` is 2,443 lines. Its wheels (`roll`, `inputs`, `follow`, `wheeledMass`,
`withWheels`) become a `vehicle` module, with no change in behaviour. `workshop::compile` leaves `motion.cpp`.
**Done when** TestPhysics, TestMachine and `check:moves` pass as before.

### 1. Parts through the wire
- `content.parts` beside `content/items.ts`, then `ops.ts` (`bun run gen`, PROTOCOL bump), `sidecar/content.cpp`, `server/game/mods.cpp`.
- The grid carries each colour's substance as well as its colour. Today it has colour only.
- Definitions reach the client with the content (network protocol bump from 111). Both sides compile
  machines, because the driver's client predicts, so both need them.

### 2. A machine holds parts
- `piece::Machine::Part` is an `Object` **or** a named catalogue part. The text becomes TFM7 and TFM6 still reads.
  A machine naming a part the world doesn't have says so and stays put. It never vanishes.
- `compile`: cells merged into boxes, a round part on an axle found as now (`roundAbout`), seat and engine from the part.
- Draw: `generateMachineMesh` uses the voxel faces `held::mesh` uses. Shape z is toward you and the
  world is left-handed: settle the conversion once, with a test on an asymmetric part.
- Pointing, boxes and faces work on a part. Sculpt, hollow, round and paint refuse with a reason.
- **Audit first:** every use of `part.object` (`game.cpp`, `content_cao.cpp`, `machine.cpp`,
  `workshop.cpp`, fracture). This is the sprint's biggest unknown.

### 3. Machines, and the creative menu
- `content.machines` builds a `piece::Machine`. It gets an item with an icon drawn from the assembled shapes
  and a **Vehicles** tab. Placing it spawns the machine on the ground, facing your way (creative only).
- `terral art render` draws the assembled machine, and `terral check` covers it.

### 4. The buggy (`registry/mods/vehicles`)
- About 3 m long: tube frame, roll cage, seat, rear engine, four knobbly tyres, long soft springs, rear drive. Around 450 kg and 75 kW.
- Iterate on the sheet, then you judge it in game. The terra-art skill gains `references/machines.md`.
- Drive scenes for `check:moves`: pull away, brake, steer, climb a slope, cross rough ground, not tip over in a hard turn.

## Done means
- TestMachine: parts read and write, compile to the stated mass, and wheels are found. `check:mods`, `check:moves` and a headless boot pass.
- Cody takes it from creative, places it, drives it over hills, gets out, reloads the world and finds it there.

## Left out
Crafting and bench assembly, fuel, damage, sounds, lights, passengers, a speedo, a seated pose beyond
what exists (the figure may look wrong in the seat: noted, not hidden), and player-made parts.

## Added after the first drive (3 Dec)
- **Buggy II** (`vehicles:buggy2`) beside the first. `bun check:vehicle` drives both.
- **Sat:** `Stance::SIT`, posed by hand in `figure/seated`, until a recorded one. Other players see it upright, not tipped with the machine.
- **F** gets in and out, and opens a tool's menu; the workshop is on `` ` `` (`keymap_workshop`).
- **Getting out** is beside it, on the side looked to (`client/world/player/getting_out`).
- **Wheel ruts are off** (`pile::WHEELS_PRESS`, TEMP). Footprints stay.

## The feel (3 Dec)
- **Ours, not Jolt's:** pedals and steering (`physics/driver`), gearbox (`physics/powertrain`), traction, per-wheel
  steering and brakes (`physics/vehicle`). Jolt keeps the tyres and springs.
- An engine part says its `gears` (km/h each) and `slip`. S brakes, then reverses; Space is the handbrake.
- `bun check:vehicle` holds them to it: no wheelspin, 0-40 km/h, a full-lock turn flat out, the stopping distance.
- Buggy 75 to 45 kW, Buggy II 110 to 65: with the wheelspin gone the old power lifted the front.
- A shape's union skips what's too far away to matter: the vehicles mod checks in 6 s, was 49.

## Next: sprint 143, the motorbike
Jolt's `MotorcycleController` (its header says it's still in development) chosen when the wheels are in one line, a raked
steering axis, forks that turn with the wheel, a stand when riderless, and a straddling pose.

## Risks
- **`part.object` is everywhere.** If the audit finds too much, a part gives its own small interface (boxes, mesh, raycast, mass) and callers move to it.
- **Coarse wheels.** At a radius of 6 cells a tyre is visibly stepped. Physics uses a smooth cylinder, so it's only looks; a finer grain for parts is a later choice.
- **Many boxes.** A tube frame may merge to hundreds. Measure it, and cap or simplify for collision.
