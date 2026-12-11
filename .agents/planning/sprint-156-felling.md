# Sprint 156: felling, again

A felled tree should fall like a tree and stay where it lands: it turns on its hinge wood, comes down
heavy, crown first into the ground, settles without skating, and is then simply there, as it lies,
until it's worked. Agreed with Cody 10 Dec 2026, after seeing sprint 152's fall in game: "the tree
doesn't fall naturally... moves round really jittery, doesn't thud like a tree, looks really light...
no friction. And when it turns to a static piece of land it's all wrong."

## What was wrong (measured 10 Dec)

| Seen | Cause |
|---|---|
| Light, skating, never still | It collided as every row of sixteenths of every trunk node: hundreds of small boxes catching on the voxel ground's edges. The biggest tree near the probe's spawn (329 blocks) was still moving after 40 s, so it was never laid |
| Falls oddly | One shove at the top and nothing at the bottom: the butt slid off the stump. The crown weighed nothing and met nothing: it went into the ground |
| Jitter | Luanti's object sync: a pose sent only after 0.2 nodes or 1° moved, rotations eased as three Euler angles |
| The end | `lay` replaced it with a log built from scratch along the nearest axis, the crown gone and the branches made items |
| Lag | Not the server: the fall's made in 3.8 ms and its steps cost 0.9 ms (2.1 ms on a small tree), 15.9 at worst. The client builds its mesh and its physics mirror of the boxes on its main thread; the rods take the mirror's cost away. Not yet measured in game |

Weight wasn't the cause: wood is 1500 kg/m³ here, so the big tree is hundreds of tonnes. In a rigid-body
world a heavy tree falls as a light one does; heaviness is read from scale, a fall that doesn't bounce,
and ground that doesn't let go.

## Decisions

- **A body may collide as rods**, capsules in its frame, instead of its boxes (as a wheel collides as its
  round). Its mass is still its boxes' (the wood exactly as it was), spread along its rods, plus what the
  rods add of their own (a crown's leaves and twigs).
- **A felled tree's rods are its wood's beams**, the generator's own (`flora::beams`, turned as `terra`
  cuts them), over the break: stem and limbs as thick as they're drawn. Its thin twigs and leaves are a
  few soft puffs round the crown, light, so the crown lands in the ground's way instead of through it.
- **The rods are in the machine's text** (TFM9), so the server and every client build the same body, and
  a client's mirror of it costs a few capsules.
- **It falls about its hinge wood.** The tree holds itself (a grip, its own) at the uncut wood by its
  notch, so it turns there, until it's leaning far enough that the wood tears, and then it's free, its
  butt kicking back as it will.
- **It stays where it lies.** Nothing is laid: when it's at rest it's asleep (physics stops stepping it)
  and, away from players, frozen. It keeps its wood, its crown and its pose, saved as any machine is.
  Mass is conserved because the wood never leaves it. (AGENTS.md said a felled tree is laid as a log
  where it comes to rest; it now says it stays as it lies, and working it is decided.)
- **Every machine moves smoothly** for whoever watches: while it moves, its pose is sent at a steady rate
  with its velocity, and a client draws it a moment behind, between the two poses it has.

## Steps

1. Rods: `physics::Rod` on a body, the machine's rods (TFM9), the tree's from its beams. Probe: the big
   tree comes to rest, and how soon.
2. The hinge: the fall turns on its hinge wood, then lets go.
3. It stays: no `lay`; at rest it sleeps where it lies. The log and offcut code goes.
4. Smooth motion: steady pose sends while moving; a client's pose buffer for machines.
5. The thud: where it lands is a hit (sprint 155's), dust and leaves, a shake for who's near.
6. Working it: limbing (an axe on a limb takes it, the crown falls as litter) and bucking (a cut across
   the stem makes two pieces). Their own design pass first.

## Built

### Steps 1 to 4 (10 Dec)

- **Rods.** `physics::Rod` (world.h): a body collides as capsules (`shapes::rods`), its mass its boxes' spread
  along them plus what leaf puffs add; a body of rods grips (0.9 at least), has no bounce, its spin damped
  (0.6), and isn't swept (`Discrete`): sweeping ~200 rods against the voxel ground was a third of the
  server's time and steps of 0.65 s as it landed. Machine text TFM9 carries them (`piece/crowns`: rods
  after crowns), protocol 119. `compile` gives them to the root body.
- **The tree's rods** (`fell/rods`): its beams as `terra` cuts them (`terra::stoodBeams`), over the break,
  the 160 thickest; the rest and its twigs as puffs (1 node, 15 kg/m³). Each starts its radius clear of the
  break; the butt's (2 nodes over it) no fatter than its wood there; a low limb reaching out more than up is
  left out (it would snap: breaking's); and any that starts in something solid (checked at the sixteenth)
  is left out, as the map round a tree in a close stand overlaps its puffs.
- **The hinge.** `physics::Pin` (`World::pin`, `Motion::pin`): a hinge to the world, square to the way it
  falls, at the butt's front edge, anchored where that is once physics has it. Wedged (3 m/s² at its top)
  till it leans 12°; torn past 40°, or when it stalls (no further lean for 1 s: caught), or at 8 s.
- **It stays.** No `lay`, no log, no offcuts (`fell/log` and `Cuts::logLike` gone); forgotten once still.
- **Smooth motion.** A driven entity sends every pose it moves to (0.002 nodes, 0.05°); a client draws a
  machine from `objects::PoseBuffer`, 1.5 sends behind, its turn slerped; what it carries or drives is
  still its own (`m_posed`).

Measured, the biggest tree by the probe's spawn (303 blocks, a many-stemmed one on a bank in a close stand):
made in 4 ms, steps 1.3 ms on average and 13 ms at most through the fall (were 29 and 648). It tips the way
it's cut, catches, tears its hinge, and lies hung on its neighbours at ~25°. The first tree found (11 blocks,
open ground) goes over clean: 53° at 1 s, flat at 2.6 s. Checks: fell 14/14, vehicle 18/18, moves 17/17,
108 engine modules (2 known skips), TestPoseBuffer 3/3, TestMachine. Not yet seen in game.

Left: the thud (step 5), working it (step 6); a hung tree can only be pushed free for now.
