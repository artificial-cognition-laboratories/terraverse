# Sprint 176: species

A world's plants become content. Today a world makes up its own 4,096 lineages from its code (founders round the
presets, then descendants), so no plant is anyone's work and none can be planned for. After this sprint a world
grows the **species mods declare**: the official `@terraverse/flora` mod first, filled from the floragen lab. The
generator still decides where (climate, water, light, slope, soil, a region's commonness, clumps, how many to a
place: all terragen's site, as now); the data says what. Asked for by Cody, 16 Dec 2026: "we would want to be
filling up our game content with plants".

**The measure:** Cody favourites a plant in the lab, presses *Add to game*, restarts a world, and finds it growing
where its climate suits, among the others; `/plant flora:<name>` stands one in front of them to work.

## Decisions

- **Native supplies the mechanism, a mod the species** (AGENTS: open and moddable). Growing from genes, judging a
  spot, placing: native, as now. Which species exist: `content.plants.create("flora:veabroupea", def)` in a mod,
  beside its blocks. With every gameplay mod off a world has no plants: a clean world.
- **A species is an authored lineage**, the lab's specimen less the lab: its name, its kind (a preset id, what it
  is drawn as: a cover, a sward), every gene by id, its colours, its tolerances (cold, dry, shade, sodden, stores,
  evergreen, wet feet). Read at the seam (`flora::species`): an unknown field, a gene out of its range or a kind
  that doesn't exist is refused, saying which species and why. No world-made home: the world gives it that.
- **Each world grows local variants.** Every species is drawn in a world as itself and `VARIANTS` (3) close
  relatives: a few genes a small step, tolerances nudged, colours drifted, homes near its own (descent, as now).
  A species is recognisable on every planet, and each planet's are its own. A species' home and range, and its
  variants', are rolled from the world seed and its *id*, so adding a species changes no other. A world holds a few
  hundred species where it drew 4,096 founders, so each ranges further (`SPECIES_RANGE`, 0.95 to 1.6 of the unit
  sphere's chord against a founder's 0.5 to 0.9): a jungle still mixes about ten in a patch, and a continent away
  still grows others (TestFlora's communities and continents, tuned to the starter set's size).
- **The world keeps a species table** (`<world>/species.json`), as it keeps its blocks' ids: names in the order
  first seen. A plant's id holds its table slot (and variant), so a mod adding species moves no plant already in
  the map. A species whose mod is gone keeps its slot (null); its plants aren't drawn or grown, and the log says how
  many are gone (no Notice yet), and it comes back as itself if its mod does. Slots: 1,024 species × 4 (itself and 3 variants) = the id's 4,096 lineages.
- **Every side grows the same plants**: the generator, the client's own land (`client/world/land`), the far view,
  the catalogue, harvest and felling all build their forest from (world seed, the table): one `flora::Forests` a
  side, each world seed's forest drawn once. The table reaches a client in `TOCLIENT_HORIZON` (as built: the
  horizon already carries the world's natural content, and every far generator, the land maker and the plants view
  read it), so no packet of its own. Protocol 123. The planetarium and the menu's planets, with no world, draw
  `species::preview()`: the starter seed's founders.
- **This is the batched world-code bump: TF28.** It takes the sprint-173 TEMPs with it: every species carries all
  its genes (no `Late::Usual`), every plant's beams narrow by radius (`Graph::narrows` for all). Worlds made before
  (TF27 and older) are refused at start, saying they were made before plants were species and which version opens
  them (recommended 16 Dec, and Cody went ahead: nothing depends on keeping them).
- **The first species are the worlds' founders**, written once by a tool into the flora mod: a fixed seed's
  founders (eight of each preset, as a world draws now, so worlds look as varied as today), each named, plus
  Cody's favourites. From then on the list is curated: added from the lab, removed by hand.
- **The lab adds to the game.** A favourite's *Add to game* writes it into `registry/mods/flora/server/species.json`
  under its name (as built: a number after it if taken, as the starter tool names; the file's `lab` map keeps which
  favourite is which species, so added again it's that species changed). The shelf marks those in the game.
- **`/plant <species>`** (admin): the species stood a few steps ahead, grown for that spot's site, its wood written
  into the map as the generator writes it. The way to test a plant's loop by hand. Refused, saying why: unknown, a
  grass (a sward, not a plant), water or a seam, or a place it doesn't live.

## Steps

1. **Library: species and the forest from them.** `flora::Species` and its reader; `Forest(Opts{ seed, species })`
   drawing each species and its variants, homed by name; `lineages()` stays as the lab's and the starter tool's.
   Tests: a forest from a table is the same for the same table; adding a species changes no other's plants;
   variants are near their species; refusals name the species.
2. **The bump.** TF28; TEMPs gone (`Late`, `narrows`); old codes refused; goldens moved (check:terragen, check:far).
3. **Engine: species from mods.** `plants` in the content handshake (ops.ts, `bun run gen`); the server's registry
   reads them; the world's table kept; `TOCLIENT_SPECIES`; every forest built from (seed, table).
4. **Content: `@terraverse/flora`.** The starter tool; `species.json` and its `main.ts`; staged with the others.
5. **Lab: Add to game**, and the shelf's mark.
6. **`/plant`.**

Checks: `bun check` (unit), `check:terragen`, `check:far`, `check:land --quick`, `check:mods`, `check:wiki`, a
headless world boot with and without the flora mod, the lab headless.

## Log

- **16 Dec**: planned with Cody after sprint 173's fruit; the flow above agreed ("exactly where we're looking to
  go"), with plants still placed by biome and density from terragen.
- **16 Dec, built** (all six steps):
  - *Library*: `genes/species.{h,cpp}` (`Species`, `Table`, `lineagesOf`, `homed`, `variantOf`, `check`, `tableOf`,
    `nameOf`); `Forest(seed, table)`; `forest/forests.{h,cpp}`, the forests by seed that harvest, felling and the
    catalogue each kept their own copy of. Founders draw every gene; every plant narrows. `roots()` held a reference
    into the axes while pushing roots onto them: a crash once every world plant could root (sprint 173's, latent
    while only the lab drew roots). Height's and girth's ranges widened to cover their presets' (a lichen, a cane, a
    barrel cactus): a species is read against them, and 24 000 drawn founders all pass `check`.
  - *TF28*: `VERSION` and `versionOf` in `spec/code.h`, older codes refused as older by number; every written code
    moved. Terragen's goldens hold (its land is unchanged); the plant golden and `FAR_FORMAT` (10) moved. The far
    view's kept plant shapes are keyed by the species too (a species changed under its id is new shapes).
  - *Engine*: `src/shared/game/species` (a lineage's JSON, a species read, a table as text, slots settled);
    `content.plants` (terra protocol 12, `library/types`); `server/game/species/world_species` keeps the world's
    slots; `MapgenParams::species`, `Maker::Opts::species`, `Horizon::species`.
  - *Content*: `@terraverse/flora`, 163 species (160 founders, 3 favourites) from
    `apps/game/scripts/bake/flora-starter.sh` (`library/life/flora/tools/starter.cpp`).
  - *Lab*: `floragen/game.{h,cpp}`, `floragen.toGame`; the shared shelf shows *Add to game* for a lab that offers it.
  - */plant*: `server/game/plant` (`grow`, `groundUnder`); `far::Generator::siteAt`; checked in the fell probe.
  - Checked: every engine module (118), TestFloraSpecies (6), terragen's hot tests, check:land --quick,
    check:wiki 71/71, check:mods, check:fell 22/0, terra's tests (182), the UI's types, a headless boot of a new
    world with the flora mod. Not run: check:palette (the faunagen session's tree doesn't configure yet), the lab
    by eye, the game by eye. Red and not this sprint's: check:vehicle (buggy2 tips turning, in a singlenode world
    with no plants) and check:machine-seam (the plane slows to 26 m/s at 200 up); not proven on master.
