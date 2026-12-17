# Sprint 181: one forest

Asked 16 Dec, after flying over woods: near trees left bare ground where the far view's had stood, until they
caught up. "Surely it should just be a refinement on looks. Most of the data is already there."

## The problem

Near and far plants are two pipelines with a hard hand-over. The far view stands every tree from the world code
alone (`far/land/stands`). The near view finds them again from scratch, each step a wait: the map block arrives and
is meshed, a budgeted scan visits it (`plants/found`), each plant is placed, each species' mesh is built at the
detail wanted (`plants/catalogue`), it's loaded into the GPU's near arena, and the chooser picks it
(`plants_cull`). Meanwhile the far view gives up a column on the near view's guess of when it's ready
(`Draw::plant` → `far/tiles/mask`'s `planted`). Any wait anywhere was bare ground, and every fix to the guess (two in
sprint 178: crowns by how far across, a mesh counted only in the arena) only moved the gap.

## Decisions

- **One set of plants, near detail a refinement.** A plant in range always draws something: its own detail when
  made, a coarser one meanwhile, and never nothing while the far view has given it up.
- **The hand-over follows what was drawn, not what was guessed.** The far view gives up a column only once the
  GPU's chooser has drawn every crown standing in it (in view or not: what's culled would have been drawn). Worst
  case, far trees stay a little longer; never a bare column.
- **Plants come from the world, not the map** (step 2). Which plant stands where is the world code's (what the far
  view already stands by): the near view takes a column's plants as soon as it's in range, the map only correcting
  it (the floor exactly, a tree felled, a sapling sown). Waiting on a block's mesh to know its trees goes.
- **A coarsest mesh always there** (step 3): each species' 1-voxel-a-block mesh made first and kept, so the fallback
  between details never has nothing to fall back to.
- **Near and far agree** (step 4): what the far view draws of a plant (its season: leafless in a dry summer, its
  colours) is what the near view draws.

## Steps

1. **Drawn, read back.** The chooser counts, per block of plants, its crowns in range it couldn't draw (no mesh, not
   in the arena); read back with what's wanted, a block with any is waiting. `Draw::plant` hands over only blocks
   read back clean since they were last changed.
2. **Plants from the world.** The near view's plant list for a column from terragen's standing (as the far view's
   stands), corrected by the map's blocks when they come.
3. **The coarsest first.** The catalogue makes every species' coarsest mesh before any finer, and never lets it go
   while the species is in range.
4. **Near and far agree.** The far view's crowns by the near view's traits at the season (leafless where the near
   ones are); checked side by side.
5. **Measured.** Flying over woods at speed (`pass.sh`): bare columns per second before and after, and how soon
   after the land a column's near trees come.

## Log
- **16 Dec, step 1 built**: the chooser (`plants_cull`) counts, on the eye's ask, each block's crowns it couldn't draw
  (out of reach, no mesh at its detail or none in the arena, a species the table hasn't), in `Wanted`'s tail by block
  slot; `GpuDraw` snapshots which block each slot held (and its `changed`) at the ask, and on the answer marks the
  clean ones drawn; a block let go is drawn again only when read back so. `resolve` adds every held block not drawn to
  `waiting`, so `Draw::plant` hands the far view only columns drawn whole. From sprint 178 kept with it: crowns found
  and reached by how far across (`Found::visit`, the chooser), a mesh counted only in the arena.
  Checked: the engine builds and stages. Not checked: the game by eye. A headless look failed before the land, on
  another session's content (`fauna:bear: no temper "defensive"`).
- **17 Dec, step 2 built (as redrawn)**: the plants were never missing: a block brings its own (`m_sprigs`). What
  kept them late was the finder: it read a block only once meshed, and placed it again at every remesh (a neighbour
  arriving, light), each a wait. Now `MapBlock::changes` rises with what a block holds (a node, its metadata, its
  plants, decoded or copied anew), never its mesh; `Found` scans every loaded block (`ClientMap::Held::Loaded`) and
  keys a block's plants by the `changes` of it and the blocks `Around` reads round it, so it's placed as soon as it's
  there and again only when its footing changes. Not taken from terragen after all: the map's sprigs are the world's
  already, with its edits. Still to do here: placement on more than one worker.
  Checked: builds, every engine module but TestLab (its saved knob, unrelated: the lab's tuning in the checkout), a
  headless look boots (no bare ground, but too high up to judge the near trees' timing). Not checked: flying, by eye.
