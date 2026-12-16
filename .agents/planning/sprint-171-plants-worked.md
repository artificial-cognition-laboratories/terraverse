# Sprint 171: plants worked

Plants stop being scenery. A small plant can be broken and gives what it's made of; ripe fruit and berries
are picked with F; and there are enough fruiting bushes and trees that a player finds them without looking
hard. The second of sprint 170's three plant scales (stands, **individuals**, trees): asked for by Cody,
15 Dec 2026. Agreed with him the same day: a broken plant gives its parts, F reaches only as far as an arm,
picked fruit comes back next season, and pointing and breaking come first.

**The measure:** a new player in a temperate forest finds a berry bush within a minute, picks it with F,
pulls up a few plants with their hands, and every item they're holding says what it came from.

## What's there today

- A small plant is a **sprig** (`library/life/sprig`): its forest's seed, its plant id and a pose, on a
  `core:growth` node at its foot. That node is not pointable, not diggable and drops nothing, so nobody can
  touch a small plant. The client grows the plant from the id and draws it (`client/views/game/plants`).
- A **tree** puts its thick beams into the map as `core:plant_wood` (what's mined today). Its leaves, twigs,
  flowers and fruit are a crown the client draws from the sprig at its trunk's foot (`Sprig::CROWN`).
- **Fruit is already grown.** `Part::Fruit`, the `Fruit`, `Berry` and `Hang` genes (sprint 140), and
  `Graph::fruits`: a bud per fruiting tip. `FRUITING` (genes/lineages.cpp) says which presets bear and how
  their fruit hangs; `BEARS` (40%) is the share of those lineages that do. So berries are rare by a
  constant, not by a missing system.
- F (`keymap_focus`, `game.cpp`) gets in a machine, takes a dropped item, or opens a shovel's menu.
- No food or hunger exists. A fruit is an item and nothing more, for now.

## Decisions

- **The plant is found by the client and checked by the server.** Only the client has the graph to hand,
  so it rays against the plants near it (their beams and fruit boxes, from the catalogue's graphs) and
  asks for "the plant at foot p" or "fruit i of the plant at foot p". The server grows the same graph from
  the sprig (its own `Forest`, as the generator does), checks the reach and that it's there and ripe, and
  decides. Nothing predicted: the client is told the result.
- **Breaking a small plant gives what it's made of**, derived from its graph and never authored: its wood
  and branches as sticks, its leaf and flesh as plant fibre, its fruit if it bears. The amounts come from the
  graph's part masses (`PARTS`' weights × volume). Counted, not weighed, until inventory by mass is decided
  (a `TEMP:`, as sprint 170's grain). The node goes back to air, and the sprig goes with it.
- **The hand and the tool.** By hand, a small plant is pulled up whole: slow for a shrub, quick for a herb.
  A knife or sickle cuts it: quicker, the same drops. Tool × material beyond that waits for breaking proper.
- **F picks.** F on a fruiting plant (a bush, or a tree's crown in reach) takes the ripe fruit in the
  cluster looked at: one press, a handful. The fruit taken stops being drawn.
- **A fruit is one form, carrying its lineage.** "Brathel berry": its name from the lineage, its colour the
  lineage's `fruit` colour, its size from `Berry`. One item definition, `core:fruit`, with the lineage in
  its metadata (as a coloured block carries `palette_index`), so a world's hundreds of fruits are
  never hundreds of definitions. Seeds and planting are later.
- **Ripeness is the calendar's** (as sprint 170's sward): a plant's fruit is set, ripe and gone by the day
  of the year, from its lineage and site. Picked fruit regrows next season. Nothing ticks.
- **What's been picked is state.** A sprig gains a small record: the day it was last picked (and, for a
  broken plant, nothing: it's gone). Kept with the block, sent with it: map format and protocol bumped.
- **More fruit.** A `bramble` preset (thorny, arching canes, dense berries) and a fruit-tree preset (a
  small broadleaf, round fruit); `BEARS` raised for shrubs; berry bushes favoured at forest edges and in
  clearings, where light reaches. This changes the world, so it rides sprint 170's batched TF bump.

## Open

- **Bigger plants:** a shrub broken whole, or cut branch by branch? Whole for now.
- **Tree crowns:** leaves can't be broken (they're not blocks). Left so for this sprint.

## Settled (Cody, 15 Dec)

- **Breaking gives the parts** (sticks, fibre, fruit), not the plant. The plant, or its seed, comes with planting.
- **F reaches an arm's length** on trees too: a tall tree's fruit needs a ladder, a shake or a felling.
- **Picked fruit regrows next season**, on the calendar.
- **Pointing and breaking first** (steps 1 and 2).

## Steps

1. **Point at a plant.** The client's ray against near plants' graphs (beams, fruit boxes); the plant or
   fruit looked at outlined as a block is. No server yet. Seen in game.
2. **Break one.** The interaction sent; the server grows the graph, checks reach, clears the node and the
   sprig, drops the parts. `core:fibre`, sticks, `core:fruit` items. A probe check: a plant broken headless
   gives what its graph says.
3. **Pick fruit with F.** Ripeness from the calendar; the picked record in the block (map format, protocol);
   the client stops drawing picked fruit. `land-order.sh` still byte for byte.
4. **Fruit as items.** Named and coloured by lineage, in the hand and the inventory (`terra-art` look).
5. **More fruit.** Bramble and fruit-tree presets, `BEARS`, where they stand. Tallied with `Forest::mix`
   before and after; the wiki's flora scene shows each.
6. **The TF bump**, with sprint 170's: `check:land`, `check:wiki`, goldens moved and said why.

## Log

**15 Dec: steps 1 and 2, pointing and breaking.**

- **Pointing** (`client/views/game/plants/aim`): `plants::Aim`, a leaf of the plants view. The shootline is tried
  against the near small plants' own quads (each plant's mesh, at the finest made), box first; one nearer than
  what the map's ray found becomes the pointed thing, its foot node, outlined by its turned box. `Standing` keeps
  its `floor`, so where it stands in the map is exact. `game.cpp`: one call in `updatePointedThing`.
- **Breaking:** `core:growth` is `snappy` 3 (the hand pulls it in 0.4 s) and in a new group `pulled`: what the
  hand pulls up whole. Whole-node digging is still off by hand (the TEMP of 1 Dec); `pulled` lets it through.
- **What it gives** (`server/game/harvest`, `plants.json`): the plant grown again from its sprig, its stems
  measured as cylinders (woody: `core:stick`; soft: `core:fibre`), its leaves as blades a millimetre thick
  (fibre), its fruit counted (`core:fruit`, berries by the handful of 20), carrying its lineage's name and
  colour ("Nedem berry", `#3a4a9a`). `interact::dig` asks it first.
- **Plants aren't life-sized.** A big shrub grows ~110 m of twigs and 5 500 leaves of ~28 cm: the voxel look, not
  a botany. The litres per item are set for play (5 L a stick, 25 L a fibre), giving that shrub 9 sticks,
  9 fibre and 13 handfuls of berries. Tune in game.
- Checked: engine built; `check:interact` 23/23 (a fruiting shrub planted, broken, its parts counted);
  `check:atlas-dig` 41/41; `bun check --changed`. `check:palette` is stale on `arms:charge` only, from before.
  **Not seen in game.**
- Not yet: the dig time is the same for a herb and a bush; a shovel or axe held over a plant is untried;
  the fruit's own name and colour aren't shown in the inventory (step 4: the page draws items by name only).

### 15 Dec (late): the quarter grid

Cody: sprint 170's swards off ("a new test that failed"); floragen keeps trees and bushes; ground cover becomes MC-like
plants on a 4×4 grid of spots per ground node, sown, grown by the calendar, broken reliably.

- `library/life/plot`: a ground node's 16 spots (plant, sown time; `WILD` always ripe), kept by map blocks
  (serialization 36), `Map::setPlot` → `MEET_PLOT` → `TOCLIENT_PLOT`; `TOSERVER_SPOT` (break, sow). Protocol 122.
- `assets/world/crops.json` + `shared/game/crops`: plants, stages (sprite node, height in sixteenths, days), drops,
  seeds, wild weights. Sprites from Good Vibes (wheat 0–7, carrots/potatoes/beetroots, flowers, grass, fern); tall
  grass, large fern and maize derived (`goodvibes.py`). TEMP(2026-12-15): a stage lasts 0.1 day while it's played with.
- Generator: `Planting::grass` lays wild spots where the sward decision says grass grows (2–8 a node by density),
  by a fixed integer hash, the same on the client's maker.
- Server `game/field`: break (drops by ripeness and chance) and sow (on `turf`/`soil`, a free spot, nothing solid on it).
- Client: `world/growth` remeshes a mesh when its next stage turns; `render/map/mesh/spots` lays crossed quads, drawn
  by `MapblockMeshGenerator::drawSpots`; `views/game/field/hands` aims (outline), left click breaks, right click with a
  seed sows.
- Checked: check:interact 33/33 (sow, refusals, green/ripe drops, a block's plots saved and loaded); engine modules
  111/111; check:terragen passed; check:land's far check fails as before (60 vs 57 trees). Not yet seen in game.

### 15 Dec (night): modes, and bushes pushing back

Seen in game by Cody: the quarter grid's grass and flowers look right. Then:
- `/creative`, `/survival` (engine commands): a player's own mode (`server/players/mode`), kept in their metadata, the
  world's till they switch. Creative's permissions (creative, fly, fast, noclip, give) only in creative, an admin's
  too; creative in a survival world is a builder's or admin's.
- Bushes push: `plants::Thicket`, a big small plant's middle (0.45 of its half across, ≥0.8 tall, ≥0.4 half wide)
  shoves the player out, 10/s of the overlap (`Body::shove`, not while busy or flying).
- Bend: a bone whose pivot is inside the body isn't shoved (it flipped hinge to hinge each step: the spazzing).
- Bent plants drawn double-sided: pulled apart, their insides showed through.
- Checked: interact 33/33, test:hot, TestFlora, check:wiki 71/71. Not seen in game.
