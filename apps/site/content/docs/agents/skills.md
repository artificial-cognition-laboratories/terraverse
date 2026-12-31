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

Go somewhere on foot. Give one of the first four.

| Argument | |
|---|---|
| `at` | `[x, y, z]`, or `[x, y]` for whatever height the ground is |
| `entity` | Someone or something, wherever it moves to |
| `what` | The nearest block of a kind it knows of, as `find` takes it |
| `place` | A name it remembers somewhere by |
| `within` | How near counts as there, 0.5 to 64 m |
| `may` | `["dig"]`, `["build"]` or both: what it may do to the ground to get there. Nothing unless said |

It walks, runs where the ground's clear, jumps, pulls itself up two blocks, drops where it won't be hurt, leaps gaps
(four blocks, with a run at it), climbs ladders, opens doors and gates, and swims. It keeps out of lava and slows down beside a fall. Left in deep water with nothing to do, it keeps
itself afloat.

With `may`, where there's no way it makes one: digs through, bridges a gap, or builds up under itself with the blocks it
has. It digs only the land's own, never a tree or anything that was made.

It plans over what it's seen, treats what it hasn't as worth a try, and plans again as it sees more. So it can walk into
a dead end and come back out, as you would. A place up to 4 km off is gone to a stretch at a time,
though the further it is over rough land, the likelier it is to end in `no_way`: a few hundred metres at a time is surer.

### `follow`

Keep near an `entity` as it moves, `within` 1 to 32 m (3 unless said), until stopped or for some `seconds`.

### `explore`

Go and see what's there: a `way` (`north`, `south-east`), or wherever it hasn't been, as `far` as 8 to 512 m (64 unless
said). `for` is a block, creature or item, as `find` takes it, and it stops as soon as it comes across one.

### `lookAt`

Turn to face a place (`at`) or an `entity`.

### `stop`

Let go of whatever has the legs.

## Working

Each of these walks to where the work is, and answers with what came of it.

| Skill | |
|---|---|
| `dig` | Break the block `at` a place, or `count` of the nearest `what`, with the best tool it has, and pick up what they give. A trunk's dug low, and the tree comes down |
| `place` | Put an `item` it has `at` a place beside a block that's there, or on clear ground by it |
| `use` | Open a door or a chest, sit, sleep: `at`, `what` or `entity` |
| `pickUp` | Gather what's lying within 8 m, or `within` up to 32; only `what`, if said |
| `equip`, `drop`, `consume` | Hold an `item`, let some of it fall, or drink it. Dropping is how it gives |
| `take`, `put` | Out of and into the nearest chest, kiln or furnace. `into: "worn"` dresses it |
| `recipes` | How an `item`'s made, what's missing, and whether it takes a bench. With none said, all it can make now |
| `craft` | Make `count` of an `item`, at the nearest workbench if it takes one |
| `smelt` | Make an `item` by fire in the nearest kiln or furnace: fuelled, waited for and taken out |

## Staying alive

| Skill | |
|---|---|
| `attack` | Fight an `entity`, or the nearest threat, with the best weapon it has. With a gun or a bow that's loaded, or that it has rounds for, it shoots from as far as that's good for: aiming ahead of what moves, reloading, and taking up something else when the last round's gone. `stop_below` is the health, of 20, it gives up at |
| `flee` | Run till nothing that threatens is within `clear` metres, 24 unless said |
| `guard` | Watch over a place or someone, and fight what comes, till stopped or for some `seconds` |

### Reflexes

What a body does without being told, faster than a mind can think. **All of them are off** until the mind turns them on, and
its fit may keep any from it.

```ts
await body.do("reflexes", { on: ["air", "fire", "flee"], off: ["fight"] })
```

`air` comes up for breath, `fire` gets out of what burns, `flee` runs from what threatens, and `fight` strikes back.

## Remembering

`remember` keeps a place by a `name`, here unless told `at`; `goTo` takes it as `place`. `places` lists them, with what was
in each chest when it last looked. `forget` lets one go.

## How it ends

Going, following and exploring end in one of these, always with where the body is (`at`) and how long it took (`took`).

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
- **Small plants, fruit and machines.** It digs and places whole blocks. A body with muscles can work the rest by hand
  where the game lets a player.
- **High places.** Sent to something up a bank, it can spend minutes looking for the way. `may`, or stopping it, is quicker.
