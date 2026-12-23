# look

What a material looks like, painted from what it's made of (sprints 192 and 194). Nothing is drawn by hand: a
rock, an ore, a soil or a cover is a line of data in `assets/matter`, and its face follows.

## The door: `look.h`

- **`Material`**: a matrix of minerals by share, its grain size and fabric (how the grains lie: massive, banded,
  foliated, clastic, glassy, loose, fibrous, fired, metal, clear, vesicular), and its inclusions (an ore's grains,
  a gem's crystals, a vein).
- **`paint(material, style, seed, place)`**: one face, 16 pixels a side by default. `block()` lays SPAN × SPAN
  faces as one world-aligned texture (`align_style = world`, `scale = SPAN`), each face painted where it stands,
  so neighbours never repeat.
- **`Cover`** (sprint 194): what grows or settles on a material without being it: grass, dry grass, tundra, moss,
  lichen, snow, frost, the crusts, rust dust, desert varnish. Made of substances, painted by how it grows (blades,
  tufts, patches, powder, crystals) with alpha: a top wholly or in part, a side as a fringe from each block's
  top down as far as it reaches, never a bottom. `cover()` gives both faces, world-aligned like `block()`.
  Its colour is its substances', each weighed by how much it tints and how little light it lets through (the
  water in a leaf colours nothing); fine clear grains scatter, so snow and frost are white though ice is clear.
- **`pebbles(rock, share)`**: a rock's stones lying in loose ground, the rock where a pebble is, clear between.
- **`colour(material)`**: its colour from afar, for a palette.
- **`Catalogue`**: every blend (`blends.json`), material (`materials.json`) and cover (`covers.json`), their
  minerals' looks from `looks.json`, read once. Immutable once loaded; share it freely.
- **`bake(catalogue, dir)`**: what `terraverse --bake-materials` does at staging: every material, every
  substance alone (solid and powder) and every cover, as PNGs named by `texture()`, `substanceTexture()` and
  `coverTexture()`. The soils are baked beside them by the engine (`src/engine/build/define/materials/soils`),
  which knows terragen's points.

Pure: floats (it's only seen, it never decides the world), seeded by integer hashes, so a texture is the same on
every machine. No threads.

## Tools

- `look_sheet <out.png> [size] [seed]`: every material, a 3 × 3 wall of each.
- `look_covers <out.png> [material]`: every cover over a material, its top and a side four blocks tall.
- The materials lab (`bun dev:materials`) tunes the style and edits materials by eye.

## Owed

- Veins are painted per face: in a world-aligned texture they break every SPAN blocks. They belong in the
  generator and the block shader.
- The materials lab doesn't show covers yet.
- A cover is painted once for every material; under a palette-tinted soil its colour is its own (overlays are
  drawn white), but the far view averages the two together.
