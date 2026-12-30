---
title: terra film
description: Shoot the films the project's mods declare, as stills, a rough cut, the finished video, or one photo.
---

# `terra film`

Shoots the [films](/docs/mods/api/game/films) the nearest project's mods declare, in the game itself on a display of
its own: nothing opens on yours. Everything's kept in `.terra/film/<film>/`, the game's log beside it.

```bash
terra film check  [name]      # its places, creatures, pieces and music, without the game
terra film sheet  [name]      # four stills of each shot, and one picture of them all
terra film draft  [name]      # a small, quick cut: draft.mp4
terra film render [name]      # the film: film.mp4
terra film photo <film>/<shot>@<seconds>
```

`name` is a film's name or part of it; a project with one film needs none.

| | |
|---|---|
| `--shot <name>` | Only that shot (sheet, draft, render). |
| `--size 1920x1080` | Render's, and a photo's (default 2560x1440). |
| `--fps 60` | Render's. |
| `--blur 8` | Views averaged into each frame, over the time its shutter's open: motion blur and soft edges. Default 1, the game's own pixels. A shot with an `aperture` takes 16. |
| `--clean` | Nothing over the picture. |
| `--json` | What was made, and what was wrong. |

A frame is kept once everything it sees has arrived, so a film never shows land loading, and one shot twice has the
same moves, light and animals: the same picture exactly, but that a creature's steps may fall a few centimetres off. What can't be seen from a frame is said: a camera inside something, land still on its way,
a cue never given. Any of those exits 1.

Video needs `ffmpeg` on the machine. Stills don't.
