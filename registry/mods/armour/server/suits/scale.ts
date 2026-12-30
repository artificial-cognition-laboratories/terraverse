// Scale: small plates laced in rows to a leather coat, each row over the top of the one under it.
import { hole, rivet, round, sheet, type Fitted, type Span } from "../draw"
import type { Construction, Kit } from "../looks"

const ROW = 1.5, WIDE = 2

/** Rows of scales round a box, each a plate with a point, every other row half a scale along. */
const scales = (x: Span, y: Span, z: Span, k: Kit): Shape[] => {
    const out: Shape[] = []
    for (let r = 0, top = y[1]; top - ROW >= y[0] - 0.01; r++, top -= ROW) {
        const along = (s: Span, put: (at: Span) => Shape[]) => {
            for (let a = s[0] - (r % 2) * WIDE / 2; a < s[1]; a += WIDE) {
                const plate: Span = [Math.max(a, s[0]), Math.min(a + WIDE - 0.5, s[1])], point: Span = [Math.max(a + 0.5, s[0]), Math.min(a + 1, s[1])]
                if (plate[1] > plate[0]) out.push(...put(plate).map(p => p.move([0, top - 1, 0])))
                if (point[1] > point[0]) out.push(...put(point).map(p => p.move([0, top - 1.5, 0])))
            }
        }
        const T: Span = [0, 1]
        along(x, at => [sheet(at, T, [z[1], z[1] + 0.5], k.main), sheet(at, T, [z[0] - 0.5, z[0]], k.main)])
        along(z, at => [sheet([x[1], x[1] + 0.5], T, at, k.main), sheet([x[0] - 0.5, x[0]], T, at, k.main)])
    }
    return out
}
/** The coat they're laced to, and them on it. */
const coat = (x: Span, y: Span, z: Span, k: Kit) => shape.union(sheet(x, y, z, k.strap), ...scales(x, y, z, k))

const spired = (k: Kit): Fitted => ({
    head: shape.union(
        // scales falling from the helm round the neck
        shape.union(coat([-4.5, 4.5], [-1, 5], [-4.5, 4.5], k)).cut(hole([-3, 3], [0, 5], [2, 7])),
        sheet([-3, 3], [0, 5], [1.5, 2], k.dark),
        // the helm: a band, then drawn up in steps to a spire
        sheet([-5, 5], [5, 6.5], [-5, 5], k.trim, 0.4),
        sheet([-4.5, 4.5], [6, 8.5], [-4.5, 4.5], k.solid, 0.75),
        sheet([-3.5, 3.5], [8, 10], [-3.5, 3.5], k.solid, 0.75),
        sheet([-2, 2], [9.5, 11.5], [-2, 2], k.solid, 0.5),
        sheet([-1, 1], [11, 13], [-1, 1], k.solid, 0.2),
        sheet([-0.5, 0.5], [13, 15], [-0.5, 0.5], k.trim),
        // ribs up it, a nasal down between the eyes, and plates over the cheeks
        sheet([-0.5, 0.5], [6, 9.5], [-5, 5], k.trim), sheet([-5, 5], [6, 9.5], [-0.5, 0.5], k.trim),
        sheet([-0.5, 0.5], [2.5, 6], [4.5, 5.5], k.solid),
        sheet([-4.5, -2.5], [0.5, 5], [4, 5], k.solid, 0.4), sheet([2.5, 4.5], [0.5, 5], [4, 5], k.solid, 0.4),
    ),
})

const corselet = (k: Kit): Fitted => ({
    chest: shape.union(
        coat([-4.5, 4.5], [0, 7.5], [-2.5, 2.5], k),
        sheet([-4.5, 4.5], [7, 8], [-3, 3], k.strap, 0.3),
        sheet([-3.5, 3.5], [7, 8.5], [-3, 3.5], k.trim, 0.3),
        // a round plate over the heart of it
        shape.cylinder({ at: [0, 4.25, 3], r: 1.75, h: 1.5, material: k.solid }),
        rivet(k.trim, 0, 4.25, 4),
    ),
    hips: shape.union(coat([-4.5, 4.5], [-0.5, 2.5], [-2.5, 2.5], k), sheet([-5, 5], [2.5, 4], [-3, 3], k.strap), sheet([-1.5, 1.5], [2.5, 4], [3, 3.5], k.trim)),
    thigh: round(4, coat([-2, 2.5], [-3, 0], [-2.5, 2.5], k)),
    // broad at the shoulder, three rows down the arm
    upperArm: round(4, coat([-2, 3], [-3, 0], [-3, 3], k), sheet([-2, 3.5], [0, 1.5], [-3.5, 3.5], k.solid, 0.75), sheet([-2, 3.5], [0, 0.5], [-3.5, 3.5], k.trim)),
})

const skirts = (k: Kit): Fitted => ({
    thigh: round(4, coat([-2, 2], [-6, 0], [-2, 2], k)),
    shin: round(3.5, sheet([-1.5, 2], [-4, 0.5], [-2, 2], k.strap, 0.2), sheet([-1.5, 2.5], [-1, 1], [1.5, 3], k.solid, 0.4), rivet(k.trim, 0.25, 0, 3)),
})

const greaves = (k: Kit): Fitted => ({
    shin: shape.union(
        // one plate up the front of the shin, tied behind
        round(3.5, sheet([-1.5, 2], [-5, -1.5], [-2, 2], k.strap), sheet([-1.5, 2.5], [-5, -1], [0, 2.5], k.solid, 0.4), sheet([-0.5, 0.5], [-4.5, -1.5], [2.5, 3], k.trim), sheet([-1.5, 2.25], [-2.5, -2], [-2.5, 0], k.trim)),
        coat([-1.5, 2], [-5.5, -4], [-2, 3.5], k),
        sheet([-1.5, 2.5], [-6, -5.5], [-2.5, 4], k.strap),
    ),
})

const gauntlets = (k: Kit): Fitted => ({
    forearm: round(3.5, sheet([-2, 2.5], [-4, -0.5], [-2.5, 2.5], k.solid, 0.4), sheet([-2, 3], [-1, -0.5], [-3, 3], k.trim, 0.2), sheet([-2, 3], [-4, -3.5], [-3, 3], k.trim, 0.2)),
    hand: shape.union(sheet([-2.5, 2.5], [-2.5, 0.5], [-2.5, 2.5], k.strap, 0.3), ...[-2.25, -0.75, 0.75].map(z => sheet([2, 3], [-1.5, 0], [z, z + 1], k.solid))),
})

export const scale: Construction = {
    made: "scale",
    named: "scale",
    kit: () => ({}),
    pieces: {
        head: { name: "helm", fitted: spired },
        chest: { name: "corselet", fitted: corselet },
        legs: { name: "leggings", fitted: skirts },
        feet: { name: "greaves", fitted: greaves },
        hands: { name: "gauntlets", fitted: gauntlets },
    },
}
