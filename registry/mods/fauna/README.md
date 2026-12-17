# @terraverse/fauna

The game's creatures. Each is a specimen as the faunagen lab writes one (its body plan, every gene, its coat's
colours), declared with `content.creatures.create`, and the game gives it an egg (`fauna:<name>_egg`, in the creative
inventory's nature) that hatches one where it's placed, a little different each time.

`server/creatures.json` is the list, `{ creatures: { name: specimen }, lab: { favourite: name } }`. The faunagen lab
edits it in place (`bun dev:faunagen`, the Game panel): open one onto the bench, tinker, save it back, make new ones,
rename and remove them. The next world started has them as they are.

A creature in a world is saved as its species and a seed, so changing a species changes every one of it; one whose
species is gone goes.
