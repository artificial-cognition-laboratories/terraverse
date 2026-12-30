---
title: Senses
description: Every channel a body can tell a mind on. What's in each, how often it comes, and in what units.
---

# Senses

Each sense is a channel with a rate of its own. The body declares the ones its [fit](/docs/agents/fit) has when it's
worn, with their units and frames, so a mind reads what it was given rather than assuming.

| Sense | Channel | A second | |
|---|---|---|---|
| eye | `/vision` | 30 | A picture, from the head |
| `imu` | `/imu` | 20 | Acceleration (m/s²) and turning (rad/s) of the head |
| `contact` | `/contact` | 20 | Whether it's on the ground, climbing, under water |
| `joints` | `/joints` | 20 | How its limbs are bent |
| `interoception` | `/interoception` | 4 | Health and breath, each from 0 to 1, and whether it's dead |
| `position` | `/position` | 20 | Where it is and which way it faces, exactly (m, rad) |
| `blocks` | `/blocks` | 2 | Every block within 3 m that isn't air, by name |
| `chat` | `/chat` | as said | What's said in the world, its own lines too: `{ from, text }` |

The first five are a body's own: what an animal has. `position` and `blocks` are told to it by the game, and no
animal has those. That's why `raw` leaves them out.

A sense can't come more often than the body steps: 60 a second, or fewer when it's drawing pictures on a slow machine.
Rates and noise are [set in the fit](/docs/agents/fit#your-own).

## Muscles

A mind with muscles moves the body itself, by the controls a player has. It holds a control by saying it again: one that
goes quiet is let go, so a mind that stops thinking stops walking.

| Control | |
|---|---|
| `/legs` | `forward`, `back`, `left`, `right`, `jump`, `crouch`, `sprint`: each held or not |
| `/look` | `yaw` and `pitch`, as speeds, up to a full turn a second (rad/s) |
| `/hands` | `dig`, `place`, `use`: each held or not |

Every body has a voice, muscles or not: text sent on `/say` is said in the world's chat.

If a mind takes its legs while a skill is using them, the skill is let go with the outcome `taken_over`. The muscles
always win.
