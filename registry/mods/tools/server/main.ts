// The tools, each a shape: a haft or grip, a head or blade, and what joins them, every part of a real
// material. Built in sixteenths of a metre, so each is as long as the real thing; the icon is drawn
// from the shape. Each says its form: what it does is the form's (the engine's forms.json), so a flint
// axe and an iron one both fell trees. How well, by material, isn't wired yet.

import { darkIron, flint, hide, iron, oak } from "./looks"

// Every tool's built upright, its haft along x = 8.5 from the foot (y 0.5) up, the head at the top,
// then leant over as a whole. The world's axes: x right, y up, z toward you, in sixteenths of a metre.
const LEAN = -32

/** An oak haft from the foot up to `top`. */
function haft(top: number) {
    return shape.capsule({ from: [8.5, 0.5], to: [8.5, top], r: 0.85, r2: 0.75, material: oak })
}

// ── stone ──────────────────────────────────────────────────────────────────────────────

const flintAxe = shape.union(
    haft(14.8),
    shape.prism({
        points: [[9, 13.4], [9, 9.6], [6.4, 8.4], [3.4, 6.6], [2.4, 7.8], [2.1, 11.4], [2.6, 15.0], [3.6, 15.6], [6.2, 14.2]],
        depth: 1.8,
        bevel: 0.6,
        material: flint,
    }),
    shape.box({ at: [8.5, 11.5], size: [2.3, 3.4, 2.3], bevel: 0.5, material: hide }),
).turn(LEAN)

// ── iron: the basic set ────────────────────────────────────────────────────────────────

// a bearded head off the haft's left, a short poll to its right, socketed in a collar
const ironAxe = shape.union(
    haft(15),
    shape.prism({
        points: [[9, 14.8], [9, 11.4], [7.4, 11.2], [5.6, 10.0], [4.0, 9.2], [3.2, 10.4], [3.0, 12.8], [3.4, 15.0], [4.5, 15.6], [6.6, 14.6], [7.6, 15.0]],
        depth: 1.6,
        bevel: 0.5,
        material: iron,
    }),
    shape.box({ at: [10.2, 12.8], size: [1.8, 3.0, 1.9], bevel: 0.4, material: iron }),
    shape.box({ at: [8.5, 12.8], size: [2.4, 4.0, 2.4], bevel: 0.5, material: darkIron }),
).turn(LEAN)

// a bar bent over the haft's top, both points drawn down, through a collar
const ironPickaxe = shape.union(
    haft(13.8),
    shape.arc({ at: [8.5, 6.6], radius: 7, r: 1.25, from: 150, to: 30, taper: 0.7, depth: 0.85, material: iron }),
    shape.box({ at: [8.5, 13.0], size: [2.4, 2.4, 2.4], bevel: 0.5, material: darkIron }),
).turn(LEAN)

// a spade's blade, rounded to a point, on a socket
const ironShovel = shape.union(
    haft(10.2),
    shape.prism({
        points: [[6.0, 9.6], [11.0, 9.6], [11.2, 13.4], [10.2, 15.2], [8.5, 15.9], [6.8, 15.2], [5.8, 13.4]],
        depth: 1.0,
        bevel: 0.4,
        material: iron,
    }),
    shape.box({ at: [8.5, 9.4], size: [2.0, 2.0, 2.0], bevel: 0.5, material: darkIron }),
).turn(LEAN)

// a hoe: a flat blade set square across the haft's top, its edge down, through a collar
const ironHoe = shape.union(
    haft(14.6),
    shape.prism({
        points: [[8.5, 15.4], [8.5, 13.4], [4.2, 12.2], [2.6, 11.0], [2.4, 12.6], [4.0, 14.2]],
        depth: 1.4,
        bevel: 0.35,
        material: iron,
    }),
    shape.box({ at: [8.5, 14.2], size: [2.2, 2.4, 2.2], bevel: 0.5, material: darkIron }),
).turn(LEAN)

/** A sword: a wrapped grip, a guard `guard` wide, and a blade from it up to its point at `tip`. */
function sword(guard: number, tip: number) {
    const from = 4.2
    return shape.union(
        shape.sphere({ at: [8.5, 0.6], r: 0.8, material: darkIron }),
        shape.capsule({ from: [8.5, 0.9], to: [8.5, 3.5], r: 0.75, material: hide }),
        shape.box({ at: [8.5, 3.85], size: [guard, 0.9, 1.4], bevel: 0.35, material: darkIron }),
        shape.prism({
            points: [[7.55, from], [9.45, from], [9.3, tip - 2.2], [8.5, tip], [7.7, tip - 2.2]],
            depth: 0.9,
            bevel: 0.35,
            material: iron,
        }),
    ).turn(LEAN)
}

const ironLongsword = sword(5.2, 15.8)
const ironShortsword = sword(3.8, 11.6)

// a hand saw: a wooden grip, the blade widening from its toe to its heel, teeth down its left edge
const sawTeeth: [number, number][] = []
for (let k = 0, y = 15.4; y > 5.0; k++, y -= 1.6) {
    const edge = 7.4 - (15.4 - y) * 0.17 // (the edge leans out toward the heel)
    sawTeeth.push([edge - 1.0, y - 0.8], [edge - 0.2, y - 1.6])
}
const ironSaw = shape.union(
    shape.prism({ points: [[7.2, 0.4], [11.2, 0.4], [11.6, 2.6], [10.9, 5.0], [6.4, 5.0], [6.6, 2.6]], depth: 1.6, bevel: 0.6, material: oak }),
    shape.prism({ points: [[10.8, 4.4], [10.0, 15.6], [7.4, 15.6], ...sawTeeth, [5.0, 4.4]], depth: 0.7, bevel: 0.2, material: iron }),
).turn(LEAN)

content.items.create("tools:flint_axe", { description: "Flint axe", shape: flintAxe, form: "axe" })
content.items.create("tools:iron_axe", { description: "Iron axe", shape: ironAxe, form: "axe" })
content.items.create("tools:iron_pickaxe", { description: "Iron pickaxe", shape: ironPickaxe, form: "pickaxe" })
content.items.create("tools:iron_hoe", { description: "Iron hoe", shape: ironHoe, form: "hoe" })
content.items.create("tools:iron_shovel", { description: "Iron shovel", shape: ironShovel, form: "shovel" })
content.items.create("tools:iron_longsword", { description: "Iron longsword", shape: ironLongsword, form: "longsword" })
content.items.create("tools:iron_shortsword", { description: "Iron shortsword", shape: ironShortsword, form: "shortsword" })
content.items.create("tools:iron_saw", { description: "Iron saw", shape: ironSaw, form: "saw" })
