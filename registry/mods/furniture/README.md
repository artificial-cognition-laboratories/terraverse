# @terraverse/furniture

What a home is furnished and built with (sprint 201). Each is a block drawn from a shape (`content.blocks.create`
with `shape`): solid within its metre (or its `size`), built at the world's sixteenths, its front turned to whoever
places it. Using is F; right-click places. Most come in four woods (oak, spruce, birch, dark), from `kit.ts`'s `each`:
a design written once against a wood, its recipe taking that wood's planks (`p`) and sticks (`s`).

| File | What | Used |
|---|---|---|
| `tables.ts` | tables, long, round, side, low and trestle tables, desk, counter | |
| `seating.ts` | chair, stool, bench, bar stool, rocking chair, armchair; stump seat, log bench | sat on (`seat`) |
| `seats.ts` | beds | lain in: where you wake, and the night skipped (`bed`) |
| `storage.ts` | chest, crate, barrel, cupboard, wardrobe, bookshelf, wall shelf, dresser; sack, basket, strongbox | opens its slots (`storage`) |
| `openings.ts` | trapdoor, slatted trapdoor, gate, shutters; iron trapdoor | opens (`swings`, `opens`) |
| `fences.ts` | fence, railing, picket fence; wattle; five stone walls; glass pane, iron bars, iron railing | joins its neighbours (`connects`) |
| `parts.ts` | ladder, post, window frame; rope ladder, three columns, scaffolding, two balustrades | ladders climbed (`climbable`) |
| `textiles.ts` | rugs and curtains in eight colours, bedroll, straw mattress | curtains open |
| `lighting.ts` | candles, lanterns, sconces, chandelier, brazier, oil lamp, campfire | they shine (`light`) |
| `kitchen.ts` | clay ware (shaped, then fired in a kiln), boards, pans, cauldron, keg, racks | |
| `outdoor.ts`, `decor.ts` | well, trough, hay, beehive, planters; banners, signs, racks, trophies, maps | |

Recipes are the inventory's 2 × 2 and the workbench's 3 × 3 (`content.recipes`); two in one pattern are refused when
the world starts. `tests/game/crafting.cpp` walks every one.
