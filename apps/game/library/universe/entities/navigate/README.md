# navigate

How a body finds its way on foot: what it's seen of the ground, a way over that ground, and the keys that walk it.
Pure: it sees cells, never the engine's map, and presses keys, never moves anything itself.

```
Sight → Memory → plan::route → Journey → Walker → Keys
```

| | |
|---|---|
| `Cell` | A node as a body on foot meets it: where it's solid, its sides, and what it is (water, a ladder, a door, harm, a grid's edge) |
| `Reader` | Cells for a chunk of ground, kept until it changes |
| `Sight` | What's looked at from an eye becomes known. Rock hides what's behind it |
| `Memory` | What's been seen, as it was then. `find` gives the nearest of a kind; `window` is a copy a plan can read on another thread |
| `moves` | From a place, everywhere one move gets to: walk, jump, drop, leap, climb, swim, door, haul. Each costs seconds. `standing.cpp` says where a body fits |
| `plan` | A* over those moves. Ground it hasn't seen is a guess, dearer than ground it has |
| `Far` | Over 40 nodes: which way to head, in tiles of 16, round what's been found shut |
| `Walker` | One route, step by step: running where it's clear, run-ups, slowing for edges, pulling up, letting go |
| `Journey` | From here to a goal. Asks for plans, hears the answers, and says how it ended |

`Able` is what a body can do (speeds, braking, jump, fall, whether it swims). The engine fills it from movement's own
constants (`src/engine/runtime/sim/machines/workshop/limits`), so tuning how a body moves tunes where it thinks it can go;
`tests/game/wayfinding.cpp` says what that made worse.

**Ground is walked as it lies.** A route's nodes are straightened wherever the ground between, followed by its slope, can
be walked, so a hillside is crossed by a straight line, not a node at a time. A step is `edged` only beside a fall that's
been seen: ground not seen yet isn't one. It runs where a straight's even enough not to trip on, and clear for 4 nodes.

## Who runs it

The game's headless body (`src/client/app/headless/skills`), and `tests/game/walked.*`, which drives the real mover with
no client. The engine makes the cells: `src/engine/runtime/sim/machines/workshop/footing`.

**The keys are presses as well as holds.** Space going down is what grabs an edge or pulls up from one, and Ctrl going
down is what lets go. Whoever drives a body has to pass both on (`Mover::pressJump`, `pressCrouch`): without them, one
that catches a ledge hangs there for good.

## Threads

It starts none. `Journey` never plans: it hands out an `Ask` and is told the `Route` later, so its owner can plan
wherever it likes. The headless body plans, looks and searches memory on one worker (`Knowledge`), in order.

## What it costs

`navigate_tests -tc='*planned in*'` prints it. A way across 64 nodes takes 6 to 7 ms. Finding there's none takes up to about
250 ms (72 000 places), so dear plans are asked for less often. A look is a few hundred rays a step.

## What's owed

- Steep, gullied land (`WAY_CODE=TF30.YQ`): it arrives about 7 times in 10, and a landing can hurt (15 nodes/s).
- Far: 2 km over real mountains isn't reached yet. It gets into pockets it can't climb out of, and it can't dig.
- Storm Isles' gorge (`WAY_CODE=TF30.dXo4ajlzZ3c.AwKAqoCAAWZAgICAgICAgICCVQ`): about half arrive. It gets down in, and can't get out.
- In a notch with no room to step back it can't jump up a node: against a wall, movement takes a jump's speed, and nothing
  steers it in the air. The plan doesn't know that; it tries, and goes another way.
- `Walker`'s distances (`WALL`, `CAREFUL`, `RUNWAY`) are its own, tuned to how a body moves today.
- Someone walking the land by sight explores one way at a time; it has no idea of where a way up is likely to be.
- The skills always ask for limits under Earth's gravity.
- A plan is remade from nothing each second: going on from the last one would be cheaper.

`WAY_CODE=<code> WAY_JOURNEYS=60 .output/bin/terraverse-world --source-file='*wayfinding.cpp' -tc='over real*'` walks another
land; `WAY_ONLY=<n> WAY_TRACE=1` traces one journey.
