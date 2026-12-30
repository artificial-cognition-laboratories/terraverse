// Leather: hide cut close and belted, a hood up over it. Light, quiet, and all straps.
import { hood, rivet, round, sheet, type Fitted } from "../draw"
import type { Construction, Kit } from "../looks"

const cowl = (k: Kit): Fitted => ({
    head: hood(k.main, k.dark, { x: 3, y: [0.5, 5.5] },
        // drawn forward over the eyes to a peak, and falling to a point behind
        sheet([-4, 4], [5, 8.5], [4, 5.5], k.main, 0.5),
        sheet([-2.5, 2.5], [5.5, 9], [5, 6], k.main, 0.4),
        sheet([-4.5, -3], [-0.5, 6.5], [4, 5], k.main, 0.2),
        sheet([3, 4.5], [-0.5, 6.5], [4, 5], k.main, 0.2),
        sheet([-3, 3], [4, 8.5], [-6, -4], k.main, 0.7),
        sheet([-1.5, 1.5], [2.5, 6], [-7, -5], k.main, 0.5),
        // its seam
        sheet([-0.25, 0.25], [8.5, 9], [-4, 5], k.strap),
        // and its mantle on the shoulders
        sheet([-5.5, 5.5], [-1, 0.5], [-4, 4], k.main, 0.4),
        sheet([-1, 1], [-1, 0.5], [4, 4.5], k.trim)),
})

const jerkin = (k: Kit): Fitted => ({
    chest: shape.union(
        sheet([-4.5, 4.5], [0, 8], [-2.5, 2.5], k.main, 0.5),
        // two fronts, laced across a gap
        sheet([-4, -1], [0, 7.5], [2, 3], k.main, 0.3),
        sheet([1, 4], [0, 7.5], [2, 3], k.main, 0.3),
        ...[1, 2.5, 4, 5.5].map(y => sheet([-1.5, 1.5], [y, y + 0.5], [2.5, 3.25], k.strap)),
        // a strap from the shoulder across to the hip, before and behind
        ...Array.from({ length: 8 }, (_, i) => sheet([-4 + i, -2.5 + i], [7 - i, 8 - i], [-3, 3.5], k.strap)),
        sheet([-1.5, 0], [4, 5.5], [3, 4], k.trim),
    ),
    hips: shape.union(
        sheet([-4.5, 4.5], [0, 4], [-2.5, 2.5], k.main, 0.2),
        sheet([-4.5, 4.5], [2.5, 4], [-3, 3], k.strap),
        sheet([-1, 1], [2.5, 4], [3, 3.5], k.trim),
        // pouches on the belt
        sheet([2, 4.5], [0.5, 3], [2.5, 4], k.strap, 0.4), rivet(k.trim, 3.25, 1.75, 4),
        sheet([-4.5, -2.5], [1, 3], [-4, -2.5], k.strap, 0.4),
    ),
    // a skirt of leather strips
    thigh: round(4, ...[-1.5, 0, 1.5].map(x => sheet([x, x + 1], [-3, 0], [-3, 3], k.main)), sheet([2, 3], [-3, 0], [-1.5, -0.25], k.main), sheet([2, 3], [-3, 0], [0.25, 1.5], k.main)),
    // a cap on the shoulder, stitched in two layers
    upperArm: round(4, sheet([-2, 3], [-1, 1.5], [-3, 3], k.main, 0.75), sheet([-2, 2.5], [-3, -1], [-2.5, 2.5], k.main, 0.3), sheet([-2, 3], [-1.5, -1], [-3, 3], k.strap)),
})

const leggings = (k: Kit): Fitted => ({
    thigh: round(4,
        sheet([-2, 2.5], [-6, 0], [-2.5, 2.5], k.main, 0.2),
        // laced up the outside, a sheath's strap round it
        ...[-1.5, -3, -4.5].map(y => sheet([2.5, 3], [y, y + 0.5], [-1, 1], k.strap)),
        sheet([-2, 2.75], [-4, -3.25], [-2.75, 2.75], k.strap)),
    shin: round(3.5, sheet([-1.5, 2], [-4, 0.5], [-2, 2], k.main, 0.2), sheet([-1, 1.5], [-1, 1], [2, 3], k.main, 0.4)),
})

const boots = (k: Kit): Fitted => ({
    // to the knee, turned down at the top
    shin: shape.union(
        round(3.5, sheet([-1.5, 2.5], [-5, -1], [-2.5, 2.5], k.main, 0.2), sheet([-2, 3], [-2, -0.5], [-3, 3], k.main, 0.4), sheet([-1.5, 2.75], [-4, -3.25], [-2.75, 2.75], k.strap), rivet(k.trim, 2.75, -3.5, 0)),
        sheet([-1.5, 2.5], [-5.5, -4.5], [-2.5, 4], k.main, 0.4),
        sheet([-1.5, 2.5], [-6, -5.5], [-2.5, 4.5], k.strap),
    ),
})

const gloves = (k: Kit): Fitted => ({
    // a bracer laced along the forearm, and a glove cut off at the fingers
    forearm: round(3.5, sheet([-2, 2.5], [-4, 0], [-2.5, 2.5], k.main, 0.3), ...[-3.5, -2.25, -1].map(y => sheet([-2, 2.75], [y, y + 0.5], [-2.75, 2.75], k.strap))),
    hand: sheet([-2.5, 2.5], [-1.5, 0.5], [-2.5, 2.5], k.main, 0.3),
})

export const leather: Construction = {
    made: "leather",
    named: "",
    kit: m => ({ main: art.of(m, { pattern: { blotch: 0.15 }, fleck: 0.2 }), under: art.of("wool", { base: ["#1f2118", "#30332a", "#42463a", "#565b4c"] }) }),
    pieces: {
        head: { name: "hood", fitted: cowl },
        chest: { name: "jerkin", fitted: jerkin },
        legs: { name: "leggings", fitted: leggings },
        feet: { name: "boots", fitted: boots },
        hands: { name: "gloves", fitted: gloves },
    },
}
