# Flora

Plants grown from where they stand. A plant is **lineage × site**: a lineage's genes say what
it could be, the site (climate, soil, wind, light) says what it becomes, and the same conditions
give the same look everywhere. Nothing is rolled freely, and nothing knows "oak" or "fern": those
are corners of the gene space (the presets).

Pure and fixed point, like terragen: the same world seed grows the same plant on every machine.
No engine dependencies; the engine draws and places what this library describes.

## The one idea

**A plant is a graph, not voxels.** The grower records what it decides: segments (start, end,
radius at each end, parent) and leaf clusters (place, facing, size, leaf template). Everything
else is *derived* from that graph, per use:

| Use | Derived as | Who asks |
|---|---|---|
| Gameplay | A few coarse blocks: trunk and big limbs as wood, the canopy as 1 m leaf nodes | the generator (`mapgen/terra_flora`) |
| Near view | A mesh per distinct plant, built once and instanced | the client |
| Mid view | The graph pruned: twigs dropped, leaf clusters merged to blobs | the client |
| Far view | A plant's silhouette as columns (trunk, canopy runs) or impostor views | the far view |

A forest is a few dozen distinct plants repeated thousands of times: a plant's id is its lineage,
its site rounded and which of a few individuals it is. So a mesh is made once per id and drawn
everywhere it stands, turned and mirrored by the spot's roll.

The world stores a plant as an id and a pose at its foot (as `library/life/sprig` does for small
plants). Its blocks are only what can be touched. A plant someone has cut stops sharing its
mesh and is drawn as what's left.

**The look is voxel.** Wood is drawn as square beams along the graph's axes, and leaves as small
voxel templates (a leaf's Form, meshed once) placed on it: the style of the world's sixteenths,
at a fraction of the faces.

## Layout

```
flora.h          the door: callers include this and nothing behind it
genes/           the gene space: each gene's range and word (GENES), the presets, a world's lineages
site/            a site → its strategy (what's short, what knocks it back) → a lineage's traits there
grow/            traits + an individual's seed → its Graph (the only grower: stems, branches, leaves, flowers)
graph/           the Graph type, and Part: what a piece is made of, one table (PARTS) every decision reads
leaf/            a leaf's Form (outline, lobes, teeth, splits, compound) → its cells
cover/           moss, turf, lichen: a patch laid as voxels, no graph
bend/            a plant bent: its bones as hinged springs, pushed by bodies brushing through (floats; the client and the wiki run it)
derive/          a Graph → its beams (beams.h: the thick ones are the map's wood), its bones (bones.h: a hinge each, stiffness 3EI/L), its voxels, its voxel-styled mesh (mesh.h: each quad riding a bone)
forest/          which lineage stands at a spot, plant ids, and the plants it's grown, kept by id (thread-safe)
common/          fixed-point vectors, rolls, colours: what the folders above compute with
```

Everything except `forest/` is value functions: values in, values out. `forest/` is the one
stateful leaf (its cache of grown plants, mutable behind a const forest). Each owner of a world's
plants holds its own `Forest`: the generator one per body (`MapgenTerra::BodyLand`), the far view
one, the client's plant catalogue one per world seed. Which plant stands on a column is one pure
function, `terra::standing` (`server/world/generate/place/terra_standing.h`), so every reader agrees.

**In the game today:** a tree's thick beams are cut into the map at sixteenths as wood
(`terra::place`), what's mined. Its leaves (merged into one grid), twigs and flowers are a crown
the client draws from the sprig at its trunk's foot (`Sprig::CROWN`), on its own (`client/views/game/plants`:
Catalogue, Found, Touch, Draw), never inside a map block's mesh. Small plants are sprigs drawn whole.

Not built yet: drawing crowns instanced, outside the map blocks' meshes (a crown is culled with
its foot's block, and dropped if its foot node changes); pruning a graph for the mid level; the far
view fed from flora.

## Rules here

- **Fixed point** for anything that decides the world (the graph, the blocks). Meshes may be float:
  they're visuals.
- **One table per kind.** A part's colour, block and weight live in one table indexed by `Part`,
  never a `switch` repeated per caller.
- **The wiki scene draws the real thing**: the same graph and mesh the game uses.
- A change to what a plant grows into changes the world: it bumps the generator's version
  (`check:terragen`'s golden).

Design history: `.agents/planning/sprint-113-flora.md`.
