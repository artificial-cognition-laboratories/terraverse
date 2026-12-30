# Sprint 208: weapons, stone age to military

The whole of `arc-weapons.md`, delegated end to end on 29 December 2026: the engine's guns, every gun, Holdout's set,
fighting by hand, survival's recipes.

**The test.** Tell a Luger from an M1911 across the hotbar. Work a Kar98k's bolt and see your hand do it. A spear keeps a
zombie off that a dagger lets in; raise a sword as it strikes and it reels.

## Decisions

- **A gun is its published numbers** (bullet, muzzle speed, rate, capacity, weight). Harm is the bullet's energy, recoil its
  momentum over the gun's weight. Nothing's balanced by hand; Holdout balances by price.
- **What a shot goes through is what the block's made of**: three times its crushing strength by how much of the block it
  fills, over the hole's volume. Never its digging group: every mod's block digs as `cracky`, steel and timber alike.
- **Fighting is in the form** (`fights` in `forms.json`: reach, arc, crit, guard, swing), harm in the material, so a weapon
  is never authored twice. Edges cut deeper by crits, blunt ones stagger and shove by their weight.
- **A guard is place, held**: frontal, blows by hand only. Raised within a quarter second of the blow it takes all of it and
  the creature reels; after that, the form's share. It wears the weapon.
- **Head and legs** are the same for a blow and a shot (`damage/parts`).
- **Cells go to the engine as bytes** (`content/packed.ts`), not a number each: at 128 a metre a gun is half a million, and
  preparing a server had come to need 6 GB. It's 0.4 GB now.

- **A gun held ready is in the picture.** 191's hip hold was below the view's edge, so no one saw a slide or bolt move; it's
  higher and further out now (`figure/src/aim.cpp`), as far as the left hand still reaches.

## Built

- `library/universe/arms`: actions, works, recoil, bloom. `engine/runtime/game/{arms,melee,damage/parts}`.
- `@terraverse/arms`: the arc's set, drawn at 128 cells a metre with moving parts; recipes to the frontier.
- `@terraverse/tools`: the weapon forms in every material that takes them.
- Holdout: an M1911 and a knife to start, five guns on the wall, the rest from the Crate.

## Not this sprint

- **Shields**, and a parried *player* reeling. A swing at the air isn't seen by others.
- **Recipes past the frontier**: smokeless powder and machined parts want stations that don't exist.
- **The Holdout README's** upgrades, paths and special guns.
