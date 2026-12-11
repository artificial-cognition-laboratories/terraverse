# Sprint 159: light

**The aim:** the world reads as 3D. A face turned from the sun is darker than one facing it, shade is lit
by the sky (blue from above), creases and corners darken, and the ground under a tree is in its shadow. The
light comes from the planet: its star's colour through its air, its sky's own colour, so the Moon's shadows
are black and a red star's day is red without anyone writing a rule for either.

Today the world is lit as flat colour (screenshots, 10 Dec): the sand is the same brightness in the open
and under the canopy, a trunk's sides barely differ, and the far trees are as bright as the near ones.

## Found

| Seen | Why | Where |
|---|---|---|
| No shadow on the sand under trees, with shadows on | The sixteenth ground is drawn by `ground_march`, which never reads the shadow map. Only `nodes_shader` and `object_shader` do | `registry/shaders/ground_march` |
| A face's shade never changes with the sun | Shade by direction is baked at meshing as fixed factors (top 1.0, ±Z 0.84, ±X 0.67, bottom 0.45) whatever the sun is doing; `ground_march` copies them | `client/render/mesh/mesh.cpp` (`applyFacesShading`), `ground_march` |
| Shade is grey, the same as light, dimmer | One light, `dayLight`, a grey scale on the vertex colour; there's no sky term | every world shader |
| The lighting sum lives in five places, drifting | Each world shader (`nodes`, `object`, `ground_march`, `far_globe`, `volumetric_light`) does its own; GLSL here has no `#include`, so nothing can be shared | `client/render/shaders/shader.cpp` (`readShaderFile`) |
| Bright surfaces clip to flat colour | No tone curve (`tone_mapping` false); vertex light is `× 2.0` and clamped | `nodes_shader` vertex |
| A player's old config keeps shadows off | Settings that were saved off stay off when the default changes | `shared/platform/settings/defaultsettings.cpp` |

What's already ours to use: the real star's direction and strength reach the shadows
(`client/views/game/view/world_view.cpp`, `m_space->light()`); `library/space/air` computes the star's
light after the air (`transmittance`, `sunTint`) and the sky's radiance per view (`sky()`, `skyImage()`);
Luanti's vertex AO (`smooth_lighting`) and sky-light level (0–15, in the vertex colour) are in every block
mesh.

## Decisions

- **The look is not a setting.** Shading, sky light and AO have no toggle: they cost nothing, and off
  they look broken, not cheaper. They come from the planet's card, never from a per-body rule.
- **Quality is a setting.** Shadows keep their existing settings (size, distance, softness, update rate),
  under Low / Medium / High presets. Brightness is one slider (`exposure_compensation`).
- **Tuning values are ours.** AO strength, sky light's weight, the bounce colour and the tone curve are
  named constants in `lighting.glsl` while we tune, chosen by eye against the fixed captures.
- **Written, not ported.** The techniques are well known; references (techniques, not code): Íñigo
  Quílez's "Outdoors lighting" (sun, sky, bounce), 0fps's "Ambient occlusion for Minecraft-like worlds".
- **The contract starts here.** The inputs `lighting.glsl` takes are the first draft of what a future
  shader pack is given. Name them for what they are.

## Phases

0. **The capture.** A fixed scene rendered headless to PNG: a known code, place, camera and three times
   (dawn, noon, dusk), at the forest's edge (trees, sand, a slope, a far view). One command writes
   before/after side by side. Every later phase is judged on it, then in game.
1. **One lighting function.**
   - The shader loader resolves `#include "name.glsl"` from a shared folder (`registry/shaders/include/`),
     once, at load; a missing include fails loudly, naming the shader.
   - `lighting.glsl`: one function from (albedo, normal, sun direction and colour, sky colours, sky-light
     level, AO, shadow) to lit colour. Every world shader calls it: blocks, objects, the ground, plants, the
     far view.
   - Shadow lookup moves into the include too, so `ground_march` gets shadows. Its cost measured with the
     march pass's GPU timers; if soft shadows cost on the ground, the ground takes a hard lookup.
   - **Done when** the captures are pixel-close to before (same maths, one place), except the ground now
     shadowed.
2. **Shade by direction.**
   - The baked face factors come out of the meshers (`applyFacesShading`, `ground_march`'s copy, the far
     view's), and the shader computes how directly each face meets the star, from the real direction.
   - Night and a star below the horizon: the direct term goes to zero, the sky term carries the light.
3. **Sky light.**
   - Each frame the client reduces the sky from `library/space/air` to two colours: from above (the sky's
     mean over the upper hemisphere) and from below (the ground's bounce, from the ground under the eye).
     Uniforms, computed on the CPU, cached by sun height.
   - The sun's colour is the star's light after the air (`sunTint`), not a grey `dayLight`.
   - The sky term is scaled by the sky-light level the meshes already carry, so dense cover is darker.
   - A body with no air (`Medium::none()`) has no sky term: black shadows, by what it is.
4. **AO, one strength everywhere.** The blocks' vertex AO, the ground's matching darkening and the far
   view's, tuned to one strength, applied to the sky term only (direct sun isn't occluded by a crease the
   same way).
5. **Tone mapping and exposure.**
   - A tone curve on by default (ACES-like, chosen on the captures); the `× 2.0` and clamp in the vertex
     shader go.
   - `exposure_compensation` as the brightness slider in the options.
   - Shadows default on, under the quality presets; old configs that saved them off move to the preset.
6. **Seen in game**, dawn to dusk, in the forest, open sand, a cave mouth, and a body with no air (the
   Moon), and its frame time measured against before.

## Not doing

Screen-space AO, real global illumination (bounce beyond the one ground colour), reflections, bloom,
volumetric light, colour grading, shader packs or the registry side. A texture or palette pass is separate.

## Checks

- The capture, each phase.
- `bun check:wiki` (scenes draw through these shaders), `check:far`, the engine modules, and a headless boot
  (every shader compiles).
- Frame time at the capture's views, before and after (`perf:boot`'s samples).

## Log

**10 Dec.** Phases 0–3 built, 5 tried, 4 and 6 open.

- **Capture:** `bun shots:look [label]` (`tests/checks/look`, `views/game/shots`): five views at three times, a sheet,
  and before|after beside it. `CONF="key = value; …"` adds settings for one run (a feature off, to bisect).
  The baseline is `.output/look/before`. The camera's place still drifts between some runs (the land under the
  spawn arrives at different times), so compare views that match.
- **One lighting function:** `registry/shaders/include/` (`lighting`, `shadow_uniforms`, `shadow_place`,
  `shadow_map`), resolved by `render/shaders/includes.cpp` at load. A missing include or an include loop throws,
  naming the shader. Nodes, objects, the marched ground and the far view all call `lightOn`. The ground takes the
  shadow map now: its light moved to `texture4` (`MATERIAL_MAX_TEXTURES` 5, a `Terraverse:` mark in irr).
- **Shade by direction:** `applyFacesShading` is gone from the mesher (9 call sites) and `mesh.cpp`. The far
  view's `SHADE` table and the ground's `shaded()` are gone too. Faces meet the real star.
- **Sky light:** `air::skyImage` integrates the upper hemisphere (`above`). The `Sky` hands
  `Daylight{way, sun, sky}` to `DaylightUniforms` (`render/shaders/daylight.h`), which game and headless add
  beside the world's uniforms. The sun is `sunTint × risen × through × brightness`. Measured: noon sun ≈ 0.97,
  sky ≈ (0.45, 0.52, 0.62); dusk at 3° sun 0.09, sky ≈ 0.3. The first frame, before the sky's first image, has
  sky 0 (harmless).
- **Adaptation on the light, not the screen:** auto exposure keys on the bright dusk sky and left the land
  black, and exposure +0.5 is only ×1.4. So `lightOn` lifts natural light by √(noon/now), capped at 2.5×,
  and lamps aren't adapted. Dusk now reads warm and dim, noon unchanged.
- **Phase 4 not done:** applying AO to the sky term only would let direct sun into caves under marched ground,
  which doesn't cast into the shadow map. That needs the ground casting first.
- **Phase 5 not decided:** tone mapping and auto exposure look strong at noon in the capture (`.output/look/auto`).
  Defaults are left unchanged until seen in game.
- **Known limits:** marched ground doesn't cast shadows, so hills don't shadow valleys. `COLORED_SHADOWS`
  colour is dropped (only its visibility is used). The `f_timeofday` shadow-strength ramps and
  `shadow_tint` are no longer read. PLAIN object materials are now lit. The thin water layer
  (`liquid_shader`, `world/sim/water`) still lights by the old day/night light. Under shadows, seabed seen
  through it takes the tree shadows, so a dark patch shows on the water at noon.
- **Checks:** build; `check:wiki` 71/71; engine modules 109/109 (2 skipped by job). `check:far` fails "no trees on
  either side", a generation check this sprint doesn't touch (trees are mid-rework in the tree); not re-run on a
  clean tree.

**10 Dec, later: the frame rate.**
- **Finding:** an in-game report showed the GPU at about 38 ms a frame, 24 ms of it the marched ground, on every
  frame, not as spikes. Shadows (0.2 ms) and this sprint's lighting were not the cause: shadows on against off, and
  the old march shader against the new, measured the same. With `ground_march = false` the GPU frame was 10 to 13 ms.
- **Cause:** each block's box spans its lowest to highest ground. On a slope a ray enters at the crest's height and
  walks down a sixteenth column at a time, often 64 to 200 steps a pixel (a heat map showed it). Each step reads about
  six texels (choosing the level, then the geomorph).
- **Fix:** a max map, 16×16 texels in the heights texture's free corner (`NODE_MOST_AT`): each node's highest top
  across every level. A ray passing above a node crosses it in one step, then reads the last skipped column so the
  riser shading stays exact. The ground went from 14 to 33 ms to 2 to 8 ms (GPU median, headless, vsync off), and the
  pictures are unchanged.
- **Tried and dropped:** drawing boxes front to back on their near faces, with conservative depth
  (`depth_greater`), so early depth testing could drop hidden ground. It made no measurable difference before or after
  the skip, so it isn't kept.
- **Capture:** `bun shots:look` now writes a perf report of the held views (`look_report`, `look_hold`; `HOLD=`, 4 s by
  default) and prints medians from `frames.jsonl`: GPU per part, and boxes drawn. Means are swamped by frames still
  loading. The GPU's clock moves (600 to 1350 MHz at 99% busy), so compare runs side by side, several each.
  `perf_report::write` takes a `since`.
- **Still open:** the far view is 4 to 11 ms of GPU. Spikes: "Plants bend" (60 to 113 ms, 65 frames) and
  "Far view: mask, textures" (about 100 ms, 14 frames) in the in-game report.

**10 Dec, hills.** Patches on smooth hills were the risers: gentle steps kept 35% of a wall's facing (`ground_steps`),
and since the sun lights by facing, a riser toward it read bright and one away dark. Whether a step counts also
depends on its size on screen, so the bands moved with distance. Block seams were checked (block edges drawn over the
normals) and are smooth. The `ground_steps` default is now 0 (the slider stays). Steps of 2/16 or more still light as
walls where they're big enough to see, which is meant.

**10 Dec, phase 4: occlusion.**
- **Found:** leaves already stop sunlight (no `sunlight_propagates`), so the light level falls a level a node under a
  canopy, into a crown and into creases. But the light curve, made for lamps, keeps 14 at 92% and 13 at 84%, so
  that shade read as open ground. Trees are drawn by `views/game/plants`, which gives the whole plant one light
  (the brightest of a few nodes up it), so a crown was one colour.
- **Sky falloff:** `encode_light` squares the day bank (14 → 84%, 13 → 70%, 12 → 59%). Every path that encodes light
  goes through it (blocks, the marched ground, plants, objects); the night bank (lamps) is untouched. It's on the light
  before the tile colour is multiplied in. A first try in `lightOn` squared the vertex colour, which carries tile and
  plant colours, so it was moved.
- **Crowns:** `flora::mesh::shade` (`library/life/flora/derive/shade.*`) gives each quad corner a `shade`: the plant's
  own cells over it, 2 blocks up across a 3×3 spread half a block apart, as light let through
  (e^(−1.2 a block), no darker than 0.35), counted in a coarse dense grid of running column totals. The catalogue
  multiplies it into the vertex colour. Test: `TestFloraShade` (a 2-block cube: top 1, underside at the darkest,
  sides brighter at the top). Cost: plant meshing 15 to 20% longer (`BenchFloraMesh`: 7.7 → 9.0 s at grain 16,
  1.75 → 2.1 s at 8, 0.82 → 1.0 s at 4); a first version on sorted columns was 10× and was replaced.
- **Not done:** fine crease darkening in crowns (merged faces would need occlusion in their merge key, which
  multiplies quads); stronger corner occlusion than the squared curve now gives blocks.
- **Checks:** engine modules 110/110 (2 skipped by job), `check:wiki` 71/71. Captures from this spot are unreliable
  for trees: near plants load late, and the other session's land changes show.
