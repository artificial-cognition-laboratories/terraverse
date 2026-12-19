// The spouts (sprint 189): each pours a stream of one substance, and what it lands on gets that matter. Water douses
// fire and cools lava to rock; lava sets wood alight and boils water away. None of that is written here: it's what
// the matter does. The dig button pours while it's held; R fills the tank from that liquid close by (anywhere in
// creative). Each drop plays its jet from the muzzle along the arc the server flies it on.

import { blackSteel, ceramic, melt, steel, tankWater, toyBlue, toyOrange } from "./looks"

// a drop's voxels, thrown with the drop (inherit: 1) and falling as it does, settling or splashing where they land
const jet = content.effects.create("arms:water_jet", {
    life: 0.05,
    emitters: [
        {
            shape: "point", burst: 28,
            speed: [0, 0.5], inherit: 1, life: [1.2, 1.8], size: [0.05, 0.11],
            grow: [[0, 0.7], [0.15, 1], [1, 0.8]],
            colour: [[0, "#e8f7ff"], [0.3, "#8ccdf0"], [1, "#4a96c8"]], emission: 0, blend: "solid",
            forces: { gravity: 9.8, drag: 0.15 }, collide: "bounce", bounce: 0.15,
        },
        {
            shape: "point", burst: 10,
            speed: [0.3, 1.2], inherit: 0.92, life: [0.5, 0.9], size: [0.02, 0.04],
            colour: "#ffffff", emission: [[0, 0.3], [1, 0]], blend: "glow",
            forces: { gravity: 9.8, drag: 0.6 },
        },
    ],
})

const lavaJet = content.effects.create("arms:lava_jet", {
    life: 0.05,
    light: { colour: "#ff7a2a", radius: 3, intensity: 0.8, fade: 0.4 },
    emitters: [
        {
            shape: "point", burst: 24,
            speed: [0, 0.4], inherit: 1, life: [1.4, 2.2], size: [0.07, 0.14],
            grow: [[0, 0.8], [0.2, 1], [1, 0.9]],
            colour: [[0, "#fff0b0"], [0.25, "#ffa23a"], [0.7, "#d8420c"], [1, "#4a1206"]],
            emission: [[0, 3], [0.5, 1.6], [1, 0.3]], blend: "glow",
            forces: { gravity: 9.8, drag: 0.1 }, collide: "settle",
        },
        {
            shape: "point", burst: 6,
            speed: [0.2, 0.8], inherit: 0.7, life: [1, 2], size: [0.05, 0.1],
            grow: [[0, 0.3], [1, 1.8]],
            colour: [[0, "#3a332e"], [1, "#151312"]], emission: 0, blend: "solid",
            forces: { gravity: -1, drag: 1.2, churn: 2, churnSize: 0.6 },
        },
    ],
})

// a pump-action water gun: a blue body, a clear tank on top, an orange pump under the barrel
const waterGun = shape.union(
    shape.box({ at: [8.6, 8.4], size: [5.2, 1.1, 0.9], bevel: 0.35, material: toyBlue }),
    shape.box({ at: [6.9, 7.2], size: [1.1, 2.2, 0.85], bevel: 0.3, rotate: 12, material: toyBlue }),
    shape.capsule({ from: [6.8, 9.6], to: [10.6, 9.6], r: 0.75, material: tankWater }),
    shape.box({ at: [9.9, 7.6], size: [2.2, 0.6, 0.8], bevel: 0.25, material: toyOrange }),
    shape.capsule({ from: [11.2, 8.5], to: [13.0, 8.5], r: 0.28, material: toyOrange }),
    shape.box({ at: [7.8, 7.6], size: [0.25, 0.7, 0.3], material: toyOrange }),
)
content.items.create("arms:water_gun", {
    description: "Water gun",
    shape: waterGun,
    spout: { matter: "water", kelvin: 290, rate: 15, litres: 0.08, speed: 13, spread: 1.2, tank: 6, effect: jet.name },
})

// a lava thrower: a steel lance from a ceramic-jacketed tank, the melt glowing through its window
const lavaThrower = shape.union(
    shape.capsule({ from: [4.2, 8.6], to: [9.0, 8.6], r: 1.15, material: ceramic }),
    shape.box({ at: [6.6, 8.6, 0.9], size: [2.4, 0.9, 0.3], bevel: 0.15, material: melt }),
    shape.capsule({ from: [9.0, 8.6], to: [15.2, 8.6], r: 0.3, r2: 0.24, material: steel }),
    shape.capsule({ from: [14.6, 8.6], to: [15.6, 8.6], r: 0.42, material: blackSteel }),
    shape.box({ at: [8.4, 7.0], size: [0.9, 2.0, 0.75], bevel: 0.25, rotate: 10, material: blackSteel }),
    shape.box({ at: [10.8, 7.9], size: [0.8, 1.2, 0.6], bevel: 0.2, rotate: -8, material: blackSteel }),
)
content.items.create("arms:lava_thrower", {
    description: "Lava thrower",
    shape: lavaThrower,
    spout: { matter: "basalt", kelvin: 1450, rate: 10, litres: 0.1, speed: 10, spread: 2, tank: 5, effect: lavaJet.name },
})
