// The first jet (sprint 144): a swept-wing fighter of the 1950s, after the F-86 Sabre, in bare
// aluminium with yellow bands. Its engine pushes rather than pulls; its wings are swept back 35° at
// their quarter chord, which the air reads off their shape, as it reads their sweep's cost near the
// speed of sound. x is ahead, y up, z to its right, in sixteenths of a metre; the ground's at y 0.

import { black, band, burnt, canopy, cover, rubber, skin, alloy, tube } from "./looks"
import { bar, sides } from "./shapes"

type XY = [number, number]

const SWEEP = Math.tan(35 * Math.PI / 180)
const AXIS = 22                     // the fuselage's middle, above the ground
const TAIL = 8                      // its tail pipe's end
const RADIUS = 6, AXLE = RADIUS, MAINS = 84, NOSE_GEAR = 162, TRACK = 21 // its wheels

// ── the wing: a thin section, its chord narrowing and its quarter chord going back toward the tip ──

const W = { root: 48, tip: 22, half: 90, from: 8, qc: 126, low: AXIS - 10, dihedral: Math.tan(3 * Math.PI / 180), thick: 0.11, camber: 0.015, incidence: Math.tan(1.5 * Math.PI / 180) }
const chordAt = (s: number) => W.root - (W.root - W.tip) * s / W.half
const frontAt = (s: number) => W.qc - SWEEP * s + chordAt(s) / 4

// A section from `from` to `to` of its chord (0 the back edge, 1 the front), its front at x0, y0.
// NACA's four-digit thickness, a little camber.
const foil = (chord: number, thick: number, from: number, to: number, x0: number, y0: number, camber = W.camber, incidence = W.incidence): XY[] => {
    const N = 8, up: XY[] = [], down: XY[] = []
    for (let i = 0; i <= N; i++) {
        const u = from + (to - from) * i / N          // along the chord from its back
        const t = 1 - u                               // from its front
        const half = 5 * thick * (0.2969 * Math.sqrt(t) - 0.126 * t - 0.3516 * t * t + 0.2843 * t ** 3 - 0.1036 * t ** 4)
        const mean = camber * 4 * t * (1 - t) + incidence * u
        const x = x0 - t * chord
        up.push([x, y0 + (mean + Math.max(half, 0.004)) * chord])
        down.push([x, y0 + (mean - Math.max(half, 0.004)) * chord])
    }
    return [...up, ...down.reverse()]
}

// A wing's slices from s0 to s1 out from the middle, `step` across each, of chord `from` .. `to`.
const panel = (z: 1 | -1, s0: number, s1: number, from: number, to: number, step: number, low: number, thick: number, material: ArtMaterial = skin) => {
    const slices: Shape[] = []
    for (let s = s0; s < s1 - 1e-6; s += step) {
        const d = Math.min(step, s1 - s), mid = s + d / 2
        const c = chordAt(mid)
        slices.push(shape.prism({ points: foil(c, thick, from, to, frontAt(mid), low + mid * W.dihedral), depth: d, z: mid * z, material: material }))
    }
    return shape.union(...slices)
}

// A part's at most 4 m a side: each half of the wing is two, its root out to the break, and on to its tip.
const BREAK = 40
const AILERON = { from: 52, to: 80, chord: 0.24 }
const root = (z: 1 | -1) => content.parts.create(z > 0 ? "vehicles:sabre_root_right" : "vehicles:sabre_root_left", {
    mass: 420,
    shape: panel(z, W.from, BREAK, 0, 1, 4, W.low, W.thick),
})
const outer = (z: 1 | -1) => content.parts.create(z > 0 ? "vehicles:sabre_wing_right" : "vehicles:sabre_wing_left", {
    mass: 220,
    shape: shape.union(
        panel(z, BREAK, AILERON.from, 0, 1, 4, W.low, W.thick),
        panel(z, AILERON.from, AILERON.to, AILERON.chord + 0.01, 1, 4, W.low, W.thick),
        panel(z, AILERON.to, W.half - 6, 0, 1, 4, W.low, W.thick),
        // its tip painted yellow
        panel(z, W.half - 6, W.half, 0, 1, 3, W.low, W.thick, band),
    ),
})
const aileron = (z: 1 | -1) => content.parts.create(z > 0 ? "vehicles:sabre_aileron_right" : "vehicles:sabre_aileron_left", {
    mass: 18,
    shape: panel(z, AILERON.from + 0.5, AILERON.to - 0.5, 0, AILERON.chord, 4, W.low, W.thick),
})
// the aileron's hinge: along its front, at its middle
const AILERON_MID = (AILERON.from + AILERON.to) / 2
const aileronHinge = (z: 1 | -1): [number, number, number] =>
    [frontAt(AILERON_MID) - chordAt(AILERON_MID) * (1 - AILERON.chord), W.low + AILERON_MID * W.dihedral + 0.5, AILERON_MID * z]

// ── the fuselage: round, from its intake to its tail pipe ──────────────────────────────────

const NOSE = 190
// From x0 to x1 and no further: a capsule's round ends cut off, so sections meet flush.
const body = (x0: number, r0: number, x1: number, r1: number) =>
    shape.capsule({ from: [x0, AXIS, 0], to: [x1, AXIS, 0], r: r0, r2: r1, material: skin })
        .and(shape.box({ at: [(x0 + x1) / 2, AXIS, 0], size: [x1 - x0, 2 * Math.max(r0, r1) + 1, 2 * Math.max(r0, r1) + 1], material: skin }))

const intake = shape.cylinder({ at: [NOSE, AXIS - 1, 0], r: 8, h: 14, axis: "x", material: skin })
// Four sections, tail to nose.
const aft = content.parts.create("vehicles:sabre_aft", {
    mass: 400,
    shape: shape.union(
        body(TAIL, 8, 40, 10.5),
        body(40, 10.5, 62, 11.6),
        shape.cylinder({ at: [44, AXIS, 0], r: 10.9, h: 6, axis: "x", material: band }),
        // the tail pipe, burnt
        shape.cylinder({ at: [TAIL + 1, AXIS, 0], r: 6.5, h: 3, axis: "x", material: burnt }).cut(shape.cylinder({ at: [TAIL, AXIS, 0], r: 5.5, h: 6, axis: "x", material: burnt })),
    ),
})
const centre = content.parts.create("vehicles:sabre_centre", {
    mass: 950,
    shape: shape.union(
        body(62, 11.6, 80, 12.5),
        body(80, 12.5, 122, 12.5),
        // the main legs, down from the wing's roots to each axle
        sides(z => bar(tube, 1, [MAINS, W.low + 1, 20 * z], [MAINS, AXLE + 2, 20 * z])),
    ),
})
const fore = content.parts.create("vehicles:sabre_fore", {
    mass: 700,
    shape: shape.union(
        body(122, 12.5, 150, 12.5),
        body(150, 12.5, 172, 11),
        // the dark panel ahead of the windscreen
        shape.box({ at: [166, AXIS + 10, 0], size: [12, 2, 8], material: black }),
        bar(tube, 0.9, [NOSE_GEAR, AXIS - 8, 0], [NOSE_GEAR + 1, AXLE + 2, 0]),
    ).cut(shape.box({ at: [148, AXIS + 9, 0], size: [26, 10, 12], material: skin })), // the cockpit
})
const nose = content.parts.create("vehicles:sabre_nose", {
    mass: 180,
    shape: shape.union(
        body(172, 11, NOSE - 6, 10),
        // the intake: open at the nose, dark inside
        body(NOSE - 6, 10, NOSE - 2, 9.6).cut(intake),
        shape.cylinder({ at: [NOSE - 9, AXIS - 1, 0], r: 8, h: 1, axis: "x", material: black }),
        shape.cylinder({ at: [NOSE - 5, AXIS, 0], r: 10.3, h: 2, axis: "x", material: band }).cut(intake),
    ),
})

// The canopy: a bubble over the cockpit, open inside.
const bubble = content.parts.create("vehicles:sabre_canopy", {
    mass: 60,
    shape: shape.union(
        shape.capsule({ from: [137, AXIS + 9, 0], to: [158, AXIS + 10, 0], r: 6.5, r2: 6, material: canopy })
            .cut(shape.capsule({ from: [137, AXIS + 9, 0], to: [158, AXIS + 10, 0], r: 5.8, r2: 5.3, material: canopy }))
            .cut(shape.box({ at: [148, AXIS + 3, 0], size: [40, 8, 20], material: canopy })),
        shape.box({ at: [158, AXIS + 11, 0], size: [1.2, 10, 11], material: skin }), // the windscreen's frame
    ),
})

const seat = content.parts.create("vehicles:sabre_seat", {
    mass: 110, // with its pilot's kit
    seat: [146, AXIS + 3, 0],
    shape: shape.union(
        shape.box({ at: [146, AXIS + 2, 0], size: [8, 2, 9], bevel: 0.4, material: cover }),
        shape.box({ at: [141, AXIS + 8, 0], size: [2, 12, 9], bevel: 0.5, rotate: [0, 0, 14], material: cover }),
        bar(black, 0.5, [153, AXIS + 1, 0], [154, AXIS + 7, 0]),
        shape.box({ at: [160, AXIS + 6, 0], size: [2, 6, 10], material: black }),
    ),
})

// ── its engine: a turbojet behind the wing's spar, pushing out of the tail pipe ────────────

const engine = content.parts.create("vehicles:turbojet", {
    mass: 1150,
    jet: { kN: 26 },
    shape: shape.union(
        shape.cylinder({ at: [86, AXIS, 0], r: 9, h: 60, axis: "x", material: alloy }),
    ),
})

// ── the tail: a swept stabiliser that turns whole (an all-flying tail, as the later Sabres had: an
// elevator alone can't lift its nose against its jet's push above the wheels), a swept fin and its rudder ──

const STAB = { root: 26, tip: 12, half: 30, qc: 24, y: AXIS + 4 }
const stabChord = (s: number) => STAB.root - (STAB.root - STAB.tip) * s / STAB.half
const stabFront = (s: number) => STAB.qc - SWEEP * s + stabChord(s) / 4
const stabSlices = (from: number, to: number) => {
    const out: Shape[] = []
    for (const z of [1, -1])
        for (let s = 0; s < STAB.half; s += 3) {
            const mid = s + 1.5, c = stabChord(mid)
            out.push(shape.prism({ points: foil(c, 0.09, from, to, stabFront(mid), STAB.y, 0, 0), depth: 3, z: mid * z, material: skin }))
        }
    return shape.union(...out)
}
const stabiliser = content.parts.create("vehicles:sabre_stabiliser", { mass: 90, shape: stabSlices(0, 1) })
// it turns about its mean chord's quarter, where its lift acts
const STAB_PIVOT: [number, number, number] = [STAB.qc - SWEEP * STAB.half * 0.45, STAB.y, 0]

// The fin to 4.5 m up, as tall as the real one: what keeps a long nose pointing into the air.
const FIN_TOP = AXIS + 50, FIN_BASE = AXIS + 6
const FIN = { back: [10, 24], front: [58, 36] } // its back and front edges' x, at its base and top
const finEdge = (edge: number[], y: number) => edge[0]! + (edge[1]! - edge[0]!) * (y - FIN_BASE) / (FIN_TOP - FIN_BASE)
const fin = content.parts.create("vehicles:sabre_fin", {
    mass: 80,
    shape: shape.union(
        shape.prism({ points: [[FIN.back[0]!, FIN_BASE], [FIN.front[0]!, FIN_BASE], [FIN.front[1]!, FIN_TOP], [FIN.back[1]!, FIN_TOP]], depth: 2, bevel: 0.6, material: skin }),
        shape.prism({ points: [[finEdge(FIN.back, FIN_TOP - 6), FIN_TOP - 6], [finEdge(FIN.front, FIN_TOP - 6), FIN_TOP - 6], [FIN.front[1]!, FIN_TOP], [FIN.back[1]!, FIN_TOP]], depth: 2.2, material: band }),
    ),
})
const rudder = content.parts.create("vehicles:sabre_rudder", {
    mass: 18,
    shape: shape.prism({
        points: [[finEdge(FIN.back, FIN_BASE + 2) - 6.6, FIN_BASE + 2], [finEdge(FIN.back, FIN_BASE + 2) - 0.2, FIN_BASE + 2],
            [finEdge(FIN.back, FIN_TOP - 1) - 0.2, FIN_TOP - 1], [finEdge(FIN.back, FIN_TOP - 1) - 5.5, FIN_TOP - 1]],
        depth: 1.6, material: skin,
    }),
})
const RUDDER_AT: [number, number, number] = [finEdge(FIN.back, (FIN_BASE + FIN_TOP) / 2), (FIN_BASE + FIN_TOP) / 2, 0]

// ── its wheels ──────────────────────────────────────────────────────────────────────────

const tyre = (width: number) => shape.union(
    shape.cylinder({ at: [0, 0, 0], r: RADIUS - 0.2, h: width, material: rubber }).cut(shape.cylinder({ at: [0, 0, 0], r: 3.2, h: width + 2, material: rubber })),
    shape.cylinder({ at: [0, 0, 0], r: 3.4, h: width - 0.6, material: alloy }),
)
const stub = (width: number) => shape.union(
    shape.box({ at: [0, 1.5, 0], size: [2.4, 3, width], material: tube }),
    shape.cylinder({ at: [0, 0, 0], r: 1, h: width + 1, material: alloy }),
)
const mainWheel = content.parts.create("vehicles:sabre_wheel", { mass: 40, shape: tyre(4) })
const noseWheel = content.parts.create("vehicles:sabre_nose_wheel", { mass: 20, shape: tyre(3) })
const mainHub = content.parts.create("vehicles:sabre_axle", { mass: 30, shape: stub(2) })
const noseHub = content.parts.create("vehicles:sabre_nose_axle", { mass: 15, shape: stub(2) })

content.machines.create("vehicles:sabre", {
    description: "Swept-wing jet",
    parts: {
        fuselage: { part: centre },
        aft: { part: aft }, fore: { part: fore }, nose: { part: nose },
        canopy: { part: bubble },
        seat: { part: seat },
        engine: { part: engine },
        rootL: { part: root(-1) }, rootR: { part: root(1) },
        wingL: { part: outer(-1) }, wingR: { part: outer(1) },
        aileronL: { part: aileron(-1) }, aileronR: { part: aileron(1) },
        stabiliser: { part: stabiliser },
        fin: { part: fin },
        rudder: { part: rudder },
        hubL: { part: mainHub, at: [MAINS, AXLE, -TRACK + 3] }, wheelL: { part: mainWheel, at: [MAINS, AXLE, -TRACK] },
        hubR: { part: mainHub, at: [MAINS, AXLE, TRACK - 3] }, wheelR: { part: mainWheel, at: [MAINS, AXLE, TRACK] },
        noseHub: { part: noseHub, at: [NOSE_GEAR, AXLE, -3] }, noseWheel: { part: noseWheel, at: [NOSE_GEAR, AXLE, 0] },
    },
    joints: [
        ...(["aft", "fore", "nose", "canopy", "seat", "engine", "rootL", "rootR", "fin"] as const)
            .map(to => ({ from: "fuselage" as const, to: to, joint: "fixed" as const })),
        { from: "rootL", to: "wingL", joint: "fixed" }, { from: "rootR", to: "wingR", joint: "fixed" },

        { from: "wingL", to: "aileronL", joint: "control", at: aileronHinge(-1), axis: "z", control: { by: "roll", degrees: 15 } },
        { from: "wingR", to: "aileronR", joint: "control", at: aileronHinge(1), axis: "z", control: { by: "roll", degrees: -15 } },
        { from: "aft", to: "stabiliser", joint: "control", at: STAB_PIVOT, axis: "z", control: { by: "pitch", degrees: 14 } },
        { from: "fin", to: "rudder", joint: "control", at: RUDDER_AT, axis: "y", control: { by: "yaw", degrees: 20 } },
        { from: "fuselage", to: "hubL", joint: "sprung", spring: { travel: "short", firmness: "firm" } }, { from: "hubL", to: "wheelL", joint: "free" },
        { from: "fuselage", to: "hubR", joint: "sprung", spring: { travel: "short", firmness: "firm" } }, { from: "hubR", to: "wheelR", joint: "free" },
        { from: "fuselage", to: "noseHub", joint: "sprung", spring: { travel: "medium", firmness: "firm" } }, { from: "noseHub", to: "noseWheel", joint: "steered" },
    ],
})
