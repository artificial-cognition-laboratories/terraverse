# Sprint 161: the light, polished

Follows sprints 159 (light) and 160 (canopy). Asked for after seeing 160 in game: the ground's colour in the ambient
light, bloom, the player's figure lit as the world is, and a sky that looked hazy when nothing was in it.

## What was wrong

- **The figure** was always in shade and cast nothing. It's an empty root node with its limbs under it, and only
  the root was in the shadow renderer's list. The renderer cast and put the shadow map only on the node listed, so
  the limbs read an empty shadow layer as full shade (as the plants did, sprint 160).
- **The sky** read as hazy for two reasons. Its picture was tone mapped channel by channel, which squeezed the bright
  blue most and greyed it. And Earth's aerosols were a hazy day's (τ 0.1), whitening the sky round the sun.
- **Bloom** was Luanti's: the whole picture blurred and mixed in, which is a haze, not a glow. It was off.
- **The bounce** off the ground was one grey (0.3), whatever the ground was.

## Done

1. **Figure.** `ShadowRenderer` treats a listed node as its whole tree: each visible part cast in the objects' pass,
   and the map bound on every part's materials each frame (so what's picked up later is lit too). In the depth pass
   each material's shadow layer is taken off while it's drawn and put back after.
2. **Sky.** `air::skyImage` shows the sky keeping its colour (`shownKeepingColour`: luminance eased toward white, not
   each channel). The light it sheds on the land (`above`) is still eased channel by channel, as the land's lighting
   was tuned against in 159. Earth's aerosols are a clear day's (`SEA_HAZE` τ 0.05).
3. **Bloom.** On by default. The extract keeps only what's brighter than 0.85 linear, over a soft knee (sunlit sand
   is about 0.6), and the glow is added, not mixed. `Lighting::bloom_intensity` defaults to 0.5.
4. **Ground bounce.** `GroundBounce` (`views/game/view/ground_bounce.*`): the tops of 81 columns round the eye, a few
   times a second, each block's texture average × its tint (as the minimap colours it), made linear and averaged,
   then eased toward over about a second. It goes to the shaders as `groundAlbedo` (`DaylightUniforms::ground`), in
   place of `lightOn`'s grey 0.3.
5. **Captures.** `bun shots:look` takes `VIEWS="yaw pitch, ..."`, `CAMERA=third` (over the shoulder) and `OVER=n`
   (`look_views`, `look_camera`, `look_over`; `Shots::parseViews`).
6. **Plants and objects cast.** The depth shader's setter (`ShadowDepthUniformSetter`) no longer caches what it
   last sent. Since 160 one setter serves the depth shader and its instanced twin, and GL keeps uniforms per program:
   the twin, drawn right after the entities with the same light matrix, was never sent one, and every plant cast
   nothing. Animated meshes get a skinned depth shader of their own (`depth_shader_skinned`), and everything else an
   unskinned one, rather than one skinned shader for all.

## Not done

- Tone mapping and auto exposure: still off, and `lightOn`'s adaptation does the eye's work. A pass later, against
  the final look.
- Colour variation per leaf, tree and grass patch.
- Contact shadows (SSAO).
- The canopy blocking the sky's light (sprint 160's "not done").
- The black band at the horizon, and trunks near black in shade (seen after 160).

## Log

**10 Dec.**
- Built 1 to 5 and checked them in `bun shots:look` at 9000: the figure lit by the sun (bright toward it, shaded away
  from it); the sky a deeper blue with a tighter glow (`haze` against `nobloom`).
- Bloom at a 0.75 threshold bloomed the sky round the sun into the same haze, so it went to 0.85.
- The figure's own shadow wasn't seen in a capture: from this spot it falls out of frame, and with `OVER=0` the
  player stood inside the ground (the land at the spot changes from run to run while the other session's generation
  work goes on).
- Checks: `TestAir` 11/11, engine modules 110/110 (2 skipped by job), `check:wiki` 71/71, `test:hot` 12/12.
- After the user looked in game: tree shadows showed, the player's and the plants' didn't. Seen with
  `ShadowRenderer::drawDebug`'s maps on screen and the depth written black: the plants were absent from the objects'
  map even when drawn with the eye's choice, and present with their own material, so the depth twin's uniforms were
  the fault (item 6). After the fix the crowns cast across the slope and on the water. The figure is in the objects'
  map; its shadow on the ground wasn't caught cleanly from this spot (steep, crowded, and half the runs underground).
  In first person only the head is hidden, so the body still casts.
- Checks: engine modules 110/110 (2 skipped by job).
