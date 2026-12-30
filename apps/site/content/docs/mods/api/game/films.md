---
title: films
description: "Trailers, photos and cutscenes, declared as code: a set, shots with a camera's move, a cast and what's written over the picture. Shot by terra film, or played live through a player's camera."
---

# films

A film is declared like anything else a mod has: a **set**, its **shots**, and how they're **cut**. The same shot
is filmed by [`terra film`](/docs/cli/film), one finished frame after another however long each takes, and played
live through a player's camera as a cutscene.

```ts check
content.films.create("hello:morning", {
    set: { near: [-2.7, 225], hour: 6.5 },
    shots: {
        valley: {
            seconds: 6,
            hour: [6.2, 6.8],
            camera: camera.dolly({ from: [0, 14, 0], to: [18, 11, 4], look: [90, 6, 40], lens: 28, ground: true }),
            over: [{ piece: "ui:title", props: { text: "Morning" }, at: 1, for: 4 }],
        },
        deer: {
            seconds: 5,
            cast: { deer: { species: "fauna:deer", at: [12, 0, 6] } },
            camera: camera.follow("deer", { from: [4, 1.6, -3], lens: 85, aperture: 2 }),
            over: [{ piece: "ui:label", props: { text: "Deer" }, pin: { at: "deer", off: [0, 1.8, 0] }, at: "moving" }],
            async action({ cast, set, wait, cue }) {
                await wait(1)
                cast.deer!.go(set.at([30, 0, 10]))
                cue("moving")
            },
        },
    },
    cut: ["valley", { shot: "deer", dissolve: 0.8 }],
    fade: { in: 1, out: 1 },
})

game.players.on("join", async player => {
    await player.camera.play("hello:morning")
})
```

## The set

| | |
|---|---|
| `code` | The world code it's filmed on. Default the server's. |
| `world` | Which of its bodies: `"luna"`. Default where players land. |
| `near` | `[latitude, longitude]` on a planet, in degrees: the nearest land. The same place in every run, as `x` and `z` aren't. |
| `at` | `[x, z]` on a flat world. |
| `scene` | One of the mods' [scenes](/docs/mods/api/game/scenes), built there: its points are places by name. |
| `hour` | The hour of day, for shots that give none. Default 9 filmed, and the world's own played live. |
| `wild` | Whether wild creatures are about. Default only the cast. |

## Places

Anywhere a shot takes a place: a point the scene names (`"gate"`), one of its cast by name (`"deer"`), or
`[x, y, z]` from the set's origin (x east, y up, z north). `{ at, off }` is a little off one of those. With
`ground: true` a camera's heights are over the land under each place. A cast member's own `y` always is.

## The camera

| Move | |
|---|---|
| `camera.hold({ at, look })` | Still. |
| `camera.dolly({ from, to, look })` | From one place to another. `look` may be two places, for a pan. |
| `camera.path({ through, look })` | Through each place at an even pace. |
| `camera.orbit({ round, radius, height, from, by })` | Round something: from `from`° (0 south, 90 west), `by`° more. |
| `camera.crane({ at, height: [low, high], look })` | Straight up or down. |
| `camera.follow(who, { from, to?, look? })` | With one of the cast, a little behind its every turn. |

Each also takes `lens` in millimetres of a full frame (18 wide, 35 as the eye takes it in, 85 a portrait; two for a
zoom), `ease`, `roll`, `shake` (0 a tripod, 1 someone walking), and `aperture` and `focus` for what's out of focus
(filmed only).

## Over the picture

`ui:title`, `ui:caption`, `ui:label` and `ui:end` are the game's. Your own are components in `view/film/`, shown as
`"<prefix>:<name>"` with the props they declare. One is drawn *at* a moment, never played: take the time from
`useFilm()`, not a clock. CSS animations are held to it for you.

```vue
<script setup lang="ts">
import { computed } from "vue"
import { useFilm } from "@terraverse/view"

defineProps<{ name: string }>()
const film = useFilm()
const shown = computed(() => Math.min(1, film.t / 0.5, (film.seconds - film.t) / 0.5))
</script>

<template><h1 :style="{ opacity: shown }">{{ name }}</h1></template>
```

`at` is seconds into the shot, or a **cue** its action gives. `pin` keeps a piece on a place or a creature, away
when that's out of sight.

## Setup and action

`setup` runs before the camera rolls; `action` as it does. Both have the shot's `cast`, its `set` (`set.world`,
`set.point(name)`, `set.at(place)`), `wait(seconds)` in the shot's own time, and `cue(name)`; the rest of the API is
there as ever. The cast is held still until the shot rolls, then does as it likes; `still: true` holds one throughout.

## Played live

`player.camera.play(film, shot?, { scene?, at? })` plays a shot, or without one the whole cut, through that player's
camera, and resolves `{ skipped }`. Their body stays where it is, a jump skips it, and nothing's built: play it where
its set is. `player.camera.stop()` gives it back at once.
