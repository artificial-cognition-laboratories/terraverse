# Terraverse

An open-source voxel universe, packaged as a game. Minecraft's insight is that it's a
universe people make games in; we take that further: real planets, physics and matter
underneath, and survival, racing, stealth or Hunger Games as things played on top.
We supply the universe and first-class official games. The community supplies most of
the content.

It's a fork of the **Luanti** engine (C++, LGPL-2.1+). We keep Luanti's rendering,
meshing, networking and map storage, and replace its shell, world generation, movement
and much of its simulation.

This file is the map and the rules. If a change contradicts a decision here, raise it
rather than drift. History is elsewhere: `planning/` holds each sprint's plan and arc,
and `planning/agents-archive.md` the old long version of this file, with every sprint's
"Built" entry.

## What the game is

**The test for anything we add:** what possibilities or decisions does it create, can
players work it out by watching and trying, and does it connect to what's already here?
The measure is whether players keep finding things to understand, problems worth solving
and ambitions worth pursuing, not simulation fidelity or feature count.

1. **Emergence over prescription.** A few powerful primitives, not special cases. Water
   boils away on the Moon because of what water is, not because a rule says so.
2. **The world is the game.** Everything lives where it makes sense: ore by geology, crops
   by climate, power by rivers and wind. Distance is real, so no teleporting chests.
3. **Knowledge is progression.** Real intuition mostly works, failures explain themselves,
   and recipes are learnable without a wiki.
4. **Problems create purpose.** Builds exist because they're needed, and systems feed each
   other. Automation is required by kind (rate, continuity, precision, environment, scale
   of energy), never by quantity.
5. **Realism serves play.** A law is modelled only as deep as it changes what a player
   decides. Readable in seconds, deep if you dig. Simulate where the effect lives, at the
   cheapest honest tier (`planning/simulation-scales.md`).
6. **Freedom through construction.** Players invent solutions from materials, shapes and
   joints. Most of the creative menu should eventually be shapes and mixtures, not items.
7. **Open and moddable.** Native code supplies mechanisms, mods (TypeScript) supply policy. Official
   content uses only public APIs, so the API stays honest. With every gameplay mod
   off you have a clean world to build your own game on.

**The direction, not a fixed roadmap:** stone, bronze, iron, mechanical, industrial, modern,
space, each pulling the player to new places. Possible business: managed hosting, then a
mod and map registry. Nothing is built for that yet.

## What exists

| Area | State |
|---|---|
| Worlds | Planets from a world code: plates, erosion, climate, rivers, geology, ores, craters, whole star systems |
| Matter | Substances, mixtures, reactions, heat, flow and air, run in the world and the wiki alike; sealed rooms still need a design pass |
| Body | Physical player: stances, parkour, climbing, falling |
| Machines | Parts, joints, suspension, engines, seats, driven cars, on Jolt |
| Space | Gravity as a field, orbits, a real sky, flying to orbit in creative |
| Online | ArcLabs accounts, friends, hosted worlds by hole punching, or through our relay when that fails |
| UI | Menus, HUD, inventory, wiki with native scenes, planetarium |

**Not there yet:** creatures beyond wildlife and the first enemies (sprints 177–182: found wild by biome and dark, tempers, no harm to players yet), boats, aircraft, swimming
by the body, breaking and structural strength, electricity and networks, breaking by tool × material,
carrying and routes (see Making and moving), and a survival loop
threading these together. Known gaps belong in `TODO.md`.

## Repo map

```
apps/game/src/      the Luanti fork, plus our systems in their own folders (below), in three, each grouped by phase:
                    engine/ (the world, no network: build/ define, make, keep; runtime/ state, sim, game; platform/),
                    server/ (hosting worlds: server.h its door; build/ run, worlds, rules; runtime/ clock, console, mods,
                    players; platform/ network, online, access), client/ (the app, its UI and views; render/, drawing).
                    engine/ includes only engine/; server/ engine/ and server/; client/ engine/, client/ and the server's door,
                    server.h. Held by bun check:boundaries; what crosses today is src/boundaries.txt, which only shrinks
                    (.agents/planning/arc-testing.md)
apps/game/src/client/app/shell/interface/   the Vue app: menus, HUD, inventory, wiki
apps/game/server/   the game's own server folder: the official TypeScript mods every world runs
apps/game/game/     the game's baked data: palette.json, moves.json, vehicles.json, ground.json
apps/relay/         the relay for friends whose networks won't connect directly: a small VM, `deploy/deploy.sh`
apps/cli/           terra: the CLI, and the sidecar that runs TypeScript mods (sprint 119)
packages/types/     @terraverse/types: the TypeScript mod API's globals, as implemented
assets/             shipped static files; assets/matter/ holds elements, substances, reactions and thermo data;
                    apps/game/assets/motion/ is the motion store: the figure's clips, a file each, and each role's default (staging bakes it into motion.bin, all the game reads)
registry/           shaders, textures; registry/worlds is user data, never clean it up
registry/mods/      the game's own TypeScript mods (@terraverse/*), run by apps/game/server
library/            our pure libraries in tiers (platform/, universe/, render/; see Libraries) and vendored dependencies (library/vendors: jolt MIT; irr is ours to change as the engine needs, its changes marked `Terraverse:`);
                    a library with its own CMake target is held to what it may include by library_boundary()
                    (cmake/Modules/LibraryBoundary.cmake): reaching past it, into src/ or another library, fails the build
scripts/            monorepo only: the bots, CI status
apps/game/scripts/  the game's dev loop, build, staging, bakes (bake/), release packaging (release/)
apps/game/tests/    the engine's unit tests (unit/, laid out as src/ is: engine/, server/, client/ by phase; doctest, a ctest a file), the runners (run/) and whole-engine checks (checks/);
                    the game's tests (game/): doctest against a TestWorld (the engine's world alone: no server, network or mods) or a TestGame (a real server, its clock turned by the test), on a world the test describes;
                    a library's own tests and tools sit in its folder (library/universe/worlds/gen/terra/terragen/tests, tools/)
planning/           sprint plans, arcs and design notes
cmake/Modules/CEF.cmake   fetches the pinned CEF build
.output/            ignored: build, runtime staging, caches, accounts
```

Our folders in `apps/game/src/`:

| Folder | Owns |
|---|---|
| `client/app/shell/` | The web UI host: embedded Chromium (its own pages on `shell://`), bridge, screens, state stream, wiki scenes |
| `library/universe/worlds/gen/terra/terragen` | The world model: a pure, fixed-point function of the world code, no engine deps. In layers, each seeing only those under it (checked by the build): `base/`, `spec/` (what a code says), `planet/` (made once per code and kept: the grid), `land/` (each place, on demand), `out/` (the atlas, each body as a world), under `src/`; `terragen.h` is the door |
| `library/universe/space/system` | A planetary system: the star, each body's card, orbits, the calendar, the sun. Takes a code's share as a `SystemSeed` (`WorldCode::system()`) |
| `library/platform/fixed` | The fixed-point numbers everything that decides a world is worked in |
| `mapgen/mapgen_terra.*`, `mapgen/terra_*` | The `terra` generator: blocks from terragen |
| `planet/` | The atlas: voxel grids laid round a sphere |
| `far/` | The far view to the horizon, and the palette bake |
| `planetarium/`, `air/`, `milkyway/` | The planet viewer and game sky, atmosphere optics, the galaxy |
| `matter/` | Substances, mixtures, reactions |
| `sandbox/` | Block physics of matter: `WorldMatter` runs in the world, `Stage` in wiki scenes |
| `fill/`, `pile/`, `ground/`, `shape/`, `sculpt/` | Liquid in a node's open space, loose ground, cut and smoothed ground, shapes |
| `library/universe/worlds/gen/flora/herbgen` | The small plants of the quarter grid (sprint 193): grasses, crops, flowers, ferns, mushrooms, mosses and more, each a herb in `assets/world/herbs.json`, every stage painted as a pixel sprite from its genes (16 px a quarter) and baked into crops.json and `registry/textures/base/pack` (`bun bake:herbs`, or the herbgen lab's Save). Pure |
| `flora/`, `sprig/` | Plants grown from their site (pure, fixed point), each world's from the species its mods declare (sprint 176: `content.plants`, kept in `<world>/species.json`, read at `src/engine/build/define/species`); small plants as the map keeps them |
| `library/universe/entities/fauna/faunagen` | Creatures' bodies (sprint 175): body plan (four legs, a bird, two legs with arms: the walking dead, sprint 179), horns and antlers (sprint 182) × genes → a rig, posed each frame by its gait (`Walker`: footfalls by Froude, feet that stay planted, legs by IK, a spine swinging with its girdles; what rides on them, each plan's `Carriage`; a bird in the air, `Flyer`), drawn in cubes at the world's grain, each bone's riding it (`voxel/`). Floats; behaviour isn't here. In the world (sprint 177): `engine/runtime/game/creatures` (the kind `core:creature`, where it goes, its health, its temper: calm, shy, defensive, or hostile, chasing a player it sees and striking; found wild about players by its `lives`, `spawn.h`; an egg of each preset hatching one) and `client/world/objects/creature.h` (each client poses it) |
| `library/universe/matter/gear` | What a tool is like in what it's made of (sprint 203): each material's hardness, toughness and density (`assets/matter/gear.json`) × a form (`assets/world/forms.json`) → mass, swing, pace, harm by kind, uses; and armour (sprint 205): a construction (`assets/world/armour.json`) × a material → mass, what it stops by kind of harm, uses. Applied in `engine/runtime/game/armour`. Pure; `gear_tests -ts=sheet --no-skip` prints the whole table |
| `library/universe/arms` | A gun's numbers and works (sprint 208): what its trigger does by action, what's worked between shots, recoil, a shot's flight. Pure, and used on both sides |
| `engine/runtime/game/arms`, `engine/runtime/game/melee` | Guns and bows, what a shot goes through (`pierce`: what a block's of, never how it's dug), bursts and charges; and fighting by hand: a form's `fights` (`forms.json`: reach, arc, crit, guard), sweeps, criticals, parries, stagger. Where a blow or shot lands is `game/damage/parts` |
| `library/universe/entities/navigate` | How a body finds its way on foot (sprint 209): what it's seen, a route over it, the keys that walk it. Sees cells, never the map; the engine makes them in `workshop/footing`. Pure |
| `library/universe/physics` | Jolt: the physics world, rigid bodies, machines, flight through air |
| `library/universe/entities/movement` | How a body moves under its own power: `mover`, `walk`, `reach`, its limbs. Decides; sees only the figure, physics and `library/platform/base` |
| `library/universe/entities/figure` | How the body looks doing what movement decided: pose, the catalogue of recorded strides and moves (the motion store, `assets/motion`: each a role with variants), bones. Sees only itself and `library/platform/base` |
| `library/platform/base` | Irrlicht's vector and box types as the engine names them (`v3f`, `aabb3f`): what every library may use |
| `library/platform/error` | Structured errors: `err::fail`/`make`/`wrap`, `err::Result`, an entry from an area's `errors.json` (`bun gen:errors`); every library may use it |
| `piece/`, `workshop/` | Machines: parts and joints, compiled into physics |
| `orbit/` | Flight under a planet's gravity and air |
| `library/universe/worlds/sim/fluid`, `weather/` | Atmosphere layer on a sphere, and live weather |
| `server/platform/online/` | STUN, hole punching, UPnP, the relay's client side (`online_relay_only` tests it), the gate (tickets, a run's secret), joining, `terra://` refs |
| `client/body`, `figure`, `liquids`, `shallow.h` | Our client parts: the player's body and fine water |
| `sidecar/` | TypeScript mods: spawns `terra runtime`, a window each step, answers its calls |
| `client/world/land/` | The land the client makes itself (sprint 145): natural blocks from the world's generator, on workers, checked by hash |
| `engine/build/make/maker/` | The generator standing alone: a chunk as emerge makes it, for a client (`Maker`) |
| `client/app/shell/lab/` | Labs (sprint 172): a dev client per library, `terraverse --lab <name>`, its page (`lab.html#<name>`) over what it tunes, editing the library's `tuning.json` in the checkout (`Knobs`, the same for all); `floragen/` (sprint 173) finds plant species by eye, its favourites kept in `library/universe/worlds/gen/flora/floragen/lab/candidates.json`; `herbgen/` (sprint 193) the small plants, painted, beside them in the game's drawing; `faunagen/` (sprint 175) creatures, walked on a treadmill of ground, kept in `library/universe/entities/fauna/faunagen/lab/candidates.json`, and the game's creatures (`@terraverse/fauna`'s `creatures.json`) edited there; `common/` what labs share (the shelf of favourites) |
| `client/app/film/`, `library/render/camera` | Films (sprint 207): a shot declared by a mod (`content.films`) flown by the camera, live (`player.camera.play`) or filmed: the server stepped in turn with it (`Turns`), each frame kept once all it sees has arrived, the page's graphics drawn at its moment. `terra film` runs it (`apps/cli/src/terra/film`); ours are in `registry/servers/films` |
| `client/app/headless/` | A body for a mind (sprint 126): the client with no window, `terraverse --body`, joined by the run secret and driven by terra over a JSON-line pipe. What a mind's given is its fit (sprint 209: `apps/cli/src/terra/body/fit`, `raw`, `guided`, `symbolic`, `full`): `senses/`, muscles (`motor`) and `skills/` (look, find, entities, goTo, follow), which know only what the body's seen. Docs: `apps/site/content/docs/agents` |

Mods are TypeScript, and only TypeScript: there's no Lua in the engine (sprint 119,
`planning/sprint-119-ts-mods.md`). The API is
designed in `apps/site/content/docs/mods/`; `terra` prepares a server folder into `.terra/`, and
the engine runs its mods in a sidecar process.
The wire's ops live in `apps/cli/src/runtime/wire/ops.ts`: change them there and run `bun run gen`
in apps/cli, which writes `sidecar/ops.h`.

A mod's art (icons, faces, held shapes, drawn from code) is drawn once, when a server is prepared
(`terra prepare` bakes it into `.terra/`, by what each is made of), and only looked up at a world's start; a
published mod carries its bake in `baked/` (sprint 157).
The game's own TypeScript mods live in `registry/mods/` (`@terraverse/materials`, `@terraverse/commands`, `@terraverse/tools`: eleven work forms and twelve weapons in every material that takes them, `@terraverse/arms`: replicas of real guns, bows and explosives (sprint 208), `@terraverse/armour`: 49 suits, six constructions in every material that takes them, drawn on the body, `@terraverse/vehicles`, `@terraverse/flora`: the plant species, `@terraverse/fauna`: the creatures, each with its egg, `@terraverse/furniture`: furniture, fences, openings and building parts in four woods, `@terraverse/stations`: workbench, kiln, furnace and standing tools)
and run through `apps/game/server`, which staging prepares into `.output/server`. The engine
runs that folder in every world not given another. Their blocks register beside the engine's
(`engine/build/define/registry`), so the world's matter, machines and the catalogue see them.
A block's weight, strength, grip and transparency come from its substance (`assets/matter`).

There's no game yet: only the skeleton (sprint 119). What's per
player or per tick is the engine's (`server/`: the sky, gravity by height, spawn, seam and travel,
the weather's readout, snow and ice, `player.cpp`: what a player's given, creative, sprinting, the
map, and `matter.cpp`: every block's matter registered and run). The generator's own blocks,
biomes and tree species are data (`assets/world/*.json`, `core:` names), and the matter's own
blocks come from its table: `engine/build/define/registry` registers them all, reading each definition as
`engine/build/define/defs` does (an unknown field is refused). Digging, placing, drops and what falls are
`engine/runtime/game/interact` (a dug block gives itself, TEMP until breaking is tool × material); an entity
off the grid is one of a few native kinds (`engine/runtime/game/kinds`: a machine, a dropped item, a falling
block). The weather finds the snow and ice it makes by
alias (`weather_snow`, `weather_ice`), as the generator finds rock (`mapgen_*`).

**Addresses.** Every place is a `terra://` ref: `terra://localhost:30000` (a server),
`terra://TF9.dGVycmE` (a code), `terra://@scope/name` (published), `terra://friend/name`. One grammar,
parsed at the seam by terra (`apps/cli/src/terra/ref`) and the engine (`server/platform/online/ref.h`), both held to
`apps/game/assets/misc/refs.json`. A ref never carries a secret.

**Who may do what** is native (`server/platform/access`): no passwords, everyone is their ArcLabs account.
A world played alone lets its one player in at once (`AUTH_MECHANISM_LOCAL`, 127.0.0.1 only), a
hosted one admits by ticket, a server terra runs (`terra serve`, `terra dev`) admits anyone on this
machine holding its run's secret (`online/local.h`, from the home's `running/<port>.json`, 0600),
and any other server takes no one. One engine opens a world at a time: a server holds its `world.lock` (`server/build/worlds/world_lock.h`).
Axon's daemon runs one of the player's worlds (`terra worlds`) as `terra serve --world <name> --world-contract`
(`apps/cli/src/terra/world`): the world contract, `axon.world/0`, on terra's own pipes (sprint 126). Permissions are `prefix:name`
(the engine's `core:fly`, a mod's `commands:kick`); roles (`player`, `builder`, `admin`) are sets
of them, kept in `<world>/access.json`, and the world's owner is always its admin. **Chat** is
native too (`Server::handleChat`, `server/runtime/console/commands`): a line is broadcast, and `/word` goes to the
engine's admin commands (`/travel`) or a TypeScript mod's.

`apps/game/scripts/stage-runtime.sh` mirrors shipped resources into `.output/`, which the run-in-place
engine uses as its share directory.

## How we differ from Luanti

We've diverged hard from Luanti and don't track upstream. Our systems live in our own
folders; where they reach into engine files, change those files as the design needs. Find them with
`git log` or by grepping for the system's name; the main divergences:

| Replaced | With | Hook points |
|---|---|---|
| Formspecs, Lua main menu, native HUD | Vue in Chromium (CEF), drawn over every frame | `main.cpp`, `clientlauncher`, `game.cpp`, `hud.cpp`, `inputhandler.cpp` |
| Map generators | `terra`, a planet on the atlas | `mapgen.cpp`, `emerge` |
| Movement | A Jolt character on the client, placed on the server | `localplayer`, `player_sao`, `content_cao` |
| Liquids | The world's matter: fills, virtual pipes, fine water | `server.cpp`, `client.cpp`, map format 31 |
| Whole-node ground | Cut, smoothed and loose ground at sixteenths | `map`, `content_mapblock`, `mesh_generator_thread` |
| Sky, clouds | Space, seen from where you stand | `game.cpp` |
| Entities that move by script | Machines as rigid bodies | `entity_sao`, `activeobject.h`, `server.cpp` |
| Auth, privileges, chat | ArcLabs tickets, roles and permissions (`server/platform/access`), native chat | `server.cpp`, `serverpackethandler.cpp`, `network/mtp` |

- Stock Luanti peers are refused. **Bump the protocol** (`network/networkprotocol.cpp`) whenever
  it changes, so mismatches fail cleanly.
- The non-shell build isn't a supported target. Irrlicht here has **no `irr::` namespace**.
- The whole engine builds as C++20 (`CMAKE_CXX_STANDARD`), which CEF needs too.

## Core mechanics

**World code.** `TF<n>.<seed>.<settings>`: seed, only the land settings that differ from
default, and the system. It carries land, not rules. **Generation is deterministic:** fixed
point for anything that decides terrain, floats only for visuals, the same on any machine. A
code must never silently change meaning: a generator change bumps the version, and a unit-test
golden pins it. Run `bun check:terragen` after any generation change.

**Planets.** terragen is a function of a place on the sphere, never of block (x, z). A 64 002
cell icosphere grid holds plates, erosion, climate, rivers and geology. A column is sampled from
it with fine detail. A body's processes come from its card (star, orbit, mass, air), never its
name. The atlas lays square grids round the sphere, 2k–16k blocks round.

**Matter.** One chain: substances (`assets/matter/*.json`) → mixtures → reactions (element
balance checked on load, rates by Arrhenius, heats from thermo data). Blocks declare `_matter`,
and heat and state do the rest. The same primitive serves a crucible, a room and a sea. Native
never knows "coal" or "bronze". **Not doing:** per-block gas dynamics, finite-element stress,
molecular chemistry, subdividing the whole world.

**Making and moving** (the direction for crafting and logistics; built so far: the crafting grid, stations,
firing, and furniture that's used, sprint 201):
- **Hand-sized is magical, bigger is built.** If it fits in a hand it's an item from a catalogue;
  anything bigger (carts, cranes, mills, buildings, engines) is engineered from blocks, pieces and
  joints. No sub-voxel modelling of tools, edges or lashings.
- **An item is form × material.** The form (axe, saw, tongs, rope, nails, axle, plank) is
  predefined and gives the affordances; the material, from `assets/matter`, gives the properties
  (hardness, density, toughness, melting point). A flint, bronze and steel axe are one form, their
  differences derived, never authored: an item says `form: "axe", of: "bronze"`, and `library/universe/matter/gear`
  works out its weight, swing, speed at its work, harm, how long it lasts and what rock it bites (sprints 203, 204). What there is
  to make things of is `assets/matter/gear.json`; a mod reads it as `content.materials`, and its looks as `art.of`.
  Quality beyond that isn't modelled yet. Gems and carbide are only ever set edges. The arc: `.agents/planning/arc-gear.md`.
- **Things and stock.** *Things* are catalogue forms, used in the hand or built into machines as
  fittings (an axle becomes a joint, rope a rope joint). *Stock* (cut block, slab, beam, plank,
  brick) is material in building sizes and becomes voxels when placed. *Loose* matter (soil,
  rubble, sawdust, ore) lies in piles. Everything has real mass; stacks are limited by weight and
  volume, never a count.
- **Things are made in the grid.** A recipe is a pattern of things in a crafting grid, as Minecraft's: the
  inventory's 2 × 2, a workbench's 3 × 3 (`content.recipes`). Patterns read as what they make (a chair looks like
  a chair), and a recipe takes any thing with a tag (`tag:planks`), so one recipe serves every wood. Two recipes in
  the same pattern are refused at start (`server/runtime/mods/recipes.cpp`). A recipe can use a tool (`with: ["tag:chisel"]`),
  kept and worn by a use; two worn tools of a kind mend into one.
- **Rock has a grade** by its crushing strength (`strength` in `blends.json`; `level` on its block, set by
  `engine/build/define/materials/hardness`), a tool its own by its bite. A grade short is slower and wears it faster,
  never a wall. Everything that wears a tool goes through `engine/runtime/game/wear` (sprint 204).
- **Heat is a station, and takes time.** Firing, smelting and cooking happen in a kiln, a furnace or a hearth: a
  thing in, fuel burning, seconds per piece, carrying on while no one's looking (`engine/runtime/game/firing`).
  The matter that's real in the world (heat, reactions) isn't yet what drives a station: later, a station's fire
  is the world's, and what it can do follows from how hot it is.
- **The tool decides which side it comes out.** Breaking is tool × material → output: granite by a
  pick is rubble, by a chisel a cut block; an oak by an axe is a log, a log at a saw is planks and
  sawdust. Mass is conserved across the line, and waste always lands somewhere as loose matter.
- **One process table for hands and machines.** A bench saw is you; a sawmill is the same process
  driven by a shaft; later a worker runs it. Crafting by hand starts things, and machines exist
  for rate and continuity, never to skip a recipe.
- **Workplaces are places; distance stays real.** A station is a block: press F and it opens, its grid or its
  slots there and nowhere else, closing when you walk away, never a global inventory. Storage is the same: a
  chest's things are in the chest. Stations today: workbench, kiln, furnace; next, the tools hung on one unlocking
  and quickening what it makes, and what's around it (the chest beside it) to hand.
- **Furniture is used.** Everything a shape draws can work by one field (sprint 201): opens, stores, seats, a bed
  that's where you wake, a ladder that's climbed, joins its neighbours, bigger than a block. Using is F;
  right-click always places.
- **Building is easy, distance is what costs.** Some magic is needed or nothing gets built: blocks
  and trees are ordinary blocks, broken into the inventory and placed from it, as in Minecraft. The
  inventory holds amounts by mass (metric: "4.5 kg of dirt", the world's sixteenth voxels its grain),
  never block counts. Weight never refuses a pickup; it slows you, down to a crawl, so dragging ore
  home is possible and slow. Hauling is built because it's faster: sled, handcart, animals in
  harness, boats, rails. The first cart must come early. Each era is a jump in what you can move, and
  big geological deposits make a route worth engineering. A tree is chopped until it snaps and
  falls as physics on its hinge wood (sprints 152, 156), and stays as it lies, a machine keeping all its wood,
  so the economy never depends on Jolt behaving: what's decided is working it (limbing, bucking).
  Winched logs are later spectacle.
- **Do it once, then hand it over.** Automation is two primitives: a *pattern* (a build or a run
  of processes recorded at a workplace) and a *route* (a journey recorded between workplaces). Whoever runs
  them, a worker, a machine or the player, is policy in a mod. Away from players a route runs
  Scheduled, conserving cargo and time, and fails honestly. The economy is sites joined by routes.
- **Next slice:** a pick and a chisel giving rubble and cut blocks (the tool deciding the side), placing cut
  blocks; then a waterwheel saw for the automation half, the same recipe driven by a shaft.

**Every primitive has four parts:** properties on definitions, sparse state the engine owns,
mod verbs (query, inject, subscribe; a mod never polls blocks), and native couplings to other
primitives. A thing is native if it's per block, per tick or across many blocks, if the client
must predict it, or if it's a mechanism. A rule is a mod's.

**Physics.** Jolt, double precision, deterministic. Player and vehicles are predicted on their
client and corrected by the server. Everything simulated runs Live near players, then Settled,
Scheduled or Frozen further out; handovers conserve matter, energy and time.

**Content is data.** One declaration says what something is, and the framework derives the rest.
Variants live in tables, never `if` chains across files. Biomes: terragen decides where, the
data says what it's made of (`assets/world/biomes.json`); the generator refuses to start if a biome is missing. World settings go
in `world.mt` as `tf_*` keys, and the engine accepts only known keys.
A library's tuning (the constants tuned by eye) is a table too: its `tuning.json` declares each knob once
(value, range, unit, why, and the tier a change rebuilds), and `bun gen:tuning` makes the struct of shipped
values and the knob table the library reads (`tuning.gen.h`; `library/platform/tune/tune.h`). Code reads its
tuning from what it's given (terragen: `code.tuning`), never a global; a cache of what it makes is keyed by
it (`WorldCode::key()`). A saved change is a generator change: goldens move, and it rides the TF bump.

**The wiki.** Wiki pages are native scenes running the real code, never animations, and every
scene is checked by `check:wiki` or `check:moves`. Worlds scenes replay
terragen's real erosion, baked by `bun palette`.

## The shell and UI

One Chromium page lives for the whole session, rendered offscreen and drawn over every frame.
Each file in `shell/` owns one concern.

**The bridge.** `interface/src/bridge/types.ts` is the source of truth; **change both sides together.**
- Intents (page → engine) are verbs registered with `shell.on`. An unanswered intent fails
  loudly. Verbs `err::fail(shell::errors::…)` for a no with a reason (`shell/errors.json`); the page gets its JSON and
  shows the catalogue's title by code (`interface/src/errors`).
- Slow verbs use `shell.onAsync`: a worker thread, so they must be pure.
- Messages (engine → page) carry a `kind`, so never name a payload field `kind`.
- The engine talks to the page with `Server::setUi(player, key, value)`, and answers its events
  in `terraUiEvent` (`server/player.cpp`); a TypeScript mod's go through the sidecar.
- **The server is the authority.** No optimistic updates. The store holds `null` for what the
  engine hasn't sent: render nothing rather than invent a value.
- The page gets the keyboard only while an editable element has focus (`bridge/keyboard.ts`).

**UI rules.**
- Build every screen from the kit (`interface/src/kit`). New patterns become kit components. UI is seen in
  the game itself, which hot-reloads the page under `bun dev`.
- The website's look (apps/site): the night palette, flat glass (`--glass`, one 1px `--glass-edge`,
  the `--sheen` top line), never a hand-written bevel. Tokens are in `theme.css`. Corners are `--radius` (2px in the game, 1px in the launcher, 3px as the site's `$radius`), on everything bordered.
  The deep ocean (`--accent-lo` fill, `--accent-hi` text) and `»` are the only brand marks. Full
  screens stand on the kit's `Sky`; the page never animates it.
- Fonts are bundled (Silkscreen, JetBrains Mono). Labels never wrap in buttons, panels never scroll
  sideways, grid children get `min-width: 0`.
- The page re-uploads to the GPU on repaint: avoid continuous full-screen animation. Heavy compute
  goes in a Web Worker.

## Running and checking

The root has the monorepo's commands (`bun dev`, `bun check`, `bun test:hot`, `bun test:game`); everything
else below is the game's, run from `apps/game` (`cd apps/game && bun check:wiki`).

```bash
bun dev                 # engine, Vite, game against the dev server (hot reload); --go enters a world; --profile two adds a second player
bun dev:terragen        # the terragen lab: its knobs beside the planetarium, the planet made again as they change; Save writes tuning.json
bun dev:floragen        # the floragen lab: a plant's genes and site, its neighbours to step through, its spread over places; ★ keeps it in flora/lab/candidates.json
bun dev:faunagen        # the faunagen lab: a creature's genes and coat, walked at a share of its top speed over flat, slopes, steps or rough; its neighbours walking beside it; ★ keeps it in fauna/lab/candidates.json
bun dev:herbgen         # the herbgen lab: a herb's stages as painted, its genes, and the engine drawing it as the game does (one plant, a field, a row of each stage); Save writes assets/world/herbs.json and bakes crops.json
bun bake:herbs          # (apps/game) herbs.json into crops.json and the herbs' sprites, by hand
bun gen:tuning          # each library's tuning.gen.h (and tuning.json in its one form) from its tuning.json; bun check fails if stale
bun check:boundaries    # (in bun check) nothing new crosses between src/'s engine, server and client, nor g_settings into the engine; src/boundaries.txt, what crosses today, only shrinks (--update when one's fixed)
bun gen:errors          # each errors.json's errors.gen.h, and the UI's catalogues (interface/src/errors); refuses a code used twice; bun check fails if stale
bun run build           # engine + production UI
bash apps/game/scripts/configure.sh             # configure the dev build: Ninja, precompiled headers, no LTO (ccache and mold when installed)
bash apps/game/scripts/build.sh -j8              # engine only, waits its turn if another build is running
bun run stage           # refresh resources in the runtime tree; bakes and servers only when what they're made from changed (scripts/stage; --fresh: all again, --draw: and every mod's pictures)
bun check:stage         # what staging kept is what it makes from nothing (in the gate); --draw: the mods' pictures too, minutes
cd apps/game/src/client/app/shell/interface && bun run typecheck
./.output/bin/terraverse --server --gameid terraverse --world <tmp dir> --port <n>   # headless boot: catches content and start-up errors
bun test:hot [library]   # the pure libraries' quick tests (each library's tests/, as library/universe/worlds/gen/terra/terragen/tests): their own small binaries, seconds; the loop to keep running
bun test:slow [library]  # their slow ones: goldens, Earth-sized worlds
bun check                # before a commit: test:hot, every engine unit test, the UI's types
bun check --changed [base]   # the same, only what your uncommitted changes (or everything since base) reach
bun run test             # (apps/game) the full tier, as the gate runs it: every library's tests hot and slow, every engine unit test
bun run test <system|path|unit.test_x>...  # what covers far, physics, library/universe/worlds/gen/terra/terragen, a file; --changed [base] as above
bun apps/game/tests/run/select/main.ts --changed   # just say what would run and why, which changed files no suite is built against, and which check:* the change reaches
bash apps/game/tests/run/unit.sh [unit.test_far...]  # the engine's unit tests (tests/unit), a ctest a file, side by side; a red one is a doctest skip citing its job
bun run test:game        # (apps/game) the game's tests (tests/game): the world's (terraverse-world, the engine alone) and a TestGame's, side by side; [name] for one
./.output/bin/terraverse-world [doctest options]   # the world's own tests: a binary linking only the engine (src/CMakeLists.txt's `engine` target), worlds side by side in one process

bun check:land          # after a generation change: check:terragen, its unit tests and check:far side by side (~1 min); --quick: terragen and the default world only (~25 s)
bun check:terragen      # each column the generator made == terragen's, in one process (tests/game/terragen.cpp), plus unit tests
bun check:wiki          # every wiki scene in the engine sandbox
bun check:moves         # every Movement, Vehicles and Flow scene through the real code
bun check:matter        # a real fire on a live server
bun check:body          # a headless body on a live server: every skill, by the pipe terra speaks (tests/game/ways.cpp)
bun check:vehicle       # the official buggy on a live server: stood, driven, turned, over rough ground, stopped
bash apps/game/tests/checks/land-order.sh   # land made in any order is the same land, and a client's maker makes it byte for byte (~7 s)
bash apps/game/tests/checks/pass.sh         # a body carried over the land at speed: what's late, server and client (PASS_SPEEDS, LOW=1, PASS_VISION)
bun check:far           # far view against generated chunks
bun check:mods          # TypeScript mods: terra's unit tests, terra prepare, then the sidecar in a headless server
bun check:dev           # terra dev on a new mod: reloads, a content restart, a broken save, Ctrl-C
bun check:serve         # terra server init, terra serve, its running/ record, joining by its secret (needs a display), stopping
bun check:film          # terra film: a shot with a cast, a cue and pieces over it, filmed twice, the same picture
terral film sheet       # in registry/servers/films: our films (check, sheet, draft, render, photo; the terra-film skill)
bun check:registry      # terra against the ArcLabs staging backend (../arclabs: arc u): login, publish, refusals, install, a headless boot
terral <args>           # terra from apps/cli source, against .output/bin's engine; the sidecar runs from source too (TERRA_CLI)
bun perf:gen            # where making a world spends its time, by step, cold and warm at 50k and 100k (SIZES=, CODE=)
bun perf:boot           # a world from launch to the far view at the horizon, cold then warm: each start-up step, each mod's load, the land arriving, each sample's frames, zones and frame budget (WORLD=, CODE=, RUNS=, SCREEN=, CPUS=; drawn by the GPU on a headless sway, GPU=soft for Xvfb)
bun perf:land           # what reading the land costs, stage by stage, at widths 1 to 4096, first time and again, all cores and one (CODE=, WIDTHS=, SQUARES=)
bun palette             # re-bake palette.json after changing blocks, textures or species
bash apps/game/scripts/bake/flora-starter.sh   # draw @terraverse/flora's starter species again (kept data: run by hand, never by a build)
bun check:palette       # fails if palette.json is stale
bun sweep:motion [role] # more clips: sweeps.json generated by Kimodo, cut, scored, and each that passes written into the motion store
bun pose-sheet          # the figure's moves as PNGs
.output/bin/terraverse --planetarium TF9.dGVycmE                                     # the planet viewer alone

bun ci:status           # CI now: what's running, what's red on master and at which step, and the CI Scoreboard (--since <date>)
arc gate terraverse     # build, the libraries' tests (hot and slow), UI and a headless world; CI runs the engine's modules
arc deploy terraverse   # package.json version → one CI build on master → every platform's package, then the tag
arc deploy launcher     # apps/launcher, on its own release track (version in tauri.conf.json)
arc deploy site         # apps/site and install.sh to Cloud Run
bun package:linux <version>   # the portable Linux package from the current build
```

To tune by eye, render a code's grid to a PNG:
`apps/game/library/universe/worlds/gen/terra/terragen/tools/tool.sh /tmp/render apps/game/library/universe/worlds/gen/terra/terragen/tools/render.cpp && /tmp/render TF9.dGVycmE out.png [scale] [relief|plates|provinces|rain|season|biomes|fertility|currents|sediment]`
(`<code>@<body>` draws another body.)

**How agents verify:** build the engine, typecheck and build the UI, boot headless for start-up errors,
run the check for what changed, and see UI in the game (`bun dev` hot-reloads it). Agents may run the engine, the game
client and the render tools to see their work or capture images from it. Say
plainly what was and wasn't run. Commit only when asked.

## Code standards

**`STANDARDS.md` is the standard:** the ladder (value function → bag → leaf → module), the
failure states that move code up it, and the invariants. Read it before writing code. It applies in
full to new code; code being worked on climbs as it's touched; stable code waits. Offenders you
find are raised in your response, first. Below is how it's spelled here.

Here, specifically: every failure a person sees is an entry in its area's `errors.json` (`library/platform/error`), `expected` when
they caused it, shown to them by its title;
the seams are the bridge, file I/O, world settings, the wire and inventory slots; unwired things
also say so in the UI (a Notice).

**No silent failures (an invariant).** Every failure reaches a place a person sees: the UI (a
refusal, a Notice), the log, or a crash report. A crash writes its signal, thread and backtrace to
stderr and `crash-<time>.txt` beside `debug.txt` (`engine/platform/system/crash.h`); the launcher
keeps the engine's stderr in the session's log. A process that dies says why, and what was waiting
on it says it's gone rather than calling it a bug (terra's sidecar: `ENGINE_GONE`).

**Debugging memory and time.** The debugger's Memory tab samples every process of the game's
tree, the engine's heap and each owner's own figure once a second; a system that holds memory
reports it with `trace::owned("System: what", bytes, count)` (`library/platform/trace/owned.h`), and what
no owner claims shows as unaccounted. Both Memory and Performance save a report folder (the
download button, which copies its path): `summary.md` first, then one fact a line (`*.jsonl`),
written for grep. Read those when asked about a snapshot.

### C++

The file limit is **~400 lines** of `.cpp`. The engine builds as C++20.

| Rung | Spelled |
|---|---|
| Value function | A free function in an anonymous `namespace {}`: declared at the top of the `.cpp`, defined below the class it serves |
| Bag | A `namespace` (`namespace results { … }`) in the `.cpp`, or in a header when two files need it |
| Leaf | `class X` with a nested `struct Opts`, `explicit X(Opts)`, a few public verbs, private members. One `.h`, one `.cpp` |
| Module | A folder with one public header, its door. The orchestrator's public members are its leaves; its initializer list is the dependency graph, in declaration order; its constructor body is empty. Internals sit in the `.cpp`, a `detail` namespace, or behind pimpl |
| Manager | A `std::unique_ptr<T> current_`. Build the candidate (may throw, nothing changed), then `current_ = std::move(candidate)`; the old one's destructor is its disposal |
| Boot root | `static std::unique_ptr<X> boot(Opts)` doing the work and throwing a structured error, over a private constructor that only wires |

```cpp
// the door: world_matter.h
class WorldMatter {
public:
	struct Opts { Ground &ground; const Catalogue &catalogue; };
	explicit WorldMatter(Opts o);

	Heat heat;            // leaves, declared in the order they're built
	Reactions reactions;
	Flow flow;
};

// world_matter.cpp: the graph, and nothing else
WorldMatter::WorldMatter(Opts o) :
	heat({.ground = o.ground}),
	reactions({.catalogue = o.catalogue, .heat = heat}),
	flow({.ground = o.ground, .heat = heat})
{}
```

Ownership follows the tree: a parent owns its children by value (or `unique_ptr` when
swapped or optional); a child is handed its siblings as references through `Opts` and never owns
them. A reference or raw pointer never owns.

Opts are built with **designated initializers** (`{.ground = ground}`), so the wiring names both
sides. They're C++20, which the whole engine now builds as, so new `Opts` are written this way
everywhere; older positional call sites climb as they're touched.

Failure states only C++ has:

| You see | Move |
|---|---|
| `new` or `delete` | A member, or `std::make_unique`. Ownership follows the tree |
| An owning raw pointer | `std::unique_ptr` |
| An out-parameter (`void f(T &result)`) | Return the value, or a struct of them |
| A `bool` argument (`draw(true, false)`) | An `enum class`, or a field of `Opts` |
| Inheritance to share code | Composition: a member. Inheritance is for an interface with several real implementations |
| A mutable `static` or global (`g_settings` and kin) | A member of the noun that owns it, passed down |
| A macro beyond include guards and platform switches | `constexpr`, a function or a template |
| `reinterpret_cast`, or a `static_cast` quieting a mismatch | Fix whichever shape is wrong |
| A `switch` on a kind repeated across files | A `constexpr` table indexed by an `enum class` |
| A header including what only its `.cpp` needs | Move the include down; forward-declare; pimpl if the private side is heavy |
| A destructor, copy or move written by hand | Rule of zero: members that manage themselves (`unique_ptr`, `vector`), so none is written. A hand-written one is a member that should own something |
| Something that isn't changed, not marked `const` (a parameter, a local, a method that reads) | `const`. It's C++'s `readonly`, and the compiler holds it |
| A big value passed by copy, or a small one by `const &` | Small (numbers, `v3f`, handles) by value, big by `const &`; return by value, which moves |
| Members in a different order from the initializer list | The declaration order is the build order whatever the list says (`-Wreorder`): make them agree |

**Plain data is a rung too.** A `struct` of public fields with no verbs (a world code, a pose, a
species) is a value, like a value function: it stays a struct, never wrapped in a class to look
like a leaf. Designated initializers name its fields in declaration order, and a field left out
takes its default silently, so give every field one (references, which can't be left out, are
the exception).

**Hot paths are data, not nouns.** What there are millions of (blocks, cells, particles, a
mesh's vertices) is never one object each: one leaf owns them as flat arrays of plain structs,
and its verbs work on a whole range at once. The ladder shapes systems; inside a system's hot
loop, data is laid out for the loop (terragen's grid, the matter's sparse state).

**Errors, by where they happen.** Throwing is for seams and start-up; a hot loop or a worker
thread never relies on it.

| Where | How it fails |
|---|---|
| A seam or start-up: files, the wire, settings, world codes, a boot root | `err::fail(entry)` (`library/platform/error`), caught where a person is told; `err::make` for one returned |
| An expected outcome inside: a refusal, "can't place here", not found | Return it: `std::optional`, or a result struct the caller must read (`[[nodiscard]]`) |
| A bug: an invariant that can't be false, in any code | An assertion that crashes with its message and a backtrace (`crash.h`), never a throw to be caught |
| A worker thread's job | Caught at the thread's edge (`err::wrap`) and handed to whoever owns the work, as a value (`err::Result<T>`). An exception never escapes a thread (it ends the process with no message) or waits unread in a future |

**Lifetimes.** A reference, pointer, `std::string_view`, `std::span` or iterator is borrowed: it
compiles whatever it outlives, and crashes later when what it points at is gone or moved. The tree
makes most borrows safe (a child borrows a sibling built before it, destroyed after it). The rest
are the dangerous ones:

| You see | Move |
|---|---|
| A `[&]` lambda, or one holding `this`, stored, queued or handed to another thread | Capture by value what the job needs, or hold it by `shared_ptr` the job owns. `[&]` only for a lambda run before the call returns |
| A `string_view`, `span` or iterator kept in a member, or past a change to its container | Keep the value, or an index. A view lives only as long as the call it was passed to |
| A reference returned to a local or a temporary | Return by value |
| A pointer into a `vector` kept while it may grow | An index, or a container that doesn't move (`deque`, a pool) |

**Threads.** A thread belongs to the noun that starts it: started by its constructor or a verb,
stopped and joined by its destructor, never detached. What crosses threads is either immutable
(built, then only read: a world code, a catalogue, a baked table) or passed as a message (a job
in, a result out, through a queue the owner holds). Data written by one thread and read by another
without either is a bug, even when it seems to work. A lock guards one noun's own state, inside
its verbs; it's never held across a call into another noun. Each system's threads, and what they
share, are written in its door.

**Luanti's code** is legacy: god classes (`Game` in `client/game.cpp`, `Server`, `Client`),
globals, positional parameters. Its size alone is never a reason to refactor it. Touching it is:

| You see | Move |
|---|---|
| About to add a method or member to a god class | Don't. The concern becomes its own module in our folder; the god class gets a member and one call into it |
| About to edit a block of logic inside a god class | If it's in the way, extract that concern first, then change it in its new home |
| Our system reaching into an engine file | A hook point only: the logic lives in our folder |

The god files only shrink. No reference module exists yet in C++; `sandbox/world` is the first
candidate (its `Ground` is already an `Opts` of dependencies).

### Libraries

`apps/game/library/` is four tiers; each includes only what's beneath it.

| Tier | Holds | May include |
|---|---|---|
| `platform/` | Knows nothing of the game: base types, errors, fixed point, trace, tuning | Nothing of ours |
| `universe/` | The simulated world, the same on server and client: worlds, matter, physics, entities, space, form | `platform/` |
| `render/` | What only the client needs to show things: sky, air, sound | `universe/`, `platform/` |
| `vendors/` | Third-party code under its own licence | Used by anyone that declares it |

Only `src/` includes `render/`. Inside `universe/worlds`, `gen/` is a pure function of the world code
(fixed point, pinned by goldens) and never includes `sim/`; `sim/` is state over time and may read `gen/`.

**A library's top level is the standard; everything under `src/` is its own.** Every library has
the same top, so its tests, errors, tuning and tools work the same way in each:

```
terragen/
  CMakeLists.txt     its own target (add_library) and library_boundary()
  README.md          ≤400 lines: what it is, its door, its threads, what's owed. Blank until an agent works on it
  terragen.h         the door: named for the library, the only header included from outside
  errors.json        its failures (bun gen:errors → errors.gen.h beside it, and the TypeScript)
  tuning.json        its knobs (bun gen:tuning → tuning.gen.h beside it)
  src/               private: laid out as the library needs
  tests/             doctest, registered with library_test(); slow cases in test_suite("slow")
  tools/  lab/       optional: standalone tools, its lab's files (candidates.json)
```

Nothing else sits at the top. `errors.json`, `tuning.json`, `tools/` and `lab/` only when it has them.

**Inside `src/`, the ladder.** The library is a module, its door the orchestrator's header; under
it, leaves and bags as the standard says. A big library is a module of modules: each a folder in
`src/` with its own door, in layers that see only those beneath (terragen's `base/`, `spec/`,
`planet/`, `land/`, `out/`, held by `library_boundary()`). A folder in `src/` is never included
from outside the library.

**The door.** What crosses it is plain data (structs of values) and the library's root, built from
`Opts`, as a boot root when building it can fail (`static err::Result<X> boot(Opts)`). Never an
engine type: the adapter in `src/` (`apps/game/src`) turns engine things into the library's and
back. A library whose door would be very large is two libraries.

Splits owed: faunagen (genes and plan are gen; `voxel/` is render), floragen's `derive/` (mesh, shade and
paint are render), and physics into separate rigid, vehicles and flight libraries. `library_boundary()`
doesn't enforce the tiers yet.

### TypeScript

`apps/game/src/client/app/shell/interface`, `apps/cli`, `registry/mods`, `packages/types`: the arclabs form. Every noun is a
capitalized factory, `X(opts)` returning a handle, its type `ReturnType<typeof X>`; a module is
a folder with one `index.ts`; wiring is `key: value`, never shorthand, and every child is built
above the `return`, which only assigns. Vue components are the UI's leaves, composables its
nouns (`interface/src/kit` for patterns). The file limit is ~300 lines.

## Licensing

- The engine is LGPL, so engine changes stay public. The game's own code and art are our choice.
- **Never build on Mineclonia or VoxeLibre** (GPL). GPL code is never copied.
- Vendored code keeps its licence beside it.
- Assets need a licence that lets the game use them and an entry in `assets/CREDITS.md` before they're committed.
  Default art is Good Vibes (Acaitart, CC BY 4.0). Nothing resembling Minecraft characters or branding.
# Standards

How code is shaped, in any language. This file is the shared core: the ladder every piece of
code climbs, the failure states that move it up, and the invariants that hold everywhere. Each
repo's AGENTS.md binds it to a language: how each rung is spelled, the language's own failure
states, and the reference files to copy.

One idea, applied recursively: **nouns own verbs, parents own children, and dependencies flow
down.** A reader learns a system by reading its root and descending only where they need to.

## The ladder

Code sits on one rung. When a trigger fires it climbs one rung: that is the only move, and no
rung is skipped.

| Rung | What it is | Climbs when |
|---|---|---|
| **0. Value function** | Pure: values in, a value out. No state, no I/O | It needs state or I/O → **2**. More than three in a file → **1** |
| **1. Bag** | A named group of related value functions | It needs shared state or I/O → **2**. It grows a second theme → two bags |
| **2. Leaf** | One noun owning one concern, with a small verb surface | It builds children of its own, passes the file limit, or its sentence needs an "and" → **3** |
| **3. Module** | A folder with one door; behind it an orchestrator wiring leaves, doing no logic | Its children need each other → redraw. It grows a second domain → sibling modules under a parent |

**A leaf is finished when its responsibility fits one sentence with no "and".** An orchestrator
builds its children, wires them and exposes a shape; it contains nothing else.

Two special forms of a leaf or module:

- **Manager.** It owns something replaceable (a connection, a loaded mod, a compiled machine).
  Callers never hold the inner thing; verbs go through `current`. A swap builds the new one first,
  then drops the old: overlap, never a gap, and a failed candidate leaves nothing changed.
- **Boot root.** Building it does work that can fail. That work lives in one `boot` that returns a
  whole object or a structured error, never a half-built one. Everything else constructs by wiring
  only.

## Failure states

Every state of the code has one next action. Each of these can be seen in a diff or counted.

| You see | What's broken | Move |
|---|---|---|
| More than three loose functions in a file | Rung 0 has overflowed | Group them into a bag |
| A loose function doing I/O or touching state | A verb with no noun | Find the noun that owns it, or make one |
| A file over the language's limit | Several concerns under one name | Name each in a sentence; each becomes a leaf; the file becomes a module |
| `if`, a loop, `try` or arithmetic in an orchestrator | A root doing work | Move the logic into the child it belongs to |
| More than three positional parameters, or two of one type side by side | Unpackaged dependencies | One `Opts` with named fields |
| A dependency reached through a global or singleton | Dependencies not flowing down | The parent passes it in through `Opts` |
| A leaf importing a sibling | A sideways reach | The parent passes it in; a concern two siblings need belongs to the parent |
| Two children that can't be built without each other | A wrong boundary | Redraw it. Thunks that break the cycle hide the signal |
| The same branch on a kind in two places | Variants as branches | A table keyed by the kind, read by every decision |
| Callers holding something that gets swapped | A missing manager | Put it behind its noun as `current` |
| Construction doing I/O, or able to half-fail | Work at construction | A boot root; construction wires only |
| A module's insides reached from outside | A second door | Promote it to the door deliberately, or redraw the boundary |
| A helper above the thing it serves | Precedence inverted | The primary thing first, its privates below |
| The same block of logic in two siblings | A shared concern duplicated | Promote it to one leaf both receive |
| A call A must make before B, by convention | Temporal coupling | A returns B |

## Invariants

Correctness, not style. Breaking one in new code is a bug.

1. **Fail loudly.** No swallowed errors, no catch-and-continue, no fallback value hiding something
   that must exist. Invalid state throws, everywhere.
2. **Validate at boundaries, trust inside.** Files, the network, processes, user input and
   settings are checked once, at the seam, into a strict shape. Past the seam nothing re-checks.
3. **Make invalid states unrepresentable.** If a function can receive bad input, its signature is
   wrong.
4. **No casts to silence a mismatch.** If two shapes disagree, one is wrong: fix it.
5. **Errors are structured**, thrown where they're detected, and an expected refusal reaches the
   person as a reason.
6. **Unwired things say so.** A stub throws "not wired yet"; it never returns empty pretending to
   work.
7. **No unmarked bypasses.** A workaround carries `TEMP:` with a date and a reason, or isn't written.
8. **Data over branches.** Variants live in tables.
9. **Caches are keyed by what actually changes them.** If the real key is too dear, don't cache.
10. **Comments say why**, at the density of the surrounding code.

## Naming and shape

- **Hierarchy over prefixes.** `world.matter.heat.step()`, not `stepWorldMatterHeat()`. One word
  at each level; the path is the context.
- **The surface is designed, not accumulated.** A top-level API reads like the product. If it
  needs a comment to say what it does, the name or the shape is wrong.
- **Construction reads as the graph.** Every child is built in dependency order before the shape
  is exposed, and wiring names both sides (`http: http`, `.http = http`): the wiring is the
  content of an orchestrator, never noise.

## Moving a codebase toward this

The standard applies in full to new code. Existing code climbs as it's worked on:

- **New code** is written on the right rung from the start.
- **Code being actively changed** is brought to standard when the time is right or it's getting in
  the way: the concern being touched is moved up first, then changed.
- **Stable code** is left alone until work reaches it. A violation in code nobody is changing is
  a note, not a task.
- **Never grow an offender.** A file already over the limit, or a class already doing ten things,
  gets no new member. The new concern becomes its own leaf or module, and the offender keeps one
  call into it.

## For agents

- Assume permission to make refactors as you code. Only large refactors need permission if they stray far from defined work.
- Before answering about code you've read, check it against the failure states. **Raise what you
  find in your response**, leading with it: what's wrong, which rule it breaks, and whether to fix
  it now or carry on. Never bury it at the end, never save it for later.
- Small things in code you're touching (a name, a loose helper, a dead include, file splitting, module movement) are fixed as you go.
  Structural things (a boundary, an orchestrator doing work, a god file growing) are raised.
- Say "stop, this needs fixing first" when the foundation is unsound for what's about to be built
  on it.
- Leave every file you touch at the same rung or higher.

**Why it's stricter than it feels.** The cheapest change, one more function in a file that already
has some, is invisible when it happens and compounds. An orphan function is a precedent: the next
person, or agent, copies the shape they find. The default must be the right shape even when one
instance would be fine.

<!-- axon:controls -->
## Control loops

_Written by axon from `.agents/control` after every run, 31 Dec 04:53. Don't edit; it's rewritten. More: `.agents/today.md`, `axon control`._

**Needs attention**

- **ci** needs-person: Windows release 20.6 → 13.0 min: every library there was compiled unoptimised (terragen 5x slow for players too), fixed on master for the next release; Master 67% (4/6), signal 2.9 min; only standing red is macOS Shell (GL 2.1), your call since 12-12 (31 Dec 00:35)

### Past 7 days

| When | Control | Result | Took | Said |
|---|---|---|---|---|
| 31 Dec 03:00 | release | ✓ holds | 1h53 | terraverse v0.1.41 (Windows libraries optimised, running worlds joined from the Play list) on Linux and Windows, site deployed; no mods changed; sprint 210 left uncommitted, still being built; macOS still red, not published |
| 30 Dec 21:00 | ci | ✗ needs-person | 3h36 | Windows release 20.6 → 13.0 min: every library there was compiled unoptimised (terragen 5x slow for players too), fixed on master for the next release; Master 67% (4/6), signal 2.9 min; only standing red is macOS Shell (GL 2.1), your call since 12-12 |
| 30 Dec 03:00 | release | ✓ holds | 1h37 | terraverse v0.1.40 (weapons, armour, films, agents that find their way) on Linux and Windows, 3 official mods published, site deployed; one Windows compile fix; macOS still red, not published |
| 29 Dec 21:00 | ci | ✗ failed | 11h40 | lost: the daemon that started it stopped before it ended |
| 29 Dec 03:00 | release | ✓ holds | 1h06 | terraverse v0.1.39 (tools in every material, graded rock, meadows) on Linux and Windows, 5 official mods published, site deployed; macOS Shell still red on GL 2.1 |
| 28 Dec 21:00 | ci | ✗ failed | 10h42 | lost: the daemon that started it stopped before it ended |
| 28 Dec 03:00 | release | ✓ holds | 22s | Nothing to ship: since v0.1.38 only CI's push.yml and notes changed; launcher, site and mods unchanged |
| 27 Dec 21:00 | ci | ✗ needs-person | 19m | Master 67% (2/3): push/hot through sccache, 5.9 → 2.5 min warm (100% hits), signal 6.2 → 2.5 min on tonight's push; only red is macOS Shell (GL 2.1), your call since 12-12 |
| 27 Dec 03:00 | release | ✓ holds | 1h10 | terraverse v0.1.38 (furniture that's used, stations, building at quarters) on Linux and Windows, 9 official mods published, site deployed; file: pins settled; macOS Shell still red |
| 26 Dec 21:00 | ci | ✗ needs-person | 1h03 | Master 50% (2/4): fixed 3 reds from sprints 198-202 (terra publish needing an engine, macOS curl link, Windows staging's sidecar), Linux/Windows release green on branch (12/21 min); push stays red on furniture/stations' file: pins, your call |
| 26 Dec 03:00 | release | ✗ failed | 2s | claude exited 1; log: /home/cody/.axon-dev/cache/daemon/controls/control-release/91e33d37-02e9-4de5-8cb7-39d99dee98dc.log |
| 25 Dec 21:00 | ci | ✗ failed | 2s | claude exited 1; log: /home/cody/.axon-dev/cache/daemon/controls/control-ci/c4316586-de65-4ccd-845f-b1032ba1928d.log |
| 25 Dec 03:00 | release | ✗ failed | 2s | claude exited 1; log: /home/cody/.axon-dev/cache/daemon/controls/control-release/c7db0e39-cba3-4705-8f1a-359f8a4ac4e2.log |
| 24 Dec 21:00 | ci | ✗ failed | 1s | claude exited 1; log: /home/cody/.axon-dev/cache/daemon/controls/control-ci/1ab26481-3668-4a91-a8f8-ad39dd876142.log |

ci 0/7 held · release 5/7 held

### ci

_Owns CI: master green, fast signal, boring releases. `0 21 * * *`, `.agents/control/ci.vue`._

✗ **needs-person**, 31 Dec 00:35: Windows release 20.6 → 13.0 min: every library there was compiled unoptimised (terragen 5x slow for players too), fixed on master for the next release; Master 67% (4/6), signal 2.9 min; only standing red is macOS Shell (GL 2.1), your call since 12-12

greenRate: 67 · signalMinutes: 2.9 · runnerMinutes: 582 · red: release: macos Shell (GL 2.1 driver vs the planet shader; developer question since 12-12)

Last session (31 Dec 00:35):

> Every library we ship on Windows was being compiled without optimisation, and master now fixes it. CEF's CMake files empty the C++ release flags for everything in `src/`, so terragen, matter, the far view and our physics wrapper were built with no `/O2` and no `NDEBUG`. Jolt and the engine's own files were not affected. v0.1.39 and v0.1.40 shipped this way, and probably every Windows build since CEF came in.
>
> `apps/game/cmake/Modules/CEF.cmake` now puts the flags back. On the Windows runner, terragen's quick tests went from 250 s to 51 s, and its golden tests still pass. Windows players should get much faster world generation in the next release, but I haven't timed that in the game.
>
> **Release build times:** a warm Windows release job went from 20.6 to 13.0 minutes, and Linux from 18.0 to 15.8, though runners vary by a couple of minutes. These changes also went in:
> - The baked galaxy picture is kept between runs.
> - Staging logs what each part took.
> - Releases no longer build the benchmarks, and packages no longer carry the engine's test binary.
> - `bun ci:linux` no longer reuses stale `node_modules`.
>
> …

### release

_Ships whatever changed: game, launcher, site. `0 3 * * *`, `.agents/control/release.vue`._

✓ **holds**, 31 Dec 04:52: terraverse v0.1.41 (Windows libraries optimised, running worlds joined from the Play list) on Linux and Windows, site deployed; no mods changed; sprint 210 left uncommitted, still being built; macOS still red, not published

shipped: terraverse@0.1.41, site · held: none · fixes: 1 · decisions: Left the uncommitted sprint 210 (a body for any mind) out: another session is still building it and Cody said nothing is committed until they say so; shipped committed master from a clean clone, ~/.cache/terraverse-release/terraverse, Cancelled the first v0.1.41 build (run 52895362747): Windows sat 15 min in the smoke test; the same code then booted 25 of 25 on a fresh runner, so judged a dead runner and retried, The release smoke test now has a limit on every wait and prints the server log (e8e56e482)

Last session (31 Dec 04:53):

> I shipped terraverse v0.1.41 on Linux and Windows and deployed the site with the updated agent docs. It's the first release with the Windows libraries compiled optimised again. It also lets the Play list join a world that's already running. The protocol is still 134, so 0.1.41 and 0.1.40 should play together. No official mods or launcher files had changed. macOS is still red on the Shell step, isn't published, and still needs the developer's decision.
>
> **Sprint 210 ("a body for any mind") is not in this release, and its files are still uncommitted in the checkout.** Another session was still building it, and Cody had told that session to commit nothing until they say so. I shipped committed master from a separate clone, `~/.cache/terraverse-release/terraverse`, because arc refuses a dirty tree. Then I fast-forwarded the checkout to master, which left the uncommitted work unchanged. The clone takes about 5 GB and can be deleted, but keeping it saves the next release a 16-minute engine build. Sprint 210 moves the protocol to 135, so the release that carries it won't play with 0.1.41.
>
> …
<!-- /axon:controls -->
