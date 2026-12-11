# Sprint 158: from Play to the horizon, as fast as the machine can

**The aim:** a player presses Play, and the whole view is there as soon as the machine can make it: the near
world meshed, and the far view drawn to the horizon. The time after joining is spent building the world, never
idling.

Sprint 157 took the mods' 27 s out of the boot. `bun perf:boot` now draws with the GPU (a headless sway; Xvfb
drew in software at 9 fps, and everything paced by the frame waited on that) and records each sample's frames,
each thread's time by zone, and the frame budget's pool and spending.

## Measured (warm, GPU, default world, ms since launch)

| | ms |
|---|---|
| In the world | 2 414 |
| Far view first drawn | 2 775 |
| Near land settled | 4 852 |
| Far view at the horizon | 5 049 |

What fills those 5 s:

| Seen | Why | Where |
|---|---|---|
| The far view held to about 25 tiles a second for 2 s after joining, every tile already on disk; then 1 000 in 0.8 s | The frame budget learns the rest of the frame "up at once, down gently", so each start-up hitch holds the pool near its 1 ms floor for about half a second. Far installs come last in the frame, and are also capped at 1.5 ms a frame of their own. The main thread is idle 60% of each frame | `client/world/frame/budget.cpp`, `views/game/far/tiles/budget.cpp` |
| The motion store: 0.76 s before the menu, every launch | 3.2 MB of JSON in 135 files, parsed by jsoncpp and the C++ stream float parser | `library/figure/motion.cpp`, `assets/motion` |
| Each block's look: 0.55 s on the main thread | Luanti's `fillNodeVisuals` decodes every block texture's PNG one at a time | `client/render/map/mesh/node_visuals.cpp` |
| Near land: 2.4 s after joining | Mesh making, mostly "ground heights" | later in this sprint, or the next |

## Phases

1. **The far view uses the frame.**
   - The frame budget's rest is the second heaviest of the last 16 frames. One hitch is forgotten, and frames
     that stay heavy are counted at once.
   - In a game, far installs are limited by the frame's slack, not their own 1.5 ms; the Planetarium keeps that
     cap.
   - Workers keep up with what's installed.
   - Measured, and checked in game for frame pacing (flying at speed too).
2. **The motion store baked to a binary.**
   - Staging (and the release) bakes `assets/motion`'s JSON into one binary file beside it, versioned, which the
     game reads.
   - The JSON stays the source: what `bun sweep:motion` writes, and what the motion tools read.
   - A stale or missing bake fails loudly in checks; at run time the game reads the binary only.
3. **Block looks decoded in parallel.**
   - The PNG decodes `fillNodeVisuals` needs run on workers, before the main thread composes and uploads.
4. **What's left**, measured again: near meshing, the sidecar's 0.25 s start, the environment's 0.16 s, and
   the cold start's 2.9 s planet grid (made once per code; it could start while the menu is still up).

## Log

- **10 Dec, phase 1.**
  - **The frame budget:** its "rest of the frame" is now the second heaviest of the last 16 frames (a new
    `TestFrameBudget` checks both cases). In a game, far installs take the frame's slack, not a 1.5 ms cap of
    their own.
  - **Result, warm on the GPU:** the far view reaches the horizon at 4.4–4.7 s instead of 5.0 s. It installs
    about 740 tiles a second from the moment the coarse planet is in, rather than 25 for two seconds. Near land
    settling (4.9–5.0 s) is now the long pole.
  - **The main thread is still idle 45% of each frame.** The frame aims for 60 fps with 2 ms spare, planning for
    its heavier frames, and near meshes take their share first. The rest is the budget working as designed.
  - **Not yet checked:** frame pacing in game (flying at speed above all).
  - **Found for phase 4:** near land waits on the server's sending, not on meshing. The mesh threads average 1.7
    busy of 6, and the machine uses 9 of its 17.6 core-seconds.
    - `GetNextBlocks` advances 1–2 shells per 90 ms step, and starts again from the nearest block still loading.
    - Each call spends up to 28 ms on the atlas lookup of a slot's blocks ("Send: slot's blocks").
    - Mesh asks are held for their neighbours, up to 1 158 at once.
  - **`perf:boot`:** the report now keeps the "Send: ", "Mesh asks: ", "Blocks: " and "Frame budget: "
    counters for each sample.

- **10 Dec, phase 2: the motion store is baked.**
  - `library/figure/baked.{h,cpp}` writes the catalogue's own values to `motion.bin`, with a head giving its
    version, joints and phases. Staging runs `terraverse --bake-motion` after the galaxy, and every release
    stages after it builds. The game reads only the bake; one missing, cut short or from another build is
    refused, saying to stage again.
  - `Catalogue::made` holds a bake to the same checks `parse` does. Discarding a variant in the motion debugger
    rewrites the staged bake too.
  - Tests: the bake reads back identical to the JSON; a bake cut short, another version, or none at all is
    refused.
  - **Result:** the motion store went from 739 ms to 1.8 ms before the menu.
- **10 Dec, phase 3: block looks.** The PNG decodes weren't the cost.
  - Of the 571–850 ms, 412 ms was the water's 32 animation frames. Each `strip.png^[verticalframe:32:i` copied
    the whole 512 × 16 384 strip (32 MB) into a base image, 13 ms a frame, before cutting out its frame.
  - `ImageSource::frameOf` now crops a plain image's frame straight from the image as read (cached once). A probe
    compared all 88 frames made in a boot against the usual way: byte-identical. Removed after.
  - Shaders built on first use are 224 ms of what's left (cold). `perf:boot` has zones for each block's
    textures, images made, GPU uploads and shaders, and marks for the four stages of `fillNodeVisuals`.
  - **Result:** content set-up went from 596 ms to 160 ms warm.
- **Where it stands (warm, GPU), since the sprint began:**

  | | Before | Now |
  |---|---|---|
  | In the world | 2.41 s | 1.37 s |
  | Far view at the horizon | 5.05 s | 3.51 s |
  | Near land settled | 4.85 s | 3.54 s |

  Cold (a new world, empty home): in the world 5.9 s → 4.5 s.
- **Checks:** engine modules 109/109 (2 skips citing their jobs), `test:hot`, `check:moves` 17/17,
  `TestFrameBudget`. Frame pacing in game is still to be seen.
- **10 Dec: the menu stays live while a world loads, and going back stops it.**
  - Input wasn't blocked by the main thread, which kept drawing and passing input on throughout. The page made
    the whole menu `inert` while entering, because the menu's verbs (`shell::Menu`) are gone for the length of
    a game.
  - Now:
    - `Entering` answers `entering.cancel`. The start-up loops (server, connecting, content), and the end of
      `createClient`, check it alongside Esc (`goingBack`).
    - The running stage reads "Going back".
    - The shell gives the page Esc while entering, and the planet the mouse the page leaves.
    - Back, Esc or leaving the screen (`MainMenu.go`) cancels, and the screen asked for opens once the menu is
      back.
    - Locked meanwhile: the create screen's controls, the world list, + New world, and the friends popover (its
      join is the menu's verb).
  - Checked headless:
    - A probe stopped the load at each stage (server, connect, prepare); each exit was clean.
    - Esc pressed into an Xvfb display mid-load (1.5, 2 and 2.5 s): the page sent `entering.cancel`, the player
      never joined, exit 0.
  - **In a new world, stopping takes about 3 s:** the server thread can't stop until the planet's grid is made.
- **10 Dec: a far-view crash at boot, fixed.**
  - `View::boxes` left texture layer 2 on the last tile's shape. A tile let go between frames (the second coarse
    planet lets go of many) left the material pointing at a freed texture, and the next frame's first
    `setMaterial` crashed in the texture cache (2 of 11 cold boots under Xvfb).
  - `render()` now clears layer 2 with the mask's two. The bug was latent since the boxes (sprint 146); this
    sprint's bigger far budget turned tiles over faster and made it likelier.
  - Result: 12 of 12 cold boots, no crash.
