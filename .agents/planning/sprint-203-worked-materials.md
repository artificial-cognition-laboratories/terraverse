# Sprint 203: worked materials

The first of the gear arc (`arc-gear.md`). Today a flint axe and an iron one are the same axe: `forms.json` gives one
speed for every material, and nothing knows what bronze is like to hit with. This sprint gives every material we'd make
a tool or armour from its real properties, works out what a form is like in it, and makes the materials themselves
things a player can get: ingots, alloys, hides, leather, wool.

**The test.** Swing the flint axe, then the iron one: the iron digs faster. Dig copper and tin, melt seven to one in a
crucible, and have bronze. Kill a cow, take its hide, tan it, and harden the leather in a kiln.

## Decisions

- **One table: `assets/matter/gear.json`.** Each material: what it is (`of`, a substance or a blend, which gives its
  density), its group, Vickers hardness (HV), strength (MPa), toughness (J/m²), and how it looks. Mohs stays where it
  is (it's what a struck block sounds like): it's a scratch scale, and puts titanium's edge above steel's.
- **An alloy's numbers are its own, never averaged.** Copper and zinc average softer than copper; brass is harder than
  either. The same for conduction, so a blend must say it.
- **A pure library works it out:** `library/universe/matter/gear`. Form × material → mass, swing, pace, harm by kind,
  how long it lasts. Every number is against the form in steel, which is what `forms.json` describes.
- **An item says what it's of:** `form: "axe", of: "flint"`. Left out, it's steel, as now. A material the form doesn't
  take is refused when the world starts.
- **Mods read the same table:** `content.materials` lists them (and which a form takes), and `art.of("bronze")` is how
  it looks, so tools, armour and ingots share one look. (Three mods each carried their own iron.)
- **Alloys are melted in a crucible.** A charge is put together in the grid by its real proportions (seven copper, one
  tin) and fired in a furnace, one ingot out for each in. The crucible's used up.
- **Creatures give what they're made of:** `drops` on a species, let fall where it dies. Hides, fur, wool, feathers,
  bone and horn are the fauna mod's, with the tanning beside them, so a server without that mod isn't missing a tag.

## Steps

1. `gear.json`, the blends it needs (stainless steel, tungsten carbide, leather, wool, silk) and aramid.
2. The `gear` library: the table read and checked, form × material, its tests.
3. The engine: `of` on an item, `Forms::made` by material. forms.json's forms gain their head, haft and harm.
4. terra: `of`, `content.materials`, `art.of`, `drops`; types, docs, tests. Its own list of forms goes: it reads
   forms.json, as the engine does.
5. Drops: the engine lets them fall; the fauna mod's species, their items, and hide to leather to hardened leather.
6. The materials mod: ingots and nuggets for every metal, smelting by ore, crucibles and charges, cut gems, shards.
   The world's own iron ore smelts (it places `core:iron_ore`; the only recipe took `core:ore_iron`).
7. The tools say what they're of. Checks, the art sheet read, a headless boot.

## Not this sprint

What rock a tool can dig, wear and breaking (204). Harm by kind reaching a body (205): until then the three are summed.
Meat, and eating. Ores the generator doesn't place.

## Built

2026-12-28. All seven steps.

- **34 materials** in `gear.json`, and the `gear` library working out each form in each (`gear_tests -ts=sheet --no-skip`
  prints it). In an axe, against steel at 1: obsidian works at 0.55, gold 0.57, stone 0.63, flint 0.68, copper 0.73,
  iron 0.80, bronze 0.84, titanium 0.97, ruby 1.10, carbide 1.13, diamond 1.61.
- **The arm is in it.** The first model swung a tool by its own weight alone, and an aluminium longsword came out the best
  metal sword a second there was. Now the arm (1.5 kg of it) moves too, and a light head lands with little behind it.
  Titanium still swings quicker than steel, and does a little less a second.
- **Glass is a group of its own** (obsidian): the keenest edge that's found, in an axe but never a pickaxe.
- **Eighteen metals**, an ingot and nine nuggets each: eight smelted from ore, eight alloyed or reduced in a crucible,
  and titanium and aluminium, which have no way to be made yet. Flint and obsidian shards; six gems, each cut its own way.
- **Creatures leave things**: every species in the lab's table has its row in `drops.ts`, typed so that a new one must say.
  One a mod's game spawned leaves nothing, so a round of Holdout isn't littered with bones.
- `materials:iron_ingot`, `iron_nugget` and the clay kept their names.
- Along the way: `library.sh` threw the compiler's words away, so a library that didn't build failed in silence.

**Owed:** ores for silver, zinc, nickel, chromite, platinum, tungsten and the gems are never placed (the next TF bump), so
brass, stainless steel, carbide and every set edge are creative's until then. Silk has no source. Harm is summed (205).

**Found, not this sprint's:** Delve's town refuses itself (a lamp at 28,21 put into slate), the same at v0.1.38.
`game.magic`'s 12 ms step is over budget on a busy machine, with or without aramid. `registry/servers/survival` has no
stations or furniture, so it has no workbench, kiln or furnace, and none of these recipes past the 2 × 2.
