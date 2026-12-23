# Fauna

Creatures' bodies from their genes (sprint 175). A creature is **body plan × genes**: the plan is
its layout (four legs, a bird, a fish), written by hand; the genes are everything inside the layout
(its size, build, stance, neck, head, ears, tail and coat), as numbers in ranges. Nothing knows
"deer" or "wolf": those are presets, corners of a plan's gene space, and species are picked in the
faunagen lab (`bun dev:faunagen`) as tight ranges round a favourite.

Behaviour is not here. What moves a creature (a mind, the physics, a lab's treadmill) is its
caller's; this library makes its body and poses it as it goes.

## The one idea

**Motion is the quality bar, not the skeleton.** A generated creature has no recorded clips, so
each plan carries its own procedural locomotion, and how it moves comes from its body, not a table
authored per animal:

- The gait (walk, trot, canter, gallop) is a row of footfalls, chosen by Froude number
  (v² / g·hip): every animal changes gait near the same Froude, so a long-legged one walks at
  speeds a short one must run.
- A stride's length follows Alexander's λ/h = 2.3 Fr^0.3, no longer than the legs can carry.
- A foot down stays down. A foot swings to where the body will be over it halfway through its
  next time down. Legs reach by inverse kinematics, a hoofed leg's cannon held as real legs hold
  it (a hind one parallel to the thigh).
- The body bobs and pitches with its feet, crouches rather than stretch a leg downhill, arches its
  spine at a gallop by its Flex, holds its head steadier than its body, and its tail and ears
  follow as springs.
- Mass is its shapes as flesh, so it goes as size cubed.

**The look is cubes**, as the world's blocks are (`voxel/`). The body is its bones' rounds (squircles, an
ellipse squared off so a flank is a flat face, not terraces, tapering from one girth to the other) blended
where they join, cut once, standing, into cubes of one grain (the world's sixteenth).

- **Each bone's cubes lie along it** (a leg a clean column, the head a block on its skull), the torso's three
  sections on the body's one grid. Where rounds overlap, the torso claims the cube, then the head, then the
  nearest bone: a seamless body and a clean head on the neck.
- **Rigid, but for the joints.** Posed, a bone's cubes turn as one piece; a corner near a joint goes part way
  with the bone across it, half at the joint, so the body bends as one skin (stretched, never stepped or holed).
  The same corner from either bone's side lands in the same place. Hidden cubes of each bone's own round fill a
  joint as it bends.
- **Shaded as blocks are:** each corner darker by how much of the body crowds it, the quad split along the
  diagonal its light agrees on.
- **Painted as pixel art:** the coat's colours, the back's giving way to the belly's down each bone through a
  dithered seam, every cube flecked a shade either way, one dark cube an eye, the top of the snout's end its nose.
- Nothing thinner than two cubes across (an ear a slab one thick); a leg's joint sits high inside the torso, as an
  animal's does. `body/` draws the bones alone as beams: the skeleton under it.

Floats, not fixed point: creatures aren't land. The server will decide where one is and what it
weighs; clients draw.

## Layout

```
fauna.h          the door
genes/           a creature (plan, genes, coat), each plan's genes and presets; an individual's genes moved a little
plan/            the plans: one row each (its genes, presets and rig), PLANS read by every decision that differs by plan
rig/             a rig (bones, legs, where the neck and tail join), built from genes; a pose (each bone placed)
gait/            gaits (the table, choosing by Froude, stride), reach (legs by IK), chain (tails, ears), Walker (a pose a
                 frame: the body and its feet, any number of legs); carry/ each plan's Carriage (what rides on the legs:
                 a quadruped's steady head, ears and tail; a bird's bobbing head, folded wings and flicking tail);
                 frame (the body's: each girdle swinging and rolling with its legs, all that rides it with it);
                 Flyer (a bird in the air: beating as hard as its motion needs, gliding, banking, flaring, legs
                 pushing off, tucking, reaching down)
voxel/           a model: the body as cubes riding its bones (shape: a bone's round; field: the body's; paint: a cube's colour)
body/            the bones alone as beams, and Quad (a face to draw)
tests/           bun test:hot fauna
lab/             not code: the faunagen lab's favourites (candidates.json, thumbs/)
```

## Plans

| Plan | State |
|---|---|
| Quadruped | Built (sprint 175): deer, boar, wolf, bear, horse; and by its sprawl gene (legs out to the sides, elbows up, the spine's wave five times a mammal's, a tail trailing on the ground) lizard, crocodile, newt |
| Bird | Built (sprint 175), walking and flying (`Flyer`; where it flies is its caller's): finch (hops), crow, duck, heron, chicken. Legs fold as a bird's (`Fold::Bird`: knee hidden, foot bone plumb), wings folded slabs, a fan for a tail, the beak the bare parts' colour. A small bird's cubes are finer (`grainFor`): a dozen along it, down to an eighth of the world's |
| Biped | Built (sprints 179, 195): the walking dead (zombie, skeleton, ghoul, brute), and the cold's: frozen thrall, rimeling, avalanche troll, glacier golem, frost giant (22 m) |
| Fish, snake, insect | Next: each a row, its own rig and carriage |

**Giants and covers (sprint 195).** A biped stands to 24 m, a quadruped to 8 m at the shoulder, a bird 6 m long. A
creature longer than 64 cubes is cut coarser (`grainFor`: an eighth, a quarter, half a block, a block), so a giant
is about as many cubes as a person. Every walking plan has two covers (`voxel/cover`): **shag**, fur standing out
past its rounds in tufts (never on hands, feet, the face or horns), and **frost**, snow and ice in patches on what's
open to the sky. Both are nothing under 0.05, so an individual's drift gives none. A quadruped also has **tusks**
from its jaw and a **trunk** from its snout: head bones as horns are, rigid for now (the tuskbreaker, a mammoth).

## In the world

Sprint 177: a creature is the server's entity `core:creature`, named by a preset and a seed (`fauna::Named`,
"deer 1234"), moved by the server (`apps/game/src/engine/runtime/game/creatures`) and posed by each client with a
`Walker`, as the lab poses it (`apps/game/src/client/world/objects/creature.h`). An egg of each preset hatches one.
