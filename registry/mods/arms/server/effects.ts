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
