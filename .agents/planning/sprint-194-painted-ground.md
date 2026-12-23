# Sprint 194: the painted ground, every block drawn from what it is

**Why.** Sprint 192 made materials from matter and painted the rocks and ores, but most of what a player stands on
is still a Good Vibes texture (121 of them in `registry/textures/base/pack`), often over the wrong matter: `core:dirt`
and `core:grass` are silica, `core:stone` is granite under a generic face, deserts and beaches are one `core:sand`.
Terragen already knows each column's soil (sprint 111: sand, silt, clay, organic, stones, parent rock, by weathering,
slope, rivers, ice and climate), but the world shows four tinted soils and biome-picked tops. This sprint makes the
ground what terragen says it is, and every ground block painted from its matter, so what you see is what's there.

**The test.** Walk from a granite upland to a basalt coast: the soil reddens and darkens, the beach is black sand, a
chalk down is pale and thin-soiled, a bog is peat, a floodplain is silty, a riverbed is gravel. Dig any of it and the
block in your hand is that mixture, named, with its real matter. No block in the ground uses a hand-drawn texture.

## Shape

**Covers: a layer over a face (new, in `look`).** What grows or settles on the ground isn't the ground: grass, dry
grass, moss, lichen, snow, frost, a salt or sulfur crust, rust dust, desert varnish. A cover is data
(`assets/matter/covers.json`): what it's made of (substances, so it has matter), its habit (blades, tufts, crust
patches, rosettes, powder, crystals) and how far it reaches down a side (grass fringes, snow caps, lichen is patchy
all over). `look::cover()` paints it with alpha, world-aligned like the material under it: the top whole, the sides
a fringe, never the bottom. A covered block is the material's block with the cover as its overlay tile, so the
ground under the grass still shows its own colour at the fringe and in the gaps. Digging it gives the ground; the
cover is lost (TEMP until breaking is tool × material: turf cut by a spade).

**Soils from their rock.** Terragen's PARENTS table already weathers each of the 27 rocks into minerals by grain
band. A soil block is a rock × stoniness (about 100, was 16), its 198 points (sand, silt, clay, organic) each a
mixture of that rock's own weathered minerals plus humus, not `soils.json`'s four classes.

**Ground as terragen says.** Beaches, dunes, deserts and riverbeds are soil points that are all sand or all stones,
from whatever rock fed them (quartz sand off granite, black off basalt). A grass top is a cover on the column's soil;
peat is the organic point, placed as the `peat` blend. Biomes keep deciding plants, covers and snow; terragen decides
the ground. `core:sand`, `core:dirt`, `core:grass`, `core:dry_grass`, `core:tundra`, `core:mud` and the crusts
stay registered for saved worlds (aliased where a material is the same thing).

**Paint everything in the ground.**
- Soils: one loose-fabric texture per rock, painted from its weathered minerals, and a palette per block: a colour
  per point from its mixture (clay reddens and darkens, humus browns, sand lightens), so 20k mixtures cost 100 textures.
- Sand, gravel, clay, mud (a soil wet through), snow (loose ice), ice and lake ice (clear), bricks (fired): materials.
- The matter's own blocks (every substance's solid and powder, today `matter_substance.png` tinted): painted as a
  one-mineral material, so pure sulfur, salt and quartz look like themselves.
- Water and lava stay the shader's. Trees, leaves and herbs are floragen's and herbgen's (below).

## Steps

1. **Before building on it.** `land/under/soil.cpp` is 480 lines: split out the parent table and weathering
   (`soil/parents.cpp`) before it grows. Fix herbgen's bake skipping the pictures of items already in crops.json.
2. **Covers in `look`.** `Cover`, `covers.json`, `look::cover()`, habits for blades, tufts, patches, powder and
   crystals; the materials lab shows a material under each cover. Tests: a cover's alpha is none on the bottom, its
   fringe stops at its reach.
3. **Soil blocks from their rock.** Registry builds a soil per rock × stoniness from the PARENTS weathering; each
   point's matter is that rock's minerals. Its texture and palette are baked at staging (`--bake-materials`).
4. **Terragen places it** (TF30, one bump for all of this). Sand, gravel and beds become soil points; the biome's
   top becomes a cover over the soil; peat where the organic level is; the carbonate source for shell sand on warm
   coasts. `biomes.json` names covers, not ground blocks. Golden, `check:terragen`, `check:land`.
5. **Every ground block painted.** Sand, gravel, clay, mud, snow, ice, bricks, the matter's solids and powders; the
   legacy blocks' `_matter` corrected (dirt is a soil, not silica). Palette re-baked; `check:far`, `check:palette`.
6. **Drop the textures.** Remove each Good Vibes texture nothing names any more, its line in `goodvibes.py` and its
   note in CREDITS. What's left (trees, leaves, water, lava, machine parts) is listed in the Built entry with who
   paints it next.

## Decisions owed

- **Trees and leaves.** Logs, leaves and cactus are still Good Vibes. Floragen paints `plant_*` already; making it
  paint each species' bark and leaf from its genes is a sprint of its own. Recommend: next sprint, not this one.
- **Covered blocks' count.** A block per soil × cover would be ~100 × 8. Recommend covers only on the soils a biome
  can put them on (grass on any, salt crust on arid, lichen on rock), registered from what terragen can place.
- **Loose ground.** A soil is loose like sand (it piles); does a grassed one hold its slope? Recommend yes: roots
  bind it, so a cover can carry a `binds` flag, and grass on a cliff edge stays until it's cut.

## Not doing

Soil that changes in play (tilling, compost, weathering, drying out): the mechanism is a block moving between its
points, the rule a mod's; a sprint of its own once this is in. Trees' and herbs' art. Liquids' looks.

## Built (23 Dec)

- **Prep.** terragen's `soil.cpp` split: what a soil is made from and named by (`land/under/kinds.cpp`: the parent
  table, soil points, stoniness) apart from how it forms; grain bands in `bands.h`. herbgen's bake now writes the
  seed and produce pictures of items already in crops.json and drops the items of herbs that are gone (26 stale).
- **Covers** in `look`: `Cover`, `covers.json` (grass, dry grass, tundra, moss, lichen, snow, frost, salt and sulfur
  crusts, rust dust, desert varnish), `cover()` painting a world-aligned top and side fringe with alpha. Colour from
  matter: clear parts colour nothing, fine clear grains scatter white. New substance `chlorophyll`; cellulose is
  off-white now (wood's brown is its lignin); manganese oxide black. `look_covers` sheet tool, tests.
- **Soils by their rock** (`src/engine/build/define/materials/soils`, out of registry.cpp): a block for each of 26
  rocks × 4 stoniness, each point's matter that rock's weathered minerals (terragen's new `soilMinerals`), humus and
  its stones. Painted at staging: fine earth per rock, a palette per point from its matter, pebbles of the rock.
  `SoilParent` is gone; `soilRock()` names a soil. Old `soil_granitic` and kin alias to their rock's.
- **Ground as terragen says.** Biomes name `core:soil` with a `cover` and how it's `laid` (sand, gravel): beaches,
  dunes, deserts, the sea floor, salt flats and marshes are the column's soil; grass, dry grass, tundra and salt crust
  are covers on it (only on the dry open top). Covered soils dig to their soil and keep its mixture
  (`interact::drops` carries the palette index); grass binds (not loose).
- **Painted ground.** Stone, dirt, grass, dry grass, tundra, sand, clay, mud, bedrock, placer gravel, crusts, snow,
  ice and the old ores take painted textures and real materials (dirt is topsoil, sand quartz sand). Every substance
  with a look has its own painted solid and powder.
- **Dropped** 68 Good Vibes textures nothing names (`goodvibes.py` DROPPED, CREDITS noted).
- Protocol 131, far palette version 5, FAR_FORMAT 13 re-pinned, palette re-baked.
- Checked: build, test:hot (46/46), engine units (107/107), check:terragen, check:far, check:palette, boundaries,
  headless boot.

**Owed.**
- **TF31.** The blocks a code makes changed (soils, covers, laid ground); terragen's own output didn't, so no golden
  moved. The version bump waits for the parallel herbs/tilling work so both ride one bump.
- Soils read grey-brown: real soils are browned by iron oxides weathered out of their minerals; `weathers.into` only
  makes kaolinite so far.
- The materials lab doesn't show covers; the far view averages a cover with the soil's palette tint.
- Stone bricks, trees, leaves and cactus still Good Vibes (next: floragen paints bark and leaves).
