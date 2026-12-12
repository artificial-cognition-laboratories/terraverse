# Sprint 164: steady shadows, and the far view's insets

The light looks right standing still (sprints 159–162). Moving, it doesn't: walking through a wood the ground
flashes sunlit for a few frames, as if the trees weren't there, and turning, the shadows change darkness once.

## Plan

1. **See it.** `bun shots:look` moving: carried along a view and turned, a picture every few frames
   (`FRAMES`, `WALK`, `TURN`, `EVERY`), and another world's size (`ATLAS`, `META`).
2. **The flash.** Find what's shown in the frames the shadows go.
3. **The turn.** The same, turning.
7. **What the GPU spends.** The developer's GPU frame 38 ms after 6: far view 19, marched ground 12.
6. **Slower the longer you play.** Fast at spawn, then low fps after a few minutes (the developer's trace
   perf-1796990087: 22 fps, "meshes to upload" 8820, frees of one old mesh 80-300 ms).
5. **Land that won't mesh.** Running about, a patch round the player stays the far view's blocky land for a minute,
   meshed in front and behind, then all at once.
4. **The far view's insets.** A coarse far tile standing in for land, drawn as a floating slab or a tower over land
   the near world has (seen from the ground while its blocks come in). Keep stand-ins where there's no land yet.

## Log

**11 Dec.**
- **1.** `Shots::Opts::moving` (the engine's `look_frames`, `look_walk`, `look_turn`, `look_every`): a picture every
  `every` frames, moved a 60th of a second's worth a frame however long it took (a picture's frame is slow, and moved
  by its time it jumped; a picture every frame came out black by turns). The look's world takes another size (`ATLAS`,
  `META`: the developer's 100k planet).
- **2.** Walking from where it stood (lifted 8, turned), the crowns' shadows were gone for 12 pictures (26 frames),
  then all came at once (the picture's mean brightness: 104 → 95). Drawn whole every frame (`shadow_update_frames =
  1`) they were there from the first. So: Luanti draws the map's shadows over 16 frames into the next map and shows it
  only once it's whole, and the frustum moves (a node walked, 15° turned) only once the last is shown: what's shown
  is a cycle or two old. Two faults in it:
  - The next map's blocks were chosen round the frustum *shown* (`getPosition()`), not the one being drawn: round
    where the eye had been. Fixed (`future_frustum.position`): one cycle late, not two.
  - Even one cycle late, nothing near where the eye had gone was shaded, the crowns not even on themselves: the old
    map doesn't cover it as it should. Why isn't found (its centre's half its reach ahead of the old look, its
    camera point the old eye, the receivers given the same). Instead: a frustum that's moved is drawn whole at once
    (`DirectionalLight::takeMoved`, Luanti's own whole draw, as for the scene's origin moving), the cheap 16-frame
    redraw kept for a frustum that hasn't. From the first picture after the move the shadows are there (104 → 94
    gone).
- **3.** The same: a turn past 15° moves the frustum, and the new map was shown a cycle or two later, at once (the
  change in darkness). Now drawn whole on the turn.
- Cost: drawing the map's shadows whole every frame was +0.8 ms CPU a frame (mean; spikes to 4 ms). Moved only, walking
  2 nodes/s and turning 20°/s for 6 s (twice): `Shadows: update` 0.65–0.79 ms a frame (0.62 standing), but 2–3 frames a
  walk 10–20 ms over in the map's whole draw. Open: draw a moved frustum's map over a few frames (4?) shown at once,
  if those hitches show.
- Engine modules 110/110 (2 skipped by job). Not seen in game.
- **4.** How an inset gets over the near world's land: `Choice` builds no finest tile where the near world has every
  column of it (`Mask::covers`, sprint 147), but a column counted as had with any block; one of its blocks still
  waiting for its mesh, or not sent yet between two that are, isn't in the mask's bits, so whatever's drawn there
  shows, and where the tile's partly covered that's a coarse stand-in over the whole hole, its cells' heights a mean
  over dozens of blocks: in one block's band of the column, a slab with clipped pillars (the developer's pictures).
  Now:
  - A column covers only whole: its blocks unbroken from lowest to highest, none waiting (`Coverage::wait`, from the
    draw list's in-range blocks with no mesh; `nearby::whole`). Where it isn't, the finest tile is built and fills
    the gap at the near world's own shape.
  - A coarse tile (`farCell > 1`) is never drawn in a column the near world has, at any height (`far_globe_shader`;
    `far_view_debug_mask` paints it cyan). Where the near world has nothing of a column it stands in as before.
  - `mask.cpp`'s loose functions were four with `whole`: the bag `nearby`.
  Engine modules 110/110.
  - **Not enough (the developer, in game: still frames and slabs against the sky).** Reproduced on a copy of their
    world (the look's new `WORLD=`, the player where they stood): 3 s in, a ceiling over the whole sky, level 7
    (128-block cells), darkened (a stand-in) or not (drawn whole: nothing finer under it ready at all, `Choice`'s
    keep_fine). Kept coarse tiles load first, and near the eye the levels between 0 and 7 are never built, so the
    stand-in for a missing finest tile is that coarse; its cell's height a hillside's mean, tens of blocks over the eye.
    Out of the near world's columns, so the mask's rule never reached it.
  - Now any coarse tile's boxes (`farCell > 1`) are pressed down near the eye (`far_globe_shader` vertex: CLOSE 2
    cells no higher than the eye, then rising GRADE 0.2 a block off). Chosen as it should be, a coarse tile is
    thousands of blocks off and never reaches the cap; only stand-ins and tiles drawn for want of finer ones do. Seen:
    the ceiling gone, the coarse band over the horizon down to it (shots gv5 against gw5, the cap off).
  - Seen alongside, not this: level-0 far boxes drawn black in places 5 s in (there with the cap off too).
  Not seen in game.
- **5.** Not the server, not the mesh threads: a straight pass (`pass.sh`, land sent whole as to a local game) never
  left a block under the body unmeshed. Flown in a slow curve (look: `FRAMES=60 WALK=10 TURN=5 EVERY=60`, a fresh copy
  of the developer's world), the far view's red came up under the player from 30 s on, and the counters said why:
  "meshes to upload" climbed 229 → 958. Made meshes went to the card first in, first out within the frame's slack
  (`MeshUploads`, sprint 133), every remesh of a block another whole mesh in the line, so one under the player waited
  behind hundreds of far and outdated ones: made, never drawn, then shown at once. Its ack waited with it, and the
  server sends no more while too many aren't acked.
  Now `MeshUploads` sends nearest the camera first (urgent, a dig, before any; one partly sent finished first) and
  keeps one a place: a block made again before its last was handed on keeps the newest, the older's acks carried
  over, its mesh let go of through `RetiredMeshes`. Flown again: red under the player only at the view's edge, now and
  then; the backlog still ~700, all far. Engine modules 110/110. Not seen in game.
  Open: the backlog's the frame's slack (headless, software-ish GPU here); far meshes moving on and on wait longest,
  the far view standing in.
- **6.** Three things, the first of them 5's own:
  - Nearest first, a mesh left behind was never sent: thousands queued, each holding its blocks. Now one past the
    map's range (+2 blocks) is handed on unsent; its ground's textures are made when it's first drawn
    (`MapBlockMesh::ground`, `hasGround` for the GPU blocks' choice). 4 min flown: 7966 waiting → 57, loaded blocks
    steady.
  - Freeing one old mesh 10-80 ms, whatever its size: `glDeleteTextures` on the marched ground's three textures
    stalled the driver 2-19 ms each (NVIDIA; timed apart from the driver's lookup, microseconds). Now `march::Pool`
    (the map's, a share in each `Drawn`) keeps them and writes the next block's over them (`writeRows`); a kind's
    kept past 2048 are deleted. Freeing old meshes 1.1-9 ms a frame → 0.09.
  - The far view's mask textures were remade at every size the near world's region took, so every few frames
    moving: up to 52 ms. Now each face's are MOST (256) a side, made once; the shader scales by MASK_TEXELS.
    Mask's worst 52 → 4.6 ms.
  - Irrlicht's texture list by name in a multimap (`CNullDriver::Textures`): it re-sorted the whole array at the
    first look after an add. Not the stall (2-3 thousand textures), but no worse and no sort.
  4 min flown, last 20 s: fps 35-36 (GPU-bound here, the far view ~9 ms of it); main thread's mesh work ~2 ms. Engine
  modules 110/110. Not seen in game.
  Open: the developer's GPU frame was 43 ms (marched ground 18, far view 19): what's left of their low fps is the
  card's, to measure next. Plants' bend/update hitches 100-140 ms in their trace. Bare crowns in a wood just come in
  (their picture after 5): crowns not drawn yet.
- **7.** The marched ground wrote its depth unannounced, so no pixel of a block's box was depth-tested before its
  march: one under a trunk or leaves marched all the same. Now `march::Pass` draws a box from outside by its front
  faces with `layout(depth_greater)` (GL_ARB_conservative_depth, enabled in every shader's header where the driver
  has it; ground_march's MARCH_FROM_OUTSIDE), nearest first; a box the eye's in or within a block of, from inside as
  before. A/B on the developer's spot (open hillside, little in front): 6.4 against 7.6 ms. Shadows are ~1 ms of it.
  The far view's cost is vertices: a tile's 32 × 32 cells, each a top, four walls and four skirts (36 vertices,
  ~10 fetches each) stood up in the vertex shader whether any of it's there, every tile in the view, hidden behind
  the near world or not. So it goes by tiles, ~7 us each, and the tiles by far_detail_hold (the developer's 75, past
  Ultra's 30; voxel_pixels 2): after 90 s on their spot, 8440 tiles 61 ms, at 30 4676 tiles 38 ms, at 0 1284
  tiles 11 ms. Its "slower after a few minutes" is that too: the fine tiles arriving.
  Now each tile lists the faces it has (`Boxes::faces`: a top, a wall where the neighbour's lower, a skirt at its
  edge), ordered by block, as rows of its shape; one buffer of slots is drawn up to its count, and the shader
  reads each slot's face (faceVertex). Same pictures (view 0 pixel for pixel; the rest within the old build's own
  run-to-run spread). Far land on the GPU: hold 75 55 → 22 ms, hold 30 38 → 11.6 ms; GPU frame at 75 76 → 37 ms.
  What's left is the CPU: ~2.1 us a tile to draw (a material, its uniforms, a call), 20 ms at 9200 tiles, before
  and after (hidden behind the GPU till now). Next: fewer calls (tiles batched), or fewer tiles for the same look.
