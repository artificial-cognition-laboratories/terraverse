// The first aircraft (sprint 143): a high-winged aluminium monoplane, nothing but parts joined. What
// lifts it is the shape of its wing and tail, read by the air where they are; it flies straight
// because its mass is ahead of its lift. x is ahead, y up, z to its right, in sixteenths of a metre;
// the ground's at y 0 under its wheels. Each part is drawn where it sits in the machine.

import { alloy, black, blade, cover, rubber, skin, tip, trim, tube } from "./looks"
import { bar, sides } from "./shapes"

type XY = [number, number]

// The wing's section, back edge to front: 24 long (1.5 m), 3½ thick, cambered, its front a little up.
const UPPER: XY[] = [[0, 0.6], [6, 2.2], [12, 3.3], [18, 3.6], [22, 3.0], [24, 1.8]]
const LOWER: XY[] = [[24, 0.9], [22, 0.3], [18, 0.1], [12, 0.1], [6, 0.2], [0, 0.3]]
const WING_BACK = 72, WING_LOW = 40       // where its back edge is, and its underside
const AILERON = 7                         // the back of the outer wing that moves
const SPAN = 80                           // root to tip, each side

// The section from `from` along its chord to `to`, set on the wing, `depth` long across and its middle at z.
const section = (from: number, to: number, depth: number, z: number, material: ArtMaterial) => {
    const cut = (line: XY[]) => line.filter(([x]) => x > from && x < to)
    const at = (line: XY[], x: number): XY => {
        for (let i = 1; i < line.length; i++) {
            const [ax, ay] = line[i - 1]!, [bx, by] = line[i]!
            if ((x - ax) * (x - bx) <= 0) return [x, ay + (by - ay) * (x - ax) / (bx - ax || 1)]
        }
        return [x, line[0]![1]]
    }
    const up = [at(UPPER, from), ...cut(UPPER), at(UPPER, to)]
    const down = [at(LOWER, to), ...cut(LOWER), at(LOWER, from)]
    return shape.prism({
        points: [...up, ...down].map(([x, y]): XY => [WING_BACK + x, WING_LOW + y]),
        depth: depth, z: z, material: material,
    })
}

// ── the fuselage ────────────────────────────────────────────────────────────

// Its side, front to back: the cowl, the windscreen up to the wing, the cabin's roof under it.
const cabin = content.parts.create("vehicles:plane_cabin", {
    mass: 170,
    shape: shape.union(
        shape.prism({
            points: [[63, 13], [100, 12], [114, 14], [121, 19], [121, 28], [114, 31], [101, 32], [93, 40], [66, 40], [63, 38]],
            depth: 20, bevel: 2, material: skin,
        })
            // inside: a cabin to sit in, its windscreen and side windows open
            .cut(shape.box({ at: [80, 26, 0], size: [30, 24, 16], material: skin }))
            .cut(shape.prism({ points: [[91, 31], [100, 31.5], [94, 38.5], [91, 38.5]], depth: 15, material: skin }))
            .cut(shape.box({ at: [79, 33, 0], size: [20, 8, 22], material: skin })),
        // a stripe down each side, and the cowl's front
        sides(z => shape.box({ at: [92, 22, 9.6 * z], size: [54, 2, 1], material: trim })),
        shape.cylinder({ at: [120.5, 23.5, 0], r: 4.5, h: 1.2, axis: "x", material: black }),
        // the floor and the panel
        shape.box({ at: [80, 13.5, 0], size: [30, 1, 16], material: black }),
        shape.box({ at: [94, 27, 0], size: [2, 6, 16], material: black }),
        // the main legs, sprung steel, out to each wheel's axle; the nose wheel's fork
        sides(z => bar(tube, 0.9, [76, 14, 8 * z], [76, 7, 19 * z])),
        sides(z => bar(tube, 0.8, [108, 13, 3 * z], [110, 7, 3 * z])),
    ),
})

const cone = (x0: number, x1: number, y0: [number, number], y1: [number, number], depth: number) =>
    shape.prism({ points: [[x0, y0[0]], [x1, y1[0]], [x1, y1[1]], [x0, y0[1]]], depth: depth, bevel: 1.5, material: skin })

// Back from the cabin, narrowing to the tail: the fin's on it.
const tailcone = content.parts.create("vehicles:plane_tailcone", {
    mass: 40,
    shape: shape.union(
        cone(40, 63, [14, 34], [13, 38], 18),
        cone(20, 40, [15, 29], [14, 34], 14),
        cone(2, 20, [16, 24], [15, 29], 9),
        // the fin, from the cone's top to its tip
        shape.prism({ points: [[3, 22], [18, 24], [8, 49], [3, 49]], depth: 1.6, material: skin }),
        shape.box({ at: [5, 48, 0], size: [5, 2, 1.8], material: trim }),
        sides(z => shape.box({ at: [30, 22, 6.2 * z], size: [40, 2, 1], material: trim })),
    ),
})

// ── the wing: two halves over the cabin, each with its strut, its outer panel and aileron ─────

const root = (z: 1 | -1) => content.parts.create(z > 0 ? "vehicles:plane_wing_right" : "vehicles:plane_wing_left", {
    mass: 42,
    shape: shape.union(
        section(0, 24, 56, 28 * z, skin),
        // its strut, down to the cabin's side
        bar(tube, 0.7, [80, 16, 9 * z], [84, 40, 40 * z]),
    ),
})
const outer = (z: 1 | -1) => content.parts.create(z > 0 ? "vehicles:plane_tip_right" : "vehicles:plane_tip_left", {
    mass: 12,
    shape: shape.union(
        section(AILERON, 24, SPAN - 56, (56 + (SPAN - 56) / 2) * z, skin),
        section(0, AILERON, 2, (SPAN - 1) * z, skin),   // the tip's rib, behind the aileron
        section(12, 24, 1, (SPAN - 0.5) * z, trim),
    ),
})
const aileron = (z: 1 | -1) => content.parts.create(z > 0 ? "vehicles:plane_aileron_right" : "vehicles:plane_aileron_left", {
    mass: 4,
    shape: section(0, AILERON - 0.2, SPAN - 58, (57 + (SPAN - 58) / 2) * z, trim),
})

// ── the tail: a stabiliser and its elevator, and the fin's rudder ───────────────────────────

const STAB_BACK = 6, STAB_FRONT = 20, STAB_Y = 21, STAB_SPAN = 30
const stabiliser = content.parts.create("vehicles:plane_stabiliser", {
    mass: 9,
    shape: shape.prism({
        points: [[STAB_BACK, STAB_Y], [STAB_FRONT - 3, STAB_Y], [STAB_FRONT, STAB_Y + 0.8], [STAB_FRONT - 3, STAB_Y + 1.6], [STAB_BACK, STAB_Y + 1.6]],
        depth: STAB_SPAN * 2, material: skin,
    }),
})
const elevator = content.parts.create("vehicles:plane_elevator", {
    mass: 4,
    shape: shape.prism({
        points: [[-1, STAB_Y + 0.5], [STAB_BACK - 0.2, STAB_Y], [STAB_BACK - 0.2, STAB_Y + 1.6], [-1, STAB_Y + 1.1]],
        depth: STAB_SPAN * 2, material: trim,
    }),
})
const rudder = content.parts.create("vehicles:plane_rudder", {
    mass: 3,
    shape: shape.union(
        shape.prism({ points: [[-4, 24], [2.8, 23], [2.8, 49], [-1, 49]], depth: 1.4, material: trim }),
    ),
})

// ── what pulls it, and where its pilot sits ─────────────────────────────────────────────────

const engine = content.parts.create("vehicles:engine_flat_four_air", {
    mass: 105,
    engine: { kW: 90, rpm: 2700 },
    shape: shape.union(
        shape.box({ at: [110, 22, 0], size: [12, 8, 10], bevel: 1, material: alloy }),
        sides(z => shape.box({ at: [110, 22, 6 * z], size: [10, 6, 3], material: tube })),
    ),
})

// Two blades up and down, each turned a little to bite the air, a spinner over the hub.
const propeller = content.parts.create("vehicles:propeller_two_blade", {
    mass: 14,
    propeller: true,
    shape: shape.union(
        shape.sphere({ at: [123, 23.5, 0], r: 3, material: skin }),
        shape.cylinder({ at: [122, 23.5, 0], r: 3, h: 2, axis: "x", material: skin }),
        ...[1, -1].map(y => shape.box({ at: [122, 23.5 + 7 * y, 0], size: [1.2, 12, 2.6], rotate: [12 * y, 0, 0], material: blade })),
        ...[1, -1].map(y => shape.box({ at: [122, 23.5 + 13 * y, 0], size: [1.2, 1.6, 2.4], rotate: [12 * y, 0, 0], material: tip })),
    ),
})

const seat = content.parts.create("vehicles:plane_seat", {
    mass: 9,
    seat: [80, 16, 0],
    shape: shape.union(
        shape.box({ at: [80, 15, 0], size: [7, 2, 8], bevel: 0.4, material: cover }),
        shape.box({ at: [75.6, 20.5, 0], size: [2, 11, 8], bevel: 0.5, rotate: [0, 0, 12], material: cover }),
        // its stick, ahead of the seat
        bar(black, 0.5, [86, 14, 0], [87, 21, 0]),
    ),
})

// ── its wheels: big, soft tyres for rough fields ──────────────────────────────────────────

const RADIUS = 6
const tyre = (width: number) => shape.union(
    shape.cylinder({ at: [0, 0, 0], r: RADIUS - 0.2, h: width, material: rubber }).cut(shape.cylinder({ at: [0, 0, 0], r: 3.2, h: width + 2, material: rubber })),
    shape.cylinder({ at: [0, 0, 0], r: 3.4, h: width - 0.6, material: alloy }),
    shape.cylinder({ at: [0, 0, 0], r: 1.2, h: width, material: tube }),
)
const mainWheel = content.parts.create("vehicles:plane_wheel", { mass: 12, shape: tyre(4) })
const noseWheel = content.parts.create("vehicles:plane_nose_wheel", { mass: 8, shape: tyre(3) })

// What each wheel turns on, riding its leg's spring: an axle's stub, drawn round the axle.
const stub = (width: number) => shape.union(
    shape.box({ at: [0, 1.5, 0], size: [2.4, 3, width], material: tube }),
    shape.cylinder({ at: [0, 0, 0], r: 1, h: width + 1, material: alloy }),
)
const mainHub = content.parts.create("vehicles:plane_axle", { mass: 5, shape: stub(2) })
const noseHub = content.parts.create("vehicles:plane_nose_axle", { mass: 4, shape: stub(2) })

const MAINS = 76, NOSE = 110, AXLE = RADIUS, TRACK = 21

content.machines.create("vehicles:plane", {
    description: "Monoplane",
    parts: {
        cabin: { part: cabin },
        tailcone: { part: tailcone },
        engine: { part: engine },
        propeller: { part: propeller },
        seat: { part: seat },
        wingL: { part: root(-1) }, wingR: { part: root(1) },
        tipL: { part: outer(-1) }, tipR: { part: outer(1) },
        aileronL: { part: aileron(-1) }, aileronR: { part: aileron(1) },
        stabiliser: { part: stabiliser },
        elevator: { part: elevator },
        rudder: { part: rudder },
        hubL: { part: mainHub, at: [MAINS, AXLE, -TRACK + 3] }, wheelL: { part: mainWheel, at: [MAINS, AXLE, -TRACK] },
        hubR: { part: mainHub, at: [MAINS, AXLE, TRACK - 3] }, wheelR: { part: mainWheel, at: [MAINS, AXLE, TRACK] },
        noseHub: { part: noseHub, at: [NOSE, AXLE, -3] }, nose: { part: noseWheel, at: [NOSE, AXLE, 0] },
    },
    joints: [
        ...(["tailcone", "engine", "propeller", "seat", "wingL", "wingR", "tipL", "tipR", "stabiliser"] as const)
            .map(to => ({ from: "cabin" as const, to: to, joint: "fixed" as const })),
        // stick to the right: the left aileron's back edge down, the right one's up
        { from: "tipL", to: "aileronL", joint: "control", at: [WING_BACK + AILERON, WING_LOW + 1, -57], axis: "z", control: { by: "roll", degrees: 20 } },
        { from: "tipR", to: "aileronR", joint: "control", at: [WING_BACK + AILERON, WING_LOW + 1, 57], axis: "z", control: { by: "roll", degrees: -20 } },
        // stick pushed: the elevator's back edge down, its nose with it
        { from: "stabiliser", to: "elevator", joint: "control", at: [STAB_BACK, STAB_Y + 0.8, 0], axis: "z", control: { by: "pitch", degrees: 22 } },
        // the right pedal: the rudder's back edge to the right, its nose with it
        { from: "tailcone", to: "rudder", joint: "control", at: [3, 36, 0], axis: "y", control: { by: "yaw", degrees: 25 } },
        // the legs: spring steel to the mains, an oil strut to the nose
        { from: "cabin", to: "hubL", joint: "sprung", spring: { travel: "short", firmness: "medium" } }, { from: "hubL", to: "wheelL", joint: "free" },
        { from: "cabin", to: "hubR", joint: "sprung", spring: { travel: "short", firmness: "medium" } }, { from: "hubR", to: "wheelR", joint: "free" },
        { from: "cabin", to: "noseHub", joint: "sprung", spring: { travel: "medium", firmness: "firm" } }, { from: "noseHub", to: "nose", joint: "steered" },
    ],
})
