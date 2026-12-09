# Sprint 154: arms

An official set of guns and explosives, `@terraverse/arms`: pistol, rifle, shotgun, carbine, their rounds,
a frag grenade, C4 and its detonator. They fire, throw and go off for real this round; bullets breaking the
matter they hit comes later. Agreed with Cody 9 Dec 2026: everything this round, explosions included; the
full set; its own mod, so a world can run tools without weapons.

## The flow

1. Hold a gun: the dig button fires (held, an automatic keeps firing at its rate). Each shot takes a round
   from the magazine; R (the tool key) reloads it from the rounds you carry, taking the gun's reload time.
   The HUD shows what's loaded and what you carry.
2. A shot is a bullet: a mass leaving the muzzle at a speed, slowed by the air and pulled by gravity, traced
   through the world until it hits. A player hit takes damage by the energy it still carries; a machine is
   pushed; a block hit shows where (sparks, dust). A shotgun fires pellets in a spread.
3. Hold a grenade: the dig button throws it. It flies, lands, and after its fuse goes off.
4. Hold C4: place it like any block. Hold the detonator: the dig button sets off every charge you placed
   within its range.
5. A blast is energy released at a point: the pressure falls with distance (scaled by the charge's cube
   root, as real blasts do). Blocks whose strength the pressure beats are broken out; players are hurt
   and thrown; machines pushed; charges it reaches go off too. A grenade's casing flies as fragments,
   which are shots.

## Decisions

- **Mechanism native, numbers the mod's.** A gun, a grenade, a charge and a detonator are declared on the
  mod's item or block as data (`gun`, `grenade`, `charge`, `detonator`), like `form` and `part`; the engine
  fires, traces, throws and blasts. The mod API has no item handlers yet, and a shot must be traced where
  the world is, per tick: native by AGENTS.md's rule.
- **One shot primitive.** A bullet, a pellet and a fragment are all a mass at a speed with a diameter: drag
  `½ρC_dAv²` (ρ from the planet's air at its height), gravity, traced segment by segment through blocks and
  objects (the environment's raycast). Damage is the energy left: J per hit point is one constant.
- **One blast primitive.** `release(pos, joules)`: TNT equivalent W = J / 4.184 MJ; scaled distance
  Z = R / W^⅓; peak overpressure by Kinney and Graham's fit. A block breaks where the pressure beats its
  matter's tension (so a grenade craters soil and leaves stone, C4 cracks the block it's on); a player's
  hurt above a threshold and pushed by the impulse. Also the mod API's `world.matter.release`.
- **Rounds are items,** carried and counted; what's loaded lives in the gun's item metadata, so a gun
  dropped and picked up keeps its magazine.
- **Charges are found by who placed them,** kept per world in `charges.json`: a detonator never scans the map.
- TEMP(2026-12-09): **a blast's broken blocks are gone,** not rubble, until breaking by tool × material
  gives loose matter (AGENTS.md: waste lands somewhere).
- No sound: the game has none yet.

## Steps

1. Content: the four declarations through terra (types, validation, docs) and the sidecar into the engine.
2. Server `arms/`: the shot, the blast, reloading and firing, thrown grenades (a native kind), charges.
3. Client: firing, throwing and detonating by the dig button, reload on R, recoil, the HUD's ammunition.
4. The mod's art: each made of real materials, rendered and judged.
5. Checks: unit tests of the ballistics and the blast; a probe firing, blasting, throwing and detonating.

## Decided along the way

- **Stone in a blast (9 Dec):** the workshop's blast took a block's strength from its flawless substance
  (granite 5e7 Pa), so a 2.5 kg charge cut nothing in stone. A brittle block (toughness under 1e3 J/m²)
  is now cracked rock in bulk, a tenth as strong (`ROCK_MASS`, motion.cpp), and a charge packed in by
  solid blocks does up to 3.6× to the ground (FM 5-250's tamping factor, `Blasts::packed`). A charge in
  stone now cuts about a block round it at sixteenths; in dirt, about two.
- **Charges set each other off only touching:** 2.5 kg's front 2 m off is 4.3e5 Pa, under `SETS_OFF`.
- **Rounds are icons:** finer than a sixteenth, a cartridge has no shape to hold.

## Checked

`tests/checks/arms.sh` (in checks.txt): 14/14. Engine modules 105/105, check:mods, terra's runtime tests,
the UI's typecheck. Not yet: a TestArms unit module for ballistics and blast numbers; anything in game.
