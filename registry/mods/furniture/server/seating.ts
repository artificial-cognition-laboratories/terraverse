// Seating (sprint 201): sat on with F, facing its front; F or Space gets up. Six designs in the four woods (kit.ts),
// and two cut from logs. A seat's height is where the hips go, in sixteenths: a chair's 8, a stool's 9, a bar stool's 13.
import { box, each, part, type Wood } from "./kit"
import { linen } from "./looks"

/** A chair's back: two posts up from its back legs, rails between them. */
function back(w: Wood, top: number) {
    return shape.union(...[3, 13].map(x => box([x, (8 + top) / 2, 3], [1.5, top - 8, 1.5], w.up)),
        box([8, top - 1, 3], [11, 2, 1], w.boardDark), box([8, top - 4.5, 3], [11, 1.5, 1], w.board))
}

/** A chair: four legs, a seat of boards, a back of two rails on its back legs. */
each({
    name: "chair", describe: "chair", pattern: ["p  ", "ppp", "s s"], count: 2, rest: { seat: { height: 8 } },
    design: w => shape.union(part.legs(w.up, { h: 7, inset: 1.5 }), part.top(w, { y: 8, inset: 2, boards: 2 }), back(w, 16)),
})

/** A stool: a round seat on three splayed legs. */
each({
    name: "stool", describe: "stool", pattern: ["p", "s"], rest: { seat: { height: 9 } },
    design: w => shape.union(
        shape.cylinder({ at: [8, 8.25, 8], r: 4.5, h: 1.5, axis: "y", material: w.board }),
        ...[[5, 5], [11, 5], [8, 12]].map(([x, z]) => box([x!, 3.75, z!], [1.5, 7.5, 1.5], w.up)),
        box([8, 3, 5], [5, 1, 1], w.across),
    ),
})

/** A bench, two blocks long: a thick seat on two splayed trestles, a stretcher between. */
each({
    name: "bench", describe: "bench", pattern: ["ppp", "p p"], rest: { size: [2, 1, 1], seat: { height: 8 } },
    design: w => shape.union(
        box([16, 7, 8], [30, 2, 8], w.board),
        ...[4, 28].flatMap(x => [box([x, 3, 5], [2, 6, 1.5], w.up), box([x, 3, 11], [2, 6, 1.5], w.up), box([x, 1, 8], [2, 1, 8], w.boardDark)]),
        box([16, 3, 8], [24, 1, 1], w.boardDark),
    ),
})

/** A bar stool: tall, a square seat, a rung round its legs for the feet. */
each({
    name: "bar_stool", describe: "bar stool", pattern: ["p", "s", "s"], rest: { seat: { height: 13 } },
    design: w => shape.union(
        part.top(w, { y: 13, h: 1.5, w: 10, d: 10, boards: 2 }).move([3, 0, 3]),
        part.legs(w.up, { h: 11.5, t: 1.5, w: 10, d: 10, inset: 0.5 }).move([3, 0, 3]),
        part.rails(w.across, { y: 5, h: 1, w: 10, d: 10, inset: 0.5 }).move([3, 0, 3]),
    ),
})

/** A rocking chair: its legs on two curved runners, a tall back of spindles. */
each({
    name: "rocking_chair", describe: "rocking chair", pattern: ["s  ", "sss", "p p"], rest: { seat: { height: 8 } },
    design: w => shape.union(
        ...[3, 13].map(x => shape.arc({ at: [x, 11, 8], radius: 9.5, r: 0.8, from: -125, to: -55, depth: 1.5, material: w.boardDark })
            .turn([0, 90, 0], [x, 11, 8])),
        part.legs(w.up, { h: 6, inset: 1.5, y: 1.5 }),
        part.top(w, { y: 8.5, inset: 2, boards: 2 }),
        ...[3, 13].map(x => box([x, 12, 3], [1.5, 8, 1.5], w.up)),
        ...[5.5, 8, 10.5].map(x => box([x, 12, 3], [1, 7, 0.8], w.up)),
        box([8, 15.25, 3], [12, 1.5, 1.2], w.boardDark),
    ),
})

/** An armchair: a low, deep seat with a linen cushion, solid arms and a padded back. */
each({
    name: "armchair", describe: "armchair", pattern: ["p  ", "plp", "p p"], key: { l: "tag:linen" }, rest: { seat: { height: 7 } },
    design: w => shape.union(
        box([8, 6.5, 9], [11, 2, 10], linen),                       // the cushion
        box([8, 11, 4], [11, 8, 2], linen),                         // the back's pad
        box([8, 4.5, 8.5], [12, 3, 13], w.board),                   // the seat's frame
        ...[1.5, 14.5].map(x => box([x, 5, 8.5], [3, 10, 13], w.board)),   // the arms
        ...[1.5, 14.5].map(x => box([x, 10.25, 8.5], [3, 0.6, 13.4], w.boardDark)),
        box([8, 8, 1.5], [16, 16, 3], w.boardDark),                 // the back
        ...[1.5, 14.5].flatMap(x => [box([x, 0.5, 2.5], [2, 1, 2], w.up), box([x, 0.5, 14], [2, 1, 2], w.up)]),
    ),
})

// ── from logs ────────────────────────────────────────────────────────────────────
const bark = art.material({ matter: "wood", base: ["#3a2a1c", "#4a3626", "#5a4430", "#6a523a"], pattern: { grain: { along: "y", scale: 1.5, wobble: 0.5 } } })
const endGrain = art.rings({ wood: art.material({ matter: "wood", base: ["#8a6a44", "#a07c52", "#b48e62"] }), bark: bark })
void endGrain

/** A stump seat: a round of log, its bark on, its cut top for sitting. */
content.blocks.create("furniture:stump_seat", {
    matter: "wood", description: "Stump seat", seat: { height: 9 },
    shape: shape.union(
        shape.cylinder({ at: [8, 8.5, 8], r: 5, h: 1, axis: "y", material: art.material({ matter: "wood", base: ["#9a7a52", "#b08e62", "#c4a274"], pattern: { blotch: 0.2 } }) }),
        shape.cylinder({ at: [8, 4, 8], r: 5.5, h: 8, axis: "y", material: bark }),
    ),
})
content.recipes.create({ makes: "furniture:stump_seat", count: 2, pattern: ["ll"], key: { l: "tag:log" } })

/** A log bench, two blocks long: a log split along its length, flat side up, on two short rounds. */
content.blocks.create("furniture:log_bench", {
    matter: "wood", description: "Log bench", size: [2, 1, 1], seat: { height: 8 },
    shape: shape.union(
        box([16, 7.5, 8], [30, 1, 7], art.material({ matter: "wood", base: ["#9a7a52", "#b08e62", "#c4a274"], pattern: { grain: { along: "x", scale: 2 } } })),
        shape.cylinder({ at: [16, 6, 8], r: 3.8, h: 30, axis: "x", material: bark }).and(box([16, 5, 8], [32, 5, 16], bark)),
        ...[5, 27].map(x => shape.cylinder({ at: [x, 2, 8], r: 2.5, h: 4, axis: "y", material: bark })),
    ),
})
content.recipes.create({ makes: "furniture:log_bench", pattern: ["lll"], key: { l: "tag:log" } })
