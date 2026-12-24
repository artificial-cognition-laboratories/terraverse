// Openings (sprint 201): what opens with F. Trapdoors flip up about their back edge, put high or low; gates swing open
// away from whoever opens them, and fences join them; shutters fold back against a window's sides. Each in the four
// woods (kit.ts), and an iron trapdoor. (Doors are @terraverse/materials'.)
import { box, each, type Wood } from "./kit"
import { darkIron, sheetIron } from "./looks"

/** A trapdoor: four boards lying flat, two battens across them underneath, iron strap hinges at the back (z 0). */
each({
    name: "trapdoor", describe: "trapdoor", pattern: ["ppp", "ppp"], count: 2, rest: { swings: "flat" },
    design: w => shape.union(
        ...[3.5, 12.5].map(x => box([x, 3.25, 2.5], [2, 0.5, 5], darkIron)),
        ...[0, 1, 2, 3].map(i => box([8, 2, 2 + i * 4], [16, 2, 4], i % 2 ? w.boardDark : w.board)),
        ...[3.5, 12.5].map(x => box([x, 0.5, 8], [2, 1, 14], w.across)),
    ),
})

/** A slatted trapdoor: a frame round slats with gaps between, light and air through it. */
each({
    name: "slatted_trapdoor", describe: "slatted trapdoor", pattern: ["sps", "sps"], count: 2, rest: { swings: "flat" },
    design: w => shape.union(
        ...[3.5, 12.5].map(x => box([x, 3.25, 2.5], [2, 0.5, 5], darkIron)),
        ...[1, 15].map(x => box([x, 1.5, 8], [2, 3, 16], w.across)), ...[1, 15].map(z => box([8, 1.5, z], [12, 3, 2], w.board)),
        ...[4, 6.5, 9, 11.5].map(z => box([8, 1.5, z], [12, 2, 1.5], w.boardDark)),
    ),
})

/** An iron trapdoor: a plate of sheet iron, a raised rim, rivets and a ring, its hinges at the back. */
content.blocks.create("furniture:iron_trapdoor", {
    matter: "iron", description: "Iron trapdoor", swings: "flat",
    shape: shape.union(
        ...[3.5, 12.5].map(x => box([x, 3.25, 2.5], [2, 0.5, 5], darkIron)),
        ...[4, 8, 12].map(x => box([x, 2.25, 8], [1, 0.5, 1], darkIron)), box([8, 2.5, 12.5], [3, 1, 1], darkIron),
        box([8, 2.5, 0.5], [16, 1, 1], darkIron), box([8, 2.5, 15.5], [16, 1, 1], darkIron),
        box([0.5, 2.5, 8], [1, 1, 14], darkIron), box([15.5, 2.5, 8], [1, 1, 14], darkIron),
        box([8, 1, 8], [16, 2, 16], sheetIron),
    ),
})
content.recipes.create({ makes: "furniture:iron_trapdoor", pattern: ["ii", "ii"], key: { i: "materials:iron_ingot" } })

/** A gate's leaf from its hinge at x `hinge` toward x `toward` (+1 or −1), shut: stiles, rails and a brace. */
function leaf(w: Wood, hinge: number, toward: 1 | -1) {
    const mid = hinge + toward * 3.5
    return [
        box([hinge + toward * 0.25, 11.5, 8], [0.5, 1, 2.6], darkIron),
        box([hinge + toward * 0.75, 7, 8], [1.5, 12, 2], w.up), box([hinge + toward * 6.25, 7, 8], [1.5, 10, 2], w.up),
        box([mid, 11.5, 8], [7, 2, 1.5], w.board), box([mid, 3.5, 8], [7, 2, 1.5], w.board), box([mid, 7.5, 8], [5, 1.5, 1], w.boardDark),
    ]
}
/** The same leaf swung open, away (−z), about its hinge: its rails along z. */
function swung(w: Wood, hinge: number, toward: 1 | -1) {
    const x = hinge + toward * 1.25
    return [
        box([x, 11.5, 7.75], [2.4, 1, 0.5], darkIron),
        box([x, 7, 7.25], [2, 12, 1.5], w.up), box([x, 7, 1.75], [2, 10, 1.5], w.up),
        box([x, 11.5, 4.5], [1.5, 2, 7], w.board), box([x, 3.5, 4.5], [1.5, 2, 7], w.board), box([x, 7.5, 4.5], [1, 1.5, 5], w.boardDark),
    ]
}
/** A gate: two leaves hung at each side of its block; used, they swing open away from you. Fences join it. */
each({
    name: "gate", describe: "gate", pattern: ["p p", "ppp"],
    rest: w => ({ opens: shape.union(...swung(w, 0, 1), ...swung(w, 16, -1)), away: true, connects: { to: "fence" } }),
    design: w => shape.union(...leaf(w, 0, 1), ...leaf(w, 16, -1)),
})

/** A shutter's leaf, shut across the front of its block from its hinge at x `hinge`: a frame round louvred slats. */
function shutter(w: Wood, hinge: number, toward: 1 | -1) {
    const mid = hinge + toward * 4
    return [
        box([hinge + toward * 0.25, 12, 15.75], [0.5, 1, 0.5], darkIron),
        box([hinge + toward * 0.75, 8, 15], [1.5, 16, 1.5], w.up), box([hinge + toward * 7.25, 8, 15], [1.5, 16, 1.5], w.up),
        box([mid, 15.25, 15], [5, 1.5, 1.5], w.up), box([mid, 0.75, 15], [5, 1.5, 1.5], w.up),
        ...[3, 5, 7, 9, 11, 13].map(y => box([mid, y, 14.75], [5, 1, 1], w.boardDark)),
    ]
}
/** The same leaf folded back against the side of its block, its slats along z. */
function folded(w: Wood, hinge: number, toward: 1 | -1) {
    const x = hinge + toward * 0.75
    return [
        box([x, 8, 15.25], [1.5, 16, 1.5], w.up), box([x, 8, 8.75], [1.5, 16, 1.5], w.up),
        box([x, 15.25, 12], [1.5, 1.5, 5], w.up), box([x, 0.75, 12], [1.5, 1.5, 5], w.up),
        ...[3, 5, 7, 9, 11, 13].map(y => box([x, y, 12], [1, 1, 5], w.boardDark)),
    ]
}
/** Shutters: two louvred leaves across the front of a window; used, they fold back against its sides. */
each({
    name: "shutters", describe: "shutters", pattern: ["p p", "p p", "p p"], count: 2,
    rest: w => ({ opens: shape.union(...folded(w, 0, 1), ...folded(w, 16, -1)) }),
    design: w => shape.union(...shutter(w, 0, 1), ...shutter(w, 16, -1)),
})
