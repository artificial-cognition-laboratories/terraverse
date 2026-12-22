# Sprint 190: scenes, a map described rather than placed

Holdout's yard is coordinates. `horde/server/yard` fills walls block by block, and the rules read the same
numbers for where the windows, the door, the gun and the start are: the map and the game are one file, and every
building more is more numbers. That holds two rooms; it doesn't hold a real siege map (several buildings,
floors, stairs, lava, machines that open doors and sell perks), and it isn't a language anyone, a person or a
model, writes a good scene in.

This sprint makes a map something you **describe**: named, nested, relational, parametric, compiled to blocks.
It's the ground every Holdout map and every structure Survival will scatter stands on.

## The language (decided 22 Dec)

What makes a scene writable, by a person or an LLM: names, not numbers; relations, not positions; parameters, not
copies; a small vocabulary. `store.west.door({ width: 2 })` can't be put in the wrong place; `[ox + 12, oy + 1, oz + 7]`
is a guess.

Three layers, each compiling into the one under it:

1. **Things** (shared mods): props, mechanisms and devices, each a kind whose behaviour its mod owns.
   - A **prop** is a shape placed and collidable, doing nothing: a table, a shelf, rubble.
   - A **mechanism** is a shape held to the world by a hinge or a slide: a door, a gate, a lift. The engine has
     hinges (`workshop/motion.h`) and an object pinned to the world (`Motion::pin`, a felled tree's hinge wood).
   - A **device** is a prop with behaviour: a perk machine, a wall buy, a power switch, an upgrade machine.
2. **Architecture**, in blocks: buildings, floors, walls, openings, stairs, roofs, paths, pools. Pure TypeScript
   that ends in `world.fill` and `world.set`: no engine change. A library mod, `@terraverse/build`, for every game.
3. **The map**: buildings, land features and named **marks** put together. The rules ask `map.marks.start`, and
   never hold a coordinate.

```ts
const town = Scene({ origin: at })
const yard = town.building("yard", { size: [12, 16], walls: "core:stone_bricks" })
const store = town.building("store", { beside: [yard, "east"], size: [12, 16] })
store.west.door("door", { width: 2, height: 3, fill: "materials:steel" })   // the wall it shares with the yard
yard.south.window("south", { width: 2, height: 2, boards: "materials:timber" })
yard.mark("start", { at: "middle" })
```

Rules of the language:
- **The scene says what goes where; mods say what each kind does.** Kinds are a table, never a branch.
- **An opening and what fills it are declared together**, so the check knows a door that doesn't fit its gap.
- **A reset puts everything back**: blocks by the bulk paste, mechanisms and devices to their start.
- **The horde reads the map's walking graph**, doors its edges, open or shut.

## Where it's placed

The language never runs in play. A scene compiles to **data**: the copy format `world.copy` already makes (a
palette and cells). In play that data is placed: at a match's start (Holdout rebuilds what the last match broke),
and later as the world is made (structures placed by the engine's own generation, for Survival's ruins and towns).

`world.paste` puts down a cell at a time through `env.setNode`, each one lit and announced on its own: fine for the
yard, seconds for a real map (100×100×30 is 300k cells). It becomes one bulk write, lit once.

No hook running mod code during generation: the engine makes chunks on its own threads, and a round trip to the
sidecar per chunk would stall the world on a mod (Luanti's `on_generated` is its main source of map lag). Data
the engine places itself does everything these games need.

## Seeing it

A model writes a fair first draft blind; it gets to a good one by seeing and checking:
- **`terra view`**: shots of a compiled map from a few angles and a plan from above, headless.
- **A map check at prepare**: every room reached from the start, every window over open ground, nothing
  floating, stairs climbable; a failure names its place.

## Steps

1. **Flat land.** A disc or cube's `land: "flat"`: one height, stone under a top, nothing growing. Holdout on it.
2. **The bulk paste.** `world.paste` writes its area in one pass and lights it once.
3. **`@terraverse/build`**, the architecture: `Scene`, buildings, walls by side, openings, marks. Compiles to
   fills and sets. Holdout's yard rebuilt in it, the same yard, its rules reading marks.
4. **`terra view` and the map check.**
5. **Placed props** (the engine: a shape in the world, static, collidable), then a first furniture mod.
6. **Mechanisms**: a door on a hinge, with limits and a motor; the horde's path through it.
7. **Devices**: a mod told when a placed thing is used, and keeping its state.
8. Later, when Survival needs it: **structures placed as the world is made**.

Steps 1-3 this sprint; 4-7 each their own after.

## Outcome (22 Dec): steps 1-3

1. **Flat land** was in the engine already: the world code's relief (`Relief::Flat`, a byte before a plane's
   seven), which the create menu used and a server couldn't ask for. Now `world.relief: "flat"` in
   `server.config.ts` (apps/cli `world.ts` writes the byte; `config.ts` refuses it with `land: "noise"`, whose hills
   are its own). Both halves pinned to one layout: `world.test.ts`, and terragen's `PlaneWorld` reading it.
   Holdout is a flat disc of the planet's land.
2. **The bulk write** is `Map::setNodes`: each place set as `addNodeAndUpdate` sets it, through the same
   `set_node_in_block` (so what lay on a changed node, shapes, plants, grass, goes as it does one at a time), lit
   in one pass; `ServerMap` queues only liquids by it, not a structure's air. `Blocks::write` is the mod API's one
   door to it, one `MEET_OTHER` for the area; `fill`, `replace` and `paste` all go through it. `paste` checks every
   cell against its palette before writing any: a structure is put down whole or not at all (it used to stop
   halfway). Proof: `VoxelAlgorithms: many nodes set at once are lit as one by one` (twin maps, every node equal).
   Lakes still ignore area edits (`terraEdited` looks at single nodes), as they already did for planting and
   felling: a structure pasted across a river doesn't dam it.
3. **`@terraverse/build`**: `Scene`, `Building`, `Wall` (doors, windows, face marks), `SIDES` as data, `Writes`
   cutting areas to 64. The yard is a scene; its handle the rules use is unchanged and derived from names. Proof:
   built beside the old yard into memory, all 80,612 cells and every place the rules read agree; the scene's own
   rules in `registry/mods/build/tests` (in `bun check`); `check:holdout` green on the flat disc, the yard built at
   a match's start and again after its end.

Not done, and next: floors and stairs, roofs, the map compiled at prepare and pasted, `terra view` and the check
(step 4). A game's world is made the first time it's played and kept, so a Holdout world made before this stays
noise until its folder (`games/holdout`) goes.

## Outcome: step 4

The check and the view, both engine-free. `scene.model()` lays the scene (the one `lay` that `build` uses) into a
`Grid`; `Check` asks standing / reached / sealed / windows of it, each problem naming its place; `build()` refuses
a scene that fails and writes nothing. `tools/view.ts` draws a plan and two isometrics to `.output/view/<fn>/`, PNG
written by hand (no dependency). The yard declares `walk: { from: "start", sealed: true }` and passes; it's still
the old yard to the block. Tests: `tests/check.test.ts`, one scene per failure. Not drawn yet: area marks (the gun).
It isn't `terra view` yet: a scene is a mod's function, and terra doesn't load mod code outside the game.

## Outcome: step 5, the general language, and the town's skeleton

Rebuilt on one idea: a scene is parts, each laying its blocks in a phase (`layers.ts`: clear, ground, surface,
structure, floors, stairs, openings, detail), so a new kind of part never needs a branch in the scene. Parts:
buildings of storeys (`storey.ts`: sides, partitions, stairs, marks), roofs as a table by kind (`roof.ts`), walls
standing alone, paint, regions, outdoor marks, loose blocks. Names (`names.ts`) and the site every part is given
(`site.ts`) replace a fan of callbacks. Buildings that overlap (more than a shared wall) are refused. The check now
walks to every storey and region, and `sealed` means the ground's edge is out of reach. The view draws a plan per
floor. Tests: `tests/parts.test.ts` (it caught stairs widening along their climb). The yard is unchanged to the
block.

The town (`horde/server/town`, `TownScene`): 96 by 96 inside a basalt wall, streets crossing at a square; 13
buildings, 45 openings, all walked into: the inn, town hall and house up stairs; the sheriff's cells, the bank's
vault and the inn's rooms by partitions; the chapel and its tower, a barn, the garage and its fenced yard, three
shops, the last burnt out. The check caught a store wall in front of the sheriff's window and a garage window
looking at the town wall. Not wired to the rules: the horde still plays the yard. `bun check` holds both maps sound.

Next: doors and the rest as assets in slots; the horde's rules on regions (zones bought open, windows per zone);
then the town played.

## Outcome: step 6, things, and the town lit

Assets: a thing made of blocks (`{ name, cells }`, offsets x right / y up / z ahead), placed whole and turned to a
side, on the ground, in a storey or on a wall's face, in a new `things` phase after the openings. The check refuses
a thing put into anything solid (laid to before the things, what's under each cell). Assets are data, so
`@terraverse/props` (lamp post, lantern, ceiling lamp, fire barrel; hand-drawn like the torch) doesn't depend on
build: a library mod's own `file:` dependency can't be resolved once bun copies it into a server, and that's what
it ran into. The town: lamp posts down both streets and at the square's corners, six fire drums, lanterns either
side of eleven front doors, a lamp in every room (the burnt shop dark). `check:holdout` green on it.
TEMP(2026-12-22): the view stands in for `content.blocks.create` and `art.texture` while it isn't the mod runtime;
`terra view`, loading mods as `terra prepare` does, removes that. Next: wall-buys in place of the G shop.
