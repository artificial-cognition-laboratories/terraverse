# Sprint 188: World shapes

Every world today is a sphere in a star system. That's right for survival and wrong for most games:
a siege, an arena or a race wants a small, finite piece of land that's quick to make and easy to read.
This sprint splits **what space a world occupies** (its shape) from **what fills it** (its land), so a
world can be a sphere, a disc or a cube, filled by realistic, noise or custom land. It can be chosen in
the create menu and in a server's config.

## Decisions

- **Shape, land and edge are three separate choices.**
  - **Shape:** sphere (today's atlas), disc, or cube.
  - **Land:** *Realistic* (terragen), *Noise* (Luanti's layered noise: cheap, gamey, any shape), or
    *Flat* (one level of ground, any shape).
  - **Edge:** a finite flat shape ends in void. There's no wall, ocean ring or wrapping (later, if
    a game needs one).
- **A disc and a cube are both a bounded block of flat land:** one Cartesian grid, one up, bedrock at
  the bottom, void past the edge. A disc is round from above; a cube is square, its depth its side.
  Neither is a planet you walk round. The atlas already gives the engine its grids, so the rest of
  the engine sees one through the same door it sees the sphere through.
- **Realistic land on a disc is a patch cut from a planet:** the world code's planet, at a place, flattened.
  You keep real geology, climate, rivers and species. Noise needs no planet: it's 3D noise read at each surface position, so
  it suits every shape.
- **No star system unless the shape is a sphere.** A disc or cube world gets a nominal sun, a day
  length and its own card (gravity, air, temperature). Orbits, other bodies and travel are sphere-only.
  A server is one star system or one finite world, never both.
- **Shape, land, edge and size are in the world code.** A code still reproduces its land anywhere, so
  this is a new code version, golden-pinned, batched with any other land change of the sprint.
  The existing `Relief::Flat` (a flat sphere) stays a Realistic option, not a shape.
- **Sizes per shape.** A sphere keeps `SIZES`. A disc or cube needs small worlds too: from 128 blocks
  across to about 16k, on its own table.

## The create menu (`menu/create/GameTab.vue`)

- **Planet shape** now means the shape: three icon choices, *Sphere*, *Disc*, *Cube*.
- **Planet size** stays, its range and note from the shape's own size table ("400 blocks across ·
  a minute to cross").
- **Land**, a new section: *Realistic · Noise · Flat*, segmented. Under Realistic go today's presets
  (Continents, Islands, Pangaea, Highlands, Ocean, Flat), moved here from Planet shape. Under Noise
  go its few knobs (height, roughness, water level). Flat has none.
- **Solar system** shows only for a sphere. For a disc or cube it's replaced by the world's sky: the
  day length and the sun.
- **The viewer** draws the shape: the planet as now, a disc or cube from the same land preview.
  Clicking chooses the spawn as it does now.
- `worldgen/config.ts` gets `shape` and `landgen`, both sides of the bridge changed together
  (`bridge/types.ts`), with the code's bytes matching `spec/code.h`.

## The server surface

`defineServer` gets a `world` beside `system`, and the two are exclusive (`library/types/config.d.ts`,
the docs in `apps/site/content/docs/server/structure/config.md`):

```ts
world: {
  shape: "disc",                  // "sphere" | "disc" | "cube"
  size: 400,                      // blocks across (a disc's diameter, a cube's side)
  land: { realistic: "TF…", at: [12.5, -40.2] },   // or { noise: { … } }, or custom
}
```

Holdout moves to a small disc: that's this sprint's proof.

## Steps

0. **The seams found.** Every system that assumes a sphere, listed with its answer for a disc and a
   cube: gravity, the sky and sun, the far view, the client's land maker and its hash, weather's
   fluid layer, spawn, travel and seams, the planetarium. This list grows step 2.
1. **The code.** Shape, land kind, edge and size in `spec/code`, in TF and TS both. Goldens: every
   existing code means what it meant.
2. **A disc with realistic land.** One bounded grid, void beyond it, fixed gravity, a nominal sun.
   `bun check:land` holds, and a disc world boots headless.
3. **Noise land.** Luanti's noise as a land maker behind the same door as terragen's columns, on
   every shape. Deterministic, made by the client too.
4. **A cube.** The disc's grid with a square edge and its depth bounded by bedrock.
5. **The create menu,** as above.
6. **The server config,** and Holdout on a disc.

## Open questions


## Built (18 Dec)

- **The code.** `terragen::Plane` (`spec/code.h`): shape, size (`PLANE_SIZES`), land, and the place it's
  cut from, as seven bytes after the params; a planet's code is unchanged. Encoded alike by the menu
  (`worldgen/config.ts`), the CLI (`apps/cli/src/terra/project/server/world.ts`) and read by terragen,
  each pinned to the same two codes (`terragen tests/code.cpp PlaneWorld`, `apps/cli tests/terra/world.test.ts`).
  New error `TERRA-TERRAGEN-013`. No TF bump: no existing code's meaning moved.
- **The generator.** `mapgen_plane` (`mg_name = plane`, `mgplane_code`): no atlas, the map's own axes.
  Terrain land is the code's planet's columns on a tangent plane at the place (`terra::Columns`, now
  place-only: its atlas adapter moved to the terra generator and the far view), with its trees;
  noise land is Luanti's fractal noise of the land settings. Bedrock (`core:bedrock`, undiggable) at
  the bottom, air past the edge, crowns over the edge cleared. `universe::make` writes a plane world
  for a plane code.
- **The void.** `server/world/run/edge`: a player 64 under the bedrock dies of the fall, or respawns
  if immortal.
- **The menu.** Planet shape: Sphere, Disc, Cube. Planet size: the shape's table. Land: Realistic
  (the presets), Noise (planes only), Flat (the relief). Solar system only for a sphere. Clicking the
  planet sets where a plane's land is cut from.
- **The server.** `world: { shape, size, land?, at? }` in `server.config.ts`; terra hands the engine
  the composed code, and staging writes it into a shipped game's `game.json`. Holdout is a 256 disc
  of noise.
- **Checked.** `tests/checks/plane.sh` (in `checks.txt`): a disc of terrain and a cube of noise
  emerged headless, every third column checked.

## Owed

- **The sky and far view on a plane.** With no atlas the client skips the planet's sky (`planetarium::Sky`)
  and the far view: the engine's plain sky, and only loaded land. A plane wants a nominal sun and a far
  view of its own few chunks.
- **Small plants on a plane.** The client draws sprigs and grass only with a horizon (`Server::horizon`,
  terra worlds only), so a terrain disc's trees show and its small plants don't.
- **The client making a plane's land itself** (sprint 145's `Maker`): planes are sent by the server.
- **Weather, snow and gravity by height** skip non-terra worlds: a plane has none.
- **The menu's planet click for a sphere** sets `draft.spawn`, which `worlds.create` never sends
  (before this sprint): the spawn chosen there does nothing.
