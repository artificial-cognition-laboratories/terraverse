// Stations (sprint 200): the places things are made. Each is a block drawn from a shape, solid within its metre:
// built in sixteenths (x right, y up, z toward you), its front (+z) turned to whoever places it. Used, a station
// opens: the workbench, the crafting grid's whole 3 × 3, where any mod's recipes (content.recipes) are made.
import { darkIron, frame, iron, oak, oakDark, paper } from "./looks"

const box = (at: ShapeVec, size: ShapeVec, material: ArtMaterial) => shape.box({ at: at, size: size, material: material })

/**
 * A workbench: an oak worktop of three boards on four legs, rails under it and a shelf low down, a board along the
 * back to stop things rolling off, a vice at its front-left corner; on it a hammer and a sheet of plans, and a
 * bucket on the shelf.
 */
const workbench = shape.union(
    // the worktop: three boards along x, light, dark, light
    box([8, 13, 4], [16, 2, 4], oak),
    box([8, 13, 8], [16, 2, 4], oakDark),
    box([8, 13, 12], [16, 2, 4], oak),
    // four legs, set in from the top's corners
    ...[[2, 4], [14, 4], [2, 12], [14, 12]].map(([x, z]) => box([x!, 6, z!], [2, 12, 2], frame)),
    // rails under the top, front and back, and across each end
    box([8, 11, 12], [10, 2, 1], frame),
    box([8, 11, 4], [10, 2, 1], frame),
    box([2, 11, 8], [1, 2, 6], frame),
    box([14, 11, 8], [1, 2, 6], frame),
    // the shelf low down, between the legs
    box([8, 2.5, 8], [14, 1, 8], oakDark),
    // the back board
    box([8, 15, 2.5], [14, 2, 1], frame),
    // a vice at the front-left: its jaw over the edge, its screw out in front
    box([3, 12.5, 14.5], [3, 3, 1], darkIron),
    box([3, 13, 15.5], [1, 1, 1], iron),
    // on the top: a sheet of plans, and a hammer lying across it
    box([6, 14.5, 8.5], [5, 1, 4], paper),
    box([11, 14.5, 10], [5, 1, 1], oak),
    box([13.5, 14.5, 10], [1, 1, 3], iron),
    // a bucket on the shelf
    shape.cylinder({ at: [11, 4.5, 8], r: 1.6, h: 3, axis: "y", material: darkIron }),
)

/** Used, it opens the whole 3 × 3 crafting grid. */
content.blocks.create("stations:workbench", { matter: "wood", share: 0.3, description: "Workbench", shape: workbench, station: "crafting" })

// four planks of any wood, in the inventory's 2 × 2
content.recipes.create({ makes: "stations:workbench", pattern: ["pp", "pp"], key: { p: "tag:planks" } })

import "./ovens"
import "./standing"
