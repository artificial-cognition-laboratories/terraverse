# @terraverse/tools

Eleven forms of tool in every material that takes them, and twelve of weapon: some 410 items (`tools:bronze_pickaxe`, `tools:flint_spear`).
Each is a `shape` of real materials, its icon drawn from it. What a form does is the engine's
(`assets/world/forms.json`); how well, how long and against what rock follows from the material (`assets/matter/gear.json`).

| Form | Its job |
|---|---|
| axe | fells trees, cuts logs |
| pickaxe | breaks rock |
| shovel | digs loose ground |
| hoe | tills earth for seed |
| saw | six planks from a log, in the grid |
| hammer | cobble to gravel, gravel to sand; a blunt blow |
| chisel | dresses stone into bricks |
| knife | a kill leaves all it has; two hides make three leather |
| sickle, scythe | mow what's ripe or wild, one block about and two |
| shears | a living sheep's wool |

The weapons are the club, mace, warhammer, battleaxe, dagger, shortsword, longsword, sabre, rapier, greatsword, spear and
halberd. How each fights (its reach, sweep, critical blows and guard) is the engine's too: `forms.json`'s `fights`.

- `server/shapes.ts`, `server/weapons.ts`: each form's design, drawn in a kit of materials.
- `server/looks.ts`: the kit for a material. A gem or carbide is an edge set in steel.
- `server/making.ts`: each form's pattern, and what's made with a tool.

Titanium's and aluminium's can't be made yet: nothing smelts them.
