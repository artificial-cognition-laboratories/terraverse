// Furniture (sprint 201): what a home is furnished with. Each is a block drawn from a shape, within its metre, built
// in sixteenths (x right, y up, z toward you), its front (+z) turned to whoever places it. Used (F), a chest opens its
// slots, a trapdoor flips up and a gate swings open, away from whoever opened it.
import "./fences"
import "./seats"
import "./tables"
import "./seating"
import "./storage"
import "./textiles"
import "./lighting"
import "./kitchen"
import "./outdoor"
import "./decor"
import "./openings"
import "./parts"
import { brass, darkIron, flame, glass, oak, oakAcross, oakDark, oakUp, paintedGreen, sheetIron, tallow } from "./looks"

/** A box by its middle and size. */
const box = (at: ShapeVec, size: ShapeVec, material: ArtMaterial) => shape.box({ at: at, size: size, material: material })


/** A lantern hanging on a chain: an iron cap and frame round four panes of glass, a candle burning inside. */
const lantern = shape.union(
    box([8, 14.5, 8], [1, 3, 1], darkIron),                    // the chain
    box([8, 12.5, 8], [5, 1, 5], darkIron),                    // the cap
    box([8, 11.5, 8], [7, 1, 7], darkIron),
    box([8, 4, 8], [6, 6, 6], glass),                          // the panes
    ...[[5, 5], [11, 5], [5, 11], [11, 11]].map(([x, z]) => box([x!, 7, z!], [1, 8, 1], darkIron)),
    box([8, 2.5, 8], [7, 1, 7], darkIron),                     // the base
    box([8, 4.5, 8], [1.5, 2, 1.5], tallow),
    box([8, 6, 8], [1, 1, 1], flame),
)

/** Under a ceiling only; it lights what's round it. */
content.blocks.create("furniture:hanging_lantern", { matter: "iron", description: "Hanging lantern", shape: lantern, mount: "ceiling", light: 13 })
content.recipes.create({ makes: "furniture:hanging_lantern", pattern: ["nnn", "ntn", "nnn"], key: { n: "materials:iron_nugget", t: "materials:torch" } })
