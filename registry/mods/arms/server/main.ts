// The arms, each a shape of real parts at its real size, in sixteenths of a metre: a gun built side on, its
// muzzle to the right; its icon is drawn from the shape. What each does is the engine's (server/game/arms):
// the numbers here are what it fires, throws or releases. A shot is a mass at a speed, slowed by the air;
// what it still carries when it lands is the harm it does. A charge's energy is J: 4.2 MJ a kilogram of TNT.

import { blackSteel, brass, hull, lead, olive, polymer, red, steel, walnut } from "./looks"
import "./spouts"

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

// a semi-automatic: a slide over a short frame, a grip raked back
const pistol = shape.union(
    shape.box({ at: [8.7, 9.0], size: [4.2, 0.95, 0.7], bevel: 0.2, material: steel }),
    shape.box({ at: [9.1, 8.35], size: [3.0, 0.5, 0.6], bevel: 0.15, material: blackSteel }),
    shape.box({ at: [7.3, 7.3], size: [1.05, 2.3, 0.75], bevel: 0.25, rotate: 14, material: polymer }),
    shape.prism({ points: [[8.1, 8.2], [9.2, 8.2], [9.0, 7.6], [8.4, 7.4]], depth: 0.25, material: blackSteel }),
)
content.items.create("arms:pistol", {
    description: "Pistol",
    shape: pistol,
    gun: { sound: "arms:pistol", round: "arms:pistol_round", speed: 360, grams: 8, mm: 9, rate: 5, magazine: 15, reload: 1.6, spread: 1 },
})

// a bolt-action: a walnut stock, a long barrel, a scope over the receiver
const rifle = shape.union(
    shape.prism({
        points: [[0, 6.2], [0, 8.6], [1, 8.9], [5, 8.5], [9.5, 8.6], [12.5, 8.5], [12.5, 7.9], [9, 7.7], [5.6, 7.6], [4.6, 6.9], [3.4, 6.6]],
        depth: 0.9,
        bevel: 0.3,
        material: walnut,
    }),
    shape.box({ at: [7.4, 8.85], size: [3.4, 0.65, 0.75], bevel: 0.15, material: steel }),
    shape.capsule({ from: [9, 8.8], to: [16.8, 8.8], r: 0.3, r2: 0.26, material: steel }),
    shape.capsule({ from: [6.0, 9.75], to: [9.8, 9.75], r: 0.38, material: blackSteel }),
    shape.box({ at: [7.0, 9.3], size: [0.4, 0.5, 0.4], material: blackSteel }),
    shape.box({ at: [8.9, 9.3], size: [0.4, 0.5, 0.4], material: blackSteel }),
    shape.sphere({ at: [6.6, 8.2], r: 0.33, material: steel }),
)
content.items.create("arms:rifle", {
    description: "Rifle",
    shape: rifle,
    gun: { sound: "arms:rifle", round: "arms:rifle_round", speed: 820, grams: 10, mm: 7.8, rate: 0.8, magazine: 5, reload: 3.5, spread: 0.1 },
})

// a pump-action: a walnut stock and forend, a barrel over its magazine tube
const shotgun = shape.union(
    shape.prism({
        points: [[0.5, 6.6], [0.5, 8.8], [1.4, 9.1], [5.6, 8.9], [5.6, 8.1], [4.6, 7.9], [3.4, 7.0]],
        depth: 0.9,
        bevel: 0.3,
        material: walnut,
    }),
    shape.box({ at: [6.9, 8.75], size: [2.7, 1.1, 0.8], bevel: 0.2, material: steel }),
    shape.capsule({ from: [8, 9.05], to: [16, 9.05], r: 0.34, material: steel }),
    shape.capsule({ from: [8, 8.4], to: [14.6, 8.4], r: 0.28, material: blackSteel }),
    shape.box({ at: [11.4, 8.4], size: [3.0, 0.8, 0.85], bevel: 0.25, material: walnut }),
)
content.items.create("arms:shotgun", {
    description: "Shotgun",
    shape: shotgun,
    gun: { sound: "arms:shotgun", round: "arms:shell", speed: 400, grams: 3.5, mm: 8.4, pellets: 9, spread: 4, rate: 1.2, magazine: 6, reload: 3 },
})

// an automatic: a moulded stock and handguard, a curved magazine forward of the grip
const carbine = shape.union(
    shape.capsule({ from: [2.4, 8.9], to: [6, 8.9], r: 0.3, material: blackSteel }),
    shape.prism({ points: [[1.4, 7.6], [1.4, 9.4], [3.9, 9.1], [3.9, 8.6]], depth: 0.75, bevel: 0.2, material: polymer }),
    shape.box({ at: [7.4, 8.95], size: [3.4, 1.1, 0.75], bevel: 0.15, material: blackSteel }),
    shape.box({ at: [10.8, 8.95], size: [3.2, 0.9, 0.85], bevel: 0.25, material: polymer }),
    shape.capsule({ from: [12.2, 9.05], to: [14.9, 9.05], r: 0.2, material: steel }),
    shape.box({ at: [8.3, 7.5], size: [0.95, 2.0, 0.6], bevel: 0.15, rotate: -12, material: blackSteel }),
    shape.box({ at: [6.3, 7.85], size: [0.8, 1.5, 0.65], bevel: 0.2, rotate: 18, material: polymer }),
    shape.box({ at: [7.4, 9.7], size: [1.6, 0.45, 0.35], bevel: 0.1, material: blackSteel }),
)
content.items.create("arms:carbine", {
    description: "Carbine",
    shape: carbine,
    gun: { sound: "arms:rifle", round: "arms:carbine_round", speed: 900, grams: 4, mm: 5.6, rate: 11, auto: true, magazine: 30, reload: 2.4, spread: 1.2 },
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
    // a 180 g charge, and its casing as 400 fragments
    grenade: { fuse: 3.5, joules: 7.5e5, throw: 15, fragments: 400, fragment: { speed: 1300, grams: 0.3, mm: 4 } },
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
