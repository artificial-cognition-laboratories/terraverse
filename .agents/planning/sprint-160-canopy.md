# Sprint 160: the canopy's shade, and plants lit as leaves

Follows sprint 159 (light). Seen in game after it: the ground under a canopy was as bright as open ground, and small
plants were far darker than the ground they stood on.

## Why

- **Crowns cast nothing.** Trees are drawn by `views/game/plants` (GPU-chosen, instanced), not as map blocks. So the
  map's light passes through their leaves, and the sun's shadow map (the map's blocks and the scene's nodes) never
  had them.
- **Plants read no shadow map.** The map's blocks and the marched ground each put the shadow map on texture layer 3;
  the plants' materials never did. So with shadows on, a plant's shader read an empty layer as full shade: every
  plant got only sky and bounce. That's the "darker than the ground" seen in game.
- **Leaves were lit as solid faces.** Real sun direction (sprint 159) left a leaf's sides and underside dark, and the
  self-shade baked into crowns (sprint 159, phase 4) darkened ferns and grass as much as crowns.

## Phases

1. **Plants receive shadows.** `shadows::layer` (`views/game/shadows/layer.h`): the shadow map put on a material's
   layer, one place. The map's blocks and the marched ground use it instead of their own copies; the plants'
   catalogue puts it on its three materials each frame (`Catalogue::shadow`, from `View::render`).
2. **Crowns cast.** The plants' GPU cull split out of `GpuDraw` into `Cull`: one look's commands, counts, chosen and
   instances; the plants, blocks and species tables shared. `GpuDraw` has two: the eye's (drawn) and the sun's
   (`GpuDraw::cast`). The sun's look culls all round the player out to the shadow distance, no finer than 4 voxels a
   node (`plants_cull` takes the finest detail drawn as `params[9].w`), small plants only within 24 nodes.
   `resolve()` asks the catalogue for a crown's grain-4 mesh wherever it's drawn finer. It's drawn by the depth
   shader's instanced twin (`IShaderSource::instanced` now keeps the original's uniform setter), back faces only
   (a crown's a closed shell: its lit side mustn't shade itself), with the shadow map taken off its material (bound,
   it's read while it's drawn into). The hook in `ShadowRenderer` is one caster callback, called in the objects'
   pass; `plants::View` sets it and clears it when it goes.
3. **Leaves lit as leaves.** A `foliage` shader feature (`FOLIAGE`), on the plants' instanced and bent shaders:
   `lightOn` wraps the sun round a leaf (half past side-on), lets 40% through from behind, and gives a leaf facing
   down 70% of the sky. A plant's baked self-shade is in full only from 3 blocks tall, lighter below
   (`flora::mesh::shade`, `FULL`).

## Not done

- The canopy blocking the **sky** (not just the sun): an overhead map of leaf cover near the player, read by the
  ground, blocks and plants. The shadow map only takes the direct sun, so under an overcast sky a forest floor's
  still bright. Next, if the shadows aren't enough in game.
- Plants on the CPU path (no compute) still cast nothing.
- Bounce from the real ground colour under a plant.

## Log

**10 Dec.** Phases 1 to 3 built.
- Found the unbound shadow layer by switching the caster off: the plants were still all dark with shadows on, and
  bright with them off.
- The first cast drew both sides of each face and shaded every plant itself; back faces only fixed it. The next
  bound the final shadow map on the depth material and turned the frame's shadows to garbage; taken off.
- Cost (`bun shots:look`, `.output/look/canopy` against `nocast`): the shadow step about 0.28 → 0.32 ms of GPU a
  frame, the sun's cull 0.04 ms of CPU.
- Checks: `TestFloraShade` (now also: a low plant's shaded lighter), engine modules 110/110 (2 skipped by job),
  `check:wiki` 71/71.
- Captures at the look spot are unreliable this week: the other session's generation changes make the land there
  differ from run to run, so comparisons were made back to back and by eye. Not yet seen in game.

**10 Dec, later.** Seen in game by the developer: dappled sun under the canopy, plants sitting with the ground, long
low-sun shadows from small plants. Signed off as "looking really good". Noticed in their shots, not yet looked into:
a black band at the horizon behind the near land (far view, low sun), and trunks reading near black in shade.
