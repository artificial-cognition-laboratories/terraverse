// Magic (sprint 184): items that cast. Each is a shape of real materials at its real size, in sixteenths of a
// metre, built standing up (a staff, a sword) or side on; its icon is drawn from it. What a spell does is the
// engine's (server/game/magic): the numbers here are how far it reaches, how hot or cold it brings what it
// reaches (K), the harm it does and how hard it throws. What's seen is the effects (./effects).

import { arc, cinder, crackle, embers, fireBurst, fireball, flameSlam, frostMist, frostNova, iceShard, iceSpikes, jolt, meteor, meteorImpact, shatter } from "./effects"
import { ashsteel, ashwood, ember, frostSteel, gold, rime, storm, wrap } from "./looks"

// ── Staff of the Long Winter (unique): a frost nova ──────────────────────────────────────

const winterStaff = shape.union(
    shape.capsule({ from: [8, 0.5], to: [8, 12.5], r: 0.6, r2: 0.55, material: ashwood }),
    shape.cylinder({ at: [8, 12.2], r: 0.55, h: 0.6, axis: "y", material: gold }),
    // the crystal: a long point up, shards round it
    shape.capsule({ from: [8, 12.8], to: [8, 15.6], r: 0.9, r2: 0.3, material: rime }),
    shape.capsule({ from: [7.6, 12.9], to: [6.4, 14.6], r: 0.55, r2: 0.2, material: rime }),
    shape.capsule({ from: [8.4, 12.9], to: [9.7, 14.4], r: 0.55, r2: 0.2, material: rime }),
)
content.items.create("magic:staff_of_the_long_winter", {
    description: "Staff of the Long Winter",
    shape: winterStaff,
    aura: frostMist.name,
    spell: { kind: "nova", effect: frostNova.name, element: "cold", sound: "magic:frost_nova", reach: 5, temperature: 240, harm: 4, push: 6, cooldown: 2 },
})

// ── Emberwake (rare staff): a fireball ───────────────────────────────────────────────────

const emberStaff = shape.union(
    shape.capsule({ from: [8, 0.5], to: [8, 12], r: 0.6, r2: 0.55, material: ashwood }),
    // an iron claw holding the ember
    shape.capsule({ from: [8, 11.8], to: [6.8, 14.2], r: 0.55, material: ashsteel }),
    shape.capsule({ from: [8, 11.8], to: [9.2, 14.2], r: 0.55, material: ashsteel }),
    shape.sphere({ at: [8, 13.4], r: 1.05, material: ember }),
)
content.items.create("magic:emberwake", {
    description: "Emberwake",
    shape: emberStaff,
    aura: embers.name,
    spell: { kind: "bolt", effect: fireball.name, element: "fire", sound: "magic:fireball", hitSound: "magic:fire_burst", impact: fireBurst.name, reach: 2.5, speed: 24, range: 60, temperature: 1300, harm: 6, push: 4, cooldown: 0.8 },
})

// ── Ashbringer (unique greatsword): a flame slam ─────────────────────────────────────────

const ashbringer = shape.union(
    // a blade near a metre and a half: wider than a hand, tapering to its point
    shape.prism({ points: [[7.1, 4], [8.9, 4], [8.7, 22], [8, 24], [7.3, 22]], depth: 1.1, bevel: 0.2, material: ashsteel }),
    shape.box({ at: [8, 3.7], size: [4.2, 0.6, 0.7], bevel: 0.2, material: gold }),
    shape.capsule({ from: [8, 0.8], to: [8, 3.4], r: 0.6, material: wrap }),
    shape.sphere({ at: [8, 0.6], r: 0.55, material: gold }),
)
content.items.create("magic:ashbringer", {
    description: "Ashbringer",
    shape: ashbringer,
    aura: embers.name,
    spell: { kind: "slam", effect: flameSlam.name, element: "fire", sound: "magic:flame_slam", reach: 5, temperature: 1100, harm: 8, push: 8, cooldown: 2.5 },
})

// ── Rimecleaver (rare axe): an ice shard ─────────────────────────────────────────────────

const rimecleaver = shape.union(
    shape.capsule({ from: [8, 0.5], to: [8, 11.5], r: 0.6, material: ashwood }),
    shape.prism({ points: [[8, 8.6], [11.6, 7.4], [12.4, 10.2], [11.6, 13], [8, 11.6]], depth: 1.1, bevel: 0.2, material: frostSteel }),
    shape.prism({ points: [[8, 9.4], [6.2, 9.8], [6.2, 10.6], [8, 11]], depth: 1.1, material: frostSteel }),
)
content.items.create("magic:rimecleaver", {
    description: "Rimecleaver",
    shape: rimecleaver,
    aura: frostMist.name,
    spell: { kind: "bolt", effect: iceShard.name, element: "cold", sound: "magic:ice_shard", hitSound: "magic:shatter", impact: shatter.name, reach: 1.5, speed: 40, range: 50, temperature: 250, harm: 5, push: 2, cooldown: 0.6 },
})

// ── Stormcaller (unique staff): chain lightning ──────────────────────────────────────────

const stormcaller = shape.union(
    shape.capsule({ from: [8, 0.5], to: [8, 12], r: 0.6, r2: 0.55, material: ashwood }),
    shape.cylinder({ at: [8, 11.8], r: 0.7, h: 0.6, axis: "y", material: gold }),
    // a fork of gold holding a storm in glass
    shape.capsule({ from: [8, 12], to: [6.6, 14.8], r: 0.55, r2: 0.3, material: gold }),
    shape.capsule({ from: [8, 12], to: [9.4, 14.8], r: 0.55, r2: 0.3, material: gold }),
    shape.sphere({ at: [8, 14], r: 0.95, material: storm }),
)
content.items.create("magic:stormcaller", {
    description: "Stormcaller",
    shape: stormcaller,
    aura: crackle.name,
    spell: { kind: "chain", effect: arc.name, element: "storm", sound: "magic:arc", hitSound: "magic:jolt", impact: jolt.name, reach: 9, range: 30, count: 4, harm: 6, push: 2, cooldown: 1.2 },
})

// ── Heart of the Falling Star (unique): a meteor ─────────────────────────────────────────

const fallingStar = shape.union(
    shape.sphere({ at: [8, 8], r: 3.2, material: ember }),
    shape.box({ at: [8, 8], size: [7.4, 0.8, 0.8], bevel: 0.2, material: gold }),
    shape.box({ at: [8, 8], size: [0.8, 7.4, 0.8], bevel: 0.2, material: gold }),
)
content.items.create("magic:heart_of_the_falling_star", {
    description: "Heart of the Falling Star",
    shape: fallingStar,
    aura: embers.name,
    spell: { kind: "fall", effect: meteor.name, element: "fire", sound: "magic:meteor", hitSound: "magic:meteor_impact", impact: meteorImpact.name, reach: 5, range: 60, height: 45, speed: 45, temperature: 1500, harm: 14, push: 12, cooldown: 6 },
})

// ── Tome of Cinders (rare): a firestorm ──────────────────────────────────────────────────

const tome = shape.union(
    shape.box({ at: [8, 8], size: [7, 9, 2.2], bevel: 0.3, material: ashwood }),
    shape.box({ at: [8.3, 8], size: [6.2, 8.4, 1.6], material: wrap }),
    shape.sphere({ at: [8, 8.4], r: 1.3, material: ember }),
)
content.items.create("magic:tome_of_cinders", {
    description: "Tome of Cinders",
    shape: tome,
    aura: embers.name,
    spell: { kind: "storm", effect: cinder.name, element: "fire", hitSound: "magic:cinder", impact: fireBurst.name, reach: 2, range: 50, count: 14, every: 0.18, spread: 7, height: 30, temperature: 1300, harm: 4, push: 3, cooldown: 8 },
})

// ── Shard of the Glacier (rare): a glacial cascade ───────────────────────────────────────

const glacierShard = shape.union(
    shape.capsule({ from: [8, 1], to: [8, 15], r: 1.6, r2: 0.3, material: rime }),
    shape.capsule({ from: [7.4, 4], to: [5.4, 10], r: 0.8, r2: 0.2, material: rime }),
    shape.capsule({ from: [8.6, 5], to: [10.6, 11], r: 0.8, r2: 0.2, material: rime }),
)
content.items.create("magic:shard_of_the_glacier", {
    description: "Shard of the Glacier",
    shape: glacierShard,
    aura: frostMist.name,
    spell: { kind: "line", effect: iceSpikes.name, element: "cold", hitSound: "magic:ice_spikes", reach: 1.6, count: 7, every: 0.1, temperature: 240, harm: 5, push: 5, cooldown: 3 },
})
import "./wider"
