---
title: Fit
description: Choose what reaches the mind. Presets for common experiments, and every switch under them.
---

# Fit

A fit says what one agent is given for one run: which senses it has, how it may act, what its skills may know, and what's
recorded for you. The body and the world don't change. The same agent can wear a different fit tomorrow.

## Presets

| Preset | Eye | Other senses | Acts by | Knows |
|---|---|---|---|---|
| `raw` | yes | balance, touch, joints, pain, its insides, its hands and slots, stereo sound, chat | muscles | what it's seen |
| `guided` | yes | the same | muscles and skills | what it's seen |
| `symbolic` | no | its insides, position, chat, and what happens to it in words | skills | what it's seen |
| `full` | yes | all of them | muscles and skills | all that's loaded |

- **`raw`** is for a mind that learns its world. It gets no names and no coordinates.
- **`guided`** is the same body with help: every skill, beside its own muscles.
- **`symbolic`** is for a language model alone. There are no pictures and nothing to steer: it acts by skills, and it can speak.
- **`full`** is all there is, and what you get if you ask for no fit.

`robot` is named and refused for now: it needs a depth camera and odometry, which aren't built yet.

## Your own

Start from a preset and say what's different:

```json
{
  "base": "raw",
  "senses": {
    "eye": { "size": [128, 128], "rate": 10 },
    "imu": { "rate": 60, "noise": 0.05 },
    "chat": false
  },
  "acts": { "skills": ["goTo", "stop"] },
  "record": ["truth"]
}
```

| Field | Takes | |
|---|---|---|
| `base` | a preset's name | What everything unsaid comes from. `full` unless said |
| `senses.eye` | `true`, `false`, `{ size, rate }` | `size` is `[width, height]` in pixels, `rate` pictures a second. 320 × 240 at 30 unless said |
| `senses.<name>` | `true`, `false`, `{ rate, noise }` | Any of the [senses](/docs/agents/senses) |
| `acts.muscles` | `true`, `false` | The body's own controls: legs, look, hands |
| `acts.skills` | `true`, `false`, a list of names | Every [skill](/docs/agents/skills), none, or those |
| `acts.reflexes` | `true`, `false`, a list of names | The [reflexes](/docs/agents/skills#reflexes) its mind may turn on: `air`, `fire`, `flee`, `fight`. They all start off |
| `acts.memory` | `true`, `false` | Whether the body keeps named places and what was in chests |
| `knows` | `"seen"`, `"loaded"` | See below |
| `record` | `["truth"]` or `[]` | See below |

A name it doesn't know, or a number out of range, is refused. Nothing is dropped quietly, so a run is never on a fit you
didn't ask for.

`rate` is readings a second, up to 60. `noise` is one standard deviation, in the sense's own unit, added to every
number. The mind is told how noisy each sense is.

## What it knows

Skills keep a memory of the ground. `knows` says how it's filled.

- **`seen`**: what the body has looked at. It sees about 100° across and 70° up and down, and rock hides what's behind it. A place it
  saw an hour ago is remembered as it was then, even if it has changed since. It also knows where someone is when it
  hears them: within 3 m, or when they speak in the chat within 64 m.
- **`loaded`**: everything near the body, through walls. Useful when seeing isn't what you're studying.

## Truth

With `record: ["truth"]` every measured reading is kept beside what was really so at that moment: where the body was, its
speed, which way it faced, its health and which controls were held. It goes to your records
and never to the mind, so you can score what a mind believed. It needs at least one measured sense in the fit.
