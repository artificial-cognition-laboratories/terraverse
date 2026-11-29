// The first tools, each a shape: a haft, a head and the binding between, every part of a real
// material. Built in sixteenths of a metre, so the axe is as long as an axe; the icon is drawn
// from the shape. What they do (cutting, digging by tool × material) isn't wired yet.

import { bronze, flint, hide, oak } from "./looks"

// built upright, the haft along x = 8.5 and the head at the top, then leant over as a whole.
// The world's axes: x right, y up, z toward you, in sixteenths of a metre
const axe = shape.union(
    shape.capsule({ from: [8.5, 0.5], to: [8.5, 14.8], r: 0.85, r2: 0.75, material: oak }),
    shape.prism({
        points: [[9, 13.4], [9, 9.6], [6.4, 8.4], [3.4, 6.6], [2.4, 7.8], [2.1, 11.4], [2.6, 15.0], [3.6, 15.6], [6.2, 14.2]],
        depth: 1.8,
        bevel: 0.6,
        material: flint,
    }),
    shape.box({ at: [8.5, 11.5], size: [2.3, 3.4, 2.3], bevel: 0.5, material: hide }),
).turn(-32)

// the head a bar bent round a point below it, thinning to both tips
const pickaxe = shape.union(
    shape.capsule({ from: [3.5, 1], to: [10.6, 10.8], r: 0.85, material: oak }),
    shape.arc({ at: [5.7, 4.4], radius: 8, r: 1.35, from: 108, to: -10, taper: 0.75, depth: 0.8, material: bronze }),
    shape.box({ at: [10.3, 10.4], size: [2.4, 2.4, 2.4], bevel: 0.5, rotate: 54, material: hide }),
)

content.items.create("tools:flint_axe", { shape: axe, tool: true })
content.items.create("tools:bronze_pickaxe", { shape: pickaxe, tool: true })
