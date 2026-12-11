// The second buggy: longer, wider, and its cage high enough for someone sat in it (their head's 19
// sixteenths over the seat's top). x is ahead, y up, z to its right; a wheel's axle is its origin.

import { corners } from "./corners"
import { alloy, black, coil, cover, cream, lamp, rubber, tail, teal, tube } from "./looks"
import { bar, sides } from "./shapes"

const RADIUS = 7

const wheel = (width: number) => {
    const half = width / 2
    return shape.union(
        shape.cylinder({ at: [0, 0, 0], r: RADIUS - 0.3, h: width, material: rubber }).cut(shape.cylinder({ at: [0, 0, 0], r: 4.4, h: width + 2, material: rubber })),
        // tread: blocks in two rows, staggered
        ...Array.from({ length: 16 }, (_, i) =>
            shape.box({ at: [0, RADIUS - 0.1, (i % 2 ? 1 : -1) * half / 2], size: [1.5, 1.2, half], material: rubber }).turn(i * 22.5, [0, 0, 0])),
        // the rim's lip, five spokes and the nut
        shape.cylinder({ at: [0, 0, 0], r: 4.6, h: width - 0.6, material: alloy }).cut(shape.cylinder({ at: [0, 0, 0], r: 3.6, h: width + 2, material: alloy })),
        shape.cylinder({ at: [0, 0, 0], r: 3.8, h: 1.2, material: black }),
        ...Array.from({ length: 5 }, (_, i) => shape.box({ at: [0, 2.2, 0], size: [1.2, 4, width - 1.8], material: alloy }).turn(i * 72, [0, 0, 0])),
        shape.cylinder({ at: [0, 0, 0], r: 1.3, h: width, material: tube }),
    )
}
const narrow = content.parts.create("vehicles:wheel_spoked", { mass: 18, shape: wheel(4) })
const wide = content.parts.create("vehicles:wheel_wide", { mass: 24, shape: wheel(6) })

// a hub and the two arms it swings on, reaching in to the frame: to its left for a right one
const hub = (z: 1 | -1) => shape.union(
    shape.box({ at: [0, 0, 0], size: [3, 4, 2], material: alloy }),
    bar(tube, 0.8, [0, -1, 0], [-4, -1, -5 * z]),
    bar(tube, 0.8, [0, -1, 0], [4, -1, -5 * z]),
)
const right = content.parts.create("vehicles:hub_arms_right", { mass: 12, shape: hub(1) })
const left = content.parts.create("vehicles:hub_arms_left", { mass: 12, shape: hub(-1) })

const engine = content.parts.create("vehicles:engine_flat_four", {
    mass: 120,
    engine: { kW: 140, rpm: 7500, gears: [42, 75, 110, 150] },
    shape: shape.union(
        shape.box({ at: [0, 3, 0], size: [9, 6, 6], bevel: 0.6, material: tube }),
        // a pair of finned cylinders each side
        sides(z => shape.union(...[-2.4, 2.4].flatMap(x => [0, 1, 2].map(i =>
            shape.box({ at: [x, 3.4, (3.6 + i * 1.5) * z], size: [4, i === 1 ? 3.4 : 4.6, 1.5], material: i === 1 ? tube : alloy }))))),
        shape.cylinder({ at: [1, 7.2, 0], r: 2.6, h: 2.4, axis: "y", material: alloy }),
        shape.cylinder({ at: [1, 8.8, 0], r: 2.1, h: 1, axis: "y", material: black }),
        shape.cylinder({ at: [-5, 4, 0], r: 2.4, h: 1.4, axis: "x", material: coil }),
        // the exhausts, swept up and back
        sides(z => bar(alloy, 0.9, [-2, 1.5, 6 * z], [-7, 2, 5 * z], [-10, 6, 4 * z])),
    ),
})

const seat = content.parts.create("vehicles:seat_bucket", {
    mass: 14,
    seat: [0, 2, 0],
    shape: shape.union(
        shape.box({ at: [0, 1, 0], size: [7, 2, 7], bevel: 0.4, material: cover }),
        shape.box({ at: [-4.6, 6.5, 0], size: [2, 12, 7], bevel: 0.5, rotate: 10, material: cover }),
        sides(z => shape.box({ at: [-3.6, 6, 3.6 * z], size: [2.4, 8, 1.2], rotate: 10, material: black })),
        sides(z => shape.box({ at: [0, 2, 3.6 * z], size: [7, 2, 1.2], material: black })),
        // its harness
        sides(z => shape.box({ at: [-3.4, 7, 1.8 * z], size: [1, 9, 1.1], rotate: 10, material: coil })),
    ),
})

const wheelInHand = content.parts.create("vehicles:steering_wheel", {
    mass: 3,
    shape: shape.union(
        shape.cylinder({ at: [0, 0, 0], r: 3, h: 1.2, axis: "x", material: rubber }).cut(shape.cylinder({ at: [0, 0, 0], r: 1.9, h: 3, axis: "x", material: rubber })),
        shape.box({ at: [0, 0, 0], size: [1, 1.2, 5], material: alloy }),
    ).turn([0, 0, 20], [0, 0, 0]),
})

const frame = content.parts.create("vehicles:buggy2_frame", {
    mass: 270,
    shape: shape.union(
        shape.box({ at: [28, 6.5, 0], size: [44, 1.4, 11], material: black }),
        // the tub: low sides to get in over, a stripe along them
        sides(z => shape.union(
            shape.box({ at: [29, 9, 6.2 * z], size: [22, 4.4, 1.4], bevel: 0.3, material: teal }),
            shape.box({ at: [29, 9.4, 6.9 * z], size: [22, 1.2, 1], material: cream }),
            bar(tube, 1, [3, 7, 5.5 * z], [54, 7, 5.5 * z]),
            // the cage: hoop, roof, windscreen, and the stay back over the engine
            bar(tube, 0.95, [18, 7, 6.5 * z], [18, 22, 6.5 * z], [19, 31, 5 * z], [33, 30, 5 * z], [41, 14, 6 * z]),
            bar(tube, 0.95, [18, 27, 6 * z], [4, 12, 5 * z], [3, 7, 5.5 * z]),
            bar(tube, 0.8, [18, 13, 6.4 * z], [6, 14, 5 * z]),
            // a coil over each hub, from the frame's towers
            ...[9, 48].flatMap(x => [
                bar(tube, 0.9, [x, 8, 7 * z], [x, 17, 7 * z]),
                ...[0, 1, 2, 3].map(i => shape.cylinder({ at: [x, 9.5 + i * 2, 7.4 * z], r: 1.7, h: 0.9, axis: "y", material: coil })),
            ]),
            shape.cylinder({ at: [56, 12, 4 * z], r: 1.9, h: 1.6, axis: "x", material: lamp }),
            shape.cylinder({ at: [54.6, 12, 4 * z], r: 2.5, h: 1.6, axis: "x", material: alloy }),
            shape.box({ at: [2.4, 10, 5 * z], size: [1.2, 1.6, 2], material: tail }),
            // mudguards over the front wheels' insides
            shape.box({ at: [48, 16.6, 6.6 * z], size: [10, 1.2, 3], bevel: 0.3, material: teal }),
        )),
        // the nose: teal, cream down the middle, a grille
        shape.prism({ points: [[39, 7], [55, 7], [55, 12], [51, 15], [42, 17], [39, 17]], depth: 11, bevel: 0.5, material: teal }),
        shape.prism({ points: [[40, 9], [55.6, 9], [55.6, 12.4], [51.2, 15.8], [42, 17.8], [40, 17.8]], depth: 3, material: cream }),
        ...[8.4, 10.4].map(y => shape.box({ at: [55.4, y, 0], size: [1.2, 1, 5], material: black })),
        shape.box({ at: [38.6, 14.5, 0], size: [1.4, 4, 10], material: black }),            // the dash
        bar(tube, 0.7, [39, 13, 0], [34.5, 15, 0]),                                          // the column
        bar(tube, 0.95, [18, 22, -6], [18, 22, 6]),
        bar(tube, 0.95, [19, 31, -5], [19, 31, 5]),
        bar(tube, 0.95, [33, 30, -5], [33, 30, 5]),
        bar(tube, 0.95, [4, 12, -5], [4, 12, 5]),
        bar(tube, 1, [57, 8, -7], [57, 8, 7]),                                               // the bumper
        sides(z => bar(tube, 0.8, [53, 7, 5 * z], [57, 8, 5 * z])),
        ...[-3.6, -1.2, 1.2, 3.6].map(z => shape.cylinder({ at: [34.4, 31.8, z], r: 1.1, h: 1.4, axis: "x", material: lamp })),
    ),
})

const wheels = corners({
    wheel: { front: narrow, back: wide }, hub: { left: left, right: right },
    front: 48, back: 9, axle: 7, hubs: 11, wheels: 15,
    spring: { travel: "medium", firmness: "medium" },
    drive: "all",
})

content.machines.create("vehicles:buggy2", {
    description: "Buggy II",
    parts: {
        frame: { part: frame },
        engine: { part: engine, at: [9, 8, 0] },
        seat: { part: seat, at: [25, 7, 0] },
        steering: { part: wheelInHand, at: [34, 15, 0] },
        ...wheels.parts,
    },
    joints: [
        { from: "frame", to: "engine", joint: "fixed" },
        { from: "frame", to: "seat", joint: "fixed" },
        { from: "frame", to: "steering", joint: "fixed" },
        ...wheels.joints,
    ],
})
