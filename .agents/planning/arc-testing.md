# Arc: testing, by way of boundaries

Started 2026-12-19. The goal is a test structure that's good, and a test structure is only as good as
the code it tests: tests written against an object made from what it's handed (its `Opts`), with no
globals and nothing reached sideways, so any shape of world can be built and checked. Luanti wasn't
built for that, which is why our tests are spread over four frameworks. So the arc is mostly about
the code: boundaries first, then the world as its own noun, then tests on it.

## Where it started

- **Four ways to test.** Luanti's `TestBase` (119 modules, ~32k lines, self-registering globals),
  Catch2 (~9 files, run as one "test" inside `TestBase`'s runner), doctest (the libraries), and probes
  (~20 C++ probes printing lines that ~40 bash scripts grep, some with inline Python).
- **No boundaries in `src/`.** `shared/` reached into `server/` and `client/`; `server/` into
  `client/`; the client into the server's insides; all of it through `Server`, a 5,000-line class that
  every mechanic was handed to get at the world.
- **Globals.** `g_settings` (~600 uses), `g_profiler`, the world's matter as a file's static.

## Done (b049cf3ba)

- doctest is the one framework. `TestGame` (`tests/game`): a real server on a world the test
  describes, its clock turned by the test, no mods unless asked. The matter check is its first test,
  replacing a probe, a bash script and inline Python with one file that names what failed.
- `src/` is three parts, each grouped by phase:
  - `engine/`: the world, no network. `build/` (define, make, keep), `runtime/` (state, sim, game:
    each mechanic once), `render/`, `platform/`.
  - `server/`: hosting worlds. `server.h` its door; `build/` (run, worlds, rules), `runtime/` (clock,
    console, mods, players), `platform/` (network, online, access).
  - `client/`: the app, its UI and views.
- The dedicated server's start is out of `main.cpp` (`server/build/run.cpp`).
- The world's matter is its server's member.

## The phases

Each makes the next possible. Every phase has a number that only goes down.

### 1. The boundaries, held

The folders become boundaries: `bun check` fails on any new include across them, and on any new
`g_settings` in the engine. What's there today is recorded (`apps/game/src/boundaries.txt`) and may
only shrink: fixing one means taking its line out, which the check asks for.

| Part | May include from `src/` and `tests/` |
|---|---|
| `engine/` | `src/engine/` |
| `server/` | `src/engine/`, `src/server/` |
| `client/` | `src/engine/`, `src/client/`, and the server's door `src/server/server.h` (it hosts a world played alone) |

Libraries (`library/`) and the system's headers are open to all. Separate CMake targets per part come
at the end of phase 2: today the parts include each other in circles, which a target can't link.

**Measure:** 139 includes across a boundary (engine → server 58, engine → client 56, client → server's
insides 20, server → client 4, server → tests 1); `g_settings` in the engine 230. Held by
`bun check:boundaries` (in `bun check`, so CI on every push), from 2026-12-19.

### 2. `engine::World`

Slice 1 (2026-12-19): `engine/engine.h`, `World` owning the parts we wrote (atlas, bodies, pager, flight,
field, terra, materials, machines, piles, matter), filled in by `Server::init`; `Server` holds one.
Slice 2: the world's lock, its definitions (items, nodes, crafts), emerge and the environment, the order
of its members the order they're torn down in. The environment and definitions owned (were raw pointers).
Slice 3, matter, the pattern: `World::Opts` has its `folder` and `share`; terra's query layer (`terra.cpp`, all
but `terraSendRivers`), `river_surface` and matter take `engine::World&`, reading no globals; matter's showing
(what each player saw react, particles) is the server's, `server/runtime/matter/show.h`, and the engine's step
says whether it stepped. A caller not yet converted passes `server->world()`. Crossings 139 → 137.
Slice 4 (2026-12-20), the rest of the mechanics at once (Sonnet agents, a worktree a group, merged by hand): the
rules (gravity, lakes, planet, weather's engine half, edge, field, motion), arms, effects, magic, creatures,
plant, pick, dig, cut, breaking, fell, interact and kinds take `engine::World&`. What they ask of players as people
is one struct, `engine::People` (`World::people`: told, shown, heard, allowed, the mods' guard), filled by the
server (`server/runtime/game/people.cpp`) and by a test however it likes. The sky went to the server whole
(`server/runtime/sky`), with the weather's telling and travel's screen (`server/runtime/weather`, `planet`).
The environment holds its `World&`, so entity kinds reach the world without the server. `World::uptime` is the
clock the pager reads. Crossings 137 → 98. Still owed here: `creatures.h` and the sidecar's `Content::Creature`, the `addBlock(Server*)` forwarder, and g_settings (230).
Slice 5 (2026-12-20): the environment and emerge off the server. The environment holds its `IGameDef` and
`World&`; a body's and an inventory's sends are `People`'s (moved, block, hurt, breath, detached); finding a
spawn is the engine's (`runtime/state/world/spawn.h`), its fixed point `World::Opts::spawn`; emerge takes the
World (its lock, `making`: the area whose edits aren't told, `shore`: the queue the step fills, and
`Opts::failed`: a thread that can't go on); the biome and schematic managers are handed the decorations; rivers
are stepped by the engine and sent by the server (`terraStepRivers`); the anticheat flags are the engine's.
Crossings 98 → 87, engine → server 18 → 6: the sidecar's content types (registry, species, creatures), the
launch options in `GameParams`, and the terminal console in `debug.cpp`.
Slice 6 (2026-12-20): the world opens and starts itself. `World::open` (emerge, the map, the planet and its
pager, flight, materials) and `World::start` (definitions closed, the environment, field, machines, piles, the
generator and the planet's checks, its saved state), in `engine/open.cpp`; between them the host registers
content (the server: the engine's blocks, the TypeScript mods, species, matter, sounds, media). A loose node's
shape and the planet's window moving are `People`'s (`shape`, `window`). The rules' hour now holds over a saved
world's time (it was set before the saved time loaded over it). Owed: the gamedef (`Open::gamedef`, the server
today), so a `TestWorld` can open one with no server.
Slice 7 (2026-12-20): the world is its own gamedef (`engine::Definitions`, `World::defs`; the server plugs in
its rollback as `defs.recorder`), content registration takes the World (`registerContent(engine::World&)`, its
data from `world.share`), and the World stops its emerge threads before its parts go. Crossings 87 → 85.

Phase 3 begun the same day: `TestWorld` (`tests/game/world.h`), the engine's world with no server, network or
mods: written, opened, the engine's content and matter registered, started; `World::people` answered with
nothing done (a test sets what it watches). The matter tests run on it (no server in them now); `TestGame`
keeps a test of its own (`server.cpp`). What both share: `hold.h` (scratch folder, lent settings, one a
process), `land.h` (the world's shapes, written; load, node, set on any `engine::World`). Owed: a world's
step without a server (`World::step`: today the server's AsyncRunStep steps the mechanics), and land shapes
beyond Empty (a flat ground, a terra planet by code).

Slice 8 (2026-12-20): the world steps itself. `World::step(dtime)` (`engine/step.cpp`): machines, felled trees,
loose ground pressed, the environment, gravity, creatures, the edge, arms, magic, auras, matter, the shore,
rivers, lakes, the planet's window, the map's timers and unloading, liquids; under its own lock, its slower
steps on its own clocks. It returns what players are to be told (`Stepped`: matter stepped, rivers' news), and
the server tells them after: the mods' window, a probe, skies, travel, weather, players. (The mods and a probe
now see the whole tick's world, where they ran mid-tick, after the environment.) `World::Start` carries the
settings read once the world's own are over the host's (`spawn`, `liquids_every`, `unload_after`; slice 5 read
`static_spawnpoint` before the game's settings layer). `TestWorld` turns its own clock (`step`, `run`).

Sprint A (2026-12-20): drawing is the client's. `engine/render` moved to `client/render`; what the engine held
of it (a block's draw data on its definition, a map block's mesh) it holds as `Owned<T>`
(`engine/platform/base/owned.h`): a pointer it never sees whole, dropped by the function its maker handed in.
Crossings 85 → 35, g_settings in the engine 229 → 106.

Sprint B (2026-12-20): the world's settings are a value. `engine::WorldSettings` (`engine/settings.h`) holds every
setting the world reads, defaulted to what the game ships; the host reads them once (`worldSettings`) and opens
the world with them, and the server's rules write creative and damage into them too. The map, its database, the
environment, players' bodies and the native kinds read them from the world; what the client draws by (textures,
the light curve) it reads itself (`client/render/draw_settings`) and hands in. `TestWorld::Opts::settings` is one,
and a test sets the hour a world starts. g_settings in the engine 106 → 49: none left in `engine/runtime`; in
`engine/build` only the map's generator settings, layered over g_settings (`map_settings_manager`), and making a
new world (`subgames.cpp`): sprint C, after which one TestWorld a process can go.

Sprint C, part 1 (2026-12-20): the engine and server reach nothing they shouldn't (but the server's probe hook,
which sprint E removes). What mods declare is the engine's (`engine::Content`, `engine/build/define/content/declared.h`;
the sidecar only reads it); `GameParams` is the server's (`server/build/gameparams.h`) and `GameStartData` the
client's (`client/app/gamestart.h`); the land's surface as the far view samples it is the engine's
(`engine/build/make/surface`: terrain, stands, horizon, tiling), its meshes the client's; collision asks the
environment for what else it may hit (`Environment::collidersNear`), which the client answers; the client's screen
info is a wire type (`engine/platform/network/clientdynamicinfo.h`); releases are the platform's; a failed assertion
runs the host's hook (`set_before_abort`) rather than reaching for the terminal console. Crossings 35 → 22: the
client's 21 into what it shares with the server (`server/platform/online`, the sidecar's folder helpers, opcodes),
which is the right direction for linking, and stays recorded.

Sprint C, part 2: the engine is a target of its own (`engine`, an OBJECT library: every `src/engine` source and the
universe's and platform's built with it), which the game links. `terraverse-world` links it alone, with the
TestWorld tests (tests/game: clock, matter) and its own main: it resolves against nothing of the server or client,
which is the proof the includes only suggested. TestWorld lost its one-a-process guard: two worlds run side by side
with their own settings. Still owed: the engine reaching `library/render/effects` (a tier), its `CHECK_CLIENT_BUILD`
branches (compiled as the client), the map's generator settings layered over g_settings, and a server target for
TestGame alike.

Sprint D (2026-12-20): TestWorld whole. Its land is `worlds::Empty`, `Flat{ground, top}` (laid as it's loaded) or
`Planet{code}` (made as the game makes a world from its code); its players are bodies with no client
(`join(name, at)`, as Server::emergePlayer makes them); what its mechanics tell players and everyone near is written
down (`told()`: "hurt bob", "sound …", "done break …"). Tests: tests/game/shapes.cpp, players.cpp (damage off: no
hurt, from WorldSettings). terraverse-world: 11 cases, 12 s. The flakes owed (atlas-land's stall, the buggy's
tipping) go with their probes into sprint E.

Sprint E, part 1 (2026-12-20): one framework. Catch2's tests are doctest's: the engine's (matrices, rotations, the
k-d tree, node definitions, the server's object manager, image loaders) in terraverse-world, the client's object
manager in the game binary (`--run-game-tests`, a ctest of its own); the glTF, .x and translation tests, which
skipped themselves without Luanti's devtest game (never shipped here), are gone. Catch2 stays only for the
opt-in benchmarks (BUILD_BENCHMARKS: doctest has none). The plane probe is tests/game/plane.cpp: a disc and a cube
from their codes, checked column by column on a TestWorld (5 s, no shell script); the pattern for the rest.

Sprint E, owed (for agents, a file each, the pattern above; check each against its old run before deleting it):
- Every probe is a doctest case and --probe is gone (sprint E, part 7): land-order a world test (7 s, was
  6 min), pass and flight measures skipped unless their scripts ask, pass on TestGame::serve with a body joined.
  a look at a user's world nothing ran, is gone.)
  With them go `--probe`, server.cpp's hook (the last server → tests crossing), tests/probe, checks.txt and
  test:checks. Moved to tests/game: every probe checks.txt ran, and the aircraft and jet nothing ran. Red before
  they moved, WARNs now (TEMP, below): fell's step time, machine_seam's pace, atlas-seam's water, the buggies' tip
  at full lock, the aircraft's climb, stall recovery and the jet going over in it.
- Done (parts 8–10): the 117 TestBase modules and the two benches are doctest files, each a ctest (unit.<stem>) in
  terraverse-world or the game binary as CMake sorts them; engine.sh, --test-module, --run-unittests, test.cpp's runner,
  skip.txt and serial.txt are gone; the release runs unit ctests on every platform. Owed: test_atlas_render's
  budgets hold under check:budgets 1 of 4 views on a quiet machine (a mesh 1.2-1.5 ms of 1; the old check's logic,
  never run in the tier); TestLab and TestPlanetarium red as before; change selection reads .o.d depfiles Ninja
  doesn't leave (it picks no engine suite since the build went to Ninja): read .ninja_deps instead.

The pattern, for each mechanic after: find what it asks of the server; what's the world (environment, map,
definitions, terra, atlas, bodies, folder, share) it takes from `engine::World&`; what's about players as
people (UI, particles, chat, sending) moves to the server's side, which calls the engine; its globals go to
`World::Opts` or its own `Opts`. `bun check:boundaries` says what it took away.

The keystone. `engine/engine.h`, the door: `World` built from `Opts` (its folder, its content, its
`WorldSettings`, its threads), owning what `Server` owns of the world today (the map and environment,
definitions, emerge, matter, piles, machines, the field). `Server` holds a `World` and calls into it.

Then the mechanics come off `Server*`, one at a time: matter first (the pattern), then piles, machines,
arms, dig, cut, fell, creatures and the rest. Each gets an `Opts` naming the parts of the world it
touches, never the server.

**Done, for a mechanic,** means it reads no globals: its settings come in its `Opts` (a plain struct,
in `WorldSettings`), its caches are its own members. A setting something changes while the world runs
becomes an explicit verb, so the change shows in code. Logging stays global (it changes nothing);
`g_profiler` is injected last (it only counts).

**Measure:** phase 1's engine → server count, and `g_settings` in the engine, both to 0. At 0 the
parts become CMake targets (`engine`, `server`, `client`) and `TestGame`'s settings shim
(`TEMP(2026-12-19)`, one game a process) is deleted.

### 3. `TestWorld`

Tests build a `World` alone: no server, no network, milliseconds, several to a process. `TestGame`
stays for what hosting does (joining, mods, the network).

### 4. The tests moved

Each old test moves and its old self is deleted, so the old frameworks shrink to nothing:
- a `TestBase` module testing a library → that library's `tests/`;
- world logic → `TestWorld`; hosting → `TestGame`;
- each probe and its bash → a doctest file; Catch2 ported, then removed.

**Measure:** `TestBase` modules (119), Catch2 files (~9), probe scripts (~40), to 0. (2026-12-20: 0, 0 but the
opt-in benchmarks, and the probes' 0.)

### 5. Library doors

`arms`, `cut` and `dig` (moved as files in b049cf3ba) get their door, CMake target with
`library_boundary()`, README and `tests/`. The libraries that include `src/engine` helpers (shape, fill,
physics, plot, sprig, sward, the atlas: constants, serialize, profiler, the thread pool, log) get those
helpers in `library/platform`.

## Owed, fitted in where they fall

- terragen's `t_least` and `t_widened` (`land/detail.h`): per-thread values set by `World::Coarse` and
  read by ~15 functions, hidden arguments; passed as a parameter instead, through `check:land`.
- `fell` (its longest step ~87 ms of 50) and `machine-seam` (its pace 26 of 28 m/s) fail every run, on 2eed0b91b as on
  b049cf3ba, tracked by no job; and atlas-seam's water past 3 seams (its job file is gone). WARNs in tests/game.
- Full lock at speed tips a buggy or doesn't by how evenly it's stepped (buggy2 by the run as a probe; buggy evenly
  stepped, -0.49). The monoplane climbs 28-29 m of 30; neither aircraft flies again out of its stall; the jet goes
  over in it. Red as probes too, tracked by nothing. WARNs in tests/game/vehicle.cpp, aircraft.cpp.
- Two TestGames one after another in a process differ (a buggy that drove alone sat still after another's game):
  state outlives a server. tests/game/run.cpp runs each case in its own process meanwhile (TEMP); find it with the
  server's settings made its own.
- `TestPlanetarium` and `TestLab` fail, likewise untracked.
- `vehicles:buggy2` lands on one of two outcomes (tipping 0.987, or 0.598 and failing) by the machine's
  conditions: 1 in 5 on one day, 3 in 4 the next, the same with and without a change. A check that can't
  be trusted either way: its threshold or its course needs a look.
- `vehicle` (the buggy) fails "without tipping" about 1 run in 2 under `test:checks`' load and never alone
  (2026-12-20, on 26c781152 as with slice 8): the same kind as buggy2, a course timed by the machine's load.
- `atlas-land` stalls about 1 run in 4 (2026-12-19, with and without slice 2): two of its six boxes ("a
  segment's east edge and the seam", "a segment down by the core") never finish emerging, and the check's
  300 s runs out. An emerge that's asked and never answered: worth finding, as it may be what players hit.
- The engine isn't a library a test binary links, so the game's tests are built into it
  (`terraverse --run-game-tests`), as the unit modules are. Phase 2's targets change that.

## Who does what

Mechanical work goes to Sonnet subagents: porting `TestBase` modules, include paths, settings uses into
a struct whose shape is decided, library doors. The design is done here and what comes back is
reviewed: `World`'s shape, what each mechanic needs, where a boundary falls.
