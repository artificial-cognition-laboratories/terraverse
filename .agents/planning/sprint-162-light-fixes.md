# Sprint 162: the light, corrected

Follows sprint 161 (polish). The user picked these from the options after 161 was seen in game: the four things seen
every minute, before new effects (aerial perspective and water next, then clouds and wind).

## Plan

0. **The shadow renderer's object pass, its own leaf.** `dynamicshadowsrender.cpp` is Luanti's, ~670 lines, and grew
   in 160 and 161 (the figure's tree cast, the map bound on its parts, the plants' hook). Those move to a leaf in
   `views/game/shadows/`, and the renderer keeps one call into each, before more is built there.
1. **The black band at the horizon.** Find what it is (far view, sky below the horizon, fog) and fix it.
2. **Trunks near black in shade.** Bark in shade should still get the sky and the ground's bounce.
3. **The canopy blocking the sky.** The shadow under a tree takes out the sun only; the sky's light still reaches the
   ground as in the open. What's under a crown should lose most of the sky.
4. **Colour variation.** Every leaf, tree and patch of grass is the same green. A tree's crown varies a little from its
   neighbours', and the ground's colour drifts across a field.

## Log

**11 Dec.**
- **0. Object pass.** `ObjectShadows` (`shadows/objects.*`): each listed node's tree cast and given the maps, and the
  plants' caster (now two verbs: `cast`, and `again`, drawing what the cast chose by another material). The renderer
  keeps one call into each: 670 → 589 lines.
- **1. The band.** It was the far view, not fog: lit by each face's own way up on a small planet, the land just past
  the near world (lit as flat) was already tilted past its own sunset at a low sun. Seen by lighting the far view by
  the scene's up (the band matched the near water). The far view's lighting normal now eases from the scene's up at
  the near world's edge to its own over 4 near reaches (`far_globe_shader`: `TILTED`); the land far off still falls
  into the night first.
- **2. Trunks.** The bark table has two near-coal colours (0x2f2a26, 0x4f4338): a trunk read 40 in full sun, black in
  shade. Lifting them (to 0x4c443c, 0x6b5a4a) changes what generation writes (map trees' palette index, far tiles:
  `TestFarFormat`'s pin), so it waits for the next batched world bump with `FAR_FORMAT` bumped and re-pinned. Not
  changed here. Under the canopy the trunks also lose sky now (3).
- **3. Canopy.** `Canopy` (`shadows/canopy.*`): the crowns the sun's cull chose, drawn again from straight above
  into a 256² height map 80 blocks across, R32F (no second cull: ~0.02 ms CPU). The shaders read it on a sixth
  texture layer (`MATERIAL_MAX_TEXTURES` 6, `shadows::CANOPY_LAYER`; `shadows::Maps` and `layer()` bind both maps at
  every receiver), placed by `canopyPlace` (`ShadowUniformSetter`). `canopy.glsl`'s `canopyOver`: 3×3 looks 1.5 blocks
  apart, a place 2 blocks under a crown's top under it in full, gaps in the coarse crowns made up (×1.6). `lightOn`
  takes it: the sky over takes 75% less, sideways less so, and the ground's bounce dims with it. Checked by painting
  the cover red (under the coast's trees and down the cliffs under them, crown tops clear), then A/B.
- **4. Variation.** `variation.glsl`: `driftOf` (brightness ±12% broad and slow, warmth ±14% on what's green) for
  blocks, the marched ground, plants and the far view's tops alike, by the world's block position; `ownOf` (±12%,
  ±10%) each plant its own, by where it stands. Water excepted.
- Checks: engine modules 110/110 (2 skipped by job; `TestFarFormat` red with the bark change, green without), `check:wiki`
  71/71, `test:hot` green. Not yet seen in game.
