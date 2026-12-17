# Sprint 182: wildlife

Asked for by Cody, 17 Dec 2026: "build us out a really nice base set of creatures to start filling the world ... lets
build those out as best we can. upgrade the fauna gen if you need to."

**Built:**
- **Horns and antlers** on the four-legged plan: genes horns (length, of the head's), horn_curve, horn_spread,
  horn_set and antlers (a smooth horn .. branching tines). Each segment and tine is a `Part::Horn` bone held in the
  head's frame (`Rig::horns`, posed by the quadruped's carriage).
- **New presets**: elk, cow, sheep, goat, ibex, pig, rabbit, fox, squirrel, camel, tortoise, frog (four legs); owl,
  gull, eagle (birds); brute (two legs). The deer has antlers. 32 species in `@terraverse/fauna`.
- **Tempers**: `defensive` added (wanders; hurt, it turns on what hurt it): boar, bear, wolf. Calm: cow, sheep, pig,
  tortoise, chicken. Hostile: crocodile and the dead.
- **Found wild** (`server/game/creatures/spawn.h`): a species' `lives` (`{ biomes, dark, group }`) says where.
  Every 2 s about each player, a spot 20–44 m off on standing ground (not water); in the light, a species whose
  biomes take it; in the dark (night, or 6 nodes under the land's surface), one that comes out in it. At most ten
  about a player. One found wild is `wild` in its state, and goes once no player is within 96 m.

**Not yet:** fish, snakes and insects (new plans); a camel's hump, a sheep's fleece as its own shape; wolves hostile
at night; spawning tuned by how many of each kind (it's uniform among what lives there); the map's light isn't used
for dark (the server's copy of the land isn't lit: the client makes it, sprint 145).
