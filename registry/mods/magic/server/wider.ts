// Wider magic (sprint 196): spells that play differently, on the engine's bolt fields. A wand that fires as fast as
// it's held (a short cooldown), orbs that seek, a lance that passes through a line of them, embers flung in a fan.
import { embers, fireBurst, fireball, frostMist, iceShard, jolt, shatter } from "./effects"
import { ashsteel, ashwood, ember, frostSteel, gold, rime, storm } from "./looks"

/** A seeking orb: a violet spark that hums, trailing motes. */
const seeker = content.effects.create("magic:seeker", {
    life: 1,
    loop: true,
    light: { colour: "#b49cff", radius: 6, intensity: 1.4, fade: 0.2 },
    emitters: [{
        shape: "sphere", radius: 0.16, rate: 1600,
        speed: [0.1, 0.5], life: [0.2, 0.45], size: [0.05, 0.11],
        grow: [[0, 1], [1, 0]],
        colour: [[0, "#ffffff"], [0.3, "#cdbcff"], [1, "#5a3cc8"]], emission: [[0, 2.5], [1, 0.4]], blend: "glow",
        forces: { drag: 2, churn: 4, churnSize: 0.3 },
    }],
})
/** A little shard, for a wand's quick shots. */
const sliver = content.effects.create("magic:sliver", {
    life: 1,
    loop: true,
    light: { colour: "#9fe0ff", radius: 4, intensity: 0.8, fade: 0.15 },
    emitters: [{
        shape: "sphere", radius: 0.08, rate: 900,
        speed: [0, 0.3], life: [0.12, 0.3], size: [0.04, 0.08],
        grow: [[0, 1], [1, 0]],
        colour: [[0, "#ffffff"], [0.4, "#bfeeff"], [1, "#3a7ad8"]], emission: [[0, 2], [1, 0.3]], blend: "glow",
        forces: { drag: 3 },
    }],
})

const frostWand = shape.union(
    shape.capsule({ from: [8, 1], to: [8, 11], r: 0.5, r2: 0.4, material: ashwood }),
    shape.cylinder({ at: [8, 10.8], r: 0.5, h: 0.5, axis: "y", material: gold }),
    shape.capsule({ from: [8, 11.2], to: [8, 14.4], r: 0.6, r2: 0.2, material: rime }),
)
content.items.create("magic:wand_of_needles", {
    description: "Wand of Needles (rapid frost)",
    shape: frostWand,
    aura: frostMist.name,
    spell: { kind: "bolt", effect: sliver.name, element: "cold", impact: shatter.name, reach: 0.8, speed: 55, range: 40, harm: 2, push: 0.5, cooldown: 0.14 },
})

const seekerRod = shape.union(
    shape.capsule({ from: [8, 0.5], to: [8, 11.5], r: 0.55, material: ashwood }),
    shape.capsule({ from: [8, 11.3], to: [6.9, 13.6], r: 0.45, material: gold }),
    shape.capsule({ from: [8, 11.3], to: [9.1, 13.6], r: 0.45, material: gold }),
    shape.sphere({ at: [6.9, 14], r: 0.6, material: storm }),
    shape.sphere({ at: [9.1, 14], r: 0.6, material: storm }),
    shape.sphere({ at: [8, 14.8], r: 0.6, material: storm }),
)
content.items.create("magic:rod_of_seekers", {
    description: "Rod of Seekers (orbs that hunt)",
    shape: seekerRod,
    spell: { kind: "bolt", effect: seeker.name, element: "storm", impact: jolt.name, reach: 1.2, speed: 16, range: 45, harm: 4, push: 1, cooldown: 1.1, count: 3, fan: 50, homing: 260 },
})

const lance = shape.union(
    shape.capsule({ from: [8, 0.5], to: [8, 10], r: 0.55, material: ashsteel }),
    shape.prism({ points: [[7.2, 10], [8.8, 10], [8.4, 14], [8, 15.8], [7.6, 14]], depth: 1, bevel: 0.25, material: frostSteel }),
)
content.items.create("magic:glacial_lance", {
    description: "Glacial Lance (pierces a line of them)",
    shape: lance,
    aura: frostMist.name,
    spell: { kind: "bolt", effect: iceShard.name, element: "cold", impact: shatter.name, reach: 1.2, speed: 60, range: 60, temperature: 250, harm: 7, push: 2, cooldown: 1.4, pierce: 5 },
})

const scatter = shape.union(
    shape.capsule({ from: [8, 0.5], to: [8, 11], r: 0.6, material: ashwood }),
    shape.box({ at: [8, 12], size: [4.2, 1.2, 1.4], bevel: 0.35, material: ashsteel }),
    shape.sphere({ at: [6.4, 13.4], r: 0.6, material: ember }),
    shape.sphere({ at: [8, 13.8], r: 0.6, material: ember }),
    shape.sphere({ at: [9.6, 13.4], r: 0.6, material: ember }),
)
content.items.create("magic:ember_fan", {
    description: "Ember Fan (a spray of fireballs)",
    shape: scatter,
    aura: embers.name,
    spell: { kind: "bolt", effect: fireball.name, element: "fire", sound: "magic:fireball", impact: fireBurst.name, reach: 1.6, speed: 28, range: 35, temperature: 1200, harm: 3, push: 2, cooldown: 1.2, count: 5, fan: 60 },
})
