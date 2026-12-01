# Sprint 140: plants, cheap trees then a living ecosystem

The goal is a rich, varied ecosystem where trees don't cost the PC more than they're worth.

## Phase 1: cheap trees (done, to be checked in game)

Measured each preset's crown by part (BenchFloraMesh benchParts). Leaves dominate, not twigs.
Twigs are only the larger share for conifers. The mesher already draws only a crown's outside,
so twigs buried in leaves cost nothing.

| Crown | /16 | /8 | /4 |
|---|---|---|---|
| giant | 2.39M | 721k | 138k |
| flattop | 1.22M | 133k | |
| weeping | 613k | 170k | 32k |
| conifer | 443k | 173k | 40k |
| broadleaf | 158k | 42k | |

- Crowns are made at 8 voxels a node at most. Small plants keep 16. (`plants::Catalogue`, CROWN_FINEST)
- A crown past 250k vertices is made a grain coarser. Only the rainforest giant is, at /4. (CROWN_MOST)
- Dropped from the plan: twigs as segments and culling buried twigs. The shell already merges
  and hides them.

## Phase 1b: the crowns' budget (done)

- Crowns over 100k vertices are made a grain coarser.
- The GPU chooser tallies the crowns in view and draws them all a grain coarser past 8M vertices,
  stepping back below 80% of it (plants_cull, Load).

## Phase 2: variety (done, to be checked in game)

- 320 lineages a world, not ~46. Small plants are weighted most. Past the first of each preset,
  every gene's range is widened 30%, and 60% of lineages are blended up to 55% toward another
  preset of their group. Leaves are tinted toward one of six hues.
- Two individuals a lineage, not six. The id is 10 bits of lineage (1 024 most), a 20-bit site
  (wind in two steps) and one bit of individual.
- Choosing draws by weight: fit against the best (to the 8th), the region's community (1 km for
  trees, 512 for ground, to the 20th) and clumps. Per 50-block window: jungle ~16 tree species
  (commonest 34%), temperate ~12, taiga ~6, desert ~4 (72%). Fits are cached per rounded site.
- Fruit genes (Fruit, Berry, Hang) and a Fruit part. Shrubs, trees, palms, grasses, reeds,
  herbs and cacti bear in 40% of their lineages: berries, tree fruit, grain heads.
- World code TF26.

## Phase 3: layers, homes and descent (done, to be checked in game)

- Four layers by height where a lineage does best: canopy (10+), understory (3–10) at tree
  spots (2 in 5 understory); shrubs (0.5–3) and herbs below between them (7 in 20 shrubs), 60%
  of the cover's density planted. Each layer's light: canopy full, understory 50% of the shade,
  shrubs 85%, herbs 95%. Where a layer has nothing living, the one beside it is tried.
- 4 096 lineages: 8 founders per preset (the first of each as it is), the rest descended from an
  earlier one: 2–4 genes stepped ±12% (1 in 8 leaps, but not size or stuff), tolerances nudged,
  colours drifted, fruit started or stopped 1 in 8. Leaf length now up to 6 m.
- Homes: each lineage a point on the planet and a range (chord 0.5–0.9); a descendant's home
  within ±0.35 of its parent's. Choosing weighs (1 − d²/r²)². Fits cached per rounded site and
  planet patch (1/32), the spot's place rounded to 1/256 so every reader agrees.
- The draw is a race (−log₂ u over the weight, the soonest wins), steady where weights move a hair.
- Plant id: 12 bits lineage, 18 site (wind dropped, fertility in two), 1 individual.
- Per 50-block window: jungle canopy 14–20 species, taiga 7–9, desert near one. Two places a
  world apart share none.
- Riverbanks: wetness raised by 35% of what's lacking, not to 0.75 outright.
- The grower stops an axis at the generator's reach less a leaf: descended lines can't be cut at
  a chunk's seam.
- Far view: a trunk's foot over a shallow counts; averaged crowns a quarter the lattice's cover.

## Later phases

1. A map tool: a top-down render of which lineage stands where, and tree density, over 2–4 km.
2. Communities: 3–8 lineages per site, drifting over 1–3 km. Monoculture only where it's harsh.
   Region size follows how fast the land changes. Density follows the large-scale climate, so the
   jungle-to-sparse jump over 200 m fades.
3. Layers: canopy, understory, shrubs and herbs, with density set by the light under the canopy.
4. Variety: more lineages per group (shrubs and herbs most), lineages blended between presets,
   and berry bush, fruit tree and cereal presets, with fruit as data on the lineage.
5. Later: soil retention and runoff in terragen, grass blades on the GPU.
