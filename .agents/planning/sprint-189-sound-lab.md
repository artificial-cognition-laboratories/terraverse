# Sprint 189: the sound lab, and the wind and leaves

Sprints 163 and 166 made the world's sounds placed and honest: a step finds its surface's takes, the air and
what's between shape it, the surroundings echo it. But there are only steps and chops, and between them the
world is a studio's silence. The rest (animals, falls, punches, swooshes, pickups, wind, rustling) is silent.
Filling that is mostly gathering and listening, and listening is slow while every candidate needs a game started.

This sprint builds the two things everything after stands on: a **lab to hear any sound** as the game would play
it, and tune it; and the **bed** under everything, wind and leaves, which carries most of what makes a place
sound like outdoors.

## Where the sounds come from (decided 21 Dec)

Three ways, each where it's strongest:

1. **Synthesized** for what's continuous and follows the world: wind, gusts, leaves, later rain and running
   water. A loop repeats and knows nothing; noise shaped by the weather's real wind rises before a storm for free.
2. **Recorded, CC0** (Freesound's CC0 filter, Kenney) for what has a character: animals, body falls, punches,
   impacts, creaks. Generation is weakest at animals. A fetch script (later) gets candidates by tag through
   Freesound's API, through the same `cut.py`, its provenance (id, author, link) in `sound.json` as a sweep's
   prompt and seed are.
3. **Generated locally** (`bun sweep:sound`, Stable Audio) for short plain sounds wanted in many variants:
   steps, swooshes, pickups, tool on material.

What makes it one game rather than a collage: one mastering chain (`cut.py`: cut, levelled to its category),
dry and close (the engine supplies the room), and a coverage list of every event the game makes.

## The bed

Wind and leaves aren't grains: they're a **bed**, a stereo stream synthesized as it plays, shaped each moment by
what's around the listener (`sound::bed`, pure, in `library/render/sound`):

- **Wind**: noise whose level rises with the wind's speed squared (its energy) and whose colour brightens with
  it, gusting by a slow random swell; turned toward where it comes from; sheltered (a cave, a room) it's dulled
  and quieter, by how much of the sky the surroundings' rays reach.
- **Leaves**: a rustle of many short, bright noise grains, how many by the leaves around (the rays that met
  foliage, nearer counting more) times the wind, and swelling with the same gusts, so the trees answer the wind.

Its numbers are data (`assets/sound/beds.json`, beside `sound.json`): what wind and leaves sound like is content,
edited in the lab. The engine plays it as a queue of buffers on one OpenAL source refilled each frame
(`output/sound/stream`). In the game the wind is the weather's where the player stands (the server's "weather"
readout, which the client already receives for the page), the leaves and shelter the surroundings' rays.

## The lab

`terraverse --lab sound` (`bun dev:sound`): everything played through the real engine (`audio::Audio`: voices,
filters, the reverb), never the page, so what's heard is what the game makes.

1. **The store**: every set, by event, its matter and force, each grain's length, peak and how it was made.
   Click a grain to hear it; the candidates (`.output/sound/candidates`, a sweep's cut grains not kept) beside.
2. **Where it's heard**: a place (open plain, wood, cliff, stone hall, cave: made-up surroundings run through the
   real `space::echo`), and how far and which way the source is.
3. **An event as the game fires it**: an event and a surface (a set's matter), played as `Audio::play` does,
   walking or running pace, with the picker's variation, so a walk's repetition is heard.
4. **Tuning a set**: its gain (dB) and pitch, kept in `sound.json` (a sweep keeps them), heard at once.
5. **The bed**: wind speed, its direction, leaves around and shelter as sliders; `beds.json` edited and heard as
   it changes; Save writes it.

Later, not this sprint: keeping and discarding candidates from the lab (promoting through the pipeline), making
more like a grain (a sweep from the lab), Freesound search in the lab, the coverage list.

## Steps

1. `sound::bed`: the bed's data (`Def`), what it's shaped by (`Scene`), and `Bed`, rendering stereo blocks. Tests:
   still air is silent, wind's level rises with speed, leaves need both leaves and wind, a sheltered bed is quieter
   and duller, the same seed the same sound.
2. `beds.json` in the store, read by the catalogue's side (`sound::bed::read`).
3. `output/sound/stream`: a stereo source fed by a `Bed`, its buffers refilled as they're played.
4. `Audio::bed(scene)`, and `Audio::audition` (a file played as a grain, for the lab).
5. The game: the weather's wind kept by the client, the surroundings' leaves and open sky, Hearing feeding the bed.
6. A set's `gain` and `pitch` in `sound.json`, played and kept by `sweep.py`.
7. The lab, its bridge (`bridge/sound.ts`) and page.
8. Listen: Cody, in the lab and in game: a plain in a breeze, a wood in a wind, a cave's mouth.

## Log
**21 Dec.**
- **1–2.** `sound::bed` (`src/bed.{h,cpp}`): wind as two decorrelated noises through a state-variable low-pass whose
  corner brightens with speed (and a touch of its band-pass: the howl), gusting by a slow random swell, panned to
  where it comes from, dulled and quieted by shelter; leaves as up to 96 band-passed noise rustles, begun by
  chance at a rate by leaves × (wind − still)^1.5, swelling with the same gusts. `beds.json` in the store, read and
  written by `bed::read`/`write`. The store's field readers became a bag (`src/fields.h`). Made-up places and what
  the bed hears of the rays (`space::around`: leaves first met, nearer counting more; the share that escaped) in
  `src/around.h`. `test:hot sound`: 10 new cases pass (still air silent, a gale 12 dB over a breeze and brighter,
  leaves need both, shelter quieter and duller, no air nothing, heard from its side, seeded, reads back, the
  store's reads, each place what it says).
- **3–6.** `output/sound/stream`: one source-relative stereo source, four 2048-frame buffers refilled each frame.
  `Audio`: the bed (`bed(scene)`, `bed(def)`), a set's tuning (`tune`), any file heard (`audition`), and `play`
  says what it played. A set's `gain` (dB) and `pitch` in `sound.json`, applied in `play`, kept by `sweep.py`.
  The game: `Client` keeps the weather's wind from the "weather" readout it already passes to the page
  (`world/player/wind.h`); `Surroundings` returns the echo and `around`; `Hearing` turns them and the wind into
  the bed's scene (wind's side about the facing). The engine builds.
- **7.** The lab (`shell/lab/sound`, `bridge/sound.ts`, `lab/sound/SoundLab.vue`, `bun dev:sound`). Typecheck and
  UI build pass; it starts off-screen (Xvfb, OpenAL's null device) and runs without error. Not yet heard.
- **Library.** `bun sound:library` (`scripts/bake/sound/library.ts`): recorded sounds gathered to listen to, made
  mono Ogg at 48 kHz (rumble out, peak at -1 dBFS, nothing else changed) under `.output/sound/library/<source>/<pack>/`
  with a `library.json` of where each came from and its licence. `import` takes zips or folders (Kenney's packs,
  downloaded by hand: kenney.nl refuses scripted downloads, 403, and that's respected); `freesound "<query>"` takes
  CC0 only, its HQ previews, with `FREESOUND_KEY` in the root .env. The lab's Library shelf lists them by pack.
