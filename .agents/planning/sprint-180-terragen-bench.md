# Sprint 180: the terragen lab as a bench

The land is noisy and its mountains don't form: some peaks, but mostly ground no higher than the grid's
smoothed cells, roughened. The parts are there (plates, stream-power erosion, the column's gullies,
streams, folds, landforms, detail); what's wrong is in how they add up at the scales a range lives at,
10 m to 50 km. That's refinement, and refinement is only as fast as the tool. This sprint makes the
lab's planet viewer the place the generator is seen and tuned: every stage visible, close enough to read a
valley, a knob changing the land in view while you look at it.

## What we think is wrong (to be seen, then fixed)

1. **Nothing below a grid cell raises a peak.** The grid's height is a cell's mean, smoothed by a
   Wendland kernel; streams, gullies and rivers only cut below it; detail is ± noise. Ridges sit at the
   smoothed mean, valleys under it. Real ranges keep the mean with summits above it.
2. **Mountain form falls between scales.** On a 16k world a cell is ~36 blocks and detail noise has the
   ranges' own wavelength; folds need cells of 256 blocks. On big worlds everything from 1 to 50 km is
   below the grid, where only carving and noise act.
3. **Roughness isn't tied to relief**: plains and ranges are equally noisy.

The missing piece is erosion below the grid's cells (stream power on an uplift field, in seeded tiles:
Cordonnier et al. 2016). The rest is refinement: carving that keeps the mean, detail by relief, a kernel
that keeps summits, one scale rule. Each is decided in the lab, against the views below.

## Done before this sprint (phase 1)

`tuning.json`'s groups are the generator's stages in order: plates → erosion → water → gullies → folds →
detail, 26 knobs. `historyKept` is keyed by the grid tier's tuning. `Pipeline.vue` lists them.

## The lab's world

The lab opens on a 157 088-block world (size 2): a cell ~350 blocks, room below it for valleys and
ridges, folds possible. The continents read well already; it's the land's shape we're after.

## Step 1: see the land

- **A terrain camera.** Far out it orbits as now; low down it tilts toward the horizon (as Google Earth
  does), and can be tilted and turned by hand (right drag), so a range is seen across, not from above.
- **A sun the lab sets**: its bearing and height over the land, apart from the time of day, raked across
  a range at will; no night side while tuning.
- **Shadows**: the land in view casts them (a shadow map from the lab's sun).
- **Height exaggeration**, ×1 to ×5, in the drawing only (the land's heights are unchanged).
- **Holes shown as holes**: what isn't drawn shows magenta, never space's black (the slits seen in the
  lab's close views, 17 Dec, are found and fixed).

## Step 2: read each stage

- **Colour modes**: natural; height (a ramp and contours); slope; curvature; water (drainage, rivers,
  lakes); a part's own share (+/−); A against B.
- **Part toggles**: a `Parts` mask on `World` leaves out what's off (smooth surface, gullies, streams,
  rivers, folds, landforms, detail, volcanic, craters): solo one, or the pipeline up to it. The far tiles
  read through `World`, so the viewer shows it.

## Step 3: ask the land why

- **Under the cursor**: height, each part's share, the grid cell, its setting and uplift.
- **A profile**: a line dragged over the land; its cross-section, each part's height stacked in colour.

## Step 4: come back to the same place

- **Saved views** per code (camera, sun, mode): the big range, a delta, a coast. Flip through them after
  a change.
- **A/B**: the saved tuning against the edited, on the same view; a difference mode in colour.

## Step 5: the grid's steps

`grid.cpp` keeps each step's heights when the lab asks (a 64 002-cell copy is 256 KB): the bare sphere,
the plates, raw uplift, coasts, each erosion round, the water. A scrubber shows the planet as it stood.
A grid knob reruns from its own stage (each stage's result kept by what it reads, as `historyKept`).

## How a change feels

- World-tier knobs (gullies, folds, detail, landforms, streams) remake the tiles in view: the camera
  stays, the old land stays until the new is there, the land looked at first.
- Grid-tier knobs rerun from the stage changed, in seconds; erosion seen round by round.
- Dragging a knob never queues: only the newest value is made.

## Then

The rest of the constants worth tuning (`land/detail.h`'s coasts, dunes, karst, meanders; `past.cpp`'s
terranes) join as their stages are tuned. A saved change is a generator change: goldens move, and it rides
one TF bump, late in a sprint.
