# Sprint 175: fauna, and the faunagen lab

A new library, `library/life/fauna`, that makes creatures' bodies from genes, and a third lab,
`bun dev:faunagen`, for finding species among them by eye, as floragen does for plants (sprint 173). Asked
for by Cody, 16 Dec 2026: "not to generate behaviour, just to get us skeletons", species picked first and
given behaviour later.

**The direction it serves:** creatures are **body plan × genes**. A plan is the layout (four-legged,
bird, fish, snake, insect), written by hand, one at a time, as real engineering. Genes are everything
inside a plan (proportions, build, stance, neck, tail, coat), and they're generated. As with plants since
sprint 171, the world never invents layouts or blends freely: species are tight gene ranges picked in the
lab, so players can learn them ("deer-shaped grazes and runs"). Behaviour comes later and only decides
where to go and how fast. The body decides how that looks.

**Motion is the quality bar, not the skeleton.** There are no recorded clips for a generated creature, so
each plan carries its own procedural locomotion, and the lab shows every creature moving, never standing
still. A creature that slides its feet or floats is a failed body, however well proportioned.

**This sprint: one plan, four-legged animals.** These are the hardest of the easy plans and the ones
players judge most harshly. If a generated deer, boar, wolf and bear walk well on a slope, the approach
holds. Fish, snakes, birds and insects are later sprints, each a row in the plans table.

**The measure:** Cody runs `bun dev:faunagen`, starts from the deer preset, and watches it walk, trot and
gallop on flat ground, a slope and steps, with feet planted (no sliding) and the head held steady. He
steps through neighbours to something boar-like and something wolf-like, favourites each with a note, and
`library/life/fauna/lab/candidates.json` holds them, each with a thumbnail and exactly regrowable.

## Decisions

- **Its own library, not `library/figure`.** The figure's `Bones` is a human with named fields (thigh,
  shin, upper[2]…) and moves by recorded clips. Fauna needs a general bone tree and procedural gaits.
  `library/life/fauna` sits beside flora, with its own CMake target and `library_boundary` (allowed:
  itself and `library/base`). Whether the player's figure becomes a plan one day is a later question.
- **Floats, not fixed point.** Flora is fixed point because the client makes land itself and must agree
  byte for byte. Creatures aren't land: the server decides where one is and what it weighs, and clients
  draw. A candidate stores its genes, so it regrows exactly on the machine that drew it, and that's all
  the lab needs.
- **A creature is a rig, posed each frame.** The library's shape:
  - *plan × genes → rig*: a bone tree (parent, rest offset, length, girth at each end), its feet, and the
    body's mass, centre and shoulder height.
  - *rig → body*: a tapered square beam per bone (flora's wood look, the world's sixteenths), plus a few
    box parts on the head (snout, ears). Coat colours by region (back, belly, legs, face).
  - *rig + gait state + ground → pose*: a rotation per bone, each frame. Drawing a pose is a few dozen
    beams, cheap enough that every view in the lab is drawn live, thumbnails included.
- **Plans are a table** (`PLANS`, keyed by `enum class Plan`): each row has its genes' ranges, its rig
  builder, its gait and its presets. This sprint ships one row (`Quadruped`), but nothing outside the
  table names it.
- **Quadruped genes, about 16, each with a range and a word (as `flora::GENES`):** shoulder height (m);
  build (slender to stocky); leg length (of body); stance (plantigrade bear, digitigrade wolf, unguligrade
  deer, which sets the foot and lower-leg proportions); back slope; spine flex (stiff horse to supple
  cat); neck length and set; head size; snout length; ear size and set; tail length and thickness; and
  the coat's colours. Presets: deer, boar, wolf, bear, horse.
- **The gait comes from the body, not an authored table** ("realism serves play"):
  - Gaits are a table of footfall phases and duty factors: walk, trot, canter, gallop.
  - The gait is chosen by Froude number (v²/gL, from leg length): walk under ~0.5, trot to ~2.5, gallop
    above. Stride length and cadence follow from it.
  - Top speed, and the speed at each change of gait, therefore come from the genes. The lab shows them.
- **Locomotion is a leaf, `Walker`.** It holds each foot's plant and the body's state. Each frame it is
  given velocity, turn rate and a ground function (height and normal at a point, like `figure::Posing`'s
  `Ground`). Feet plant and stay planted; a swing foot lands on a place found ahead by the ground; legs
  reach by two-bone IK (three-segment for unguligrade, the hock following). The body bobs with each
  footfall, the spine flexes in a gallop, the head holds level against the bob, and the tail and ears
  follow as springs. Pure: what the lab draws and what the game will draw are the same answer.
- **Mass is derived:** the body's shapes × a flesh density. Shown in the lab beside shoulder height and
  the speeds, so "is this a cat or a cow" is a number as well as a look.
- **Share what floragen and faunagen both do, don't copy it** (STANDARDS: the same block in two
  siblings). These are generic already, or nearly:
  - the shelf (candidates.json, thumbnails, notes);
  - the bench's moves over a list of ranged numbers (set, hold, roll, neighbours, back);
  - the view's grid, scale figure and turned camera;
  - on the page: the gene rows, favourites and thumbnails.

  They move to `lab/common/` and `interface/src/lab/common/` first, and floragen moves onto them with its
  tests unchanged. What's left in each lab is its specimen, its grower or rig, and its view's contents.
- **The lab's own:**
  - `client/app/shell/lab/faunagen/`: specimen (plan, genes, individual), view (the creature moving on a
    ground), verbs, door.
  - `interface/src/lab/faunagen/`, `bridge/faunagen.ts`, and `faunagen.*` verbs in `bridge/types.ts`.
  - Registered in `lab.cpp` beside floragen, saving into `library/life/fauna/lab/candidates.json`.
  - `bun dev:faunagen` in both package.jsons.
- **The view's ground is a treadmill:** the creature moves on the spot and the ground scrolls under it.
  Grounds are a table: flat, slope up, slope down, steps, rough. Controls on the page: speed (or a gait
  to hold), turning, ground. The main view turns and zooms by the mouse; neighbours walk at one shared
  speed, so they compare side by side.

## Not this sprint

Behaviour, spawning in the world, Jolt bodies or ragdolls, sound, smooth or skinned skins, horns and
antlers, and every other plan. Nothing reaches a world, so no world code bump and no protocol change.

## Steps

0. **Share the lab's common parts.** Shelf, bench over ranged numbers, view furniture, page components,
   all into `lab/common`. Floragen on them: `TestFloragenLab` and the page unchanged in use.
1. **`library/life/fauna`**: door `fauna.h`, `README.md` (as flora's), `plan/` (`PLANS`), `genes/` (the
   quadruped's genes and presets), `rig/` (plan × genes → rig, mass), `body/` (rig → beams and coat),
   CMake target and boundary. Tests in the library's `tests/` (`bun test:hot fauna`): every preset and
   random genes within range give a connected rig with no NaN, feet at the ground at rest, mass within
   the plan's bounds.
2. **`gait/` and `Walker`**: the gait table, the choice by Froude number, foot planting, IK, bob, spine,
   head, tail. Tests: a planted foot moves less than 1 cm in world space while planted, at every gait on
   flat ground and a 20° slope; the gait changes up and down at the speeds its legs say; no leg is
   asked to reach past its length on the test grounds.
3. **The lab's engine side**: specimen, view on the treadmill, verbs, door, `--lab faunagen`.
   `TestFaunagenLab`: specimen round trip to the bit, moves and back, refusals, the shelf's file.
4. **The page and `bun dev:faunagen`**: genes, plan, speed, ground, main view, neighbours, favourites,
   and mass and speeds shown.
5. **Checks**: `bun check --changed`, `bun test:hot fauna`, typecheck and the UI build. The lab booted
   on a headless sway (never the desktop) and screenshotted moving. Cody's eye in the window is the
   real check.

## Birds (the second plan, 16 Dec)

Cody: "lets get our other lineage in next. birds would be a good one." A bird is a new row of `PLANS`, never a
branch: its genes, presets and rig builder, its gaits, and how it carries its upper body.

- **Rig, generalised:** legs, torso sections and ears become lists (a quadruped's four, three and two; a bird's
  two, two and none), and a rig gains wings. New parts: `Wing` (a folded wing's three bones: arm, forearm, hand)
  and `Shank` (a bird's bare tarsus, one cube thin). The beak is the snout, painted as the bare parts (the coat's
  feet colour: a duck's orange bill and feet, a crow's black).
- **Gaits by plan:** each plan's rows (a quadruped's walk, trot, canter, gallop; a bird's walk and run, or hop
  for one that hops, by its genes), chosen by Froude as now.
- **The walker, split:** the footfalls (cycle, planted feet, swings, IK, crouching downhill) over any number of
  legs, shared; the upper body by plan (`Carriage`, an interface with two real implementations): a
  quadruped's neck, head, ears and tail as now; a bird's head bobbing as it walks (held still in the world, then
  thrust: a pigeon's), folded wings, its tail fanned and bobbing.
- **Grain by size:** a finch at the world's 1/16 is two cubes. A model's grain is the coarsest of 1/16, 1/32 and
  1/64 that gives its body a dozen cubes or more, as a sprite artist draws each creature at a size it reads at.
  (Answers the small-creature question below, for now.)
- **Genes (~16):** length, build, legs, posture (level .. upright), neck, neck curve, head, beak length, beak
  depth, beak curve, wings, tail, tail fan, toes, hops, head bob. **Presets:** finch, crow, duck, heron, chicken.
- **Not now:** flight (wings spread and flapping is a pose; flying is a controller: its own step), perching,
  swimming.

## Open for Cody

- ~~**The look**~~: answered 16 Dec, cubes at the world's grain (`voxel/`; the Log).
- **The grain for small creatures:** one grain for all (a rabbit is 3–4 cubes tall), or finer below a size?
  The lab's 1/32 look is there to judge it by.
- **Presets:** deer, boar, wolf, bear, horse, or others you'd rather start from?

## Log

- **16 Dec, steps 1 to 4 built, step 0 waiting** (Claude, with Cody's go-ahead, "lets do this").
  - **Order changed:** the floragen session was mid-edit in `lab/floragen/` (paint, then voxel ground), so step 0
    waits for it. Meanwhile faunagen was built on its own, sharing what it could without touching floragen's files:
    the shelf was written once, generic, as `lab/common/shelf` (floragen moves onto it in step 0), and the page uses
    floragen's `Thumbs.vue` and `GeneRow.vue` in place (they move to common then). Still duplicated, for step 0:
    the verbs' field readers (`text`, `number`, `whole`, `refusing`), the view's turned camera and figure, and
    `Favourites.vue`.
  - Step 1: `library/life/fauna` (genes, plan, rig, body; its own target and boundary). Presets: deer 108 kg,
    horse 682 kg, bear over three wolves. `bun test:hot fauna`.
  - Step 2: `gait/` (the gait table by Froude, `reach` (IK, the hind cannon parallel to the thigh), `Chain` (tail,
    ears), `Walker`). What the tests found and fixed, each a real gait bug: going downhill a leg was asked past its
    length (now the body crouches, no further than 30% of a leg, and a foot it still can't reach lands short); a
    front cannon held plumb put the knee out of reach (it leans toward the leg's line, or away when folded tight);
    a crouch toward a foot already left behind pulled the body to the ground. Every preset at four Froudes on flat
    and 20° up and down, and 40 random creatures over flat, down and steps: feet planted to the bit, no bone off
    its length by 1 cm, ankles on the ground.
  - Step 3: `lab/faunagen/` (specimen, bench, view, grounds, door, verbs), `--lab faunagen`. `TestFaunagenLab` 6/6.
    `shell::Quads` draws a face from the side (c1−c0)×(c2−c0) points to: the body and ground are wound so (a
    headless run showed ground wound the other way invisible); floragen's view's figure boxes are wound inward,
    told to its session.
  - Step 4: the page (`interface/src/lab/faunagen/`, `bridge/faunagen.ts`), `bun dev:faunagen`.
  - Checks: `bun check --changed` (118 modules, the UI's types), `bun test:hot fauna`. The lab run on a headless
    sway and screenshotted: a deer walking (Froude 0.48, feet down by the walk's sequence), neighbours walking,
    ground, the readouts; a gallop over steps (walk set in code for the run, then put back). **Not seen:** a
    person's clicks (the headless sway takes none), favourites and their thumbnails made from the page (the shelf
    is tested; the thumbnail is floragen's code). Cody's to try in the window.
- **16 Dec, step 0 done** (floragen's ground landed, its session agreeing). `lab/common/`: the shelf (floragen's
  favourites moved onto it, its one candidate's `size` now under `about`), `intent` (the verbs' field readers),
  `orbit` (the turned camera), `figure` (the scale figure, its boxes wound out). The page's `lab/common/`:
  GeneRow, Thumbs, a generic Favourites, `types.ts`. TestFloragenLab and TestFaunagenLab 6/6; floragen's session
  checked its side.
- **16 Dec, the look: cubes** (Cody: "our proper voxel art style… like minecraft but higher quality, but still
  ultimately blocks"; the plan's beams-or-boxes question, answered). `voxel/`: the bones' rounds blended at their
  joints (`shape`), filled once standing with cubes of a grain, each riding its nearest bone (`Model`), painted as
  pixel art (`paint`: the coat, a dithered belly seam, flecks, eyes, nose). Nothing under two cubes across. The
  lab's look: 1/16 (the world's grain), 1/32, Bones. Seen in it, and changed: a leg's joint now sits high inside
  the torso (`JOINT_IN`), so the upper leg is the body's and the leg shows from the belly down, not stilts under
  a plank; a neck thick to its middle; deer, wolf and bear presets deeper in the body. `fauna.model` tests: every
  face wound out, on the grid standing, each still a cube's side walking; 30 random creatures. Next to try:
  pattern genes (spots, stripes, socks, blaze), ambient occlusion per cube, then the walk.
- **16 Dec, the renderer refined; walking somewhere** (Cody: "point and click for the viewer… .4m/s default";
  a hole in the boar's leg; "the head separate? …at some point we'd need them to turn anyway, so we either stretch
  or overlap"). Both, each where it serves:
  - Each bone's cubes laid along it, the torso's on the body's one grid; where rounds overlap the torso claims,
    then the head (`Field`'s claim): legs as clean columns, the head a clean block that turns on its neck. Seen
    by colouring cubes by bone: the torso's sections stepped against each other as the spine moved.
  - Stretch: a corner near a joint goes part way with both bones (`skinned`), so the body is one skin; overlap:
    each bone's hidden cubes of its own round fill a bent joint (the boar's hole).
  - The round squared (`SQUARE` 3.2): a round body cut into cubes was terraces down its flanks, read as lumps.
  - Corner shading as Minecraft's smooth light (`CORNER_LIGHT`), the diagonal chosen by it; a smaller nose.
  - Walk: speed in m/s (0.4 to start; each no faster than its top). A click on the main view's ground sends it
    there (`Orbit::clicked`, `ray`; marched to the ground), a mark where; it turns toward it, slows to arrive,
    stands. The main camera stays put in the world now; thumbnails still turn with theirs. Seen on a headless
    sway (a click by XTEST: its XWayland won't move the pointer, so the test shifted the pick in code, since put
    back): the boar turned, walked to the mark and stood.
  - `fauna.model`: faces out, joints shared, walking: 80% of faces within a quarter of square, none past six
    cubes (a knee bent near square stretches its outside face three or four; a horse's neck root swung wide, near
    six). Unchecked here: `bun check --changed` red on TestFlora, TestFloraFruit and TestFarFormat's goldens,
    floragen's work in progress in flora (none of it touched here).
- **16 Dec, birds** (Cody: "the stretching is a little too much under the arm… lets get our other lineage in
  next. birds would be a good one"):
  - Under the arm: a joint's skin is two-way on the spine, neck and head, one-way at a limb's root
    (`BOTH_WAYS`): a leg's corners blend into the body, the body's don't follow the leg (it webbed the leg to
    the belly). Seen on the deer.
  - The second plan, as a row (`PLANS`), with no branches on plan: rig lists (legs, torso, ears, neck),
    `Rig::gaits` (`Run`, `Hop` beside the quadruped's four), `Wing`, `Wings`, and the parts `Wing`, `Shank`, `Fan`
    in every per-part table. The walker split: the body and feet over any legs; what rides on them a `Carriage`
    (an interface, two real ones in `gait/carry/`), the table of them by plan.
  - A bird's leg folds its own way (`Fold::Bird`: knee hidden in the body, foot bone about plumb; a quadruped's
    hind pantograph made a heron a zig-zag). Its hips high in its back. A bird is 0.4 of its shape as flesh
    (`PLUMAGE`): finch, crow, duck and chicken weigh near their birds (tested).
  - The head bob: held still in the world for 60% of each step, then thrust ahead (`carry/bird.cpp`), by gene.
  - Small creatures in finer cubes (`grainFor`): a finch at 1/128.
  - Found on the way: a foot's landing place was a step stale, which a finch moving a fifth of its leg a frame
    never caught up to downhill; and a crouch to exactly a leg's reach rounded out of it. Both fixed for all.
  - Seen on a headless sway: the five presets side on, walking. Duck and crow read; the chicken lacks a comb, the
    heron is coarse at the world's grain (0.8 m tall: 13 cubes) and its drawn-in neck kinks as one bend; the
    finch's toes are blobs. Not seen: the head bob moving, the hop moving (only stills).
  - `bun test:hot fauna` green (17: birds in every case, gaits by genes, birds' weights). `bun check --changed`
    red only on TestFarFormat (the far work in progress, not touched here).
- **16 Dec, spine, sprawl, flight** (Cody: "what do they look like flying… soaring, flapping for take off";
  "quadrupeds… might need spine movement"; "lizard like 4 leg creatures, with legs to the side"; "lets build
  these out properly"):
  - **Spine.** Each end of the body is a girdle (`BodyFrame::hinds`, `fronts`): it swings toward the leg it carries
    forward (by the gait's offsets, so a walk's diagonal pairs bend the trunk in a C, alternating, as a lizard's
    does) and drops on the side whose foot is up. Everything placed on the body (leg tops, neck, tail, wings) is
    placed through it; the torso is a cubic leaving each girdle along its line. The body shifts a quarter of the
    way over the feet holding it up. Table columns `yaw`, `roll`; `Rig::wave` scales the swing.
  - **Steps.** A landing foot is placed along the turn, not straight on; turning on the spot steps (its ends' speed
    round the turn is its speed). Tests: the spine swings walking and is still standing; every plan turns on the spot.
  - **Sprawl** (a quadruped gene, 0 a mammal .. 1 a lizard): legs at the flank, the foot out to the side by 1.3 of
    its height, the leg 1.4 of its line (so the elbow stands above the shoulder), bent out and up (`Leg::splay` in
    `reach`), a body twice as wide, the spine's wave 1 + 4·sprawl², top speed down to 0.15, the tail trailing on
    the ground (the carriage keeps it out of it). Ears may be none. Presets lizard, crocodile, newt. Seen from
    above: legs out, the trunk swinging. The crocodile's sections step against each other at its swing; the newt
    is chunky at 1/128 (legs two cubes).
  - Found: a tail's top was painted its belly's colour (a bone pointing back had its up down); fixed for all.
  - **Flight.** `fauna::Flyer` poses a bird from where its hips are and how it moves: power from holding height
    (0.35), climbing, slower than its gliding speed, speeding up; glides only coming down; wingbeat 3.98·m^-0.27 Hz
    (a crow 4.6, a finch 11); the wing down and forward, up folded with the hand trailing, swept back gliding
    fast; banked into a turn (atan v·ω/g); nose up slow and flaring; legs standing on the ground while it reaches
    it (pushing off, touching down), else down near the ground, tucked behind higher. The lab's `Flight` (behaviour,
    the lab's): up ahead to twelve of its heights, a circle twenty-five body lengths wide; down where clicked,
    slowing, to stand. "Take off" / "Land" in the lab, a click lands it; the page hears `flying`.
  - Seen on a headless sway (a temporary trigger, removed): the crow and duck take off beating hard, circle
    beating at about 40%, flare wings up and legs out, land on the mark and walk on. Not seen: soaring (nothing
    rises yet: a bird only glides coming down), a finch's or heron's flight; the main camera keeps its direction, so
    a bird flying at it passes close.
  - `bun test:hot fauna` 23 green; `bun check --changed` green.
