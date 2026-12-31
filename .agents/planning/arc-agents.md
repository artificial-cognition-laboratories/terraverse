# Arc: agents

Agreed with Cody, 29 December 2026: a high-level API for minds in the world, built top down, with every sense and skill
one that can be switched on or off. An experiment is one agent and one task run under two **fits**.

## Layers

```
mind (axon)     decides, writes TypeScript, remembers     seconds to minutes
skills          goTo, find, dig, craft, attack            inside the body, 60 a second
controls        /legs /look /hands                        the player's own keys
body            the game's movement                       apps/game/src/client/app/headless
```

A skill presses the same keys a person does. So every `goTo` is recorded as a goal, what was sensed and what the legs did:
training data for the mind that learns from raw senses, and a scripted skill can be replaced by a learned one of its name.

## The fit

What a body senses, what it can do, and what it may know. Asked for with the lease, fixed for it, recorded with the session.

```ts
{ base: "guided", senses: { eye: { size: [320, 240], rate: 10 }, imu: { noise: 0.02 }, blocks: false },
  acts: { muscles: true, skills: ["goTo", "stop"] }, knows: "seen", record: ["truth"] }
```

| Preset | Senses | Acts | Knows |
|---|---|---|---|
| `raw` | eye, imu, contact, joints, interoception, chat | muscles | seen |
| `guided` | `raw`'s | muscles, every skill | seen |
| `symbolic` | interoception, position, blocks, chat | every skill | seen |
| `full` (none asked) | everything | everything | loaded |
| `robot` | `raw`'s, depth, odometry | muscles | seen (waits for depth) |

Three gates: **computed** (a body makes only what its fit needs), **delivered** (the manifest is the fit; what's withheld
isn't mentioned), **recorded** (truth, for scoring, never the mind's). What the model reads of it each turn is attention,
the cognet's. What can't be given is refused, never dropped.

## Skills

A request, progress, then one result. A failure has a code, a sentence, and what would help (`nearest`).

| | Skill | Sprint |
|---|---|---|
| Know | `look` `find` `entities` `self` | 209 |
| Move | `goTo` `follow` `lookAt` `stop` | 209 |
| Work | `dig` `place` `use` `equip` `craft` `take` `put` `drop` `recipes` | 210 |
| Fight | `attack` | 210 |

- **Verbs, not plans.** `dig` is here; `gatherWood` is code the agent writes.
- **One skill has the legs.** A new one replaces it. Knowing and speaking overlap anything.
- **Skills don't leak.** An answer says only what `knows` allows.

## Order

- **209, getting there:** the fit, skills through both repos, what's been seen, finding, going.
- **210, a body for any mind** (`sprint-210-any-mind.md`): every sense as a signal, in words, or both; the work and fight
  rows, reflexes, ways made by digging and building, named places; Terry, a language model living on it.
- **211, layers:** depth, segments (what each pixel is) and motion beside the eye's colour.
- **Later:** parkour in routes (vaults, ledges), digging through, boats and cars, creatures walking by `navigate` too.
