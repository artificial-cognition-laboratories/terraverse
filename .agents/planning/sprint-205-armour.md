# Sprint 205: armour

The third of the gear arc (`arc-gear.md`): what's worn, as tools are held. A construction (how it's made) × a slot × a
material, seen on the body, stopping harm by its kind.

**The test.** Put a suit on and you look like someone in armour, running, climbing and crouching. Mail turns a sword and
not a mace. Plate turns both and slows you.

## Decisions

- **A piece is drawn round a bone** (`ItemDef.fitted`): a shape for each bone it's on, in the bone's own frame, moving with
  it. The figure is rigid boxes on joints, so nothing stretches. Its icon is the same pieces, on a body at rest.
- **A limb's piece is drawn once**, for the side on the right as you face the wearer, and mirrored.
- **Armour's drawn at 32 cells a metre:** an arm is three and a half sixteenths across, too few for a rim or a rivet.
- **Five slots:** head, chest, legs, feet, hands. The hands are last in the list, so what's kept in older worlds stays put.
- **One layer a slot.** Padding under mail or plate is in its recipe (a mail shirt takes a linen one), not a second set
  of slots. Agreed with Cody, 29 Dec 2026.
- **Each construction is drawn once** and takes its material's look: about 30 designs for the arc's 49 suits.

- **Lined, not closed.** A piece can't wrap a joint without rubbing through the body, so it's open on a limb's inside and
  the body's own box there takes its lining's colour (`under`). No thickness, so nothing clips.
- **Base, then trim, then special suits** (agreed 29 Dec 2026). The base set is construction × material: the construction
  is its silhouette, the material its colour, every number derived. Gems are scales and trim, never plate.
- **Trim is kept on the piece,** never an item each: 245 pieces would be thousands. A gem has a small effect; metals and
  dyes are looks only.

## Phases

- **A. One suit of steel plate on the figure.** Built, and liked.
- **B. A suit of each other construction,** and the skin lined. Built; Cody judges each before its materials are filled in.
- **C. Every material** (49 suits, 245 pieces), recipes, tooltips. Fur and ceramic have a look of their own. Built.
- **D. Protection by kind of harm:** cut, pierce and blunt in place of one physical number (`stats.h`), what a piece turns
  aside worked out by `matter/gear` from its construction and material; how it wears. Weight slowing who wears it, and
  warmth, a number until the body feels temperature. Built; the balance is Cody's to judge against real fights.
- **E. Trim:** gold, silver, a gem or a dye, on any piece.
- **F. Special suits,** about ten, each a shape of its own with an effect for the whole of it: creature suits (antlered
  hide, feathers, the walking dead's bone), magic ones (ember, frost, storm), and working ones (diving, a smelter's, space),
  which wait for a body that feels water, heat and vacuum. One creature suit and one magic suit first.

## Built

**A.** `worn.h` (`engine/build/define/items`): the slots, the bones, and a fitted piece, sent at the end of an item's
definition (protocol 134). What a player wears goes to everyone who sees them (`AO_CMD_SET_WORN`), and `Wardrobe` puts it
on their figure. The inventory's figure wears it too. The figure at rest is `assets/misc/figure.json`, read by terra and
held to the skeleton by its tests. `terra art render` draws what's worn on a figure (`worn.png`). A shift-click puts a
piece on. `fleck` on a material: how much its cells differ, low for polished plate.

**B.** Padded linen, leather, bronze scale, iron mail and aramid (`registry/mods/armour/server/suits`, a file each), any of
them drawn in any material. `under`: the lining, on the game's figure and the inventory's. `weave` in a material's pattern:
light and dark by turns, for mail and cloth. `worn.png` shows every suit.

**C.** Which materials a construction takes is `assets/world/armour.json`, read by the engine and terra alike
(`content.materials.for("mail")`). Mail's made of rings and scale of scales, each cut from an ingot; metal goes over a padded
piece, gems into a steel one. `describeUse` (`game/wearing.ts`) says what a piece stops, weighs and stands. Drawing anything is
2.6 times as quick (`shape/nearest.ts`, and rays that miss end at once): 245 pieces take 2¼ minutes the first time, not 6.

**D.** `gear::Construction` × material → `gear::Armour` (kg, the share of each kind stopped, uses, warmth), carried by the item's
definition. A blow says its kinds (`PlayerHPChangeReason.by`: a tool's from its form; a creature claws, gores, bites or kicks by
its body; a shot pierces). `engine/runtime/game/armour`: a shot's stopped by what's on the part it struck, any other blow by the whole suit, each
piece as much as it covers, and each is worn by as much. Health is whole, so what rounding took or left is owed to the next blow.
Weight slows walking (`gear::pace`): steel plate 15%, gold 28%, leather 6%; in creative nothing weighs or wears. `player.stats` still
scales on top, and an element's harm (a spell, an imbued blade) goes through armour untouched.

## Owed

- Silk, aramid and ceramic have no source, so no recipe; titanium and aluminium have a recipe and no way to the ingot.
- Warmth is worked out and shown nowhere: no body feels it.
- A blast isn't armoured against: it's struck by no one.
- A figure's pieces are drawn a face a cell, unmerged. One suit is fine; a crowd in armour isn't measured.
