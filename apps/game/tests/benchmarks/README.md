# Benchmarks

How fast each system runs on a fixed input, held to a budget that only tightens. Perf work ends with
`bun perf --update`, so what it won is kept: a later change that costs it back fails `bun perf`.

## The target

**90 fps at 2560×1440 with good settings, on the reference machine** (a mid-range PC: i7-9700K, 8 cores;
RTX 2080 Ti; set 2026-12-21, when it ran ~60 fps at 1080p), **at the reference settings**: the
developer's own (as of 2026-12-23, `tests/checks/lib/scenario.ts`'s REFERENCE): `voxel_pixels = 3`,
`far_voxel_pixels = 3`, `far_smooth = false`, `viewing_range = 100`, `far_view_max = 2000`, `far_detail_hold = 40`,
`antialiasing = fsaa`, `fov = 90`. `bun perf:frames` measures two places at them, still then moving: `open` (TF30's
spawn, the sea and its coast) and `forest` (under the trees of a 50 000-block world); `PLACES=`, `SETTINGS=`. Its table
counts each part's triangles, fragments and kept samples (gputime's `Count::Pipeline`), the waste where GPU
times can't be trusted (a throttling card). That is **11.1 ms a frame**, on the main thread
and the GPU each, at p99 and not just on average. Every system's budget is a share of it:

| Where | Budget a frame | Notes |
|---|---|---|
| Main thread, all of it | 11.1 ms | p99; the frame cap and vsync aside |
| Far view, main thread (update + render) | 2 ms | was ~19 ms in world (2026-12-17's report) |
| Near world draw | 3 ms | |
| Everything else on the main thread | 6 ms | client step, UI, physics, the page |
| GPU | 11.1 ms | at 1440p |

Work off the main thread (tile building, meshing, generation) has no frame budget, but it shares 8 cores:
what it costs shows up as late land and as a preempted main thread, so it's held to its own benchmarks.

```bash
bun perf                      # build, run every benchmark, compare with budgets.json (exit 1 when one's over)
bun perf flora ground         # those whose BENCH name holds one of the words
bun perf --update             # then tighten each budget to what was measured (new ones are set; none loosen)
bun perf --update --allow-regression "why"   # loosen too, when a cost is worth it: the reason goes in the commit
bun perf --no-build           # the binaries as they are
```

## What's measured

nanobench (`library/vendors/nanobench`, MIT) runs each measure after a warm-up, as many times as a stable
median needs, and reads the CPU's own counters where the machine lets a process (Linux):

| Measure | Holds | Why |
|---|---|---|
| instructions a unit | the budget, to 1% | the machine's other work (builds, agents) barely moves it, so it's what catches a regression |
| ms a unit, the median | the budget, with 25% headroom | what a player feels; it moves with load, so it's checked loosely |
| spread | nothing | the median's own error: a result over ~5% wasn't measured well (a busy machine, too few runs) |

A budget is set from a measure plus headroom (instructions 3%, time 25%), so a budget only fails on a real
change, not the noise. Run on a quiet machine before `--update`: a budget set while a build runs is loose.

Every run is appended to `.output/perf/history.jsonl` with its commit, for what changed when.

## Where they are

| Folder | Built into | For |
|---|---|---|
| `engine/` | `terraverse-bench` (the engine alone) | `src/engine`'s systems: the map, lighting, matter in the world |
| `library/` | `terraverse-bench` | a pure library: terragen, floragen, physics |
| `client/` | the game binary (`--run-game-tests`) | what draws: meshing, the far view |

A file is found by its name (`bench_<system>.cpp`). An `engine/` or `library/` benchmark including the client,
the server or what draws fails the configure: it belongs in `client/`.

## Writing one

```cpp
#include "tests/benchmarks/perf.h"

BENCH("ground: a block a slope runs diagonally across")   // a doctest case, skipped unless asked
{
	const auto data = slope();                             // the input, made once: never inside what's timed
	perf::measure("ground.mesh.slope", [&] {               // the key: system.what.case, unique, kept in budgets.json
		perf::keep(mesh(data));                            // keep what it computes, or the compiler may drop the work
	}, { .unit = "block" });
}
```

- **A fixed input.** A world code, a fixed seed, a scene built in code: the same work every run, on every
  machine. Never the time, a random device or the machine's config.
- **One thing a measure.** The work a player waits on, at the size they meet it (a block, a tile, a plant):
  `.batch` counts how many a run does, so the result is per one.
- **Slow runs** (a second or more) take `.epochs = 3`; very fast ones (well under a microsecond) put a loop
  inside and count it in `.batch`.
- **Check it did the work** (`CHECK(vertices > 0)`): a benchmark of nothing is fast.
- **Keys are kept.** Renaming one drops its budget; say so in the commit.
