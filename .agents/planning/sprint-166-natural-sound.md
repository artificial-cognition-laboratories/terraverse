# Sprint 166: sound that sounds outside

Sprint 163 put the world's sounds in, placed and echoing. Walking about, everything sounds like a small room
(Cody, 11 Dec 2026: "very echoey ... like im in a small room"). This sprint makes the surroundings honest: a plain
dry, a forest a soft dull wash, a cliff a slap, a cave a long ring, from the world's shape and matter, never a rule
saying "outside".

## Why it rang

`Surroundings` cast 32 rays from the ear, each stopping at the first thing it met; `space::room` called what
fraction met something "enclosed", their mean distance the room's size, and `space::echo` made a Sabine cube of it.
On a grass plain 15 of the 32 point down and meet the ground within a few metres: half enclosed, a 4.7 m room,
0.28 s of reverb 27 ms after the step. A small room exactly. On bare stone the same sums gave a 5 s cathedral.
And the reverb's reflections had a floor (0.1 + …), five times EFX's default, so even nothing around slapped.

The ground under you isn't a room. A step's sound meets it once and goes up into the sky; that one bounce, a
millisecond or two behind, is already in the grain (each was recorded on a ground). Reverb needs sound thrown
between surfaces, again and again.

## Plan

1. **Rays bounce.** Each ray, at what it meets, goes on: mirrored off a block's face or water's, scattered any
   way off leaves. Up to 3 bounces; one that goes its reach meeting nothing has escaped to the sky, which keeps
   nothing.
2. **The echo from the paths** (`library/sound`, `space::echo(paths)`):
   - *Reflections* (EFX's early ones): what the first bounce throws straight back, by how squarely it met and how
     much it keeps, counted only past 3 m (nearer ones fuse with the sound itself: the precedence effect). Their
     delay: there and back.
   - *Tail* (the late reverb): what's still bouncing after two bounces. On a plain, nothing (ground, then sky).
   - *Decay*: the tail's survival per bounce and the distance between bounces (Eyring's form):
     RT60 = 13.8 · path / (343 · −ln keep).
   - *Brightness*: how much of the highs what was met keeps, by the energy it threw back.
3. **The reverb plays them as EFX has them**: its gain at its presets' 0.32, reflections and tail levels from
   the echo, from zero (no floor).
4. **Tests on made-up places**: a plain nearly dry, a stone hall long and loud, a lone cliff a reflection with
   no tail, a wood duller than stone.
5. **Listen.** Cody, in game: a plain, a wood, a cliff's foot, a cave.

Later, not this sprint: a quiet bed of wind and leaves (a world that's silent between steps sounds like a
studio, however right the steps), and each source's own reflections (step 7 of sprint 163, other players).

## Log
**11 Dec.**
- **1–4.** `Surroundings` casts 48 rays, each up to 3 bounces: mirrored off the face it crossed (the axis it was
  going most along, at a corner), scattered off leaves (a hashed way, different each casting so the wash averages).
  `space::echo(paths)` replaces `Room`/`room()`: reflections by facing × kept, past 3 m; tail what's left after two
  bounces; decay by Eyring from the bounces after the first (a leg to the sky a step that kept nothing). The reverb
  holds EFX's gain at 0.316 and sets reflections and tail from the echo (1 = EFX's cave preset's 0.5 and 0.706),
  from zero. On made-up places: a grass plain early 0.04, no tail, 0.1 s; a stone plain the same, early 0.08; a
  cliff 20 m off early 0.27 at 103 ms, no tail; a wood early 0.41, tail 0.27, dull (0.62); a 6 m stone hall
  early 0.69, tail 0.97, 8 s (the cap: bare granite keeps 98.6% a bounce). `test:hot sound` 12 cases pass; the
  engine builds. Not yet heard.
