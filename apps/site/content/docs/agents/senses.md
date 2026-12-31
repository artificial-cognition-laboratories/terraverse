---
title: Senses
description: Every channel a body can tell a mind on. What's in each, how often it comes, and in what units.
---

# Senses

Each sense is a channel with a rate of its own. The body declares the ones its [fit](/docs/agents/fit) has when it's
worn, with their units and frames, so a mind reads what it was given rather than assuming.

A *signal* is numbers, or a picture. A *described* sense is JSON, for a mind that reads. Where one thing has both, they
come from the same moment and can't disagree: a blow is `pain` to one mind and `hurt` to another.

### Signals

| Sense | A second | |
|---|---|---|
| eye | 30 | A picture, from the head, on `/vision` |
| `imu` | 20 | Acceleration (m/s²) and turning (rad/s) of the head |
| `contact` | 20 | Whether it's on the ground, climbing, under water |
| `touch` | 20 | Whether something's against its feet, its head, and each side of its legs and its trunk |
| `joints` | 20 | How its limbs are bent |
| `joint_speeds` | 20 | How fast each is bending (rad/s) |
| `interoception` | 4 | Health and breath, each from 0 to 1, and whether it's dead |
| `pain` | as felt | How hard, which way it came from, and the part of the body |
| `hearing` | as heard | Stereo sound, as its two ears have it |
| `held` | 10 | What's in its hand: slot, item, count, wear, reach, swing, and how far through a block it's dug |
| `slots` | 4 | What's in each slot it carries, as numbers |
| `position` | 20 | Where it is and which way it faces, exactly (m, rad) |

### Described

| Sense | Comes | |
|---|---|---|
| `hurt` | as it's hurt | `{ lost, how, what?, part?, way?, entity?, by?, health }`. `how` is struck, fall, touched, drowning or hurt |
| `sounds` | as heard | `{ what, way?, away?, loud }` |
| `things` | as it changes | What it gained, lost or broke, each `[{ item, count }]` |
| `around` | as it changes | `{ threats, night, hour, weather?, temperature? }`, the nearest threat first |
| `blocks` | 2 a second | Every block within 3 m that isn't air, by name |
| `chat` | as said | What's said in the world, its own lines too: `{ from, text }` |

Every channel is the sense's name with a slash: `/imu`, `/hurt`. `position` and `blocks` are told to a body by the game,
and no animal has those. That's why `raw` leaves them out.

A skill that was started and has ended is told on `/skills`: `{ id, skill, state, result, error? }`. So a mind that sets
something going never has to ask whether it's over.

A sense can't come more often than the body steps: 60 a second, or fewer when it's drawing pictures on a slow machine.
Rates and noise are [set in the fit](/docs/agents/fit#your-own).

## Muscles

A mind with muscles moves the body itself, by the controls a player has. It holds a control by saying it again: one that
goes quiet is let go, so a mind that stops thinking stops walking.

| Control | |
|---|---|
| `/legs` | `forward`, `back`, `left`, `right`, `jump`, `crouch`, `sprint`: each held or not |
| `/look` | `yaw` and `pitch`, as speeds, up to a full turn a second (rad/s). Positive `pitch` looks down |
| `/hands` | `dig`, `place`, `use`, `reload`: each held or not. `dig` strikes and fires too, and `place` guards, by what's held |
| `/hold` | The slot in its hand, 0 to 8. It stays as said |
| `/items` | One move of things: `from`, `from.slot`, `to`, `to.slot` (-1: wherever there's room), `count` (0: all). The lists are named in the manifest; a grid's result is one, so taking from it crafts |

Every body has a voice, muscles or not: text sent on `/say` is said in the world's chat.

If a mind takes its legs while a skill is using them, the skill is let go with the outcome `taken_over`. The muscles
always win.
