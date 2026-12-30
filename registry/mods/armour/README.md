# @terraverse/armour

Armour, drawn on the body: how it's made (a construction) in what it's made of, a piece for each of five slots. 49 suits:

| Construction | In | Good at |
|---|---|---|
| padded | linen, wool, silk | light, a little of everything, and worn under metal |
| leather | leather, hardened leather, fur | light; fur's the warm one |
| scale | wood, bone, eleven metals, six gems set in steel | cuts, best of all in diamond |
| mail | eleven metals | cuts, and not blows |
| plate | eleven metals | all three, and it's heavy |
| modern | aramid, ceramic | a point: a bullet |

What a piece stops, weighs and stands is the engine's to work out (`assets/world/armour.json`, `library/universe/matter/gear`);
nothing here says a number.

- `server/main.ts`: every construction in every material it takes.
- `server/suits/`: a construction a file, each piece drawn round the bone it's worn on (`fitted`). Fur and ceramic are cut their
  own way.
- `server/looks.ts`: a suit's materials: what it's of, its trim, straps, and the lining that shows where a joint opens.
- `server/draw.ts`: what they're all drawn with.
- `server/making.ts`: recipes. An ingot is cut into rings (a hammer) or scales (a chisel). A pattern to a slot; metal goes over a
  quilted piece for the same slot, scales on leather, and gems into a steel scale piece.

**No recipe yet**, for want of a source: silk, aramid and ceramic. Titanium's and aluminium's have one, but nothing makes the ingots.

`terra art render` draws `.terra/art/worn.png`: each suit on a figure, straight on, from in front and from behind.
`--match iron_plate` draws one.
