# Sprint 177: creatures in the world

The faunagen lab's creatures (sprint 175) walk in the game. Asked for by Cody, 16 Dec 2026: "lets get our first
basic species into the game, simple movement and health. and a spawn egg so i can spawn them."

**The measure:** in creative, Cody takes a deer egg from the inventory's nature, places it, and a deer stands
there, wanders off a few strides at a time, its legs walking the ground as in the lab; punched, it runs, and
punched enough it's gone.

## Decisions

- **A creature is an entity of kind `core:creature`** (`server/game/creatures`), named by its preset and seed
  (`fauna::Named`, written "deer 1234": the library's, so server and client make the same body from it). The
  server moves it: stands 2–7 s, wanders 2–7 s at a walk (Froude 0.12 for its legs), turning at most 1.6 rad/s;
  walked into what it can't step up (a block for one with a hip over 0.4 m, half one below), it turns away. It's
  physical (the engine's collision), its box about its standing size.
- **Health is the engine's**: `fleshy` 100, hurt by what punches it as a player is; its most is 2·∛kg (a crow 2,
  a deer 11, a horse 16; 2..40). Hurt, it runs from what hurt it at 0.75 of its top speed for 5 s; at none it's
  gone. What it saves: its name, its heading, its health.
- **Each client poses it** (`client/world/objects/creature.h`, the visual "creature"): its rig and cubes made once
  from its name, a Walker each frame from where it's drawn and how fast that moves, its feet on the map's ground
  (`groundUnder`, the figure's), its faces rebuilt each frame under the object's shader and light. Nothing of a
  pose goes over the wire: an object's properties carry its name (`creature`, protocol 124).
- **An egg of each preset** (`core:egg_<preset>`, the creative inventory's nature), its icon an egg of its coat's
  colours drawn from fills: placed on the ground, it hatches one there, facing away from who placed it, with a
  seed of its own; used up outside creative.
- **Creatures are a mod's** (`@terraverse/fauna`, `server/creatures.json`, through `content.creatures.create`), each
  with its egg (`fauna:<name>_egg`). The faunagen lab edits that file: its "In game" tab lists them with thumbnails,
  opens one onto the bench, saves, makes new, renames, removes, and adds a favourite ("Add to game").

## Not yet

- Birds walk (hop) and don't fly: the Flyer is in the library, nothing decides when one takes off.
- No water: a creature in water sinks to its floor and walks there.
- No creatures appear by themselves; no drops; nothing it wants (flee from players near, graze, flock).
- A creature's mesh is rebuilt on the CPU each frame (the lab's way): fine for a few dozen; a herd of hundreds
  would want the bones skinned on the GPU.

## Log

- **16 Dec, built.** Library: `fauna::preset`, `Named`, `write`, `named`, `creature` (test:
  ACreatureIsNamedByItsPresetAndSeed). Engine: `OBJECTVISUAL_CREATURE`, `ObjectProperties::creature`, protocol
  124; `server/game/creatures` (the kind, the eggs, `hatch`), `interact::place` hatching an egg;
  `client/world/objects/creature` and GenericCAO's member and calls. Check: `creatures.sh` (`--probe
  creatures`, in tests/run/checks.txt): eggs registered, an egg placed hatches a deer and is used up, it's drawn
  as one, a deer's health (11), it wanders (about 7 m in 20 s) with its feet on the floor, it's saved as itself,
  punched it's hurt and runs (9 m in 2 s), punched enough it's gone. 14 of 14.
- Seen in the game on a headless sway (a temporary hook hatching four on a stone floor laid at the spawn, removed):
  a deer, wolf, crow and lizard standing on the floor in their coats, shadowed, then wandering (the crow hopping).
  Every egg's icon drawn by the page (13). Found on the way: GenericCAO places its object's frame only when
  `getSceneNode()` gives a node, so the creature gives its own (without it, it was drawn off its box).
- Not seen: placing an egg by hand in the game, punching one in the game, a creature on a slope or steps, many at once.
- Engine modules 118 green, fauna tests 24 green, creatures check 14/14.
