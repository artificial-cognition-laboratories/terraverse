// Mail: rings through rings, hung like cloth. A long shirt slit to the thigh, a coif round an open face, and a plain cap.
import { dagged, hood, round, sheet, type Fitted } from "../draw"
import type { Construction, Kit } from "../looks"

/** Rings: each a light cell, the gap beside it dark. */
const ringed = (material: GearMaterialId) => art.of(material, { pattern: { blotch: 0.1, weave: { scale: 0.5, mix: 0.6 } }, fleck: 0.2 })

const coif = (k: Kit): Fitted => ({
    head: shape.union(
        hood(k.main, k.dark, { x: 2.5, y: [1, 6] },
            // closer about the face, and spread on the shoulders
            sheet([-3.5, 3.5], [0, 7], [4, 5], k.main, 0.5),
            sheet([-5, 5], [-0.5, 1.5], [-5, 5], k.main, 0.4),
            sheet([-5.5, 5.5], [-1, 0.5], [-4, 4.5], k.main, 0.4)),
        // the cap, and its nasal
        sheet([-5, 5], [6, 7], [-5, 5.5], k.solid, 0.4),
        sheet([-4.5, 4.5], [6.5, 9.5], [-4.5, 5], k.solid, 1.25),
        sheet([-3, 3], [9, 10.5], [-3, 3], k.solid, 0.75),
        sheet([-0.5, 0.5], [3, 9], [5, 6], k.solid),
    ),
})

const hauberk = (k: Kit): Fitted => ({
    chest: shape.union(
        sheet([-4.5, 4.5], [0, 8], [-2.5, 2.5], k.main, 0.5),
        // hanging full over the breast and the back
        sheet([-4.5, 4.5], [0, 6], [-3, 3], k.main, 0.4),
        sheet([-3, 3], [7.5, 8.5], [-2.5, 3], k.strap),
    ),
    hips: shape.union(
        sheet([-5, 5], [-0.5, 2.5], [-3, 3], k.main, 0.3),
        // bagged over its belt
        sheet([-5, 5], [3, 4.5], [-3.5, 3.5], k.main, 0.5),
        sheet([-5, 5], [2, 3], [-3.5, 3.5], k.strap),
        sheet([-1, 1], [1.75, 3.25], [3.5, 4], k.solid),
        sheet([-1.5, -0.5], [-0.5, 2], [3, 3.75], k.strap),
    ),
    thigh: round(4, sheet([-2, 3], [-4, 0], [-3, 3], k.main), dagged([-2, 3], -4.5, -4, 3, k.main)),
    // wide sleeves, to the elbow
    upperArm: round(4, sheet([-2, 2.5], [-3, 1], [-2.5, 2.5], k.main, 0.5), sheet([-2, 3], [-5, -1], [-3, 3], k.main, 0.3), dagged([-2, 3], -5.5, -5, 3, k.main)),
})

const chausses = (k: Kit): Fitted => ({
    thigh: round(4, sheet([-2, 2.5], [-6, 0], [-2.5, 2.5], k.main)),
    shin: round(3.5, sheet([-1.5, 2], [-5, 0.5], [-2, 2], k.main), sheet([-1.5, 2.25], [-1.5, -0.75], [-2.25, 2.25], k.strap)),
})

const boots = (k: Kit): Fitted => ({
    shin: shape.union(
        round(3.5, sheet([-1.5, 2.5], [-5, -2.5], [-2.5, 2.5], k.main), sheet([-1.5, 2.75], [-3, -2.5], [-2.75, 2.75], k.strap)),
        sheet([-1.5, 2.5], [-5.5, -4.5], [-2.5, 3.5], k.main, 0.3),
        sheet([-1.5, 2.5], [-5.5, -5], [3, 4.5], k.strap, 0.2),
        sheet([-1.5, 2.5], [-6, -5.5], [-2.5, 4.5], k.strap),
    ),
})

const mufflers = (k: Kit): Fitted => ({
    forearm: round(3.5, sheet([-2, 2.5], [-4, 0], [-2.5, 2.5], k.main, 0.2), sheet([-2, 2.75], [-3.5, -2.75], [-2.75, 2.75], k.strap)),
    // mail over the back of a mitten, its palm leather
    hand: shape.union(sheet([-2.5, 2], [-2.5, 0.5], [-2.5, 2.5], k.strap, 0.3), sheet([0, 2.5], [-3, 0.5], [-2.5, 2.5], k.main, 0.3), sheet([-1, 0.5], [-1.5, -0.5], [2, 3.5], k.main, 0.2)),
})

export const mail: Construction = {
    made: "mail",
    named: "mail",
    kit: m => ({ main: ringed(m) }),
    pieces: {
        head: { name: "coif", fitted: coif },
        chest: { name: "hauberk", fitted: hauberk },
        legs: { name: "chausses", fitted: chausses },
        feet: { name: "boots", fitted: boots },
        hands: { name: "mufflers", fitted: mufflers },
    },
}
