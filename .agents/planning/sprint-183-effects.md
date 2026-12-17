# Sprint 183: effects that look like magic

Asked 17 Dec, the start of the magic arc (a PoE-like mod: forms × materials with affixes, skill gems and supports,
currency as crafting). Magic must be 3D, voxel and real time, and look powerful. Today's effects are Luanti's
camera-facing sprites (`client/views/game/sky/particles.h`), sent from the server one spawner at a time (the arms'
flashes and blasts, `server/game/arms/effects.h`). Light is baked per node, so nothing glows on what's around it.
This sprint builds the engine under the magic: voxel effects, lights that move, and the glow. Spells and the mod
come later.

## Decisions

- **Effects are voxels, not sprites.** These are lit, shaded cubes at the world's grain or finer, shrinking towards
  a glowing core. One instanced draw for each material (opaque, emissive, additive). The world's look extends to
  its magic.
- **A new library, `library/render/effects/`.** It follows the standard layout: the door `effects.h`, `tuning.json`
  and a lab. It's pure: it sees `platform/` and is handed what it needs to collide against. The engine adapter
  (`src/client/render/effects/`) turns the map and camera into its inputs.
- **Simulated on the GPU.** Voxels live in flat buffers (position, velocity, size, colour, emission, age). A
  compute pass steps them, with gravity, drag, curl noise, vortex and attractor forces. They collide against an
  occupancy texture of the blocks near the player, so sparks bounce and embers settle. The CPU touches emitters
  only. GL 4.3 compute is fair game (macOS isn't a constraint).
- **An effect is data.** An `EffectDef` gives its emitters (a point, sphere, ring, cone, line or trail; a rate or
  a burst), its forces, its curves over life (size, colour, emission), its lights, and its sub-effects on death or
  impact. Effects are declared in a mod's content and baked at `terra prepare`, like its art.
- **Sent once, played everywhere.** The server sends `play(effect, at, dir, seed, attached-to?)`. Each client runs
  it the same way from the seed, so there's no traffic per particle. This is a new packet and a protocol bump. The
  old Luanti particles stay until arms moves over to the new system (step 6).
- **Lights that move.** Clustered point lights in the world shader (a budget of 256, culled to tiles on screen).
  They're added on top of the baked node light, and fall off with distance and a cheap occlusion term.
  Effects and their emitters own the lights.
- **HDR emission into bloom.** Emissive voxels write above 1. The second stage's bloom
  (`client/render/pipeline/secondstage.cpp`) is fed from them with a threshold and a tunable radius. Heat
  distortion, screen flashes and shake each sit behind a setting. A setting caps the voxel and light budgets for
  weak GPUs.

## Steps

1. **The library and its lab.** Buffers, the compute step, the instanced draw, `EffectDef` parsing
   (`errors.json` for a bad def). `terraverse --lab effects`: an effect's def edited live beside it, in a dark
   scene and on a meadow. Proof: 50k emissive voxels at 60 fps in the lab, the cost shown per pass (gputime).
2. **In the world.** The adapter, the occupancy texture round the camera, depth tested against the map, sorted
   blending for the additive pass. Proof: a burst on the meadow bounces off the ground and lies on it.
3. **Lights.** Clustered lights in the world and far shaders, a light on an emitter or a voxel group, HDR
   emission into bloom. Proof: at night, a moving orb lights the grass and trees under it.
4. **Over the wire.** `TOCLIENT_EFFECT` (protocol bump), effects declared in mod content and baked, a mod verb
   `effects.play`, attached effects that follow an object. Proof: a test mod's command plays a fireball, and two
   players (`--profile two`) see the same one.
5. **The first shapes.** Trails behind a moving emitter, branching lightning made of voxel segments, a ring
   wave and a dome. Proof: four reference effects in the lab, saved as fixtures (fireball, frost nova, lightning
   arc, shield).
6. **The arms move over.** The muzzle, tracer, impact and blast become effect defs, and Luanti's particle path is
   kept only for what still uses it (raise it if that's nothing).

## Checks

- `TestEffects*` (hot): def parsing and refusals, the same seed playing to the same state on the CPU reference
  step, the light clusters' culling.
- A probe check: a mod plays an effect, and the packet reaches a headless body intact.
- By eye (the developer, in game): the reference effects at noon and at night, with bloom on and off; the frame
  cost at the budget.

## Not this sprint

Spells, mana, items with affixes, sockets, projectiles as an entity kind, and effects acting on the world (heat,
impulse, debris, decals). Those are the next sprints of the magic arc, and this one is built so they only add data
and verbs.

## Log
- **17 Dec, step 1 built: the library and its lab.** `library/render/effects` (render tier): `EffectDef` as data,
  read from JSON and written back (`read.cpp`, `write.cpp`, refusals as `TERRA-EFFECTS-001`), baked curves, `Playing`
  (slots, seeded throws spread along a moving effect's way) and `Pool` (flat arrays; gravity, drag, churn as curl
  noise, swirl, pull; bounce and settle against blocks; capped, drops counted). `src/client/render/effects/draw`:
  a cube a voxel, one instanced call a blend (`effects_shader`); solid lit and written to depth, glow screened and
  not. The lab: `bun dev:effects`, the file's effects listed, the open one's definition edited as JSON on the page
  (played as it's typed, refused with where and why), still, circling or thrown, ×1 to ×200, night or day, Save.
  Kit: `CodeArea`. Reference set: fireball, frost-nova, sparks, arcane-orb, shield (`lab/effects.json`).
- **Decided while building: the step is on the CPU for now**, not the GPU as planned. It's what makes a seed
  replay alike everywhere, what the tests check, and it costs ~1 ms for 35k voxels (step) plus ~1.7 ms to build and
  send the instances, at the lab's 80 fps cap. A compute step comes when the budget needs it.
- **Glow is screened (one + one − src), not added**: added, a few overlapping went flat white. Real headroom waits
  for HDR (step 3).
- Checked: `bun test:hot effects` (13 cases: reading, refusals, round trip, the reference file; bursts, rates over
  uneven steps, seeds, the cap, settling, stopping, trails, curves), the engine built, the UI's types, the lab run on
  a headless sway and its frames read (all five effects, and 35k voxels). Not checked: the lab by hand (clicking,
  editing, Save), anything in a world (step 2).
- **17 Dec, steps 2 and 4 built, and the first items (sprint 184's spells, brought forward on the developer's
  word).** Effects are mod content: `content.effects.create(name, def)` (the lab's JSON), sent in the content op
  (sidecar protocol 14), read and baked when the world starts (`server/game/effects/played`: a wrong one stops
  it, naming the effect). `TOCLIENT_EFFECT` (0x77, protocol 127, `shared/game/effects/wire`): define, play, move,
  stop; a definition sent to each player once, before its first play; a player within 160 nodes is told. The
  client (`client/world/effects/view`) plays them from definition and seed, carries a moving one on at its
  velocity between moves, collides with walkable nodes (the library a half node over from the map, so a node is a
  cell), and draws after the solid world.
- **Spells** (`ItemDef.spell`; `shared/game/magic/spell.h`; `server/game/magic`; client `client/world/magic/casting`):
  nova, slam (half circle on the ground ahead) and bolt (flown by the server, landing as a nova where it strikes a
  block or body). Where one lands, blocks with matter are heated to at least, or chilled to at most, its
  temperature (`matter.world->heat`, `touch`), and bodies but the caster's are harmed; creatures are thrown.
  `magic.cast` with the aim, a cooldown each (the server's, the client's only to not send). UI value `magic`.
- **`@terraverse/magic`** (`registry/mods/magic`): Staff of the Long Winter (frost nova, 240 K), Emberwake
  (fireball, 1300 K), Ashbringer (flame slam, 1100 K), Rimecleaver (ice shard, 250 K); six effects.
- A gun's `effects: { muzzle, impact }` is read and carried to the engine, but **not played yet**: arms still use
  particles (step 6). The Cinderbore waits on it.
- Owed: a player isn't thrown by a spell (`TEMP`: their body is the client's); voxels are lit only by their own
  emission and the shader's sun, not the node light where they are (step 3); no mana, no affixes.
- Checked: the engine built; `tests/checks/magic.sh` (8 ok: the four spells, frost chilling water to 240 K and
  not past its reach, fire bringing a log to 1300 K); `arms.sh` (14 ok); apps/cli `bun run check` (183 pass);
  engine modules (2 red, neither this work: `TestLab.testSaved` on terragen's uncommitted tuning, and
  `TestPlanetarium.testZoomStaysOverTheBody`). Not checked: any of it seen in game.
- **17 Dec, casting a lot backed everything up (the developer, in game).** Each landing chilled or heated every
  block of its sphere, buried and air alike: ten novas left 1078 blocks awake and the matter's step at 20 ms, so
  the server fell behind and shots and effects queued. Now only a solid block with air beside it is reached (a
  pond freezes at its top): 120 awake, 2 ms. And a bolt is no longer told each server step (a reliable packet a
  tick a player each): it flies straight, so the client carries it from its play till its stop. The probe now
  holds a nova's cost (`magic.sh`, 9 ok).
- **17 Dec, steps 3 and 5 built, with attached effects and four more spells (the developer's four).**
  - *Attached effects:* a play held by an object (`TOCLIENT_EFFECT` Play carries `object` and `length`), going where
    it goes, turned with its yaw; the server re-tells what's held to whoever joins (`Played::joined`). Auras
    (`ItemDef.aura`, `server/game/effects/auras`): each held item's effect worn at the right hand, stopped when it's
    put away or its holder leaves. Every magic item has one (frost mist, embers, static).
  - *Lightning:* the library's `bolt` shape, a jagged walk along the way with three forks, made again each
    `flicker` s; a play's `length` stretches it to what it struck. Spell kind `chain` (Stormcaller): the body nearest
    the aim within 20°, then `count` jumps each within `reach`, an arc and a jolt each.
  - *Light (step 3, as far as a first pass):* an effect's `light` ({ colour, radius, intensity curve, fade }); the
    library gives each lit effect's light each step (`Effects::lights`), the client sends the 8 worth most to the eye
    (`client/render/effects/lights`, a uniform factory like daylight's) and `include/effect_lights.glsl` adds them in
    the nodes and object shaders. Not yet: grass, plants and the far view; no shadows; no HDR or bloom from them.
  - *Shockwave:* an emitter's `sweep`, its ring grown from `radius` to it while it emits; Ashbringer's slam rolls
    a ring of dust and fire out to 7 m, a meteor's to 12.
  - *Spell kinds* `line` (Shard of the Glacier: ice spikes marching, each on the ground ahead), `fall` (Heart of the
    Falling Star: a meteor from 45 m over where it's aimed) and `storm` (Tome of Cinders: 14 falls by the golden
    angle over 7 m).
  - Checked: `bun test:hot effects` (16: a bolt reaches its play's length, jagged; a sweep grows; a light where its
    effect is, fading); `magic.sh` (16: the cascade freezing a channel to lake ice all along, a meteor and a
    firestorm burning their logs, lightning striking three deer in turn, the nova's cost); arms, creatures, terra's
    183. The game run on a headless sway into a world: the new shaders compile, the land draws. Not seen: any
    effect, aura or light in the game.
