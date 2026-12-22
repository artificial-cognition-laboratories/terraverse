# Sprint 193: herbs, the small plants painted from genes

**Why.** The 3D small plants (ferns, flowers, little bushes as voxels) looked poor at voxel scale and cost too much
to draw. 2D sprites on the quarter grid read clearly, draw cheaply by the thousand, and already carry stages and
harvest (sprint 171). So everything small becomes a sprite: grasses, cereals, vegetables, flowers, herbs, ferns,
undergrowth, vines, berry bushes, mushrooms, mosses, lichens, water plants, seedlings, cacti. A forest is 3D trees
over a floor of these.

**How.** A pure library, herbgen (`library/universe/worlds/gen/flora/herbgen`), paints each stage's sprite from a
herb's genes, at one grain (16 pixels a quarter). Its stages come from what it has: a crop sprouts, leafs, buds,
flowers, fruits and ripens. The game's set is data, `assets/world/herbs.json`, baked into crops.json and the textures
by `bun bake:herbs` or the lab's Save. The herbgen lab (`bun dev:herbgen`) shows a herb's stages as painted and the
engine drawing it as the game does: one plant, a field, or a row of each stage.

## Built

- herbgen: genes, stages, a painter per habit, icons, the gene table, herbs.json read and written, the bake; tests.
- The base set: 149 herbs. The first twenty are the old crop table's plants in their places, now painted; the rest are
  new: grasses and reeds, cereals, roots and bulbs, leaves, fruiting vegetables, herbs, wild flowers, ferns and jungle
  floor, berry bushes, mushrooms, mosses and lichens, water plants, tree seedlings, desert plants. Every new one has
  a seed, so any can be sown in creative; crops have their produce, with a picture.
- The herbgen lab.

## Next

1. Tune by eye in the lab: the set's weakest are the compound-leaved crops (tomato reads a little like a conifer) and
   the densest ferns.
2. Wild placement by biome and climate: forest floor (ferns, mushrooms, mosses, seedlings), jungle undergrowth (the
   1 m sprites), meadows (grasses and flowers), wetlands (reeds, sedges), deserts (cacti, agave), tundra (cottongrass,
   lichens). A generation change: batched into the next TF bump.
3. Crops by climate: growth paced by temperature and rain where they're planted.
4. Water plants on water, and flat sprites (lily pads, duckweed, moss mats).
5. Produce as items of form × material (a carrot is a root of carrot), when items get forms.
