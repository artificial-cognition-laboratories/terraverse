---
title: Skills
description: What a mind can ask its body to do by name. Looking, finding, going and following, and everything that can come of it.
---

# Skills

A skill is something the body knows how to do. The mind says what; the body works out how, and always answers with what
happened.

## Asking

An agent's code has one object, `body`:

```ts
await body.skills()                            // what this body can do, with each one's schemas
await body.do("goTo", { at: [12, 40, 3] })     // done when it ends: { state, result, error }

const id = await body.start("follow", { entity: 7 })   // carries on while you do something else
await body.status(id)                          // { state: "running", progress: { at, doing, left, took } }
await body.ended(id)                           // wait for it: the same answer `do` gives
await body.cancel(id)
```

`state` is `succeeded`, `failed` or `cancelled`. **A failure is an answer, not an exception**: `error` says why in a
sentence, and `result.outcome` is a code to branch on. If your code is stopped while it waits in `do`, the body stops
too.

One skill has the legs at a time. Asking for another lets go of the first, whose outcome is then `replaced`. Skills that
only look or remember run beside it.

## Knowing

### `self`

How the body is: its `name` in the world, `at`, `facing`, what it's doing (`is`), `health`, `breath`, what it's `holding`, and what it `has`.

### `look`

What's round it that it's seen.

| Argument | |
|---|---|
| `within` | Metres, 2 to 64. 24 unless said |

Answers with what it stands `on`, what it's `looking_at`, each kind of block `around` with its count and its nearest, and
the `entities` about.

### `find`

The nearest it knows of something, nearest first.

| Argument | |
|---|---|
| `what` | A block's name (`core:stone`), words of one (`oak log`), a tag (`tag:planks`), or a creature or item by name |
| `within` | Metres, up to 256. 128 unless said |
| `count` | How many, up to 24. 5 unless said |

```json
{
  "blocks": [{ "block": "core:oak_log", "at": [31, 12, 4], "away": 14.2, "way": "north-east" }],
  "entities": []
}
```

Empty lists mean it's seen none yet: go and look somewhere else. A name no block has fails with `unknown_name`, and
`like` holds the nearest names there are.

### `entities`

Every player, creature, dropped item and machine it knows of. Takes `within`, `kind` (`player`, `creature`, `item`,
`machine`, `block`, `thing`) and `name`. Each has an `entity` id, which `goTo`, `follow` and `lookAt` take, and
`seen_ago` in seconds if it's out of sight now.

## Going

### `goTo`

Go somewhere on foot. Give one of the first three.

| Argument | |
|---|---|
| `at` | `[x, y, z]`, or `[x, y]` for whatever height the ground is |
| `entity` | Someone or something, wherever it moves to |
| `what` | The nearest block of a kind it knows of, as `find` takes it |
| `within` | How near counts as there, 0.5 to 64 m |

It walks, jumps, pulls itself up two blocks, drops where it won't be hurt, leaps gaps, climbs ladders, opens doors and
gates, and swims. It keeps out of lava and slows down beside a fall. Left in deep water with nothing to do, it keeps
itself afloat.

It plans over what it's seen, treats what it hasn't as worth a try, and plans again as it sees more. So it can walk into
a dead end and come back out, as you would. A place up to 4 km off is gone to a stretch at a time,
though the further it is over rough land, the likelier it is to end in `no_way`: a few hundred metres at a time is surer.

### `follow`

Keep near an `entity` as it moves, `within` 1 to 32 m (3 unless said), until stopped or for some `seconds`.

### `lookAt`

Turn to face a place (`at`) or an `entity`.

### `stop`

Let go of whatever has the legs.

## How it ends

Going and following end in one of these, always with where the body is (`at`) and how long it took (`took`).

| Outcome | |
|---|---|
| `arrived`, `followed` | It did it |
| `no_way` | It looked at every way it could find and none gets there. `nearest` is as near as it could |
| `stuck` | There looked to be a way and it couldn't make it go |
| `gave_up` | It was still looking for a way after several minutes. Asked again, it starts with what it's since seen |
| `no_footing` | It isn't standing anywhere it can walk from |
| `target_lost` | It lost sight of who it was after. `last_seen` is where |
| `unknown_place` | It's seen none of `what` near here |
| `crossed` | It crossed into another part of the planet, and the place isn't reachable by its old coordinates |
| `moved` | Something else put it elsewhere: a teleport, a respawn |
| `died` | It died on the way |
| `timeout` | It took longer than the skill is allowed |
| `stopped`, `replaced`, `taken_over` | It was let go: by you, by another skill, by your own muscles |
| `body_lost` | The world closed, or the body left it |

A request that makes no sense fails at once: `bad_args`, `unknown_skill`, `unknown_name`, `unknown_entity`, `too_far`.

## What it's not good at yet

- **Cliffs and gullies.** On plains and hills it nearly always gets where there's a way to. On very steep, broken land it
  often fails or takes the long way round, and it can climb down somewhere it can't get back up from.
- **Other gravity.** It judges its jumps and falls as on Earth, wherever it is.
- **Work.** There are no skills yet for digging, building, crafting or fighting. A body with muscles can dig and place by
  hand.
