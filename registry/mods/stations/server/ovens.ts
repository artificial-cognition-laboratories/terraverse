// Ovens (sprint 201): the kiln and the furnace, where things are fired. Used, each opens a slot for what's fired, one
// for its fuel and one for what it makes (content.recipes.fire says what each makes of what; fuels are said here).
// The kiln is daubed from clay and fires clay; the furnace is laid from stone and smelts ore and sand.
// TEMP(2026-12-24): firing is a recipe's seconds, not the matter's heat (kaolinite → metakaolin waits for that), and
// neither glows when lit until a lit oven is its own block.
import { baked, darkIron, daub, embers, fieldstone, soot } from "./looks"

const box = (at: ShapeVec, size: ShapeVec, material: ArtMaterial) => shape.box({ at: at, size: size, material: material })

/** A kiln: a beehive of daubed clay narrowing in steps to a flue, a baked arch at its front with embers in it. */
const kiln = shape.union(
    // the mouth first (where parts overlap, the first wins): the fire, the dark round it, a baked arch
    box([8, 2, 15.5], [5, 2, 1], embers),
    box([8, 3.5, 15.5], [5, 5, 1], soot),
    box([8, 4, 15.5], [8, 7, 1], baked),
    box([8, 2.5, 8], [16, 5, 16], daub),
    box([8, 7, 8], [14, 4, 14], daub),
    box([8, 10.5, 8], [11, 3, 11], daub),
    box([8, 13, 8], [7, 2, 7], daub),
    box([8, 14.5, 8], [4, 3, 4], baked),
    box([8, 15.5, 8], [2, 1, 2], soot),
)
content.blocks.create("stations:kiln", { matter: "kaolinite", description: "Kiln", shape: kiln, station: "kiln", light: 0 })
content.recipes.create({ makes: "stations:kiln", pattern: ["ccc", "c c", "ccc"], key: { c: "core:clay" } })

/** A furnace: a block of laid stone, an iron door over its fire, a grate under it and a flue at the back. */
const furnace = shape.union(
    // the front first (where parts overlap, the first wins): its fire through the door's slot, the door, the grate, the flue
    box([8, 9, 15.5], [5, 1, 1], embers),
    box([8, 15, 3], [4, 2, 4], soot),
    box([8, 8, 15.5], [8, 6, 1], darkIron),
    box([8, 3, 15.5], [8, 2, 1], soot),
    ...[5.5, 8, 10.5].map(x => box([x, 3, 15.75], [1, 2, 0.5], darkIron)),
    box([8, 7, 8], [16, 14, 16], fieldstone),
    box([8, 15, 8], [14, 2, 14], fieldstone),
)
content.blocks.create("stations:furnace", { matter: "granite", description: "Furnace", shape: furnace, station: "furnace" })
content.recipes.create({ makes: "stations:furnace", pattern: ["sss", "s s", "sss"], key: { s: "materials:cobble" } })

// what burns in them, and for how long a piece: wood by its bulk, charcoal and coal longest
content.recipes.fuel({ from: "tag:log", seconds: 15 })
content.recipes.fuel({ from: "tag:planks", seconds: 15 })
content.recipes.fuel({ from: "core:stick", seconds: 5 })
content.recipes.fuel({ from: "materials:charcoal", seconds: 80 })
content.recipes.fuel({ from: "core:ore_coal", seconds: 80 })
