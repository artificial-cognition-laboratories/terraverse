# Sprint 152: felling

Trees become interactive: chop a trunk with an axe, and once what's left can't hold the tree up it snaps,
falls whole (wood and crown) as a body, and lands as a log the axe's cuts (sprint 123) work on.
Agreed with Cody 9 Dec 2026, after looking at what exists.

## The flow

1. Hold an axe, look at a tree's trunk, dig: each swing takes a bite out of the face you hit (a notch,
   at sixteenths), the bites at one height lining up into one notch.
2. After each bite the trunk's judged: if what's left at the notch can't carry what the tree was built
   to carry, it snaps.
3. Everything of the tree above the notch leaves the map as one machine: its wood blocks as they
   were, its crown drawn on it. It tips toward the notch (and its own lean) and falls under physics.
4. Where it comes to rest it becomes a log in the world, lying along the way it fell: its stem's length,
   tapering as the stem did, as the wood that looks most like it. Branches and the rest of the wood
   fall as offcuts beside it; leaves are gone (litter later).
5. The axe's cut menu works on it as on any log: planks, beams, posts, firewood.

## Decisions

- **One rule for every tree, not an axe special case.** Whether it stands is a judgement of the section
  left; the axe is just the first thing that cuts it.
- **When it snaps.** A tree is built to carry its storms with about four times to spare (the "uniform
  stress" of tree biomechanics: trunks grow so the wind's stress is even, a safety factor ~4.5). So the
  load it must still carry is its intact section's capacity over SAFETY, plus its own weight's lean
  over what's left: `σ·Z_left < σ·Z_intact/SAFETY + m·g·e`. In numbers: a tree goes about halfway
  through whatever its size (a fat one is more chopping to get there); its weight's lean is a few
  percent of a trunk's strength, so only a thin trunk under a heavy crown far to a side goes much
  sooner. Chopping from two sides works. Strength σ is its block's (matter's tension), mass from the
  wood's density and what's above. Later: the weather's wind as the live storm, so trees go sooner in one.
- **Which way.** Toward the notch: from what's left's middle toward the middle of what's gone, plus its
  lean. Notch the side you want it to fall.
- **At rest it's world.** "Structure is world, motion is machine" (sprint 123): the fall is physics,
  where the log lands is decided (along the nearest level axis of its trunk), so the economy never
  depends on Jolt behaving. AGENTS.md's "Physical felled trees … later spectacle" is reworded.
- **The wood.** TEMP(2026-12-09): the log is the cut table's wood nearest the tree's own wood colour,
  until woods are species of matter (making-and-labour.md, "Parts and materials").
- **The crown rides the machine.** A machine carries crowns (a sprig and where its foot is, its own
  grid); the text is TFM8, the protocol bumped. The client draws them with the plants' meshes, at the
  machine's transform. The stump's sprig is gone, so its crown isn't drawn there too.
- **A tree is several pieces.** A piece is 16 blocks a side; a felled tree is as many as it needs,
  welded, one rigid body.

## Steps

1. `assets/world/fell.json`: which tools fell (by group: `trunk`, given to `core:plant_wood`) and their
   bite. `server/game/fell/` (door `fell.h`): `Trees` (the tree a trunk node is part of, from crown
   sprigs near it, regrown from its id), `judge` (pure: snaps, which way), `notch` (pure: the bite),
   `Chops` (a swing: the bite taken and judged), `Felled` (the tree above the break made a machine,
   watched to rest, then laid as a log by `log`).
2. Client: `client/world/cut/chopping`: an axe dug at a trunk sends `fell.chop` in place of a dig. The
   axe's cuts now apply to the `log` group (placed logs), never a standing trunk.
3. `piece::Machine` crowns (TFM8, `piece/crowns`), `plants::Riding`: crowns carried by machines, drawn
   each frame (`client/world/objects/crowns_carried` gathers them).
4. Checks: `TestFell` (the judgement, the bite, the log's shape), `tests/checks/fell.sh` (`--probe fell`:
   a tree near spawn chopped until it snaps, fallen, laid as a log).

## Built

Steps 1–4 written. Known edges, left for after Cody's look in game: the stump can't be chopped or dug
(its crown sprig's gone, so no tree is found for it); a tree that comes to rest still upright stays a
machine; a log laid on other trees can float; gravity is the surface's, not the place's.

## Then: tools as forms

Cody chopped trees in game with the old `core:axe`; the tools mod's art-drawn axe did nothing. An
item is form × material (AGENTS.md), so the engine's tools are now forms, not items:
`assets/world/forms.json` names each (axe, saw, pickaxe, shovel, longsword, shortsword) with how it
swings (TEMP: one speed for every material). A mod's item says `form: "axe"` (the items API; the
engine refuses a form it hasn't), and becomes a tool of that group. cuts.json, digs.json and
fell.json name forms; `server/game/forms` answers an item's form. `core:axe` and `core:shovel` are
gone. The tools mod is the flint axe and the iron set (axe, pickaxe, shovel, longsword, shortsword,
saw); the bronze pickaxe is gone. The saw cuts logs as the axe does.

## Then: digging that answers

A bore's cells came back ~20 s late, and the client's prediction didn't seem to show. The client held
every packet that reads the map (a shape, a removal) behind *every* block sent before it, and the
decoder takes blocks in order, waiting on each one the client makes itself (sprint 145): a dig's
answer queued behind the whole land being made. Now a node's change waits only for its own block
(`client/world/blocks/holding`, TestHolding); what reads more of the map waits as before. The server
sent a busy step's changes only within 5 nodes of a player's feet, a bore's reach, and past it resent
the block whole later: now within 16. The bore's ring is drawn 3 sixteenths toward the eye (it was
hidden under smoothed ground, drawn as the slope through its steps). Dug turf (`turf` group: grass)
is the soil under it, server and prediction alike (`shared/game/dig/turf.h`): its steps had each worn
a line of grass. Unmeasured: the 20 s cause is read from the code, not timed; Cody's look decides.

Still late at times, so the rest of the path: the server sent a change only to a client that had
acknowledged its block, and the client acknowledges once it's decoded it, so every cell dug while a
dug block travelled sent it again whole, a cascade. Node changes (add, remove, shape, fill, metadata)
now go on the blocks' channel, after their block, so they're sent while it travels. The decoder took
blocks strictly in order, waiting on each the client was still making: now it takes whatever's ready,
two of one place in order (TestHolding). A refused cell was "put back" by sending its block, a no-op to a
client that had it: now its node and shape are told again (`Digs::retell`).

## Done means

Engine build, `TestFell`, `TestMachine`, the probe check, a headless boot; then Cody chops a tree in game,
watches it fall with its crown, and cuts planks off the log.

## Not this sprint

Wood species, leaf litter, limbing branches by hand, dragging logs, a tree hung up in another (it lands
where it rests), sounds, the swing's force by tool (every axe bites alike), the tree's own fracture
in the fall.
