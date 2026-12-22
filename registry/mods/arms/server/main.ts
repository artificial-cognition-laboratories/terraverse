// The arms, each a shape of real parts at its real size, in sixteenths of a metre: a gun built side on, its
// muzzle to the right; its icon is drawn from the shape. What each does is the engine's (server/game/arms):
// the numbers here are what it fires, throws or releases. A shot is a mass at a speed, slowed by the air;
// what it still carries when it lands is the harm it does. A charge's energy is J: 4.2 MJ a kilogram of TNT.

import { blackSteel, brass, hull, lead, olive, polymer, red, steel, walnut } from "./looks"
import "./spouts"
import { impact, muzzleFlash, tracer } from "./effects"

// ── rounds ─────────────────────────────────────────────────────────────────────────────
// (finer than the world's sixteenths: each is its picture, drawn from its shape, and held as that)

/** A cartridge stood up: its case, and what it fires out of it. */
function cartridge(length: number, r: number, tip: ReturnType<typeof shape.sphere> | null, caseOf = brass) {
    return shape.union(
        shape.capsule({ from: [8, 8 - length / 2], to: [8, 8 + length / 4], r: r, material: caseOf }),
        tip ?? shape.sphere({ at: [8, 8 + length / 4], r: r * 0.85, material: lead }),
    ).turn(-32)
}

content.items.create("arms:pistol_round", {
    description: "Pistol round",
    icon: art.icon(cartridge(0.7, 0.28, shape.sphere({ at: [8, 8.3], r: 0.27, material: lead }))),
})
content.items.create("arms:carbine_round", {
    description: "Carbine round",
    icon: art.icon(cartridge(1.2, 0.2, shape.capsule({ from: [8, 8.3], to: [8, 8.75], r: 0.15, r2: 0.05, material: brass }))),
})
content.items.create("arms:rifle_round", {
    description: "Rifle round",
    icon: art.icon(cartridge(1.4, 0.25, shape.capsule({ from: [8, 8.35], to: [8, 8.95], r: 0.18, r2: 0.05, material: lead }))),
})
content.items.create("arms:shell", {
    description: "Shotgun shell",
    icon: art.icon(cartridge(1.1, 0.35, shape.cylinder({ at: [8, 7.55], r: 0.37, h: 0.2, axis: "y", material: brass }), hull)),
})

// ── guns ───────────────────────────────────────────────────────────────────────────────

// a striker-fired semi-automatic, 19 cm: a slide with its sights and serrations over a polymer frame, a
// trigger in its guard, a grip raked back with the magazine's base under it
const pistol = shape.union(
    shape.box({ at: [8.55, 9.15], size: [3.0, 0.55, 0.5], bevel: 0.12, material: steel }),
    shape.box({ at: [7.4, 9.15], size: [0.5, 0.45, 0.54], material: blackSteel }),
    shape.box({ at: [7.15, 9.5], size: [0.25, 0.18, 0.4], material: blackSteel }),
    shape.box({ at: [9.9, 9.5], size: [0.15, 0.18, 0.2], material: blackSteel }),
    shape.cylinder({ at: [10.05, 9.1], r: 0.12, h: 0.1, axis: "x", material: blackSteel }),
    shape.box({ at: [8.8, 8.7], size: [2.4, 0.4, 0.46], bevel: 0.1, material: polymer }),
    shape.arc({ at: [8.5, 8.5], radius: 0.38, r: 0.09, from: 180, to: 360, depth: 0.7, material: polymer }),
    shape.box({ at: [8.45, 8.35], size: [0.1, 0.3, 0.15], rotate: 10, material: blackSteel }),
    shape.prism({ points: [[7.3, 8.6], [8.1, 8.6], [7.75, 7.1], [6.95, 7.2]], depth: 0.52, bevel: 0.12, material: polymer }),
    shape.box({ at: [7.3, 7.05], size: [0.85, 0.15, 0.56], rotate: 12, material: blackSteel }),
)
content.items.create("arms:pistol", {
    description: "Pistol",
    shape: pistol,
    grain: 32,
    hold: { carry: "pistol", grip: [7.55, 8.1], support: [7.5, 7.6] },
    gun: { effects: { muzzle: muzzleFlash.name, tracer: tracer.name, impact: impact.name }, sound: "arms:pistol", reloadSound: "arms:reload", round: "arms:pistol_round", speed: 360, grams: 8, mm: 9, rate: 5, magazine: 15, reload: 1.6, spread: 1 },
})

// a bolt-action, 1.1 m: a walnut stock with its pistol grip, comb and rubber butt pad, a receiver with the
// bolt's handle, a barrel tapering to its crown, and a scope in two rings over it, its objective belled
const rifle = shape.union(
    shape.prism({
        points: [[0.6, 6.4], [0.6, 8.7], [1.6, 9.0], [4.2, 8.95], [5.6, 8.75], [9.6, 8.7], [11.8, 8.55], [11.8, 8.1], [9.0, 7.95], [6.4, 7.85], [5.9, 7.2], [5.3, 6.8], [4.7, 7.0], [4.9, 7.7], [3.2, 7.2]],
        depth: 0.8,
        bevel: 0.25,
        material: walnut,
    }),
    shape.box({ at: [0.45, 7.55], size: [0.3, 2.35, 0.82], bevel: 0.1, material: polymer }),
    shape.box({ at: [7.3, 9.0], size: [3.2, 0.6, 0.6], bevel: 0.15, material: steel }),
    shape.capsule({ from: [6.4, 9.05], to: [6.2, 8.4], r: 0.08, material: steel }),
    shape.sphere({ at: [6.2, 8.35], r: 0.2, material: steel }),
    shape.capsule({ from: [8.9, 9.0], to: [17.4, 9.0], r: 0.28, r2: 0.18, material: steel }),
    shape.arc({ at: [6.7, 8.2], radius: 0.4, r: 0.08, from: 180, to: 360, depth: 0.6, material: blackSteel }),
    shape.box({ at: [6.7, 8.15], size: [0.1, 0.35, 0.15], rotate: 10, material: steel }),
    shape.capsule({ from: [5.6, 10.0], to: [10.0, 10.0], r: 0.26, material: blackSteel }),
    shape.capsule({ from: [4.9, 10.0], to: [5.7, 10.0], r: 0.36, r2: 0.28, material: blackSteel }),
    shape.capsule({ from: [9.8, 10.0], to: [11.2, 10.0], r: 0.3, r2: 0.46, material: blackSteel }),
    shape.box({ at: [7.6, 10.35], size: [0.4, 0.25, 0.35], material: blackSteel }),
    shape.box({ at: [6.5, 9.55], size: [0.35, 0.55, 0.5], material: blackSteel }),
    shape.box({ at: [9.0, 9.55], size: [0.35, 0.55, 0.5], material: blackSteel }),
)
content.items.create("arms:rifle", {
    description: "Rifle",
    shape: rifle,
    grain: 32,
    hold: { carry: "long", grip: [5.3, 7.4], support: [10.0, 8.2] },
    gun: { effects: { muzzle: muzzleFlash.name, tracer: tracer.name, impact: impact.name }, sound: "arms:rifle", reloadSound: "arms:reload", round: "arms:rifle_round", speed: 820, grams: 10, mm: 7.8, rate: 0.8, magazine: 5, reload: 3.5, spread: 0.1 },
})

// a pump-action, 1 m: a walnut stock and ribbed forend, the receiver with its ejection port, a vent-ribbed barrel
// over the magazine tube, a bead at the muzzle
const shotgun = shape.union(
    shape.prism({
        points: [[0.6, 6.6], [0.6, 8.8], [1.6, 9.1], [5.0, 8.95], [5.6, 8.85], [5.6, 8.0], [4.9, 7.8], [4.4, 7.1], [3.8, 7.2], [3.9, 7.8]],
        depth: 0.8,
        bevel: 0.25,
        material: walnut,
    }),
    shape.box({ at: [0.45, 7.7], size: [0.3, 2.2, 0.82], bevel: 0.1, material: polymer }),
    shape.box({ at: [6.9, 8.75], size: [2.6, 1.0, 0.75], bevel: 0.15, material: steel }),
    shape.box({ at: [7.1, 9.0], size: [1.0, 0.35, 0.78], material: blackSteel }),
    shape.arc({ at: [6.6, 8.1], radius: 0.4, r: 0.08, from: 180, to: 360, depth: 0.6, material: blackSteel }),
    shape.capsule({ from: [8.1, 9.05], to: [16.2, 9.05], r: 0.3, material: steel }),
    shape.box({ at: [12.1, 9.4], size: [8.0, 0.1, 0.18], material: blackSteel }),
    shape.sphere({ at: [16.05, 9.45], r: 0.09, material: brass }),
    shape.capsule({ from: [8.1, 8.45], to: [14.8, 8.45], r: 0.26, material: blackSteel }),
    shape.box({ at: [11.2, 8.4], size: [3.0, 0.75, 0.82], bevel: 0.25, material: walnut }),
    ...[10.1, 10.6, 11.1, 11.6, 12.1].map(x => shape.box({ at: [x, 8.4], size: [0.12, 0.8, 0.86], material: polymer })),
)
content.items.create("arms:shotgun", {
    description: "Shotgun",
    shape: shotgun,
    grain: 32,
    hold: { carry: "long", grip: [4.3, 7.5], support: [11.2, 8.4] },
    gun: { effects: { muzzle: muzzleFlash.name, tracer: tracer.name, impact: impact.name }, sound: "arms:shotgun", reloadSound: "arms:reload", round: "arms:shell", speed: 400, grams: 3.5, mm: 8.4, pellets: 9, spread: 4, rate: 1.2, magazine: 6, reload: 3 },
})

// an automatic, 85 cm: a collapsible stock on its buffer tube, the lower with its pistol grip, trigger guard and
// curved magazine, the upper with its rail and rear sight, a ribbed handguard, the front sight post, the muzzle's brake
const carbine = shape.union(
    shape.prism({ points: [[1.0, 7.4], [1.0, 9.4], [1.6, 9.45], [3.2, 9.1], [3.2, 8.6], [1.6, 8.2]], depth: 0.7, bevel: 0.15, material: polymer }),
    shape.capsule({ from: [2.6, 8.95], to: [5.4, 8.95], r: 0.27, material: blackSteel }),
    shape.box({ at: [6.5, 8.55], size: [2.4, 0.6, 0.62], bevel: 0.1, material: blackSteel }),
    shape.box({ at: [6.9, 9.2], size: [3.2, 0.7, 0.6], bevel: 0.1, material: blackSteel }),
    shape.box({ at: [7.0, 9.62], size: [3.0, 0.15, 0.4], material: steel }),
    shape.box({ at: [5.7, 9.85], size: [0.3, 0.4, 0.4], material: blackSteel }),
    shape.prism({ points: [[5.6, 8.3], [6.25, 8.3], [5.9, 7.0], [5.25, 7.1]], depth: 0.55, bevel: 0.12, material: polymer }),
    shape.arc({ at: [6.55, 8.15], radius: 0.36, r: 0.08, from: 180, to: 360, depth: 0.6, material: blackSteel }),
    shape.box({ at: [6.5, 8.05], size: [0.1, 0.3, 0.15], rotate: 10, material: steel }),
    shape.arc({ at: [10.2, 9.0], radius: 3.0, r: 0.38, from: 218, to: 252, depth: 0.5, material: blackSteel }),
    shape.box({ at: [10.4, 9.15], size: [3.4, 0.85, 0.8], bevel: 0.25, material: polymer }),
    ...[9.2, 9.8, 10.4, 11.0, 11.6].map(x => shape.box({ at: [x, 9.15], size: [0.12, 0.6, 0.86], material: blackSteel })),
    shape.capsule({ from: [12.1, 9.1], to: [14.0, 9.1], r: 0.15, material: steel }),
    shape.box({ at: [12.4, 9.75], size: [0.2, 0.9, 0.3], material: blackSteel }),
    shape.cylinder({ at: [14.1, 9.1], r: 0.22, h: 0.6, axis: "x", material: blackSteel }),
)
content.items.create("arms:carbine", {
    description: "Carbine",
    shape: carbine,
    grain: 32,
    hold: { carry: "long", grip: [5.75, 7.8], support: [10.4, 8.9] },
    gun: { effects: { muzzle: muzzleFlash.name, tracer: tracer.name, impact: impact.name }, sound: "arms:rifle", reloadSound: "arms:reload", round: "arms:carbine_round", speed: 900, grams: 4, mm: 5.6, rate: 11, auto: true, magazine: 30, reload: 2.4, spread: 1.2 },
})

// ── explosives ─────────────────────────────────────────────────────────────────────────

// a frag grenade: a ribbed steel body, its fuse and lever on top, the pin's ring
const grenade = shape.union(
    shape.sphere({ at: [8, 7.8], r: 0.7, material: olive }),
    shape.cylinder({ at: [8, 8.55], r: 0.28, h: 0.4, axis: "y", material: blackSteel }),
    shape.capsule({ from: [8.2, 8.7], to: [8.75, 7.5], r: 0.12, material: blackSteel }),
    shape.arc({ at: [7.55, 8.75], radius: 0.25, r: 0.07, from: 0, to: 360, material: steel }),
)
content.items.create("arms:grenade", {
    description: "Frag grenade",
    shape: grenade,
    grain: 32,
    // a 180 g charge, and its casing as 400 fragments
    grenade: { sound: "arms:blast", fuse: 3.5, joules: 7.5e5, throw: 15, fragments: 400, fragment: { speed: 1300, grams: 0.3, mm: 4 } },
})

// a block of plastic explosive in its wrapping: two bands of olive tape round it, a stencilled label on each
// side, and the cap a detonator fires pressed into its top. 2.5 kg of TNT's energy
const PUTTY = ["#8a8476", "#a39d8e", "#b8b2a2", "#cbc6b6"] as const
const wrapped = (middle: readonly string[]) => art.texture({
    palette: { t: "#3a3f28", u: "#4b5233", k: "#1f1f1c", w: "#cbc6b6", r: "#a3281e", c: "#80602a" },
    layers: [
        { noise: PUTTY, scale: 3, seed: 7 },
        { rows: [
            "................", "................",
            "tttttttttttttttt", "uuuuuuuuuuuuuuuu",
            ...middle,
            "uuuuuuuuuuuuuuuu", "tttttttttttttttt",
            "................", "................",
        ] },
        { bevel: 0.25 },
    ],
})
content.blocks.create("arms:charge", {
    description: "Demolition charge",
    matter: "rubber", // TEMP(2026-12-09): until matter has an explosive
    texture: {
        sides: wrapped([
            "................", "...kkkkkkkkkk...", "...kwwkwkwwwk...", "...kwkkwkwkkk...",
            "...kwwkwkwwwk...", "...kkkkkkkkkk...", "................", "................",
        ]),
        top: wrapped([
            "................", ".......cc.......", "......crrc......", "......crrc......",
            ".......cc.......", "........k.......", ".........kkkk...", "................",
        ]),
    },
    charge: { joules: 1.05e7 },
})

// a hand detonator: a moulded body, its antenna and the firing button
const detonator = shape.union(
    shape.box({ at: [8, 7.6], size: [1.3, 2.0, 0.65], bevel: 0.25, material: polymer }),
    shape.capsule({ from: [8.4, 8.6], to: [8.4, 10.6], r: 0.1, material: blackSteel }),
    shape.sphere({ at: [7.8, 8.1, 0.3], r: 0.34, material: red }),
).turn(-15)
content.items.create("arms:detonator", {
    description: "Detonator",
    shape: detonator,
    detonator: { range: 120 },
})
