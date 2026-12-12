# Sprint 169: water that looks like water

The water simulation (virtual pipes, sprint 122) is good; how water's drawn isn't. Three layers draw it, and none is
lit: the grid near (`liquid_shader`: a per-vertex colour, a fixed 22% "sky" sheen, darker deep; its fragment only
fogs), the flat layer (`Flat`/`Faces`: no shader at all, fixed-function vertex alpha) and the far sea (the far view's
shader, a baked colour). None uses the outdoor light (lighting.glsl, sprint 159): their light is the map's level times
a fixed colour.

The simulation already hands the GPU what a water shader needs: each column's top and ground in a texture, rewritten
as it moves, never a mesh rebuilt. So everything here reads textures the simulation writes; the mesh never depends on
a shader's wave, so physics, swimming and the eye agree.

## Steps

0. **The look, before.** `bun shots:look` at the TF27 shore: the sea from the bank and from over it, morning, noon,
   dusk.
1. **`water.glsl`, one light for all water.** Fresnel (2% looking down, all at grazing), the sky in the reflected way
   (the air's own colours: straight up, the horizon toward the star and away; `Daylight` carries them), the star's
   glint, and the water's own colour lit as the land is (`lightOn`). The flat layer gets a shader, so the grid and the
   flat water are one look.
2. **Normals per pixel.** From the simulation's heights (an unsnapped height in the texture: the drawn tops snap to
   sixteenths, the light follows the real surface), and fine ripples carried by each column's current (a velocity
   texture), so a river reads as running when nothing's in it.
3. **Colour by depth.** What's under shows through by how much water's in the way (the depth's known per column, and
   per face in the flat layer), going to the water's own colour deep; then foam where it thins on the shore.
4. **Seams.** Grid against flat, flat against the far sea; morning to dusk.

Later, its own sprint: refraction (the scene's colour and depth before the water's drawn), the land mirrored.

## Log
- **Step 0** (11 Dec): `.output/look/before`, the TF27 shore (OVER 12, yaw 90 pitch 12 and yaw 270 pitch 30) at 5000,
  9000, 13000: one flat blue, darker squares where a tile's light wasn't known (its old light's 0.25 floor), no
  colour from the dusk sky, the far sea a step at the near water's edge.
- **Step 1.** `include/water.glsl`: Fresnel (F0 0.02), the sky mirrored from the air's own picture (`SkyImage::dome`,
  nine ways: 3°, 25°, 90° up × toward the star, side on, away; `Air::dome`, `Daylight::dome`, `skyDome[9]` to every
  shader), the star's glint (normalized Blinn-Phong), what's under through it by the bent path's depth
  (`WATER_CLEAR` 1.4 nodes), the rest its own colour lit by `lightOn` (`WATER_SCATTER` 0.4: a block's colour is how
  it looks, not what it sends back; 0.8 read neon). Drawn premultiplied (`EMT_ONETEXTURE_BLEND`, ONE,
  ONE_MINUS_SRC_ALPHA): mirror and glint add over what's under. The flat layer has a shader now
  (`liquid_flat_shader`): its faces carry their raw colour, and in their texture coordinates how open (`light::open`:
  the day bank, as the mesher's; the outdoor light does the time of day) and how deep (`deepUnder`, to 6). So neither
  layer's rebuilt by the day's light any more (`Flat::m_relit`, `Draw::texels(relight)` gone). A side's lit as its
  top (a wall of glass mirrored the sky white). Light not known reads open (was black).
- **Step 2.** The grid's texture's b is its surface unsnapped (was the CPU's ripple light, `look::surface`'s, unused
  now by the game); each pixel's normal from it between the columns' middles, a ledge past 4 sixteenths flat. A
  second texture (`liquids_currents`, RG32F) its current: its river's, and its wake's (flow out over depth), ≤ 4
  nodes/s. Fine ripples (4 waves, deep water's speeds, faded where a pixel's wider) carried by it in two crossfaded
  phases (a flow map's). The flat water's ripples are still water's: no current's known there.
- **Step 3.** Depth as above; foam where it thins under 0.14 nodes at a shore, lapping, broken (`waterShore`). Not
  seen headless: the TF27 shore's cliffs into deep water.
- **Step 4.** The far sea lit by `waterLook` too (both paths): a wet cell's texel carries −2 − its depth in its grain
  channel (`Relief::deep`, `Boxes::upload`), a coarse cell its wet ones' mean and their own colour; the top's colour
  the palette's (what's under), its side's the water's. Seen at 9000 boxes and smooth: near, flat and far one sea to
  the horizon; dusk mirrors the warm sky toward the star; night dark.
- **Not water:** black specks over the sea near the cliffs, in the baseline too, drifting run to run: leaves falling
  from the cliff's trees, I think. Standing the water's node at the eye (drawn last of the transparent pass) didn't
  change them; reverted.
- Far tests 10/10, engine modules 111/111, `TestAir`. `library/space/air/tables.cpp` 436 → 444 lines (over 400
  already): its sky picture and its tables want splitting.
