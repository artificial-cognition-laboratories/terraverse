# Sprint 209: getting there

The first of the agents arc (`arc-agents.md`): an agent that can get anywhere, and knows only what it may.

**The test.** Told "go to the far side of that hill", it goes: round the lake, up the bank, through the door, and says
plainly why when it can't. The same agent under `raw` isn't told a skill exists.

## Decisions

- **The planner reads what the feet meet.** Its cells come from `GroundSnapshot::parts`, the boxes and solids the player's
  physics is given, so a route and a foot can't disagree about the ground. Luanti's pathfinder (whole nodes, solid or not)
  is left to the creatures.
- **`library/universe/entities/navigate` is pure:** ground in, a route and keys out. No map, client or thread, so
  its courses are quick tests, and the wild test drives the real `Mover` over generated land faster than time passes.
- **What's seen is what rays from the eye met**, spread over the view a few hundred at a time, against cells, on the
  body's own worker. A step of the body pays only for copying a block.
- **Memory is as it was last seen.** A block taken away behind it is still there to it, till it looks.
- **Unknown ground is walkable, at a price.** It sets off, sees more, and plans again.
- **Far is the same rule, coarser:** tiles of 16 m, priced by what crossing them cost or turned out to.
- **Skills cross to the model's code by a socket** the body module holds: an axon tool runs in another process.

## Phases

0. **Foundations.** `Senses` a leaf a sense; skills their own module, not `Headless`'s.
1. **The fit,** lease → axond → terra → body. Vision only when asked; `/position` not in `raw`; truth sent.
2. **Skills,** request to result in both repos. `lookAt`, `stop`.
3. **Seen.** `look`, `find`, `entities`, `self`.
4. **Paths.** Courses, one an edge case.
5. **Going.** `goTo`, `follow`.
6. **Far.** 2 km.
7. **The site's docs.**

## Measures

- A thousand seeded journeys on generated land: at least 95% of those that can be made are, no death by its own route,
  none without a result.
- 64 m planned in under 5 ms. Under 1 ms added to a body's step. Ten bodies at once.

## Built

- **The fit,** end to end: `?fit=` or `AXON_FIT` → axond's lease → terra (`terra/body/fit`: `raw`, `guided`, `symbolic`,
  `full`) → the body's `--fit`. `robot` is refused till there's depth and odometry. Truth goes to the record.
- **Skills:** self, look, find, entities, goTo, follow, lookAt, stop. In an axon agent's code, the `body` tools.
- **navigate,** and cells from the engine's own ground. Its README says how it goes together and what's owed.
- **The site:** `docs/agents`, five pages.

**Found by driving the whole chain** (terra's world contract, a body, the bridge), which no test did: a body with no
window never sent the *presses* of Space and Ctrl, so one that caught a ledge hung there for good; a crevice between faces too steep to stand on held a body, or a player,
falling for ever on the spot (now it's footing: `World::Impl::wedge`); readings came at half
their rate; a body under water with no route sank. All fixed, each but the rates with a test.

| Measure | Wanted | Got |
|---|---|---|
| Journeys that can be made, made | 95% of 1000 | 25 of 25 on a plain, 35 of 36 on hills, 12 of 17 in `TF30.YQ`'s gullies (its hardest landing 15.4 nodes/s: it hurts). The thousand wasn't run |
| 64 m planned | 5 ms | 6 to 7 ms; no way at all, up to 250 ms |
| Added to a body's step | 1 ms | 0.9 ms going (7.6% of a core against 2.1% standing) |
| 2 km | there | Not yet: two tries on real land ended in `no_way`, after about 360 m (a pocket among rock spires) and 1 km. 300 m over flat ground, round a wall 80 long, arrives |
| Ten bodies | at once | Four, each at full pace. About 580 MB each, so ten needs a bigger machine |
