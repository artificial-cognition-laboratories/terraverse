---
name: terra-film
description: Make films, trailers, showcase videos, cutscenes and in-game photos of Terraverse with its film API (content.films, the camera global, terra film), and get them looking right by reading sheets of stills before rendering. Use when asked for footage, a trailer, a promo or feature video, a screenshot or photo of the game, or a cutscene in a mod.
---

# Terraverse films

A film is declared in a mod's TypeScript and shot by the real game on a hidden display: it only ever shows what the
game does. The API is `apps/site/content/docs/mods/api/game/films.md`, the command `apps/site/content/docs/cli/film.md`.
Ours live in `registry/servers/films/mods/reel/server/`, one file a film; `first_light.ts` is the reference.

## The loop

1. **The treatment,** in a comment at the top of the file: the one idea, and what someone should feel. One idea.
2. **The place.** Find it before writing shots: a scouting film, `camera.hold` toward each compass point at `lens: 24`
   from 20 blocks up, and read its sheet. A set `near` a latitude and longitude is the same place every run.
3. **The shot list:** for each, what's seen, the move, and why it's there. Cut any without a why.
4. **Write it,** then `terral film check`. It needs no game: run it after every change.
5. **`terral film sheet`** and read `sheet.png`, then any still that matters at full size. Fix the framing here, one
   shot at a time (`--shot`): a shoot is a minute or two of land arriving, then quick.
6. **`terral film draft`,** for pace. Pull frames across each cut with ffmpeg and read them in order.
7. **`terral film render`,** and read frames from the finished file before saying it's done. Give its absolute path.

Never launch the game on the person's desktop: `terra film` has a display of its own. One shoot at a time.

## What makes it look good

- **Light first.** The sun low and to the side: hours 6 to 8 and 17 to 19. Never noon. Look across the light or
  toward it, not with it behind you.
- **One move a shot,** slow. A dolly of 5 to 15 blocks over 5 seconds is plenty; the eye reads speed from what's
  near, so put something near the lens.
- **Three depths:** something close, the subject, and land behind. Flat ground from standing height is dull; go low
  through the plants or high over the ridge.
- **Change size at each cut:** wide, close, wide. Two wides in a row read as a mistake.
- **Lens says scale.** 18–28 for land, 35–50 for a subject in its place, 85–135 for a creature. A long lens needs
  less moving, and keeps the background big.
- **Hold it.** 4 to 7 seconds a shot; a first shot longer. End on the strongest picture, not the title.
- **Few words.** One line a shot at most, and most shots none. A title comes after the picture has been seen.
- **Creatures:** put them on level ground, side on, moving across the frame: `go` somewhere in `action`. Check their
  feet in a still. `{ pace: 0.12 }` is a stroll, 0.2 a trot; without one they run flat out. A camera beside their path
  that looks at them beats `follow`, which swings round as they turn.

## What goes wrong

- *The camera is inside something* or grass fills the frame: raise it, or start further on. Heights with `ground: true`
  are over the land made there, not over trees.
- *Dark sheet:* the hour is that place's own. The sun rises near 6, later behind a mountain.
- *Something waits on a cue never given:* the action returned early, or the shot ended first.
- *It closed before its last shot:* read `.terra/film/<film>/film.log`.
