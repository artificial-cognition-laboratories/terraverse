# effects

Effects made of voxels (sprint 183): fire, frost, sparks, mana. An effect is data, its emitters each throwing
voxels from a shape, pushed by forces, shaped over their lives by curves. It's played at a place, pointing a way,
from a seed, and stepped each frame; the client draws what it gathered (`src/engine/render/effects`). Pure: no
engine, no GPU. The same definitions, seeds and steps make the same voxels, which is what lets the server send an
effect once and every client play it alike (step 4 of the sprint).

## The door: `effects.h`

| Part | What |
|---|---|
| `EffectDef`, `EmitterDef` (`src/def.h`) | What an effect is: plain data, metres and seconds |
| `read::effect`, `read::file` | From JSON, each field checked once (`errors::BadDef` says where and why); `read::json`, `read::file`, `read::text` the other way |
| `bake(def)` → `Def` | Made ready to step: each curve sampled into a table. Shared, so an effect replaced keeps what it threw |
| `Effects` | Plays (`play`, `move`, `stop`), steps (`step(dt, solid)`), gathers by blend (`glow`, `solid`), counts (`stats`) |

## A definition

```json
{ "name": "sparks", "life": 0.1, "emitters": [{
	"shape": "cone", "angle": 60, "burst": 1500,
	"speed": [3, 11], "life": [0.6, 1.6], "size": [0.03, 0.06],
	"grow": [[0, 1], [1, 0.3]],
	"colour": [[0, "#fff8e0"], [0.4, "#ffc040"], [1, "#a02808"]],
	"emission": [[0, 4], [1, 0.3]],
	"blend": "glow",
	"forces": { "gravity": 9.8, "drag": 0.4 },
	"collide": "bounce", "bounce": 0.45 }] }
```

- **Shapes**: point, sphere, shell, ring, disc, cone, line, each turned to the effect's way.
- **Forces**: gravity, drag, churn (curl noise: swirls without gathering), swirl (round the way), pull (to the place).
- **Curves** are a number, or `[[at, value], ...]` over a voxel's life; colours `"#rrggbb"`, sRGB, made linear.
- **Blend**: `glow` is light screened over what's behind (never written to depth, so it needs no sorting); `solid`
  is a lit cube.
- **Collide**: `bounce` or `settle` against the blocks `step` is given (`Solid`: is the node at x, y, z solid).

The reference set is `lab/effects.json`, made in the lab: `bun dev:effects` (`terraverse --lab effects`).

## Inside

- `Playing` (`src/playing.h`): each effect played, a slot (`Owner`) of its place, age and what it owes each
  emitter. A rate is spread across a step, along the way the effect moved, each voxel aged by how late in the step it
  came, so a fast trail is a line, not beads. A slot is free once its effect has stopped and its voxels are gone; an
  `Id` names a slot and which play of it, so an old one does nothing.
- `Pool` (`src/pool.h`): every voxel alive as flat arrays, never an object each. Stepped, collided, aged, the dead
  swapped out for the last, the rest gathered to draw. A throw past the cap (`Opts::most`) is dropped and counted.

## Threads

One: the client's main thread steps it and draws what it gathered. Nothing in it is shared.

## Owed

- The step is on the CPU: about 1 ms for 35k voxels on the developer's machine, and the draw's instance build
  about as much again. A compute step (the driver's `runCompute`, as the map's blocks use) when the budget needs it.
- Lights that move, HDR emission into bloom (step 3); effects over the wire (step 4); trails, lightning, rings and
  domes as shapes of their own (step 5).
