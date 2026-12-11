// The buggy's parts. A shape's x is ahead, y up, z to its right, in sixteenths of a metre; each
// is drawn round where it's joined, so a wheel's axle is its origin.

import { alloy, cover, lamp, paint, rubber, tube } from "./looks"
import { bar as tubing, sides } from "./shapes"

const RADIUS = 6
// blocks of tread round the rim, every other one to one side
const knobs = Array.from({ length: 12 }, (_, i) =>
    shape.box({ at: [0, RADIUS - 0.2, i % 2 ? 1.1 : -1.1], size: [1.6, 1.4, 2.2], material: rubber }).turn(i * 30, [0, 0, 0]))

export const wheel = content.parts.create("vehicles:wheel", {
    mass: 16,
    shape: shape.union(
        shape.cylinder({ at: [0, 0, 0], r: RADIUS, h: 4, material: rubber }).cut(shape.cylinder({ at: [0, 0, 0], r: 3.6, h: 6, material: rubber })),
        ...knobs,
        shape.cylinder({ at: [0, 0, 0], r: 3.7, h: 2, material: alloy }),
        shape.cylinder({ at: [0, 0, 0], r: 1.4, h: 4, material: tube }),
    ),
})

/** What a wheel turns on, riding its spring. */
export const hub = content.parts.create("vehicles:hub", {
    mass: 8,
    shape: shape.box({ at: [0, 0, 0], size: [3, 3, 2], material: tube }),
})

export const engine = content.parts.create("vehicles:engine", {
    mass: 95,
    engine: { kW: 95, rpm: 7000, gears: [40, 70, 105, 140] },
    shape: shape.union(
        shape.box({ at: [0, 3, 0], size: [8, 6, 7], bevel: 0.8, material: tube }),
        shape.box({ at: [0, 7, -2.4], size: [7, 3, 2.6], bevel: 0.5, material: alloy }),
        shape.box({ at: [0, 7, 2.4], size: [7, 3, 2.6], bevel: 0.5, material: alloy }),
        shape.cylinder({ at: [0, 9, 0], r: 1.8, h: 2.4, axis: "y", material: paint }),
        shape.capsule({ from: [-3, 3, 4], to: [-8, 4, 4], r: 0.9, material: alloy }),
        shape.capsule({ from: [-3, 3, -4], to: [-8, 4, -4], r: 0.9, material: alloy }),
    ),
})

export const seat = content.parts.create("vehicles:seat", {
    mass: 12,
    seat: [0, 2.5, 0],
    shape: shape.union(
        shape.box({ at: [0, 1.2, 0], size: [7, 2.5, 7], bevel: 0.6, material: cover }),
        shape.box({ at: [-4.2, 6, 0], size: [2.2, 11, 7], bevel: 0.6, rotate: 10, material: cover }),
    ),
})

const bar = (from: [number, number, number], to: [number, number, number], r = 0.9) => tubing(tube, r, from, to)

export const frame = content.parts.create("vehicles:buggy_frame", {
    mass: 240,
    shape: shape.union(
        shape.box({ at: [22, 6, 0], size: [38, 1.6, 10], material: tube }),
        sides(z => shape.union(
            bar([3, 7, 5.5 * z], [43, 7, 5.5 * z], 1),
            bar([13, 7, 6 * z], [14, 27, 5 * z]),                 // the hoop behind the seat
            bar([14, 27, 5 * z], [27, 26, 5 * z]),
            bar([27, 26, 5 * z], [34, 14, 5.5 * z]),              // the windscreen's line
            bar([14, 25, 5 * z], [3, 8, 5 * z]),                  // the stay over the engine
            shape.box({ at: [23, 10, 6 * z], size: [19, 4.5, 1.4], bevel: 0.4, material: paint }),
            shape.cylinder({ at: [45, 11, 3 * z], r: 1.5, h: 1.6, axis: "x", material: lamp }),
        )),
        bar([14, 27, -5], [14, 27, 5]),
        bar([27, 26, -5], [27, 26, 5]),
        bar([3, 8, -5], [3, 8, 5]),
        shape.prism({ points: [[32, 7], [45, 7], [45, 10], [42, 13], [34, 15], [32, 15]], depth: 10, bevel: 0.6, material: paint }),
        bar([32, 12, 0], [28, 15, 0], 0.7),
        shape.cylinder({ at: [27.7, 15.2, 0], r: 2.4, h: 1.2, axis: "x", rotate: -35, material: rubber }),
        bar([45.5, 8, -6], [45.5, 8, 6], 1),                      // the bumper
    ),
})
