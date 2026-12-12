# Sprint 163: sound

The world starts to be heard, and heard where it is: a footstep sounds like what it lands on, a chop like the
wood it bites, and what you hear depends on the space and the air between you and it. This sprint is the
infrastructure, end to end, proven by a first base set (walk, land, dig, chop, a tree's fall). More sounds then
go in as content, not code.

Agreed with Cody 11 Dec 2026, after a first listen to Stable Audio 3's sound model: "these are sounding really
good". Stay on OpenAL Soft, the library already linked; generate the base set locally, like the motion store.

## Where it starts

- **Playback works, roughly.** Luanti's OpenAL manager (`client/app/output/sound/`, ~1,900 lines) is built
  (`USE_SOUND`), made by `Game` (`game.cpp:593`), its listener moved with the camera each frame
  (`Game::updateSound`). It places sounds in 3D with distance fall-off and reads Ogg Vorbis by name from media.
- **Nothing feeds it.** `SoundMaker`'s footsteps are a timer on the camera's bob, playing a block's
  `sound_footstep`, which no block fills. `TOCLIENT_PLAY_SOUND` survives, but Lua was its only sender.
- **Missing:** mixing groups (one master volume), filters and echo (OpenAL Soft's EFX, never turned on), the
  medium, footfalls from the real body, sounds by event × material, a store, a bake.
- **Music** plays in the page (`interface/src/music`) and stays there.

## The first listen (11 Dec)

`.output/sound/bakeoff.py`: 15 prompts × 3 seeds through `small-sfx` (Stable Audio 3, 433M) on the 2080 Ti,
in `.output/tmp/sound/`. **~0.4 s a clip**, 2.8 GB of GPU memory. One-shots come out with a clean floor (~−90 dB).
The loud ones (blasts, shots, chops, splashes) are clipped by the library itself (`model.py`: `clamp(-1, 1)`),
which the pipeline must undo by taking the output before the clamp. Footsteps come out ~12 dB quieter than
shots: loudness is normalised per event. The `medium` model needs Flash Attention 2, which doesn't run on Turing:
`small-sfx` it is, and it's the one made for effects.

**Licence:** the Stability AI Community License: we own what it makes, free to ship below $1M annual revenue.
Gated on Hugging Face (accepted on Cody's account), with Google's Gemma terms on its text encoder. Neither weight
is ever shipped: only the sounds. Each generated sound is recorded in `assets/CREDITS.md` by what made it.

## Decisions

- **OpenAL Soft, rewritten into our shape.** It's linked and packaged on all three platforms already. EFX gives
  per-voice low-pass filters (blocking, distance, the medium) and echo zones; HRTF is free; synthesis later
  fills buffers through its callback buffers. Luanti's manager is replaced, not grown: what survives is the Ogg
  reading and the device.
- **A sound is an event × a surface, never a file a block names.** Events: `step`, `land`, `dig`, `chop`, `fall`
  (more later: `scrape`, `splash`, `blast`). A surface is derived from a block's matter: loose ground by grain
  size (gravel, sand, soil), solid rock, wood, metal, glass, frozen water (snow, ice), plants. A mod's block sounds
  right with no work; `sound_footstep`, `sound_dig`, `sound_dug` go from the node definition.
- **The material shapes the grain.** Hardness and density nudge pitch and brightness, the event's force sets gain:
  heavier landings louder and duller. Small changes on a recorded grain, not synthesis (that's a later sprint, with
  `stiffness` and `damping` added to substances for impacts).
- **Your own actions play at once, on your client.** Footfalls from `figure::Skeleton::planted(side)`, the
  chop at `Chopping::landed` (the swing's hit frame), the dig where the dig lands. Waiting on the server would be heard.
- **Others' actions come as events, not file names.** A hit (`TOCLIENT_HIT`, sprint 155) already tells nearby
  players the content, where and how hard: its sound is made from it on each client, so another player's chop needs
  nothing new. What isn't a hit (a tree landing, a remote player's footfalls) comes as `TOCLIENT_SOUND`: an
  event, a substance, a place, a force. Protocol bumped (119 → 120). `TOCLIENT_PLAY_SOUND` goes.
- **World sounds are mono.** OpenAL places only mono sources. The pipeline folds them; stereo stays for beds.
- **Space and medium are the engine's, never baked in.** Prompts ask for dry, close sound. Blocking is a few
  rays through the voxels to the source (each solid one cuts the highs further); echo is how enclosed and how big
  the space around the listener is, sampled a few times a second, setting one EFX echo zone; the medium is the air
  where the listener stands (the atmosphere's density: thinner air quieter and thinner, vacuum silent but for your
  own body's sounds, under water muffled).
- **Mixing groups:** master, effects, ambience. Music stays in the page, on its own setting. The settings page
  gains effects and ambience volumes.

## The shape

```
library/sound/          pure, no engine deps, held by library_boundary(), tested by test:hot
  catalogue             event × surface → its grains, read from assets/sound/sound.json at the seam
  surface               a block's matter → its surface
  pick                  which grain: never the last one again, weighted toward the force
  shape                 material and force → pitch, gain, brightness
  medium                air density → gain and the highs lost over distance
  space                 what the rays and the room samples say → a filter and an echo setting
client/sound/           the module: door sound.h, replacing client/app/output/sound/
  device                the OpenAL Soft device, context and EFX (boot root: fails with why)
  voices                a pool of sources, each with its filter; the oldest quietest go when it's full
  groups                master / effects / ambience, from the settings
  listener              the camera, each frame
  sources               the hooks: feet, dig, chop, hits, the server's events
server/game/sound/      what the server tells: TOCLIENT_SOUND to players near
assets/sound/           the store: <event>/<surface>/<n>.ogg and sound.json (how each was made, its score)
apps/game/scripts/bake/sound/   sweep:sound: sweeps.json, generate, cut, clean, score, write the store
```

`Game` gets a member and one call into `client/sound` per frame; `SoundMaker` and `updateSound`'s body go.

## Steps

1. **`library/sound`.** Catalogue, surface, pick, shape, medium, space, with their tests: surfaces from real
   substances (granite → rock, sand pile → sand, oak → wood, snow), no grain twice in a row, a vacuum silent, a
   heavier step louder. `bun test:hot sound`.
2. **`sweep:sound`.** The bake-off grown into the pipeline, shaped as `sweep:motion`: `sweeps.json` (event,
   surface, prompts, seeds, length, kind), generate (resumable; the env in `.output/sound`, made by the script
   if missing), take the output before the library's clamp, cut by kind (grains: each hit found and sliced;
   one-shots: trimmed to attack and tail), clean (mono, high-pass ~40 Hz, edge fades, loudness per event),
   score and drop with why (clipping, two hits in one grain, a noisy floor, wrong length), write Ogg and
   `sound.json`. `bun sweep:sound [event]`.
3. **Staging.** `assets/sound` staged into the runtime tree; the catalogue loaded from it at start, a missing or
   malformed file refused with why.
4. **`client/sound`.** Device (with EFX), voices, groups, listener; Luanti's manager removed; mute, volume keys
   and the unfocused volume kept. A unit module plays nothing audible but checks the voice pool, groups and
   filter settings (OpenAL Soft's null device).
5. **The base set.** Sweeps for: `step` on rock, gravel, sand, soil, grass, wood, snow, shallow water; `land` on
   the same; `dig` in soil, sand, gravel, rock; `chop` into wood, and the final crack; `fall` (a trunk hitting the
   ground). Generated, cut, scored, written. Listened to in `.output/tmp/sound` before going in.
6. **Feet, dig, chop.** The local player's footfalls from the skeleton (a step at walking, a land after a drop
   by its speed), the dig and the chop where they land. Heard in game.
7. **Others.** Hits make their sound on each client; `TOCLIENT_SOUND` (protocol 120) for footfalls of remote
   players and a felled tree landing (the fell machine's first hard contact). Two players: each hears the other.
8. **Space and medium.** Blocking by rays, echo by the room around the listener, the medium from the atmosphere.
   Heard: a cave rings, a wall muffles, the Moon is silent but for your own feet.
9. **The debugger's Sound tab.** Every grain by event and surface, played, its score and prompt shown, a
   discard that removes it from the store (as the Body tab does for clips).

1–3 don't need each other. 4 then 6 is the first thing heard: your own feet on real ground.

## Checks

- `bun test:hot sound`: the library.
- A `TestSound` engine module: the catalogue loads the staged store, voices and groups on the null device.
- The fell probe: a felled tree's landing is told (`TOCLIENT_SOUND`).
- Headless boot with the store staged: no start-up errors.
- In game, by Cody: feet on each surface, dig, chop, a tree's fall, a cave, the Moon.

## Not this sprint

Synthesis (wind, rain, fire, engines), modal impacts and the substances' `stiffness` and `damping`, ambience
beds by biome and weather, shots and blasts (they come with the hits they belong to), a mod API for sound
(after the events settle), Steam Audio or any real propagation, music in the engine.

## Log

**11 Dec. Steps 1–3.**
- **1. `library/sound`** (`catalogue`, `pick`, `voice`). No surface list in code: a block's matter alone can't
  say it (logs and leaves are both wood, grass and dirt both silica, snow and ice both water), so a place is its
  `Hold` (solid, loose, turf, foliage, plant, liquid) and what's known of its grain, density and hardness, and each
  set in the store says the same of itself; the nearest set held the same way is the one heard. A new surface is a
  new set. `Picker` never repeats the last grain. `voice` bags: `shape::grain` (material and force), `medium::through`
  (air density, under water, the body's own path), `space::blocked` and `space::echo` (Sabine on the room's
  absorption). `bun test:hot sound`: 15 cases, 399 assertions, the committed store among them.
- **2. `bun sweep:sound [event]`** (`scripts/bake/sound`: `model.py`, `generate.py`, `cut.py`, `sweep.py`,
  `sweeps.json`). The model's environment is `.output/sound/model` (pinned commit; set up by the script if missing).
  Its latents are decoded here, not through the library's `generate()`, which clamps to ±1. `cut.py`: hits found
  on a 5 ms loudness envelope, within 30 dB of the take's loudest; mono, high-pass 40 Hz, 2/15 ms fades, loudest
  50 ms levelled to the sweep's dBFS, peak ≤ −1; dropped with why: too short, too long, two hits, a floor under
  30 dB below. The footsteps: 8 surfaces × 2 prompts × 3 seeds = 48 takes in ~50 s, every set filled to 12 grains
  (96, 928 KB). A second run makes and stores nothing.
- **3. Staging:** `assets/sound` → `.output/games/terraverse/sound`. The store's loading at start moves to step 4:
  `client/sound` owns the catalogue. Sounds credited in `assets/CREDITS.md`.

**11 Dec. Steps 4–6: the infra laid out, then heard.**
- **4. Block sound facts on the wire** (protocol 120). The server derives each block's `sound::Matter` from its
  matter (`server/game/sound/derive`: hold from groups and state; density by volume, hardness and grain by share,
  a rock's own grain over its minerals'; `air` is the matter's name for nothing, so no sound) and sends it in the
  node definition (`shared/game/content/sound_wire`), replacing Luanti's three `SoundSpec`s. Substances gained
  `hardness` (Mohs).
- **5. `client/app/output/sound`** (namespace `audio`), replacing Luanti's manager and `SoundMaker` (deleted):
  `Device` (OpenAL Soft, EFX table, HRTF), `Bank` (every grain decoded once into a buffer; stereo refused), `Voices`
  (48 sources, a low-pass each, all sending to the reverb), `Reverb`, and `Audio`, the door and boot root. Luanti's
  `ISoundManager` stays as a dummy for the client's sound packets until step 7 (`TEMP` in `sound.h`). A broken store
  stops the game with why; no device plays on silent and logs it. Settings: `effects_volume` ("World volume"),
  `sound_hrtf` (auto/on/off). `Hearing` (`client/world/player/hearing`) is the module Game holds: `Footfalls`,
  `Handwork` (dig, shovel bite, chop), `Surroundings`.
- **First listen in game (the developer):** sounds heard, but steps didn't land with the feet and sounded dry. The
  grains' impacts were 6–160 ms in (peaks up to 0.4 s), some held 2–3 hits, grass ran 0.6–0.7 s.
- **6. Sync, force, space:**
  - *Sync:* `cut.py` cuts each grain to its one impact (from 20 dB under its peak; what's before, a scuff, cut away),
    refuses a grain slower than `attack` to its loudest (35 ms; grass 50) or with a second impact (a 10 dB rise after
    it peaked), and trims a long tail rather than refusing it. Onsets now 6.5 ms mean, 37 ms worst (222 grains).
  - *Force:* each surface swept soft (sneak, force 0.3, −27 dB), ordinary (walk, 1, −20) and hard (run, 3, −14);
    `Set.force`, `Catalogue::find(event, matter, force)` (nearest matter first, then nearest force among its takes).
    `Footfalls` takes each foot's downward speed from the posed figure (`Posing::foot`), held 0.1 s (a foot's
    planted once still, just after it struck), energy as its square; 80 ms up before a new step. `STRIKE` (1.2
    nodes/s = force 1) is a guess, `TEMP`, logged per step ("Footfalls:" in debug.txt, verbose) to be set from play.
    `Picker::vary`: ±3% pitch, ±2 dB each play. A softer blow is now duller; a harder one is its own takes.
  - *Space:* `Surroundings` casts 32 rays (24 nodes, 4 Hz) from the ear; solids, water and leaves meet them;
    `space::room` gathers them, `space::echo` gives decay, wet, the first reflections' delay and brightness, and
    `Reverb` (EFX reverb, eased over 0.6 s) plays it. HRTF on OpenAL Soft's own call by default.
  - Run: engine built, `bun test:hot sound` (18 cases), every library's hot tests, 110 engine modules green, headless boot clean, UI typecheck.
    Occlusion isn't wired: every sound so far is the player's own; it comes with others' sounds (step 7).
- **Second listen (the developer):** better in the scene, but most steps silent. Measured with a probe walking the
  real figure (`Posing` over the motion store, flat ground, 1.5–7 nodes/s): every plant fires, never flickering;
  but a foot comes *down* at ~0.5–0.7 nodes/s whatever the pace, so against the guessed `STRIKE` of 1.2 nearly every
  step played the soft takes (−27 dB, and grass's soft ones a faint swish). A foot's *whole* speed in the figure's
  frame (`moving()` plus its swing) does follow pace: 1.45 creeping, 2.7 walking, 3.9 running. `STRIKE` = 2.7, set
  from that (no longer TEMP): creep 0.29 (soft), walk 1.0, run 2.1 (hard). A foot on cut ground finds the node
  under the one at its feet when that one's air. Chops: `chop/wood` swept (axe and hatchet, 12 grains), heard each
  time an axe's swing lands on what it fells.
