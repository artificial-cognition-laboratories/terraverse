# Sprint 180: the terragen lab as a bench

The terragen lab (sprint 172) showed six knobs over a whole planet. The land is noisy, its mountains are
the wrong scale, and its subtle shaping bugs can't be found that way: what shapes the land was in
constants, and what's wrong with it lives at 10 m to 10 km, far below what a whole planet shows. This
sprint makes the lab the place the generator is tuned: every shaping constant a knob, the land seen
at each step of the pipeline, and close enough to judge.

## Phase 1: the pipeline and its knobs (done)

- `tuning.json`'s groups are the generator's stages, in the order it runs them:
  plates (history.cpp) → erosion (wear.cpp) → water → gullies (amplify.cpp) → folds (relief.cpp) → detail.
  26 knobs, up from 6: collision and arc uplift, how far a collision reaches, the highest crust, how
  fast uplift fades; erodibility, uplift against wear, creep, deposition, rebound, rounds; the
  gullies' depth, fall by octave, steepest side, shortest hillside; fold ridges' heights and face;
  the detail's octave persistence. Every value is unchanged: goldens hold.
- `historyKept` is keyed by the grid tier's tuning too (it was keyed by the code alone, so a plates
  knob would have shown a stale history).
- `Amplifier` takes `Opts` (it had six positional parameters, and needed a seventh).
- The page's left side is `Pipeline.vue`: a row per stage (its number, tier, edited count), one open,
  its knobs dense (reasons on hover). `KnobList.vue` is gone; the kit's `Knob` has `dense`.

Known: `detail.persistence` is the octaves' falloff and `detail.slope` the range's, though real land
makes one the other (2^−slope). Kept apart so the goldens hold; joining them is a tuning decision,
made in the lab, and rides the TF bump.

## Phase 2: each land stage on its own

The column's height is a sum of parts: the grid's smooth surface, the gullies, the landforms, the
detail, folds, volcanic, craters, streams, rivers. A `Parts` mask on `World` (none by default, so
nothing else changes) leaves out what's off, and the lab gets a row of toggles: solo a part, or the
pipeline up to it. The far bake and the planetarium both read through `World`, so they show it.

## Phase 3: close enough to judge

- **Patch**: a click on the planet opens a shaded heightmap of the land there, 1 to 64 km across,
  drawn by the engine in a box the page lays out (as faunagen's views are), the world tier made again
  in 0.1 to 0.2 s. A and B side by side.
- **Profile**: a line dragged over the patch; its cross-section, each part's height stacked in colour.
- **Spectrum**: the patch's roughness against wavelength (a log-log line, real land's 0.8 slope
  drawn under it). "Too noisy" becomes a number a knob moves.

## Phase 4: the grid's steps

`grid.cpp` keeps each step's heights (the grid is 64 002 cells: a copy is 256 KB) when the lab asks:
the bare sphere, the plates, the history's raw uplift, after the coasts, after erosion, the water.
A scrubber on the planet's panel shows the planet as it stood after that step.

## Then

The rest of the constants worth tuning (`land/detail.h`'s coasts, dunes, karst, meanders;
`past.cpp`'s terranes) join as the stages that use them are tuned. A saved change is a generator
change: the goldens move, and it rides one TF bump, late in the sprint.
