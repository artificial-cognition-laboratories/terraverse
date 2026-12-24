// Beds (sprint 201): lain in with F, where its sleeper wakes, and at night they sleep. (Seats are seating.ts,
// ladders parts.ts.)
import { each } from "./kit"
import { linen, madder } from "./looks"

const box = (at: ShapeVec, size: ShapeVec, material: ArtMaterial) => shape.box({ at: at, size: size, material: material })


/**
 * A bed two blocks long, its foot toward whoever places it: a frame of its wood, a headboard and a lower footboard, a
 * mattress, a pillow at the head and a red blanket turned down over the rest.
 */
each({
    name: "bed", describe: "bed", pattern: ["lll", "ppp"], key: { l: "tag:linen" }, rest: { size: [1, 1, 2], bed: true, seat: { height: 8 } },
    design: w => shape.union(
        box([8, 7.6, 9.5], [14.6, 1, 1.5], linen),                  // the blanket's turned-down edge, first so it shows
        box([8, 7.25, 19.5], [14.6, 1.5, 21], madder),              // the blanket
        box([8, 7.5, 5], [11, 2, 5], linen),                        // the pillow
        box([8, 3, 16], [15, 2, 30], w.boardDark),                  // the frame's rails
        ...[[1.5, 1], [14.5, 1], [1.5, 31], [14.5, 31]].map(([x, z]) => box([x!, 2, z!], [2, 4, 2], w.up)),
        box([8, 12, 1.5], [16, 2, 2.4], w.boardDark),               // the headboard's cap, and the board
        box([8, 8, 1.25], [16, 12, 2], w.board),
        box([8, 5.5, 31], [16, 7, 2], w.board),                     // the footboard
        box([8, 5.5, 16], [14, 3, 28], linen),                      // the mattress
    ),
})
