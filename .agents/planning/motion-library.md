# The motion library

How the figure's moves are made, and where it's going. Started 2026-11-28.

## The rule

The game decides, the motion shows it. Physics and the mover own outcomes (whether you clear the wall, when a
punch lands, when a stone leaves the hand); the library owns how it looks, and supplies timing (`off`, `back`,
`hit`). Nothing in the game waits on an animation.

## Where moves come from

`apps/game/scripts/bake/motion/library.json` lists every cycle and clip the game has, in header order, and prompts
being explored. Each move is one of:

Each cycle and clip is a **role** the figure plays (`walk`, `punch_right`), with one or more named **variants**
and the one `chosen`. A variant is:

- **frozen**: mocap cut once (100STYLE, CMU), its JSON kept in `frozen/<role>/<variant>.json`.
- **kimodo**: a prompt, a duration and a seed for NVIDIA's Kimodo, and `take`, the one chosen of the four it makes.
  The bake cuts the chosen take into its frozen JSON too, so `motion.json` is always made from committed JSON and
  `bun check:motion` needs no GPU.

The bake writes every variant into `apps/game/assets/game/motion.json`, the catalogue the figure reads at start
(`library/figure/catalogue.h`: refused, naming the file and the fault, if any role the figure plays is missing).
`figure::Library` holds the catalogue being played and swaps it whole (`choose(role, variant)`): a clip partway
through keeps the catalogue it started from. One library per client, owned by the launcher.

Kimodo's licence (code Apache-2.0, weights NVIDIA Open Model License) claims nothing in its outputs. It only runs on
a developer's machine; the game ships what the bake distils from it. `walk, jog and run keep their mocap
as a `mocap` variant beside the generated `kimodo`.

## Making moves

```bash
cd apps/game
bun bake:motion     # generate what's missing, rebuild the preview, cut chosen takes, write motion.json
bun run stage       # so the game reads the new motion.json
bun check:motion    # motion.json is what frozen/ makes
```

Add a prompt to `explore` (or to `cycles`/`clips`), run the bake, and open `.output/motion/takes/index.html` in a
browser (VS Code's preview blocks its script). Pick a take by setting the move's `"take"`, run the bake again. A
changed prompt, duration or seed is a new folder of takes; the old ones stay cached. Seeded takes repeat on the same
machine, not necessarily on another GPU: the committed frozen JSON is the record, not the seed.

Prompts that worked: plain and physical, one action, "a person ...", the manner said outright ("at a steady, relaxed
pace", "as fast as they can"). Cycles want long straight takes (10 s) so `cycles.py` has strides to average.

## Setting up Kimodo (once per machine)

Needs an NVIDIA GPU with ~8 GB free (its text encoder, Llama 3 8B, loads 4-bit), `uv`, a Hugging Face token in
`~/.cache/huggingface/token`, and ~20 GB of disk.

```bash
mkdir -p .output/motion && cd .output/motion
git clone --depth 1 https://github.com/nv-tlabs/kimodo.git
uv venv --python 3.10 env && . env/bin/activate
uv pip install torch --index-url https://download.pytorch.org/whl/cu124
uv pip install -e "./kimodo[soma]" bitsandbytes accelerate
```

The first bake downloads the weights (~16 GB). `generate.py` reads Llama from an ungated mirror (`LLAMA`, marked
TEMP) until Meta's own repo is reachable with our token.

## Where it's going

1. **Generated gaits** (now): walk, jog, run and sprint from Kimodo through the existing `Strides`; then back, sides
   and crouched.
2. **The catalogue as data** (done 2026-11-28): `motion.json`, roles with variants, read at start; the figure
   and movement each a library with a build-enforced boundary. The debugger's **Body tab** (done 2026-11-28)
   browses it: every role and its variants, ↑ ↓ to play each on your figure at once, "make default" writing
   `scripts/bake/motion/picks.json` (the game writes it, the bake reads it), and your figure's state now (stance,
   pace, the strides it's blending, feet, head shake, the move playing). Next: **the night loop**: sweeps of prompts
   and seeds generated unattended, each take cut and scored (pace against where it's played, head shake, skate),
   the broken dropped, the rest as candidates the Body tab lists (keep, reject) beside the shipped variants; then a
   preview figure in the tab; then `figure/motion.cpp` (677 lines) split into strides and moves.
3. **Motion matching for locomotion**: each frame, the library's best match to the body's pose, velocity and path
   ahead, in place of averaged strides: real starts, stops and turns.
4. **One verb end to end, the vault**: the mover's trigger, a sweep of takes over wall heights (Kimodo's
   end-effector constraints put the hand on the wall), matching, and the hand's IK target. Every verb after copies it.
5. **The rest** as gameplay needs them: strikes and reactions, carrying and throwing, climbing.

Real-time generation (NVIDIA's ARDY) is one to watch, not to build on: a network in every client's loop, harder to
keep deterministic for the server, and less control over feel.
