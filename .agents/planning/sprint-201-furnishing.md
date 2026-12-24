# Sprint 201: Furnishing, a home worth building

**Why.** Sprint 200 gave blocks drawn from shapes, stations, and Minecraft's crafting grid: a workbench, planks,
a door. That's the frame. A home still has nothing in it: nowhere to put things, sleep, sit or climb, and nothing
you'd craft past a door. This sprint fills it: a few hundred early-game things a player makes and lives with, and
the handful of mechanisms they need to work, not just stand there.

**The test.** In survival, from a fresh spawn: chop logs, make planks and a workbench. Build a cottage with a
panelled door and shutters that open with F. A ladder up to a loft through a trapdoor. A fenced garden with a
gate. A table and chairs to sit at, a chest and a wardrobe holding the day's haul, a bed slept in that skips the
night and is where you wake after dying. Flax spun to thread and woven to cloth, for the bed and a rug. Clay dug
from a riverbank, shaped into pots and a jug, fired in a kiln, set on a counter. Lanterns on the walls. Every one
of those made at the workbench or a station, from the world, with no wiki.

## Decisions

- **Working, not decoration:** doors, trapdoors, gates and shutters open; storage stores; beds sleep; ladders
  climb; chairs and benches seat; the kiln and furnace fire. Workstations past those (loom, anvil, grindstone…)
  stand as furniture now and become stations when their processes come.
- **F uses, right-click places.** Using is F (doors, gates, stations, chests, chairs, beds), as AGENTS.md's
  workplaces say; right-click always builds against what's pointed at.
- **Four woods:** oak, spruce, birch (new pale planks) and dark. Every wooden design comes in each, from one
  declaration and the woods table: content is data.
- **Grid crafting, MC's.** Shapes in, output out (sprint 200). Firing is the one timed thing: a kiln or furnace
  takes fuel and works its input over seconds, as Minecraft's furnace does.
- **Where it lives:** `@terraverse/materials` gets building parts (fences, walls, panes, bars, ladders, trapdoors,
  gates, shutters, posts) and the intermediates (sticks, birch planks, fibre, thread, cloth, dyes, clay, ingots);
  `@terraverse/stations` the workplaces (kiln, furnace, and the standing ones); a new `@terraverse/furniture`
  everything you furnish with (tables, seats, storage, beds, textiles, lighting, kitchen, decor, signs). Each
  depends on what it names.
- **Shapes drawn from a kit.** A furniture kit in TypeScript (legs, a top of boards, panels, frames, turned
  spindles, iron straps) takes a wood and returns parts, so a design is written once and the woods multiply it.
- **What things weigh is derived.** A shape block's share is the metre it fills (its voxels), never authored.
- **AGENTS.md's Making and moving** is rewritten to match: recipes in the grid, firing at a station, the rest of
  the direction (form × material, distance is real, stations are places) kept.

## Phases, in the order they're built

### A. Using things (F)
- F on a usable block uses it (server: one path for doors, stations, storage, seats, beds); right-click no longer
  uses anything, so a block's always placed against a door or a chest. Held F doesn't repeat.
- **Trapdoors:** a slab hinged along one edge, flat, flipping up against it. Placed on the top or bottom half of
  the face aimed at (lies high or low). A mod's `swings: "flat"`.
- **Gates:** a fence's gate, opening outward from whoever opens it, its two leaves on posts. Joins fences (D).
- **Shutters:** a pair beside a window, as a door's twin.
- **Iron doors and trapdoors:** too heavy for a hand, opened only by what drives them later; for now they open with
  F as wood does (TEMP until redstone's kin exist), and say so.

### B. Storage
- A block's own slots: `storage: { slots: 27 }` (a chest 27, a crate 18, a barrel 27, a wardrobe 54…). The engine
  keeps them with the node (its inventory, saved in the map), and lets only whoever's near open it.
- F opens it: the inventory screen with its slots over the player's, as a bench's grid (sprint 200's station
  path, kind `storage`). Shift-click moves between them. Two players may have one open; both see moves.
- Broken, what's in it falls as items, never lost. A full chest weighs what's in it (matter).
- Storage made as other things too: a wardrobe two tall, a barrel on its side or standing, a clay storage jar.

### C. Bigger than a block, and placed on walls
- **Shapes that spill past their metre:** `size: [2, 1, 1]` (a bed, a long table), `[1, 2, 1]` (a wardrobe,
  a grandfather clock later). Each cell a hidden part node, as a door's upper half is: placed together if there's
  room, broken together, turned together. The door's two-tall becomes this.
- **Collision from the shape:** a few boxes (greedy over its voxels, capped) instead of one round it, so a
  table's legs and top are what you bump, and a chair's back stands above its seat.
- **Mounting:** `mount: "wall" | "ceiling" | "floor"` for a shape block: a shelf, a sconce, a sign on a wall;
  a chandelier under a ceiling; turned to what it's put against, and falling when that goes.

### D. Connecting
- A block that joins its neighbours: fences, railings, picket fences, stone walls, glass panes, iron bars. Its
  shape is a post and a side (each a `shape`), the side drawn toward each neighbour that joins (the same family,
  or any solid block). The engine draws a mesh block's pieces by what's beside it (content_mapblock), and its
  boxes the same way. Walls rise in the middle where they turn, as Minecraft's.
- Fence gates (A) join fences and walls.

### E. The body: climbing, sitting, lying down
- **Climbing:** `climbable: true` (ladders, a rope ladder, scaffolding). The body's climbing (it already climbs
  ledges) takes a ladder: up and down by looking and moving, held on it, off at the top. Ladders mount on walls.
- **Sitting:** `seat: [x, y, z]` on a shape block. F sits the body there facing the block's front, the view
  following; moving or F again stands up. One body a seat.
- **Beds:** `bed: true` on a two-long shape. F lies down in it (only at night, or it says why not), the view laid
  back. It's where you wake after dying (the player's respawn point, kept by the engine, cleared if the bed's
  broken). Everyone in a world in bed at night: `@terraverse/time` skips to dawn (a mod's rule, the engine's event).

### F. Making chains
- **Recipe tags:** blocks and items take `tags` (`planks`, `logs`, `wool`…); a recipe's key takes `{ tag }`. One
  workbench recipe for every plank.
- **Intermediates:** sticks (two planks → four), birch planks from birch logs.
- **Textiles:** flax and cotton harvested give fibre; three fibre → thread; four thread → cloth (linen); flowers
  → dyes (eight); cloth + dye → coloured cloth. A spinning wheel and loom stand now, take the steps later.
- **Clay:** `core:clay` dug gives clay lumps; lumps shaped in the grid make unfired ware (pot, jug, cup, bowl,
  plate, vase, jar, flower pot, lamp, bricks); fired, they're ware.
- **Firing:** a kiln and a furnace are stations with an input, fuel and an output (`station: "kiln"`,
  `"furnace"`): fuel burns for its seconds (logs, planks, sticks, coal), the input's worked for its seconds, and
  the output stacks. `content.recipes.fire({ from, makes, seconds, at: "kiln" | "furnace" })`. The kiln fires
  clay; the furnace smelts iron ore to ingots, for lanterns, chains, bars, straps and the iron door.
  TEMP: firing is a recipe's seconds, not the matter's heat (kaolinite → metakaolin is there for when it is).

### G. The catalogue (the bulk of the sprint)
Built in batches, each: designs from the kit, recipes, `terral check`, the art sheet read, then seen in game.
`W` is in each of the four woods.

| Batch | Things | Count |
|---|---|---|
| Openings | plank, panelled and glazed doors (W), trapdoor and slatted trapdoor (W), fence gate (W), shutters (W), iron door, iron trapdoor | 30 |
| Fences and walls | fence, railing, picket fence (W), wattle fence, cobble, mossy cobble, brick, stone brick and slate brick walls, iron bars, glass pane, iron railing | 21 |
| Building parts | ladder (W), rope ladder, post (W), stone brick, slate and sandstone columns, window frame (W), scaffolding, stone balustrade, slate balustrade | 19 |
| Tables | table, long table, round table, side table, desk, counter, low table, trestle table (W) | 32 |
| Seating | chair, stool, bench, bar stool, rocking chair, armchair (W), stump seat, log bench | 26 |
| Storage | chest, crate, barrel, cupboard, wardrobe, bookshelf, wall shelf, dresser (W), sack, wicker basket, iron-bound strongbox | 35 |
| Beds and textiles | bed (W), bedroll, straw mattress, rugs (8 colours), curtains (8 colours) | 22 |
| Lighting | lantern, hanging lantern, candle, candlestick, candelabra, wall sconce, chandelier, brazier, clay oil lamp, campfire | 10 |
| Kitchen and clay | pot, jug, cup, bowl, plate, vase, storage jar, flower pot, amphora (each unfired and fired); cutting board, bread board, hanging pans, cauldron, keg, wine rack, grain sack, hanging herbs | 26 |
| Workplaces | kiln, furnace (working); loom, spinning wheel, anvil, chopping block, sawhorse, grindstone, potter's wheel, tanning rack, cooking hearth | 11 |
| Outdoor and farm | well, trough, hay bale, scarecrow, planter box (W), beehive, woodpile, hitching post, signpost, wheelbarrow, cart wheel, birdhouse | 15 |
| Decor | banners (8 colours), antler trophy, weapon rack, armour stand, coat rack, book stack, wall map | 14 |
| Signs | wall sign, standing sign (W), their words later | 8 |
| Intermediates | sticks, birch planks, fibre, thread, linen, dyes (8), clay lump, iron ingot, iron nugget | 17 |
| | | **~286** |

Candles want wax and tallow, which have no source yet: made from what there is (thread and resin from spruce)
until bees and creatures give them.

### H. The catalogue as players see it
- A **Furniture** tab beside Building blocks (and Openings? kept to one tab unless it's crowded), ordered by kind
  then wood, so a wood's set reads together.
- `terral art render` draws a shape block in 3D (iso, large), not only its icon, and shows its connected and
  multi-cell forms, so a batch can be judged on the sheet before the game.
- Descriptions that read: "Spruce wardrobe", "Fired clay jug", "Linen (red)".

## How it's checked
- Each mechanism has a game test (TestGame on the official mods, or a TestWorld): using opens and closes; storage
  keeps and drops; a two-cell shape places and breaks whole; fences join; a ladder's climbable; a bed sets the
  respawn; firing makes its output over its seconds; every recipe makes what it says (one table-driven case that
  walks every declared recipe).
- terra's tests for each new API (`tags`, `storage`, `size`, `mount`, `connects`, `seat`, `bed`, `climbable`,
  `recipes.fire`), `terral check` and the art sheet for each mod, the UI typecheck, a headless boot.
- Cody checks each batch in game: the sheet first, then placed, used and crafted in survival.

## Not this sprint
Words on signs, paintings, redstone's kin (what drives an iron door), the matter's heat doing the firing, wax and
tallow from bees and creatures, sheep and wool, furniture you can pick up whole with its contents, tool × material
breaking.

## Built (24 Dec)
All of A–G; H's Furniture tab (anything drawn from a shape, `creative_furniture`), descriptions per wood. 244
furniture items, 12 stations, 35 materials blocks; 294 grid recipes, each walked by `tests/game/crafting.cpp`, and
two recipes in one pattern refused at start (`server/runtime/mods/recipes.cpp`; it found bench × low table and
trough × gate). The site's docs (`api/content.md`) carry every new field; AGENTS.md's Making and moving rewritten.

Owed:
- The art sheet draws a shape block large in 3D (its icon), but not its connected or multi-block forms.
- The tab lists alphabetically, so by wood; not by kind.
- A bed is lain in sitting (TEMP); the dig path doesn't catch an oven up before emptying it.
- Not seen in game yet.
