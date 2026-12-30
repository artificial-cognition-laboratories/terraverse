# Sprint 207: film

One way to point a camera at the world, for everything that wants one: trailers, clips, photos and cutscenes. It's part
of the mod API, and our own videos are made with nothing else.

**The test.** A film written only in a mod's TypeScript, with a title and a label on something that moves, made into an
mp4 by one command: no pop-in, no stutter, no hand on a mouse, and the same film if a frame takes ten times as long to
draw. Any of its shots plays live for a player from the same declaration.

## Why it's one thing

A **shot** is a **camera** (a track: where it is, what it looks at, its lens, over time), a **cast** (what's in it), an
**action** (what happens) and what's **over** the picture (text, graphics). A **film** is shots on a **set** (a world, a
scene, an hour), cut together.

| Use | What it is | Drawn |
|---|---|---|
| Film | shots, cut together | offline, frame by frame, as slow as it needs |
| Photo | one moment of a shot | offline, one frame |
| Cutscene | a shot played for a player | live, in their game |

## The API

```ts
content.films.create("first-light", {
    set: { code: "TF30.dGVycmE", scene: "hamlet", hour: 6 },
    shots: {
        gate: {
            seconds: 6,
            hour: [5.6, 6.4],                                           // a timelapse: the sky's own, over the shot
            camera: camera.dolly({ from: "gate", to: [14, 3, 22], look: "square", lens: 35 }),
            over: [{ piece: "ui:title", props: { text: "Terraverse" }, at: 1, for: 3 }],
        },
        bolt: {
            seconds: 5,
            cast: { deer: { species: "fauna:red_deer", at: "wood" } },
            camera: camera.follow("deer", { from: [-4, 1.2, -6], lens: 70 }),
            over: [{ piece: "my_mod:label", props: { text: "Red deer" }, at: "bolts", for: 2, pin: "deer" }],
            async action({ cast, set, wait, cue }) {
                await wait(1.5)
                cue("bolts")
                cast.deer.go(set.point("far-field"))
            },
        },
    },
    cut: ["gate", { shot: "bolt", dissolve: 0.5 }],
    music: "my_mod:theme",
})

await player.camera.play("first-light", "bolt")       // the same shot, live; a key skips it
```

- **Moves are value functions** (`camera.hold`, `dolly`, `path`, `orbit`, `crane`, `follow`) that return a track: plain data.
- **Places** are the set's: a point a scene names, `[x, y, z]` from its origin, or a cast member. `ground: true` measures
  heights from the land under each point.
- **Times are seconds into their own shot, or a cue** the action calls. Never frame numbers, never the film's own clock.
- **The cast is declared,** so a name can be checked without running anything. `setup` runs before the camera rolls,
  `action` as it does, with the ordinary mod API.
- **Graphics are pieces:** `ui:title`, `ui:caption`, `ui:label`, `ui:end`, or a mod's own in `view/film/`, with typed
  props, the kit, and the whole frame. `pin` keeps one on something in the world.
- **Lens in millimetres** (full-frame). `aperture` and `focus` for depth of field.

```
terra film check  [name]     its names, times and moves, with nothing drawn
terra film sheet  [name]     stills through each shot, one picture: what an agent reads
terra film draft  [name]     a small, quick mp4
terra film render [name]     the master: --size, --fps, --blur; --clean leaves the graphics off; --shot, one again
terra film photo  <film>/<shot>@<seconds>    one frame
```

## Decisions

- **A film frame is a length of time.** One clock gives what's drawn its time (`frame::Clock`): live the wall's, on film
  the frame's own. What's paced or measured keeps the wall's.
- **The server is stepped by the film** (`Turns`): it steps when told, says so on the wire, and the frame's drawn once the
  client has heard it. The mods' windows are inside its step.
- **A film frame waits for its land.** Budgets are lifted, and it's kept once nothing it sees is still arriving.
- **The camera is its own thing,** over whatever the player's does. Filming, an unseen rider goes with it so the land
  comes; creatures don't see them and grass doesn't bend. Live, the player stays where they are.
- **One mechanism for softness:** sub-frames through the shutter, moved a little across a pixel and the lens, added up in
  linear light. Antialiasing, motion blur and depth of field, with no shader. `--blur` is off by default: the game's pixels
  are its look.
- **A graphic is drawn at a time, not played.** The page is told the frame's time, sets every animation on it to that
  moment, and marks its paint with the frame's number; the frame's taken when the mark comes back.
- **Graphics go over the finished picture,** so text is never blurred.
- **It only shows what the game does.** Settings go as high as they go; nothing's added that can't be played.
- **ffmpeg encodes, found on the machine and never shipped.** Frames go down a pipe. Photos and the sheet don't need it.
- **An agent writes a film in three steps:** a treatment (the one idea, the feeling), a shot list (what's seen, the move,
  why it's there), then the code.

## Phases

- **A. The track:** `library/render/camera`, pure. Paths at an even pace, easing, a look that lags, seeded handheld.
- **B. The clock and the turns.** Done when a film is the same with every frame made late.
- **C. The camera and the shoot:** `client/app/film`: the rider, waiting for land, exposure, frames down a pipe.
- **D. The API:** `camera`, `content.films`, `player.camera`, the wire, docs and types.
- **E. Graphics:** the film layer in the page, `view/film/`, `useFilm()`, pins, the stock pieces.
- **F. `terra film`,** and its check.
- **G. The `terra-film` skill, and a first film** made with it.

## Built

All seven phases. The first film is `registry/servers/films/mods/reel/server/first_light.ts`: a day in one valley, six
shots, its score synthesised by the mod's own `tools/first_light.ts`.

What filming it taught:
- **"Nothing's arriving" isn't "it's all here".** A shot waits for the server to say everything in view is sent
  (`RemoteClient::sentAll`, `Turns::landSent`), as well as for the client to be still.
- **The rider must face as the camera does:** the server sends land by where a player looks.
- **A set is a latitude and longitude** (`near`): on a planet, x and z depend on how the atlas was paged in.
- **A long lens wants the whole planet fine.** A shot's far view is held to what it frames, and to as much land as a
  28 mm lens takes in at 1080p (`View::framed`).
- **Creatures only bolted:** `body.go` and `chase` take a `pace` now, for any mod.
- **A cast is the same animals each time:** `bodies.spawn` takes a `seed`. Land is filmed the same to the byte; a creature's
  steps can fall a few centimetres off, by where its server was in telling of it as the shot began. Exact would mean
  starting every one of the server's timers at the roll.
- **Flat worlds are filmed too:** they've no far view to wait for, and their hour is the clock's.
- **A draft's voxels are the film's share of the picture,** or it shows different land.

Left as they were: the shell's `Shots`, `Flight` and `terra view --render` still have drawing paths of their own.

## Not this sprint
- **Weather on film.** The game doesn't draw its weather yet (`weather/tell.cpp`).
- **People as actors.** Each is a client of its own, to be stepped by the film too. And with them, the real inventory and
  menus in use.
- **Photo mode** on a key, and what a server allows of it.
- **Takes:** real play kept as it was sent, and filmed again from anywhere.
- **The world's own sound,** drawn offline (OpenAL Soft can render to a buffer). Music only until then.
- Cutting to a beat, and anything a video editor does better.
