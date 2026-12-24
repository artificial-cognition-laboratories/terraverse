// Tables (sprint 201): eight designs, each in the four woods (kit.ts). A dining table's top is at 14, a desk's at 13,
// a low table's at 7; legs stand in from the corners so a chair goes under.
import { box, each, part } from "./kit"

/** A table: a top of three boards, an apron rail under it, four square legs. */
each({
    name: "table", describe: "table", pattern: ["ppp", "s s", "s s"],
    design: w => shape.union(part.top(w, { y: 15 }), part.rails(w.boardDark, { y: 14 }), part.legs(w.up, { h: 14, t: 2 })),
})

/** A long table, two blocks across, walked under between its legs. */
each({
    name: "long_table", describe: "long table", pattern: ["ppp", "ppp", "s s"], rest: { size: [2, 1, 1] },
    design: w => shape.union(part.top(w, { y: 15, w: 32, boards: 4 }), part.rails(w.boardDark, { y: 14, w: 32 }),
        part.legs(w.up, { h: 14, t: 2, w: 32 })),
})

/** A round table: a disc of a top on a turned pillar and a cross of feet. */
each({
    name: "round_table", describe: "round table", pattern: [" p ", "psp", " s "],
    design: w => shape.union(
        shape.cylinder({ at: [8, 14, 8], r: 7.5, h: 1.5, axis: "y", material: w.board }),
        shape.cylinder({ at: [8, 7, 8], r: 1.2, h: 13, axis: "y", material: w.up }),
        box([8, 0.75, 8], [12, 1.5, 2], w.boardDark), box([8, 0.75, 8], [2, 1.5, 12], w.boardDark),
    ),
})

/** A side table: small and square, a drawer under its top and a shelf low down. */
each({
    name: "side_table", describe: "side table", pattern: ["pp", "ss"],
    design: w => shape.union(
        box([8, 10, 13.6], [3, 1, 0.6], w.boardDark),                 // the drawer's pull, first so it shows
        part.top(w, { y: 12, w: 12, d: 12, boards: 2 }).move([2, 0, 2]),
        box([8, 9.5, 13], [10, 3, 0.8], w.board),
        part.legs(w.up, { h: 11, t: 1.5, w: 12, d: 12, inset: 0.5 }).move([2, 0, 2]),
        box([8, 3, 8], [10, 1, 10], w.boardDark),
    ),
})

/** A desk: a top over a stack of three drawers at its right, a panel at its left, a kneehole between. */
each({
    name: "desk", describe: "desk", pattern: ["ppp", "psp"],
    design: w => shape.union(
        ...[2.5, 6.5, 10.5].map(y => box([12, y, 15.5], [2, 1, 1], w.boardDark)),  // the pulls
        ...[4.5, 8.5].map(y => box([12, y, 15.5], [7, 1, 1], w.boardDark)),        // between the drawers
        part.top(w, { y: 14, boards: 2 }),
        box([12, 6.5, 8], [7, 13, 14], w.board),
        part.panel(w, [1.5, 6.5, 8], [1.5, 13, 14]),
        box([5, 9, 2], [7, 8, 1], w.boardDark),
    ),
})

/** A counter: a closed cabinet, a thick top overhanging its front, its two doors' frames and pulls. */
each({
    name: "counter", describe: "counter", pattern: ["ppp", "ppp", "ppp"],
    design: w => shape.union(
        ...[6.5, 9.5].map(x => box([x, 9, 15.5], [1, 2, 1], w.boardDark)),
        box([8, 7.5, 15.5], [1, 12, 1], w.boardDark),
        box([8, 0.5, 15.5], [16, 1, 1], w.boardDark),
        part.top(w, { y: 16, h: 2, boards: 2 }),
        box([8, 7, 7.5], [16, 14, 15], w.board),
    ),
})

/** A low table: long and low, its top thick, before a bench or a hearth. */
each({
    name: "low_table", describe: "low table", pattern: ["ppp", "s s"],
    design: w => shape.union(part.top(w, { y: 7, h: 1.5, inset: 1 }), part.legs(w.up, { h: 5.5, t: 2, inset: 1.5 })),
})

/** A trestle table: boards across two splayed trestles, a stretcher between them. */
each({
    name: "trestle_table", describe: "trestle table", pattern: ["ppp", "sss", "s s"],
    design: w => shape.union(
        part.top(w, { y: 14, boards: 3 }),
        ...[3, 13].flatMap(x => [box([x, 7, 4], [1.5, 13, 1.5], w.up), box([x, 7, 12], [1.5, 13, 1.5], w.up),
            box([x, 1, 8], [1.5, 2, 12], w.across), box([x, 12, 8], [1.5, 1.5, 12], w.across)]),
        box([8, 5, 8], [10, 1.5, 1.5], w.boardDark),
    ),
})
