# Sprint 197: level design as good as Blender's

**Why.** A scene is only as good as its API is easy to use. Holdout's town (sprint 190) has every building, storey,
door and window, and the check walks it, but it looks like a sketch: flat walls of one block, windows that are holes,
roofs that are stacked rectangles, the same building turned the same way everywhere, lamp posts placed by loops of
coordinates. Agents do good level design in Blender because its language is strong (primitives, modifiers,
transforms, instancing, materials, selection, procedural scatter) and because they render and look. We keep what
Blender lacks (meaning: buildings, rooms and openings by name; the check that a map plays; the world's own blocks and
matter) and take the rest.

**Not Blender itself.** Its meshes know nothing of our blocks, sixteenths or matter. An importer (glTF or MagicaVoxel
→ a part) can come later, as a door in, never as the way levels are made.

**The test.** An agent rebuilds Holdout's town in less code than today, renders it from the street at night, and it
reads as a place: brick buildings on a stone base course, corner stones, framed glass windows with sills, boarded
windows on the horde's side, gable roofs of stairs and slabs with an eave, a porch on the inn, rubble and moss where
the town's gone to ruin. Every building faces its street. The check still passes.

## Blender against us

| Blender | Ours today | This sprint |
|---|---|---|
| Geometry finer than a block (bevels, trims) | Whole blocks | Shapes at sixteenths (the engine has them, sprint 192): stairs, slabs, panes, trims |
| Modifiers (array, mirror, boolean, bevel), a stack kept live | A verb writes blocks once; loops by hand | `array`, `mirror`, `scatter`, booleans on shapes; parts re-laid from their description |
| Transforms, instancing | `at`, `beside`; no turning | Parts in their own frame, placed with `facing` and `mirror`; every builder turns |
| Materials: node graphs, noise, wear | One block a wall | Styles (tables): mixes by weight and seeded noise, trims, roofs; wear by passes |
| Geometry nodes: scatter, noise | None | `scatter`, `path`, seeded noise, every random from the scene's seed |
| Selection: faces by normal, edges | Names for single things | `select`: walls (outside, inside), openings by kind, rooms, roofs' eaves, corners |
| Render, look, fix | `terra view`: flat plans and isometrics | `terra view --render`: the engine draws named viewpoints, textured and lit, day and night |

## Phases, in the order they're built

### A. Shapes a mod and a scene can write (engine)
- **A shape language** (TypeScript, pure, `@terraverse/types`): a shape is a 16³ mask, made from boxes in sixteenths,
  unions, differences, turns (four ways about y, upside down) and mirrors. The stock ones as data
  (`apps/game/assets/world/shapes.json`): slab (bottom, top), stairs (straight, inner corner, outer corner), pane
  (post, through, corner, tee, cross), post, beam, sill, cornice, lintel, quarter and half blocks.
- **The wire:** `world.set`/`world.fill` take a shape (a mask, sent once and named by its hash in a batch), kept by
  `Map::setShape`, so it's stored, meshed, collided and sent as any cut node is.
- **Joins:** a pane, a fence or a stair picks its form from its neighbours when it's written (a stair against another
  turned a quarter becomes a corner; a pane meets panes and walls). Native, a pure rule beside cut/blocks.h, used by
  scenes and, when players place them, by interact.
- **Glass takes a shape:** a transparent block shaped is drawn as glass in its shape (a pane is glass two sixteenths
  thick), meshed with the cut nodes, its faces between glass culled.
- **Players:** the creative menu's shapes (stairs, slab, pane) for every placeable block, as forms of it, not new
  blocks; placing turns them by where you look, upside down against a ceiling.
- Limit, stated: a node is one block, so materials change at whole blocks; detail finer than that is geometry.

### B. Scenes write state (TypeScript)
- `Writes.set(at, block, { shape, facing })`, and the Grid keeps shapes, so the check walks on stairs and slabs
  (a step is a half block, a stair climbs) and `terra view` draws them.
- Every builder takes `facing` (and `mirror`): a building's front is its `facing`, its sides named from it
  (front, back, left, right), so the same house fronts any street.

### C. The render loop (engine + terra)
- `scene.view(name, { from, toward, time })`: named viewpoints, eye height by default.
- `terra view --render`: the engine with no window (`--shoot`), the scene laid in a scratch world, each view drawn by
  the real renderer (textures, the far view, the sky at the view's hour, lamps at night) to PNG beside the plans.
- The agent's loop: write, `terra view --render`, look, fix. The check still runs first.

### D. Styles (data)
- `content.styles.create("horde:frontier_brick", { wall: mix, base: { block, height }, corners, frame, sill,
  lintel, cornice, roof: { block, edge: "stairs", ridge: "slab", eave }, floor, trim })`.
- A **mix**: `{ of: [[block, weight], …], by: "noise" | "random", scale }`, seeded by the scene and the place, so
  it's the same every time it's laid. Anywhere a block is taken, a mix may be.
- Buildings take `style`; anything a style says can be overridden where it's used.
- Roofs from shapes: gable and hip of stairs on the slope, slabs at the ridge, an eave of the style's trim.

### E. Openings dressed
- Window kinds: `glass` (panes in a frame, a sill, a lintel), `shutters`, `boarded` (the horde's), `bars`, `empty`.
- Door kinds: `door` (a real door: a block that opens, native, its state the check reads), `arch`, `gap`.
- Each kind is a table row: what it lays round the hole, from the style.

### F. Parts, transforms, repetition
- `content.parts.create(name, (part, params) => …)`: a piece in its own frame (porch, chimney, stall, lamp row),
  placed by `scene.part(name, { at, facing, mirror, params })`, any number of times.
- `array({ along, count, every })`, `mirror({ axis })`, `path({ through: [...], every })`, `scatter({ in: region,
  density, seed, keepOff })`.
- Booleans on a scene's own shapes: `carve` (a hole through what's laid), `union` by laying.

### G. Selection and passes
- `scene.select({ walls: "outside" | "inside", openings: kind, rooms, roofs, corners, edges })`: what a pass works on.
- Passes over what's laid: `decay({ amount, seed })` (blocks gone, rubble below, cracks by mix), `overgrow` (moss and
  grass onto stone near the ground), `dress` (lamps in rooms, clutter along walls), each a function of the selection.

### H. Holdout's town, again
- Rebuilt with all of it, rendered, reviewed street by street. Less code than today's.

## Order and checking
A and B first (the shapes and their writing), then C (the loop: everything after is judged by eye), then D–G, then H.
Each phase: `bun check:mods`, `terra view` on Holdout, the engine built, a headless boot; A also `bun check` (the
engine's unit tests) and a game test placing and meshing a shaped glass pane and a stair.

## Owed, not this sprint
- Import (glTF, .vox) as a part.
- Materials finer than a block (a frame of timber holding glass in one node).

## Decided on the way (2026-12-23)

- **Quarters, not sixteenths.** The finest grain for structures and terrain is 0.25 m. The scene API works in
  quarters (`shape/quarters.ts`: 4×4×4, bit x + 4z + 16y), widened to the engine's sixteenths on the wire. Forms
  (`shape/forms.ts`) are a table made facing north, turned, flipped and mirrored.
- **Furniture and doors are assets, not engine blocks.** Tables, chairs and doors are things made on their own,
  with their own code and behaviour, shipped first in the base materials and blocks mods. A scene builds from
  blocks as a player would, and stands those assets in it: a style's `door.thing`, `storey.dress`. Phase E's native
  door is dropped.
- **`content.prefabs`**, not "parts" (already machine parts). **`content.styles`** beside it.
- **A building's left and right are its own**, looking out of its front, as a prefab's frame is.

## Built

A, B (seeded writes, mixes), D, E (dressing from the style; door assets), F (prefabs, repeat, scatter, random), G
(passes: decay, overgrow, any `pass` with `select`), `scene.view` declared; types, docs, tests (`styled.test.ts`).
**Not yet:** C's engine render (`terra view --render`), copy/paste keeping shapes, player-placed glass at
quarters, terra view drawing quarters, and H: Holdout's town rebuilt in styles.

### Houses to the standard of a good hand-built one (2026-12-23)

The farm showed the scene API couldn't say what makes a house good: depth, shaped roofs, materials that contrast.
Rather than tune maps, one house (`horde:cottage`) is rewritten each round, and what it can't say becomes the next
change. Decided:
- **Grain.** A mod's block may have a `grain` (a log, a beam): it turns as it's put down, and `world.set`/`fill` and
  scenes say its `axis`. The engine already drew a cut shape's faces by the block's facedir, so a log stair works.
- **Forms are form × material, held on the stack.** Any plain solid block (cut::blocks::placed) is taken in a form
  from the catalogue (a strip of them; a search for "stairs" finds every block's stairs); the stack's metadata says
  its form, and it's placed facing the way you look, upside down under a ceiling or high on a wall. One table of
  forms, `assets/misc/forms.json`, holds the scene API (forms.ts) and the engine (library/universe/form/forms) to
  the same shapes. The page draws a formed stack from the block's faces (FormedBlock). TEMP: a formed stack weighs
  a whole block in the engine, as a part placed by halves does.
- **Roofs are a shell**, a stair thick, worked out a column at a time: surface stairs, the same upside down under
  them in `under`, eaves hanging at the walls' top, a gable's `verge` trim, the walls closed to the underside in
  `gable`. Kinds gable, hip, shed, flat.
- **Next:** buildings of volumes (a main block, wings and a porch, each roofed, roofs meeting in valleys; dormers),
  and the pieces that stand out placed for you (log ends at corners, beam ends at floors, sills, balconies).
- **Done (2026-12-23, second round):** eaves open under (no underside or cornice past the walls); walls in bays
  (bays.ts: mirrored lines, openings by `bay`, frame posts on the lines, a jetty's windows centred on the ground's);
  log walls (`logs`: laid along, crossed corners, ends out by turns); wings (`beside` + `joined`: no wall between,
  the roof run on to the other's ridge, every roof laid together in a `roofs` phase, the higher per column, level
  ones joined as an inside corner, a lower one kept under another's eave). The farm rebuilt on them: the farmhouse
  with a cross-gabled hall, the L-shaped log cabin as the east edge with a porch lean-to, the south strip gone.
