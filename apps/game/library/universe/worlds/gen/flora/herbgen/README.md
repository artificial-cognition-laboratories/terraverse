# herbgen

The small plants of the quarter grid, painted from their genes (sprint 193, `.agents/planning/sprint-193-herbs.md`).
Grasses, cereals, vegetables, flowers, herbs, ferns, undergrowth, vines, berry bushes, mushrooms, mosses, lichens,
water plants, seedlings and cacti are all **herbs**: plain data in `assets/world/herbs.json`, each drawn as a pixel
sprite per stage of its life and stood in its cell of a ground node's sixteen spots
(`library/universe/worlds/sim/flora/plot`). Trees stay floragen's, in 3D; everything small is a herb, because a
sprite is cheap to draw by the thousand and reads at voxel scale.

## The door: `herbgen.h`

| What | Is |
|---|---|
| `Herb` | Its genes: `habit` (grass, reed, cereal, rosette, upright, bush, fern, vine, trailer, mushroom, moss, lichen, pad, sapling, cactus), `width` (1, 2 or 4 spots) and `height` (quarters), its leaves, flowers, ears, fruit, root or cap and their colours; `game`, the crop table's own fields, kept as written |
| `stages(h)` | Its life from what it has: a crop sprouts, leafs, buds and flowers if it blooms, fruits and ripens if it bears; a wild plant sprouts, grows and flowers; a fungus buttons and grows |
| `standOf(h)` | How it stands, by its habit: how many quarters its sprite's drawn across (a grass's, fern's or rosette's goes past its cell, over its neighbours) and how far its sprites lean out of its foot (`splay`, a node group the game reads: three leaning quads, not two crossed) |
| `paint(h, stage)` | That stage's sprite: `standOf(h).across × PIXELS` wide, `height × PIXELS` tall (16 pixels a quarter, every sprite at one grain) |
| `icon(h, Produce/Seed)` | Its yield and its seed as 16 × 16 inventory pictures |
| `genes()` | The genes as one table (id, kind, range or choices): the lab's panel, herbs.json's keys |
| `read`, `readHerb`, `write`, `writeAll` | herbs.json: only what differs from a herb's defaults is written; an unknown gene or a value out of range is refused (`errors.json`) |
| `bake(herbs, crops)` | crops.json's `plants`, `nodes` and new `items` made from the herbs, and every picture to write |
| `png(image)` | A PNG's bytes |

Pure and deterministic: the same herb paints the same pixels on any machine (its own splitmix64, seeded by its id and
`variant`). Floats are fine here: sprites are visuals, baked and kept, and never decide the world.

## Inside `src/`

```
canvas.*     a sprite being drawn: whole pixels, each a part, a colour and the shape that drew it; finish() shades it
             as pixel art is (lit from above, darker where it meets air, another part or another shape, a speck of grain)
parts.*      what every habit puts on its stems: flowers, ears, fruit, roots, mushrooms, fronds and compound leaves
sward.cpp    grasses, as tufts: a few thin curved blades from a narrow foot, air between them (held by a test: a sward's
             foot is under 45% filled, its tips under 20%), dark at the root, light at the tip, one now and then dead
habits.*     the soft-stemmed habits' painters (reed, cereal, rosette, upright, bush, fern), and the table of painters by habit
odd.cpp      the rest: seedling, vine (on its stake), trailer, mushroom, moss, lichen, pad, sapling, cactus
life.cpp     stages by how a habit lives (a table), paint, icons
table.cpp    the genes' table, read and write
bake.cpp     herbs into the crop table
png.cpp      TEMP(2026-12-22): look's PNG writer twice, till a PNG writer has a library of its own in platform/
```

A field's look is mostly not in the sprite: the game turns, nudges and leans each plant by where it is (`spots::of`),
and tints it by its field, its clump and itself (`registry/shaders/include/variation.glsl`), the turf under it by the
same field. So a sward is painted open and plain, in six variants, and never tinted here.

No threads; nothing kept between calls.

## Using it

- `bun dev:herbgen`: the lab (`src/client/app/shell/lab/herbgen`). A herb's stages as painted, its genes, and the
  engine drawing it as the game does: one plant, a field, or a row of each stage. Save writes herbs.json and bakes.
- `bun bake:herbs`: the same bake by hand (`tools/bake.cpp`), into crops.json and `registry/textures/base/pack`.
- `herbgen_sheet <herbs.json> <out.png> [scale] [id…]` (`.output/build/src/herbgen/`): every stage of every herb on
  one sheet, to judge the painter by eye.

The first twenty herbs keep their places in the table: a saved spot names its plant by its index. New herbs go after
the rest, and none is ever taken out of the middle.

## Owed

- Where herbs grow wild: only the first twenty are laid by the generator (`wild`), by weight where grass grows. Biome,
  climate, shade under trees, forest floor, jungle undergrowth and water belong to the generator's placement, and
  change the land, so they ride the next TF bump.
- Water plants are sown on ground for now; sitting on water (and drawn flat, as lily pads should be) is owed.
- Crops grow whatever the climate; growth by temperature and rain where they're planted is owed.
- Mosses and lichens on rock and bark, and flat sprites (a mat on the ground, as tilled soil is drawn) are owed.
