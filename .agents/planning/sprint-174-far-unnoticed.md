# Sprint 174: the far view, unnoticed

The aim (the developer, 16 Dec): **you can't tell where the far view starts.** Distant Horizons' bar: far away looks
as good as close up, and whatever detail is lost is lost to distance, never to a seam, a step or a flat colour. The
developer plays at `voxel_pixels` 2. Three things show the far view today, in the developer's pictures of 16 Dec:

1. **Crowns at ~50 m shaded on the wrong faces.** Only there, everywhere else fine.
2. **The seam.** From above, the near world is a square of yellow-green ground among a denser, greener, flowerier
   far meadow; from the ground the change is plain at the edge.
3. **The far land is blocky and flat.** Big one-colour voxels, no texture, levels stepping.

## 1. The crowns' shadows: cast by a different crown

`GpuDraw::cast` (`views/game/plants/gpu_draw.cpp`) runs the sun's cull with `eye = c.centre`: the shadow map's
centre, which `shadows/dynamicshadows.cpp` sets 35% of the shadow distance **ahead of the camera** (~49 m at
`shadow_map_max_distance` 140). The cull picks a crown's detail by its distance from that point. So a crown ~50 m
off is drawn coarse (by the eye: 1–2 voxels a block) but cast fine (by the centre: right beside it, 4 a block, the
sun's finest). Receiver and caster are different shapes; cast by their far sides (`FrontfaceCulling`), the drawn
surface falls in and out of the caster's shell, and faces shade wrongly. The two culls also coarsen under their own
budgets (`CROWN_BUDGET` and ×4, each its own `load[3]`), a second way to disagree in a dense wood.

Prediction to confirm first: the bad band follows the **look**, not the feet (turn on the spot and it moves).

**Fix:** the sun's look takes its detail from the camera (the drawn detail, no finer than `SHADOW_LEAST`, with the
eye's coarsening); the centre and reach only bound what's cast. `Cull::run`'s positional `params[]` become a named
struct both looks fill, so a look can't be given half the other's frame again.

## 2. The seam

| Seen | Suspect | Where |
|---|---|---|
| Near ground yellow-green, far greener and browner | the near's sward (sprint 170) tints its ground; the far's ground is the palette's texture mean, its sward painted | `far/bake/palette*`, far shader `plants()` |
| Far meadow denser and flowerier than the near's | small plants stamped as whole-block voxels, a coarse voxel solid at a quarter full (`Stands::FILL`) | `far/land/stands*.cpp` |
| Texture stops at the edge | near blocks textured; far wear only a grain, faded by footprint | far shader, `far/grain.*` |
| Light changes at the edge | near: shadow map, AO, canopy map; far: horizon map, crown cover, tuned apart | `lighting.glsl` inputs either side |
| A square edge | the mask is map block columns, cut hard | `far/tiles/mask.*` |

Measured before changed, with `bun shots:pair` (sprint 168): each row's own number, noon and dusk, on the
developer's meadow world and a forest edge.

## 3. The far land's detail

- **One colour a voxel.** A level-k voxel is 2ᵏ blocks of its mean. A cell should carry its children's spread too,
  so a coarse voxel's surface varies at the scale of what it averages and reads as many blocks, not one.
- **Texture carried out.** The near's block textures reach as far as their texels are a pixel or more; the grain
  fades only past that, not sooner.
- **Levels step.** A tile's swap for its children is instant; blended (dither or morph over a few frames or a band
  of distance) so a level's change is never seen.
- **Plants a level finer than their land, crowns keeping their gaps** (sprint 168's leftovers), so a far wood is
  trees, not a carpet.
- **Colour kept.** No averaging a varied place into mud: the spread above, and kinds kept by pick, not mean.

## Plan

0. **The crowns' shadows** (1), and on the way: `far/view.cpp` back under the file limit (439 lines; its
   doubled `log.h`).
1. **The seam measured.** `shots:pair` at noon and dusk, the table's rows each a number.
2. **Ground and plants at the seam.** The sward's colour in the far ground; far small plants no denser than the
   near's; the edge blended rather than square.
3. **Light at the seam.** Far AO and canopy against the near's, until `shots:pair`'s light either side agrees.
4. **Far detail.** Spread within a voxel, texture out to its pixel, levels blended, plants a level finer.
5. **Checks.** `bun run test far`, `bun check:far`, `bun check:land --quick`, GPU and worker time against sprint
   166's; the developer's look in game at 2 px.

Far only: nothing here changes land, so no world code bump. A change to what a tile holds bumps `FAR_FORMAT`.

## Log

**16 Dec.**
- **0. The crowns' shadows.** `Cull::Look` splits `eye` (what details are picked by distance from: the camera, for
  both looks) from `centre` (what crowns are taken out to `range` from: the shadow map's centre, for the sun's), and
  gains `following`: the sun's look takes the eye's coarsening (`plants_cull` reads it from binding 11, `Follow`)
  rather than keeping its own budget. So each crown is cast as it's drawn, no finer than `SHADOW_LEAST`. Small plants'
  shadows reach `SHADOW_WHOLE` from the eye now, not from the centre. Shader checked with `glslangValidator`; no
  suite runs the cull (it needs a GPU): the developer's look in game is the check.
- `far/view.cpp` 439 → 382 lines: placing and culling the tiles is `far/placed.*` (`inSight`); its doubled `log.h`
  gone. Far tests 10/10.
- **The crowns ~50 m off weren't shadowed: their twigs showed.** The developer's look after the shadow fix: still
  striped. Reproduced headless with the developer's settings (`viewing_range` 80, `fov` 101, `voxel_pixels` 2,
  `far_smooth`; Cedar Grove's copy): the striped crowns were near ones (untinted by `far_view_debug_levels`), at the
  coarse grains past ~50 m, their faces bark-grey. `Builder::coarsened` gave a coarse cell its highest-ranked fine part,
  and a branch outranks a leaf, so every coarse cell a twig passed through was bark: grey columns through the crown,
  read as shade. Now a coarse cell shows what fills most of it, each part by `PartInfo::shows` (bloom and fruit 2,
  the rest 1), then rank. The far view's crowns are coarsened the same way: `FAR_FORMAT` 9, TestFarFormat re-pinned.
  Before and after: `.output/look/crowns-before-after.png`. Flora and far tests green (16 modules). The shadow change
  stays: a real mismatch, just not this one.
