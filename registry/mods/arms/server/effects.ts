// The arms' effects, each as the effects lab writes one (`bun dev:effects`): tune them there, paste them back.
// Lengths m, times s; colours sRGB; emission is the light a voxel gives. A gun names them (gun.effects): its flash is
// played at the muzzle of the gun in the hand, its tracer flown from there to where the shot lands, its impact there.

const flash = [[0, "#ffffff"], [0.25, "#fff0a8"], [0.6, "#ffa030"], [1, "#a03008"]] as const
const smoke = [[0, "#b8b4ac"], [1, "#6e6a64"]] as const

/** A shot leaving the muzzle: a white-hot cone of flame, a ball of it round the muzzle, and a curl of smoke. */
export const muzzleFlash = content.effects.create("arms:muzzle_flash", {
    life: 0.05,
    light: { colour: "#ffc060", radius: 7, intensity: [[0, 4], [1, 1]], fade: 0.08 },
    emitters: [
        {
            shape: "cone", angle: 18, burst: 500,
            speed: [6, 18], life: [0.03, 0.07], size: [0.02, 0.05],
            grow: [[0, 1], [1, 0]],
            colour: flash, emission: [[0, 5], [1, 1]], blend: "glow",
            forces: { drag: 12 },
        },
        {
            shape: "sphere", radius: 0.04, burst: 250,
            speed: [0.5, 3], life: [0.03, 0.08], size: [0.04, 0.09],
            grow: [[0, 1], [1, 0]],
            colour: flash, emission: [[0, 4], [1, 0.5]], blend: "glow",
            forces: { drag: 10 },
        },
        {
            shape: "sphere", radius: 0.05, burst: 80,
            speed: [0.4, 1.5], along: 1.2, life: [0.5, 1.2], size: [0.03, 0.07],
            grow: [[0, 0.6], [1, 1.6]],
            colour: smoke, emission: 0, blend: "solid",
            forces: { gravity: -0.6, drag: 3, churn: 1.5, churnSize: 0.3 },
        },
    ],
})

/** A shot in flight: a hot core trailing a short streak, as a tracer round's seen. Flown till it lands. */
export const tracer = content.effects.create("arms:tracer", {
    life: 1,
    loop: true,
    light: { colour: "#ffb050", radius: 3, intensity: 1.2, fade: 0.05 },
    emitters: [
        {
            shape: "point", rate: 9000,
            speed: 0, life: [0.04, 0.07], size: [0.02, 0.03],
            grow: [[0, 1], [1, 0.2]],
            colour: [[0, "#fffbe8"], [0.4, "#ffd070"], [1, "#ff6a18"]], emission: [[0, 4], [1, 0.5]], blend: "glow",
        },
    ],
})

/** A shot striking: sparks thrown back off what it hit, a puff of dust, a moment's light. */
export const impact = content.effects.create("arms:impact", {
    life: 0.05,
    light: { colour: "#ffb060", radius: 2.5, intensity: [[0, 2], [1, 0]], fade: 0.1 },
    emitters: [
        {
            shape: "cone", angle: 65, burst: 140,
            speed: [3, 10], life: [0.1, 0.35], size: [0.012, 0.025],
            colour: [[0, "#fff4c0"], [0.5, "#ffa030"], [1, "#a03008"]], emission: [[0, 4], [1, 0.3]], blend: "glow",
            forces: { gravity: 9.8, drag: 1.5 }, collide: "bounce", bounce: 0.4,
        },
        {
            shape: "cone", angle: 50, burst: 160,
            speed: [0.6, 2.8], life: [0.5, 1.3], size: [0.03, 0.08],
            grow: [[0, 0.5], [1, 1.5]],
            colour: [[0, "#a89c88"], [1, "#6e665c"]], emission: 0, blend: "solid",
            forces: { gravity: 1.2, drag: 3.5, churn: 1, churnSize: 0.3 },
        },
    ],
})

/** Black powder: a dirty orange flash, and a bank of white smoke that hangs where it was fired. */
export const powderSmoke = content.effects.create("arms:powder_smoke", {
    life: 0.08,
    light: { colour: "#ffa850", radius: 6, intensity: [[0, 3], [1, 0]], fade: 0.12 },
    emitters: [
        {
            shape: "cone", angle: 22, burst: 350,
            speed: [4, 13], life: [0.04, 0.1], size: [0.03, 0.06],
            grow: [[0, 1], [1, 0]],
            colour: [[0, "#ffe9a0"], [0.4, "#ff9a30"], [1, "#8a2a08"]], emission: [[0, 4], [1, 0.6]], blend: "glow",
            forces: { drag: 9 },
        },
        {
            shape: "cone", angle: 24, burst: 420,
            speed: [1.5, 9], life: [1.6, 4], size: [0.05, 0.13],
            grow: [[0, 0.4], [0.2, 1], [1, 1.8]],
            colour: [[0, "#e8e6e0"], [1, "#a8a6a0"]], emission: 0, blend: "solid",
            forces: { gravity: -0.15, drag: 4, churn: 1.2, churnSize: 0.6 },
        },
    ],
})

/** A rocket or a launched grenade on its way: its motor's flame, and the smoke it leaves. */
export const rocketTrail = content.effects.create("arms:rocket_trail", {
    life: 1,
    loop: true,
    light: { colour: "#ff9a40", radius: 5, intensity: 2, fade: 0.1 },
    emitters: [
        {
            shape: "sphere", radius: 0.05, rate: 2500,
            speed: [0, 1], life: [0.04, 0.1], size: [0.04, 0.09],
            grow: [[0, 1], [1, 0.2]],
            colour: [[0, "#fff6d0"], [0.5, "#ffb040"], [1, "#ff5a10"]], emission: [[0, 5], [1, 1]], blend: "glow",
        },
        {
            shape: "sphere", radius: 0.08, rate: 900,
            speed: [0, 0.6], life: [0.8, 2.2], size: [0.05, 0.11],
            grow: [[0, 0.5], [1, 1.8]],
            colour: [[0, "#c8c4bc"], [1, "#807c76"]], emission: 0, blend: "solid",
            forces: { gravity: -0.3, drag: 2, churn: 0.8, churnSize: 0.4 },
        },
    ],
})

/** What a launcher gives off behind and round it: a cough of smoke. */
export const backblast = content.effects.create("arms:backblast", {
    life: 0.1,
    light: { colour: "#ffb050", radius: 8, intensity: [[0, 4], [1, 0]], fade: 0.15 },
    emitters: [
        {
            shape: "sphere", radius: 0.2, burst: 500,
            speed: [1, 6], life: [0.6, 1.8], size: [0.05, 0.12],
            grow: [[0, 0.5], [1, 1.7]],
            colour: smoke, emission: 0, blend: "solid",
            forces: { gravity: -0.3, drag: 3, churn: 1, churnSize: 0.5 },
        },
    ],
})

/** Burning fuel thrown from a flamethrower: a rope of it, curling to smoke. */
export const flameJet = content.effects.create("arms:flame_jet", {
    life: 0.6,
    loop: true,
    light: { colour: "#ff8a2a", radius: 7, intensity: 2.5, fade: 0.2 },
    emitters: [
        {
            shape: "sphere", radius: 0.12, rate: 1600,
            speed: [0.2, 2], inherit: 0.35, life: [0.2, 0.55], size: [0.07, 0.17],
            grow: [[0, 0.5], [0.4, 1.2], [1, 0.3]],
            colour: [[0, "#fff2b0"], [0.3, "#ffb030"], [0.7, "#f05a10"], [1, "#4a1a08"]], emission: [[0, 4.5], [0.7, 2], [1, 0]], blend: "glow",
            forces: { gravity: -2.5, drag: 2, churn: 2, churnSize: 0.5 },
        },
        {
            shape: "sphere", radius: 0.15, rate: 160,
            speed: [0.2, 1], inherit: 0.2, life: [0.6, 1.4], size: [0.08, 0.16],
            grow: [[0, 0.3], [1, 1.6]],
            colour: [[0, "#3a332c"], [1, "#1c1a18"]], emission: 0, blend: "solid",
            forces: { gravity: -2, drag: 1.5, churn: 1, churnSize: 0.6 },
        },
    ],
})

/** Fuel landing and burning: a pool of low flames. */
export const fireSplash = content.effects.create("arms:fire_splash", {
    life: 0.5,
    light: { colour: "#ff8a2a", radius: 6, intensity: [[0, 3], [1, 1]], fade: 0.6 },
    emitters: [
        {
            shape: "disc", radius: 0.7, burst: 220, rate: 500,
            speed: [0.4, 2.2], life: [0.3, 0.9], size: [0.05, 0.13],
            grow: [[0, 0.6], [0.3, 1], [1, 0]],
            colour: [[0, "#fff2b0"], [0.35, "#ffa828"], [1, "#a83008"]], emission: [[0, 4], [1, 0.5]], blend: "glow",
            forces: { gravity: -3, drag: 2, churn: 1.5, churnSize: 0.4 },
        },
    ],
})

/** A bottle of petrol breaking: a burst of flame that spreads along the ground, and black smoke. */
export const petrolBurst = content.effects.create("arms:petrol_burst", {
    life: 3.5,
    light: { colour: "#ff8a2a", radius: 12, intensity: [[0, 5], [0.2, 3], [1, 0]], fade: 0.8 },
    emitters: [
        {
            shape: "sphere", radius: 0.3, burst: 900,
            speed: [2, 8], life: [0.3, 0.9], size: [0.06, 0.16],
            grow: [[0, 0.7], [0.3, 1.2], [1, 0]],
            colour: [[0, "#fff6c8"], [0.3, "#ffb030"], [0.7, "#f05010"], [1, "#401408"]], emission: [[0, 5], [1, 0.4]], blend: "glow",
            forces: { gravity: 2, drag: 3, churn: 2, churnSize: 0.5 },
        },
        {
            shape: "disc", radius: 2.2, rate: 1500,
            speed: [0.4, 2.4], life: [0.35, 1], size: [0.06, 0.15],
            grow: [[0, 0.5], [0.3, 1], [1, 0]],
            colour: [[0, "#fff2b0"], [0.35, "#ffa828"], [1, "#a83008"]], emission: [[0, 4], [1, 0.4]], blend: "glow",
            forces: { gravity: -3.5, drag: 2, churn: 1.5, churnSize: 0.5 },
        },
        {
            shape: "disc", radius: 1.6, rate: 170,
            speed: [0.6, 2], life: [1.2, 2.8], size: [0.1, 0.22],
            grow: [[0, 0.4], [1, 1.8]],
            colour: [[0, "#3a332c"], [1, "#171513"]], emission: 0, blend: "solid",
            forces: { gravity: -2, drag: 1.2, churn: 1, churnSize: 0.8 },
        },
    ],
})

/** A smoke grenade: white smoke pouring out and hanging, thick enough to hide in. */
export const smokeCloud = content.effects.create("arms:smoke_cloud", {
    life: 16,
    emitters: [
        {
            shape: "sphere", radius: 0.3, rate: 420,
            speed: [0.8, 3.4], life: [5, 9], size: [0.12, 0.3],
            grow: [[0, 0.3], [0.15, 1], [1, 2.2]],
            colour: [[0, "#e6e6e4"], [1, "#b4b4b2"]], emission: 0, blend: "solid",
            forces: { gravity: -0.08, drag: 1.4, churn: 0.8, churnSize: 1.2 },
        },
    ],
})

/** Nothing seen: a bow. */
export const unseen = content.effects.create("arms:unseen", {
    life: 0.01,
    emitters: [{ shape: "point", burst: 1, speed: 0, life: 0.01, size: 0.001, colour: "#000000", emission: 0, blend: "solid" }],
})

/** An arrow on its way: its shaft, as a streak of itself. */
export const arrowFlight = content.effects.create("arms:arrow_flight", {
    life: 1,
    loop: true,
    emitters: [
        {
            shape: "point", rate: 2600,
            speed: 0, life: 0.012, size: [0.016, 0.02],
            colour: "#b89868", emission: 0, blend: "solid",
        },
    ],
})

/** An arrow striking: a few chips. */
export const thud = content.effects.create("arms:thud", {
    life: 0.05,
    emitters: [
        {
            shape: "cone", angle: 60, burst: 30,
            speed: [0.6, 2.4], life: [0.2, 0.6], size: [0.012, 0.03],
            colour: [[0, "#a89c88"], [1, "#6e665c"]], emission: 0, blend: "solid",
            forces: { gravity: 9.8, drag: 1.5 }, collide: "bounce", bounce: 0.3,
        },
    ],
})
