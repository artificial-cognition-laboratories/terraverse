# Sprint 192: materials, drawn from their matter

Every solid block should be what it's made of, and look it. Today the matter is real (substances with
thermo, rocks as mineral mixtures, soils as compositions) but the blocks aren't: 90 hand-written entries,
each a fixed Good Vibes PNG, granite's `_matter` empty, dirt, grass and sand all "silica", copper ore a
picture of copper ore. This sprint joins them: a block's face is painted from its composition, so a new
rock or ore is a line of data and never a texture.

## Decided (22 Dec)

- **Textures come from the matter.** One pure function: a material and a seed in, a tile out. No PNG is
  drawn for a rock, ore or soil again.
- **A material is a rock with inclusions.** `rocks.json` is the table of materials: its matrix (minerals by
  mass), grain and fabric, and optional inclusions (a mineral, its share, size, habit, clustering). An ore is
  a rock with inclusions; its grade is a number, and readable by eye.
- **How a substance looks is data** (`assets/matter/looks.json`): lustre, translucency, how much its colour
  varies, the habit it grows in. Its colour is already the substance's.
- **Baked catalogue first.** Each material is a registered node with a generated tile. A material id per
  block (param2 or a side table, an atlas in the mesher) is the later step, and the description is shaped
  so it's a change of storage, not a redesign.
- **The TF bump is fine.** Swapping the generator's blocks for materials moves the goldens; it's batched.

## Parts

1. **Data.** `looks.json` for every mineral. Rocks gain `fabric` (massive, banded, foliated, clastic,
   glassy) and `inclusions`. Ores become rocks with inclusions (copper: chalcopyrite in quartz veins;
   diamond: crystals in kimberlite). The missing minerals and gems as substances (diamond, corundum,
   beryl, garnet, fluorite, gypsum, dolomite, sphalerite, cinnabar, silver), each with its thermo.
2. **`library/universe/matter/look`**: the painter. Pure, floats (it's visual, never decides the world),
   seeded by integer hashes so a tile is the same on every machine. Tiles wrap. Grain in mm is drawn at a
   tuned scale (real grains are sub-pixel at 16 px a metre), its knobs in `tuning.json`.
   A tool renders a sheet of every material to a PNG.
3. **The materials lab** (`bun dev:materials`): pick minerals, shares, grain, fabric and inclusions; see
   the tile, a wall of it and a lit cube; ★ keeps it in `look/lab/candidates.json`, and a kept material can
   be written into `rocks.json`.
4. **Blocks from the catalogue.** `engine/build/define/registry` registers a node per material, its tile
   painted at start-up (or baked by staging). terragen's rock choice names a material; the static rock,
   ore and soil PNGs retire. TF bump.
5. **Every material placeable**: a creative tab from the catalogue.

Later: made materials as mixtures (glass variants, brick, terracotta, concrete, mortar), organics beyond
"wood" (cellulose, lignin, humus), strata that carry across blocks (world-space texturing), per-block
materials, breaking by tool × material on these properties.

## Built (22 Dec)

- Parts 1–3. Eleven new substances (diamond, ruby, sapphire, emerald, garnet, fluorite, gypsum, dolomite,
  sphalerite, cinnabar, silver; their formation heats in build.py's LITERATURE and thermo.json by hand, since
  Cantera isn't installed here). Rocks gain `fabric`, plus kimberlite, marble, quartzite, dolostone and rock salt.
  Obsidian gets 3% magnetite, which is what makes it black. Pyroxene, olivine and ilmenite get a `tint`.
  `looks.json` and `materials.json` hold 21 ores and gems.
- `library/universe/matter/look`: the painter and the catalogue, tests, and `look_sheet <out.png> [size] [seed]`.
  A fine-grained rock takes its colour from its blend, weighted by tint; glass by tint³ (it's seen through).
- The materials lab: `bun dev:materials`.

Next: part 4 (blocks registered from the catalogue, terragen naming materials; the TF bump).

### Built: step 4, the generator (22 Dec)

- **Every material is a block.** `src/engine/build/define/materials` registers `core:<id>` for each blend and ore that
  the world's own blocks don't already name: the kind decides what digs it and whether it's loose, clear glass is
  glasslike with alpha, and an ore's matter is its rock's minerals plus its inclusions. They're in the catalogue's
  new Materials tab.
- **Textures painted from matter at staging.** `terraverse --bake-materials` (`look::bake`) writes
  `tf_material_<id>.png` into the game's textures: 4×4 blocks of faces, each painted where it stands, drawn
  world-aligned (`align_style = "world"`, scale 4), so neighbours never repeat. Each block's grains are now
  seeded by its place. The existing rocks, gravel and regoliths draw these, and their palettes still tint them.
- **TF29.** 14 more rocks in terragen, each named as its blend:
  - The beds grade: conglomerate under sand, siltstone, then mudstone in the mud, chalk where the sea was humid
    and deep, dolostone where it was arid.
  - In a range the beds are baked (quartzite, marble), and the mud by depth (slate, phyllite, schist).
  - Ophiolites: serpentinite over peridotite.
  - Arcs: rhyolite, and diorite plutons. Gabbro under the sea floor and the rifts.
  - Soil parents for each, generated from blends.json (held by test_terragen_matter).
  - Ores: the `mapgen_ore_*` aliases now point at the painted ores in their rock.
- Protocol 129 (the horizon's rock table), FAR_FORMAT 12, palette re-baked, terragen golden 298772861.

Owed: veins in terragen and the shader (veins.cpp is still TEMP: in a world-aligned tile it seams every 4
blocks); an ore drawn in whatever rock the generator puts it in (each ore has one host for now); soils, peat
and clays placed from the blends; kimberlite pipes for diamonds; a default fabric for each kind.
