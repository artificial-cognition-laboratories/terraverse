# Sprint 195: Delve, and its first enemies

Delve (registry/servers/poe: a town, wilds in rings, the Warden, the HUD and passive tree, built first this sprint) needs enemies beyond the undead: giants many storeys tall, smaller pack
creatures, fliers. They come from faunagen as every creature does: genes in a plan, a species found in the
lab and baked into `@terraverse/fauna`'s creatures.json. This sprint is the generator's upgrades and a base set
to see in the lab. Behaviour (attacks, phases) is the next sprint's.

## Decisions

- **Size is a gene's range, and grain follows size.** A biped stands to 24 m and a quadruped to 8 m at the
  shoulder. A creature long enough is cut coarser (an eighth, a quarter, half a block, a block), so a giant is
  as many cubes as a person, not millions. The server's box, step and health grow with it.
- **Surface genes on every walking plan:** shag (fur standing out past the round, in tufts) and frost (snow and
  ice caked on its upper surfaces, by blotches). Both nothing below a threshold, so an individual's drift doesn't
  give a deer fur.
- **Tusks and a trunk are head bones**, as horns are: chains held in the head's frame. Rigid for now.
- **Presets for the set:** frozen thrall, rimeling, avalanche troll, frost giant (the many-storey one), glacier
  golem (a stand-in until block bodies), tuskbreaker, a roc (the giant flier). Each also a species in
  creatures.json, so the game has them.

## Next (not this sprint)

- Hit volumes per bone, paths for bodies wider than a block, ground shake.
- Block-built bodies that lose chunks (the golem as it should be), attachments (clubs, the shard ring), glow.
- The floater plan (the Hailcaller), membrane wings, an attack table (charge, throw, orb, burst, keep away).
