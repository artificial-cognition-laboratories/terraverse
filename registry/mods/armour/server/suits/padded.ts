// Padded: layers of cloth quilted into tubes, high at the neck and long in the skirt. Worn alone by who can afford no
// more, and under everything else.
import { hood, round, sheet, type Fitted, type Span } from "../draw"
import type { Construction, Kit } from "../looks"

/** Tubes standing along x over a face, one each sixteenth and a half, before (z > 0) or behind. */
const tubes = (x: Span, y: Span, z: Span, k: Kit) =>
    Array.from({ length: Math.floor((x[1] - x[0] + 0.5) / 1.5) }, (_, i) => sheet([x[0] + i * 1.5, x[0] + i * 1.5 + 1], y, z, k.main))
/** Tubes round a limb, one over the next. */
const rolls = (x: Span, y: Span, z: number, k: Kit) =>
    Array.from({ length: Math.floor((y[1] - y[0] + 0.5) / 1.5) }, (_, i) => sheet(x, [y[1] - i * 1.5 - 1, y[1] - i * 1.5], [-z, z], k.main, 0.2))

const coif = (k: Kit): Fitted => ({
    head: shape.union(
        hood(k.main, k.dark, { x: 3, y: [0.5, 6] },
            // rolls over the crown from ear to ear, and a thick one round the face
            ...[-3.5, -1.5, 0.5, 2.5].map(z => sheet([-4.5, 4.5], [7.5, 9], [z, z + 1.5], k.main, 0.4)),
            sheet([-4, 4], [-0.5, 7], [4, 5], k.main, 0.4),
            ...[-3.75, -2.25, -0.75, 0.75, 2.25].map(x => sheet([x + 0.25, x + 1.25], [0, 7.5], [-5, -4], k.main)),
            sheet([-5, 5], [1, 7], [-3, -1.5], k.main, 0.2), sheet([-5, 5], [1, 7], [-1, 0.5], k.main, 0.2), sheet([-5, 5], [1, 7], [1, 2.5], k.main, 0.2)),
        // tied under the chin
        sheet([-0.5, 0.5], [-1, 0.5], [4.5, 5.5], k.strap),
    ),
})

const gambeson = (k: Kit): Fitted => ({
    chest: shape.union(
        sheet([-4.5, 4.5], [0, 8], [-2.5, 2.5], k.main, 0.5),
        // a collar standing round the neck
        sheet([-4, 4], [7.5, 9], [-3, 3.5], k.main, 0.5),
        ...tubes([-4, 4], [0, 7.5], [-3, 3], k),
        // laced down the front
        sheet([-0.5, 0.5], [0, 8], [3, 3.5], k.strap),
        ...[1, 3, 5, 7].map(y => sheet([-1, 1], [y, y + 0.5], [3, 3.75], k.trim)),
    ),
    hips: shape.union(
        sheet([-4.5, 4.5], [0, 4], [-3, 3], k.main, 0.2),
        ...tubes([-4, 4], [-0.5, 3], [-3.5, 3.5], k),
        // a sash, its end hanging
        sheet([-5, 5], [2.5, 4], [-3.5, 3.5], k.strap, 0.2),
        sheet([1.5, 3], [-0.5, 3], [3.5, 4], k.strap),
    ),
    // the skirt, split for the stride
    thigh: round(4, sheet([-2, 3], [-3.5, 0], [-3, 3], k.main, 0.2), ...tubes([-1.5, 3], [-4, -0.5], [-3.5, 3.5], k)),
    upperArm: round(4, sheet([-2, 2.5], [-5, 1], [-2.5, 2.5], k.main, 0.5), ...rolls([-2, 3], [-5, 1.5], 3, k)),
    forearm: round(3.5, sheet([-2, 2], [-3.5, 0], [-2, 2], k.main, 0.2), ...rolls([-2, 2.5], [-3.5, 0.5], 2.5, k)),
})

const chausses = (k: Kit): Fitted => ({
    thigh: round(4, sheet([-2, 2.5], [-6, 0], [-2.5, 2.5], k.main, 0.3), ...tubes([-1.5, 2.5], [-6, 0], [-3, 3], k)),
    shin: round(3.5, sheet([-1.5, 2], [-4, 0.5], [-2, 2], k.main, 0.2), ...rolls([-1.5, 2.5], [-4, 0.5], 2.5, k), sheet([-1.5, 2.5], [-1.5, -1], [-2.75, 2.75], k.strap)),
})

const boots = (k: Kit): Fitted => ({
    // soft, bound round with thongs
    shin: shape.union(
        round(3.5, sheet([-1.5, 2.5], [-5, -2.5], [-2.5, 2.5], k.main, 0.4), sheet([-2, 2.75], [-3.5, -3], [-2.75, 2.75], k.strap), sheet([-2, 2.75], [-4.5, -4], [-2.75, 2.75], k.strap)),
        sheet([-1.5, 2.5], [-5.5, -4.5], [-2.5, 4], k.main, 0.4),
        sheet([-1.5, 2.5], [-6, -5.5], [-2.5, 4], k.strap),
    ),
})

const mitts = (k: Kit): Fitted => ({
    forearm: round(3.5, sheet([-2.5, 3], [-4, -2], [-3, 3], k.main, 0.5), sheet([-2.5, 3], [-3, -2.5], [-3.25, 3.25], k.strap)),
    // the fingers all in one, and a thumb
    hand: shape.union(sheet([-2.5, 2.5], [-3, 0.5], [-2.5, 2.5], k.main, 0.6), sheet([-1.5, 0.5], [-2, -0.5], [2, 3.5], k.main, 0.3)),
})

export const padded: Construction = {
    made: "padded",
    named: "padded",
    kit: m => ({ main: art.of(m, { fleck: 0.6 }), under: art.of(m) }),
    pieces: {
        head: { name: "coif", fitted: coif },
        chest: { name: "gambeson", fitted: gambeson },
        legs: { name: "chausses", fitted: chausses },
        feet: { name: "boots", fitted: boots },
        hands: { name: "mitts", fitted: mitts },
    },
}
