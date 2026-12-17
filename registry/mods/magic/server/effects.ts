// The magic's effects, each as the effects lab writes one (`bun dev:effects`): tune them there, paste them back.
// Lengths m, times s; colours sRGB; emission is the light a voxel gives.

const frost = [[0, "#ffffff"], [0.3, "#9fe6ff"], [1, "#2a6dd8"]] as const
const fire = [[0, "#fff4d0"], [0.25, "#ffb02e"], [0.6, "#e0400f"], [1, "#3a0a04"]] as const

/** All round the caster: a ring of frost flung out, and rime settling on the ground. */
export const frostNova = content.effects.create("magic:frost_nova", {
    life: 0.3,
    light: { colour: "#9fd8ff", radius: 9, intensity: [[0, 3], [1, 1]], fade: 0.6 },
    emitters: [
        {
            shape: "ring", radius: 0.4, burst: 6000,
            speed: [6, 9], along: 0.4, life: [0.6, 1.1], size: [0.05, 0.12],
            grow: [[0, 1], [0.7, 0.8], [1, 0]],
            colour: frost, emission: [[0, 2], [0.4, 0.8], [1, 0]], blend: "glow",
            forces: { drag: 3, churn: 2, churnSize: 0.6 },
        },
        {
            shape: "disc", radius: 3.5, rate: 4000, until: 0.3,
            speed: [0, 0.3], along: 1.5, life: [1.5, 3], size: [0.08, 0.2],
            colour: [[0, "#e8f8ff"], [1, "#b4dcf0"]], emission: [[0, 0.6], [1, 0]], blend: "solid",
            forces: { gravity: 6 }, collide: "settle",
        },
    ],
})

/** A ball of fire, trailing smoke: played following the bolt. */
export const fireball = content.effects.create("magic:fireball", {
    life: 1,
    loop: true,
    light: { colour: "#ff9a3c", radius: 8, intensity: 1.6, fade: 0.2 },
    emitters: [
        {
            shape: "sphere", radius: 0.25, rate: 2500,
            speed: [0.2, 0.8], life: [0.25, 0.6], size: [0.08, 0.16],
            grow: [[0, 1], [0.6, 0.7], [1, 0]],
            colour: fire, emission: [[0, 2.5], [0.5, 1.2], [1, 0]], blend: "glow",
            forces: { gravity: -2.5, drag: 1.5, churn: 6, churnSize: 0.4 },
        },
        {
            shape: "sphere", radius: 0.3, rate: 120,
            speed: [0.2, 0.5], along: 1.4, life: [1.2, 2.2], size: [0.05, 0.09],
            grow: [[0, 0], [0.25, 0], [0.5, 0.8], [1, 1.6]],
            colour: [[0, "#3a332e"], [1, "#151312"]], emission: 0, blend: "solid",
            forces: { gravity: -1.2, drag: 0.8, churn: 3, churnSize: 0.8 },
        },
    ],
})

/** Where a fireball lands: a flash of fire, sparks bouncing, smoke rising. */
export const fireBurst = content.effects.create("magic:fire_burst", {
    life: 0.15,
    light: { colour: "#ffa040", radius: 10, intensity: [[0, 3.5], [1, 2]], fade: 0.8 },
    emitters: [
        {
            shape: "sphere", radius: 0.3, burst: 5000,
            speed: [3, 8], life: [0.3, 0.8], size: [0.1, 0.22],
            grow: [[0, 1], [0.5, 1.3], [1, 0]],
            colour: fire, emission: [[0, 3], [0.4, 1.4], [1, 0]], blend: "glow",
            forces: { gravity: -3, drag: 4, churn: 6, churnSize: 0.5 },
        },
        {
            shape: "cone", angle: 70, burst: 1200,
            speed: [3, 10], life: [0.6, 1.6], size: [0.03, 0.06],
            grow: [[0, 1], [1, 0.3]],
            colour: [[0, "#fff8e0"], [0.4, "#ffc040"], [1, "#a02808"]], emission: [[0, 4], [1, 0.3]], blend: "glow",
            forces: { gravity: 9.8, drag: 0.4 }, collide: "bounce", bounce: 0.45,
        },
        {
            shape: "sphere", radius: 0.6, burst: 400,
            speed: [0.5, 1.5], life: [1.5, 3], size: [0.08, 0.14],
            grow: [[0, 0.4], [1, 2]],
            colour: [[0, "#3a332e"], [1, "#151312"]], emission: 0, blend: "solid",
            forces: { gravity: -1.5, drag: 1, churn: 3, churnSize: 1 },
        },
    ],
})

/** A greatsword driven into the ground: a half ring of flame rolling out, embers thrown up. */
export const flameSlam = content.effects.create("magic:flame_slam", {
    life: 0.4,
    light: { colour: "#ff8a30", radius: 11, intensity: [[0, 3.5], [1, 1.5]], fade: 0.8 },
    emitters: [
        {
            shape: "ring", radius: 0.5, burst: 7000,
            speed: [5, 8], life: [0.4, 0.9], size: [0.12, 0.24],
            grow: [[0, 0.6], [0.3, 1.2], [1, 0]],
            colour: fire, emission: [[0, 2.5], [0.5, 1], [1, 0]], blend: "glow",
            forces: { gravity: -4, drag: 2.5, churn: 5, churnSize: 0.5 },
        },
        {
            shape: "disc", radius: 2, rate: 6000, until: 0.25,
            speed: [1, 4], along: 4, life: [0.8, 1.8], size: [0.03, 0.06],
            colour: [[0, "#fff8e0"], [0.5, "#ff9020"], [1, "#801804"]], emission: [[0, 3], [1, 0.2]], blend: "glow",
            forces: { gravity: 6, drag: 0.6 }, collide: "bounce", bounce: 0.3,
        },
        {
            // the shockwave: a ring of dust rolling out over the ground, kicked up where it passes
            shape: "ring", radius: 0.6, sweep: 7, rate: 14000, until: 0.4,
            speed: [0.5, 2], along: 2.5, life: [0.6, 1.4], size: [0.08, 0.16],
            grow: [[0, 0.6], [0.3, 1.2], [1, 0.4]],
            colour: [[0, "#8a7a68"], [1, "#4a4038"]], emission: 0, blend: "solid",
            forces: { gravity: 7, drag: 1.5, churn: 2, churnSize: 0.6 }, collide: "settle",
        },
        {
            shape: "ring", radius: 0.6, sweep: 7, rate: 6000, until: 0.4,
            speed: [0.2, 1], along: 1, life: [0.25, 0.5], size: [0.08, 0.16],
            grow: [[0, 1], [1, 0]],
            colour: fire, emission: [[0, 2], [1, 0]], blend: "glow",
            forces: { gravity: -3, drag: 2, churn: 4, churnSize: 0.4 },
        },
        {
            shape: "disc", radius: 2.5, burst: 900,
            speed: [0.2, 1], along: 1, life: [2, 3.5], size: [0.1, 0.18],
            grow: [[0, 0.5], [1, 1.8]],
            colour: [[0, "#4a3f37"], [1, "#1a1715"]], emission: 0, blend: "solid",
            forces: { gravity: -1, drag: 1, churn: 2, churnSize: 1 },
        },
    ],
})

/** A shard of ice in flight: a hard bright core, a trail of frost. */
export const iceShard = content.effects.create("magic:ice_shard", {
    life: 1,
    loop: true,
    light: { colour: "#9fd8ff", radius: 5, intensity: 1.2 },
    emitters: [
        {
            shape: "point", rate: 1500,
            speed: [0, 0.3], life: [0.15, 0.35], size: [0.06, 0.1],
            grow: [[0, 1], [1, 0]],
            colour: [[0, "#ffffff"], [1, "#7fd0ff"]], emission: [[0, 2], [1, 0.4]], blend: "glow",
        },
        {
            shape: "sphere", radius: 0.1, rate: 600,
            speed: [0.2, 0.8], life: [0.4, 0.9], size: [0.03, 0.06],
            colour: frost, emission: [[0, 1], [1, 0]], blend: "glow",
            forces: { gravity: 2, drag: 2, churn: 2, churnSize: 0.3 },
        },
    ],
})

/** Where a shard strikes: splinters of ice thrown out and settling. */
export const shatter = content.effects.create("magic:shatter", {
    life: 0.1,
    emitters: [
        {
            shape: "sphere", radius: 0.2, burst: 1500,
            speed: [2, 6], life: [0.8, 1.8], size: [0.05, 0.12],
            colour: [[0, "#eefaff"], [1, "#a8d8f0"]], emission: [[0, 0.8], [1, 0]], blend: "solid",
            forces: { gravity: 9.8, drag: 0.5 }, collide: "settle",
        },
        {
            shape: "sphere", radius: 0.3, burst: 2500,
            speed: [1, 4], life: [0.3, 0.7], size: [0.04, 0.09],
            grow: [[0, 1], [1, 0]],
            colour: frost, emission: [[0, 2], [1, 0]], blend: "glow",
            forces: { drag: 3, churn: 2, churnSize: 0.4 },
        },
    ],
})

// ── lightning ────────────────────────────────────────────────────────────────────────────

const lightning = [[0, "#ffffff"], [0.3, "#d8ecff"], [1, "#5a8cff"]] as const

/** One arc of chained lightning, stretched to what it struck: a hard white core, a blue haze round it, flickering. */
export const arc = content.effects.create("magic:arc", {
    life: 0.18,
    light: { colour: "#bcdcff", radius: 11, intensity: [[0, 4], [1, 1.5]], fade: 0.15 },
    emitters: [
        {
            shape: "bolt", length: 6, radius: 0.7, flicker: 0.05, rate: 45000,
            speed: 0, life: [0.05, 0.12], size: [0.05, 0.08],
            colour: lightning, emission: [[0, 5], [1, 2]], blend: "glow",
        },
        {
            shape: "bolt", length: 6, radius: 0.7, flicker: 0.05, rate: 9000,
            speed: [0.3, 1.2], life: [0.15, 0.35], size: [0.1, 0.18],
            grow: [[0, 1], [1, 0]],
            colour: [[0, "#9cc4ff"], [1, "#2a4cc8"]], emission: [[0, 0.8], [1, 0]], blend: "glow",
            forces: { drag: 3, churn: 3, churnSize: 0.3 },
        },
    ],
})

/** Where an arc strikes: a crack of sparks. */
export const jolt = content.effects.create("magic:jolt", {
    life: 0.1,
    emitters: [
        {
            shape: "sphere", radius: 0.2, burst: 900,
            speed: [3, 9], life: [0.2, 0.6], size: [0.03, 0.06],
            grow: [[0, 1], [1, 0.2]],
            colour: lightning, emission: [[0, 4], [1, 0.5]], blend: "glow",
            forces: { gravity: 6, drag: 1 }, collide: "bounce", bounce: 0.4,
        },
    ],
})

// ── the sky falling ──────────────────────────────────────────────────────────────────────

/** A meteor coming down: a rock wreathed in fire, a long trail of flame and smoke behind it. */
export const meteor = content.effects.create("magic:meteor", {
    life: 1,
    loop: true,
    light: { colour: "#ff8a30", radius: 16, intensity: 2.5, fade: 0.1 },
    emitters: [
        {
            shape: "sphere", radius: 0.6, rate: 300,
            speed: 0, life: [0.05, 0.1], size: [0.25, 0.35],
            colour: [[0, "#3a2a22"], [1, "#2a1a14"]], emission: [[0, 0.6], [1, 0.6]], blend: "solid",
        },
        {
            shape: "sphere", radius: 0.9, rate: 9000,
            speed: [0.5, 2], life: [0.3, 0.9], size: [0.15, 0.3],
            grow: [[0, 1], [0.6, 0.8], [1, 0]],
            colour: fire, emission: [[0, 3], [0.5, 1.4], [1, 0]], blend: "glow",
            forces: { gravity: -3, drag: 1.5, churn: 8, churnSize: 0.6 },
        },
        {
            shape: "sphere", radius: 0.8, rate: 900,
            speed: [0.3, 1], life: [2, 4], size: [0.15, 0.3],
            grow: [[0, 0.5], [1, 2.4]],
            colour: [[0, "#3a332e"], [1, "#151312"]], emission: 0, blend: "solid",
            forces: { gravity: -1, drag: 1, churn: 3, churnSize: 1.2 },
        },
    ],
})

/** A meteor's landing: a blast of fire, rock thrown out, a shockwave over the ground, smoke climbing. */
export const meteorImpact = content.effects.create("magic:meteor_impact", {
    life: 0.5,
    light: { colour: "#ffa040", radius: 18, intensity: [[0, 5], [0.3, 3], [1, 1]], fade: 1.5 },
    emitters: [
        {
            shape: "sphere", radius: 0.8, burst: 14000,
            speed: [4, 14], life: [0.4, 1.2], size: [0.15, 0.35],
            grow: [[0, 1], [0.4, 1.4], [1, 0]],
            colour: fire, emission: [[0, 4], [0.4, 1.6], [1, 0]], blend: "glow",
            forces: { gravity: -4, drag: 3.5, churn: 8, churnSize: 0.8 },
        },
        {
            shape: "cone", angle: 70, burst: 1500,
            speed: [6, 16], life: [1.5, 3], size: [0.1, 0.25],
            colour: [[0, "#4a3a30"], [1, "#2a201a"]], emission: [[0, 1.5], [0.3, 0], [1, 0]], blend: "solid",
            forces: { gravity: 9.8, drag: 0.3 }, collide: "bounce", bounce: 0.25,
        },
        {
            shape: "ring", radius: 1, sweep: 12, rate: 20000, until: 0.5,
            speed: [0.5, 2], along: 3, life: [0.6, 1.4], size: [0.12, 0.22],
            grow: [[0, 0.6], [0.3, 1.2], [1, 0.4]],
            colour: [[0, "#8a7a68"], [1, "#4a4038"]], emission: 0, blend: "solid",
            forces: { gravity: 7, drag: 1.5, churn: 2, churnSize: 0.8 }, collide: "settle",
        },
        {
            shape: "sphere", radius: 2, burst: 2500,
            speed: [1, 4], along: 3, life: [3, 6], size: [0.2, 0.4],
            grow: [[0, 0.5], [1, 3]],
            colour: [[0, "#3a332e"], [1, "#151312"]], emission: 0, blend: "solid",
            forces: { gravity: -1.5, drag: 1, churn: 3, churnSize: 2 },
        },
    ],
})

/** A small falling fire: one of a firestorm's. */
export const cinder = content.effects.create("magic:cinder", {
    life: 1,
    loop: true,
    light: { colour: "#ff9a3c", radius: 6, intensity: 1.4, fade: 0.1 },
    emitters: [
        {
            shape: "sphere", radius: 0.2, rate: 2000,
            speed: [0.2, 0.8], life: [0.2, 0.6], size: [0.07, 0.14],
            grow: [[0, 1], [1, 0]],
            colour: fire, emission: [[0, 2.5], [1, 0]], blend: "glow",
            forces: { gravity: -3, drag: 1.5, churn: 5, churnSize: 0.4 },
        },
    ],
})

// ── ice ──────────────────────────────────────────────────────────────────────────────────

/** One of a glacial cascade's: spikes of ice bursting up out of the ground, and a ring of frost. */
export const iceSpikes = content.effects.create("magic:ice_spikes", {
    life: 0.12,
    light: { colour: "#9fd8ff", radius: 6, intensity: [[0, 2.5], [1, 0.5]], fade: 0.5 },
    emitters: [
        {
            shape: "cone", angle: 18, burst: 2200,
            speed: [3, 10], life: [1.2, 2.2], size: [0.1, 0.22],
            grow: [[0, 1], [0.8, 1], [1, 0]],
            colour: [[0, "#f0fbff"], [1, "#9fd2f0"]], emission: [[0, 0.8], [1, 0.1]], blend: "solid",
            forces: { gravity: 4, drag: 6 }, collide: "settle",
        },
        {
            shape: "ring", radius: 0.3, burst: 2500,
            speed: [2, 5], life: [0.3, 0.7], size: [0.05, 0.1],
            grow: [[0, 1], [1, 0]],
            colour: frost, emission: [[0, 2], [1, 0]], blend: "glow",
            forces: { drag: 4, churn: 2, churnSize: 0.4 },
        },
    ],
})

// ── auras: worn while an item's held ─────────────────────────────────────────────────────

/** Frost breathing off a winter staff's crystal. */
export const frostMist = content.effects.create("magic:frost_mist", {
    life: 1,
    loop: true,
    light: { colour: "#9fd8ff", radius: 3, intensity: 0.6 },
    emitters: [
        {
            shape: "sphere", radius: 0.15, rate: 160,
            speed: [0.05, 0.2], along: 0.6, life: [0.6, 1.2], size: [0.03, 0.06],
            grow: [[0, 0], [0.2, 1], [1, 0]],
            colour: frost, emission: [[0, 1.2], [1, 0]], blend: "glow",
            forces: { gravity: 0.6, drag: 1, churn: 1, churnSize: 0.3 },
        },
    ],
})

/** Embers drifting up off what's held: a fire staff, a burning blade. */
export const embers = content.effects.create("magic:embers", {
    life: 1,
    loop: true,
    light: { colour: "#ff8a30", radius: 3.5, intensity: 0.8 },
    emitters: [
        {
            shape: "line", length: 0.8, rate: 220,
            speed: [0.05, 0.2], along: 0.4, life: [0.6, 1.4], size: [0.025, 0.05],
            grow: [[0, 1], [1, 0]],
            colour: [[0, "#fff0c0"], [0.4, "#ff9a30"], [1, "#801804"]], emission: [[0, 2.5], [1, 0]], blend: "glow",
            forces: { gravity: -1.5, drag: 1, churn: 3, churnSize: 0.3 },
        },
    ],
})

/** Static crawling over a lightning staff's head. */
export const crackle = content.effects.create("magic:crackle", {
    life: 0.4,
    loop: true,
    light: { colour: "#bcdcff", radius: 3, intensity: [[0, 1.2], [0.5, 0.3], [1, 1]] },
    emitters: [
        {
            shape: "bolt", length: 0.5, radius: 0.15, flicker: 0.04, rate: 2500, until: 0.12,
            speed: 0, life: [0.03, 0.07], size: [0.02, 0.04],
            colour: lightning, emission: 4, blend: "glow",
        },
    ],
})
