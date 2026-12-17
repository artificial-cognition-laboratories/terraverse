# Sprint 178: picking fruit

Asked 16 Dec, after sprint 176's species: a fruiting tree's fruit couldn't be picked, and aiming at a bush outlined
the whole of it. Fruit is now its own target: aimed at one at a time, outlined alone, picked into the hands.

## Decisions

- **The dig button picks**, one bunch (a `Graph::fruits` bud) a press: a fruit each, berries by the handful, as
  breaking gives them (`Harvest::fruit`). Holding dig on a fruit never breaks the bush under it.
- **Bushes and trees alike.** The aim tests each fruit's box (`flora::mesh::fruits::boxes`, at the finest grain)
  before the plant's own quads, on crowns too, looked for 12 nodes round the line.
- **What's picked is kept at the plant's foot** (`picked::KEY` in its node metadata, `src/shared/game/picked`): saved
  with the map, sent with the block, no format change. Breaking a picked bush gives only the rest.
- **A picked plant is drawn as its own**: the catalogue's meshes and the GPU draw's species are keyed by what's picked
  too (a few plants, not a forest). Until its mesh is made it's drawn as it was.
- **The server's word** (`TOSERVER_PICK`, protocol 125): no plant, no such fruit, already picked, out of reach (6
  nodes from the eye, and how far out it hangs) are refused in chat. Nothing's predicted.
- TEMP: picked stays picked until ripening follows the calendar (sprint 171 step 3), which grows it again.

## Log

- **16 Dec, built**: library (`mesh::Opts::picked`, `fruits::boxes`), `src/shared/game/picked`,
  `src/server/game/pick`, the aim, catalogue and both draw paths, `Client::sendPick`.
  Checked: TestFloraFruit (5, two new: picked one at a time, kept as text), every engine module (118), the UI's
  types, check:fell (28/0: a fruit taken from a tree, kept, refused twice, from afar and past its fruit),
  check:interact (33/0). Not checked: a picked bush broken (the probe's spot only bore on a tree), and the game by
  eye: the outline, the fruit going, a picked plant's mesh swapping in.
- **16 Dec, the game's species curated from the lab** (asked after picking: start the flora fresh, curated by hand).
  `@terraverse/flora`'s species.json emptied (the 160 drawn founders and 3 favourites gone; don't run
  flora-starter.sh again). The floragen lab's right side is two tabs, *In game* (the mod's whole list) and
  *Favourites*. A species is opened onto the bench at the bench's site, saved back (the bar says when the bench has
  changed from it), made new from the bench (its own name or one given), renamed, removed (a second click), or added
  from a favourite (its thumbnail copied). Each kept is thumbnailed from the next frame, in
  `library/life/flora/lab/species/`. A species' lineage carries its name. Starting a fresh plant or opening a
  favourite closes the open species, so Save can't overwrite it with something else.
  Built: `lab/floragen/game.{h,cpp}` (the list's editor), `lab/floragen/species.cpp` (floragen.species.*),
  `GameSpecies.vue`. Checked: TestFloragenLab 7/7 (add, save, rename, remove, refusals, read back), every engine
  module, the UI's types, a world booted with the list empty. Not checked: the lab itself (it opens a window).

## Log: the base set (16 Dec)

- **Families.** `Species::family` (a mod's `PlantDef.family`): species of one family share their home and range in a
  world, so a forest is a tree and its few close variants together. `TestFloraSpecies.testFamilyShareHome`.
- **Cones.** `Grower::crowned` let branches fall to their shortest by 0.77 of the stem whatever the crown, so a
  conifer's top was stubs on a bare spike over a skirt. They now fall over the whole stem. Far tiles move:
  `FAR_FORMAT` 11, repinned.
- **The set.** `registry/mods/flora/server/species.json` holds 175: the 59 ground plants (grass, flowers, mosses)
  and 116 trees, shrubs, palms, understorey and succulents, found with the contact sheet
  (`library/life/flora/tools/sheet.cpp`) by sweeping one gene at a time on a promising draw, then stepping kin
  round each keeper. Each was drawn living at its site.
- **What the genes taught.** Acacia: wide node spacing (`internode` 0.4) and leaves crowning each tip, not the
  flat-top preset's crown. Poplar: `reach` 0.5 (the column preset's 0.2–0.3 is a bare pole). A dry-summer tree
  needs low `dry` *and* `evergreen`, or it stands leafless.
- **Still weak.** Bamboo draws as small poplars (none kept); barrel cacti are plain columns; giants' crowns are
  small for their height; the presets for column, flat-top and conifer still draw poorly and want their ranges
  moved to what's above. No thumbnails were made for the new species.
