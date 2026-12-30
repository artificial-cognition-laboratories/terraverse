// Fur: pelts worn hair out, thick at the neck, the shoulders and every hem. Warm, and little else.
import { dagged, hood, rivet, round, sheet, type Fitted } from "../draw"
import type { Construction, Kit } from "../looks"

// (its paler underfur's `trim`: a ruff, a cuff)
const pelted = (k: Kit): Fitted => ({
    head: hood(k.main, k.dark, { x: 3, y: [0.5, 6] },
        // a ruff standing round the face
        sheet([-4.5, 4.5], [-0.5, 7], [4, 5.5], k.trim, 0.7), sheet([-5, 5], [0.5, 6], [3.5, 4.5], k.trim, 0.4),
        sheet([-4.5, 4.5], [6.5, 9], [-4, 4.5], k.main, 1),
        // the beast's own ears, left on
        sheet([-4.5, -2.5], [8.5, 11], [0, 1.5], k.main, 0.4), sheet([2.5, 4.5], [8.5, 11], [0, 1.5], k.main, 0.4),
        sheet([-4, -3], [8.5, 10], [1.5, 2], k.trim), sheet([3, 4], [8.5, 10], [1.5, 2], k.trim),
        // hanging shaggy down the nape
        sheet([-4, 4], [-1.5, 7], [-5.5, -4], k.main, 0.5),
        dagged([-4, 4], -2.5, -1.5, 5.5, k.main).cut(sheet([-6, 6], [-4, 0], [-4, 7], k.main))),
})

const coat = (k: Kit): Fitted => ({
    chest: shape.union(
        sheet([-4.5, 4.5], [0, 8], [-3, 3], k.main, 0.6),
        // one side over the other, its edge turned to show the underfur
        sheet([-4, 1.5], [0, 7], [2.5, 3.5], k.main, 0.3),
        ...Array.from({ length: 7 }, (_, i) => sheet([1 - i * 0.25, 2.25 - i * 0.25], [i, i + 1], [3, 4], k.trim)),
        // a whole pelt over the shoulders, tied by its paws
        sheet([-5, 5], [6, 8.5], [-3.5, 3.5], k.trim, 0.7),
        dagged([-4.5, 4.5], 5, 6, 3.5, k.trim),
        sheet([-1, 1], [5.5, 7], [3.5, 4], k.strap), rivet(k.dark, 0, 6.25, 4.25),
    ),
    hips: shape.union(
        sheet([-5, 5], [0, 4], [-3, 3], k.main, 0.4),
        sheet([-5, 5], [2.5, 3.5], [-3.5, 3.5], k.strap),
        sheet([1, 2], [0.5, 3.5], [3.5, 4], k.strap),
    ),
    thigh: round(4, sheet([-2, 3], [-3, 0], [-3, 3], k.main, 0.2), dagged([-2, 3], -4, -3, 3, k.trim)),
    upperArm: round(4, sheet([-2, 3], [-4.5, 1.5], [-3, 3], k.main, 0.8), sheet([-2, 3.5], [-0.5, 1.5], [-3.5, 3.5], k.trim, 0.8)),
    forearm: round(3.5, sheet([-2, 2.5], [-3, 0.5], [-2.5, 2.5], k.main, 0.3)),
})

const leggings = (k: Kit): Fitted => ({
    thigh: round(4, sheet([-2, 2.5], [-6, 0], [-2.5, 2.5], k.main, 0.3), sheet([2, 3], [-5.5, -0.5], [-2, 2], k.main, 0.3)),
    // bound crosswise from the knee
    shin: round(3.5, sheet([-1.5, 2.5], [-4, 0.5], [-2.5, 2.5], k.main, 0.3), ...[-0.5, -1.75, -3].map(y => sheet([-1.5, 2.75], [y, y + 0.5], [-2.75, 2.75], k.strap))),
})

const boots = (k: Kit): Fitted => ({
    shin: shape.union(
        round(3.5, sheet([-1.5, 2.5], [-5, -2], [-2.5, 2.5], k.main, 0.2), sheet([-2, 3], [-2.5, -0.5], [-3, 3], k.trim, 0.7), sheet([-1.5, 2.75], [-4, -3.5], [-2.75, 2.75], k.strap)),
        sheet([-1.5, 2.5], [-5.5, -4.5], [-2.5, 4], k.main, 0.4),
        sheet([-1.5, 2.5], [-6, -5.5], [-2.5, 4], k.strap),
    ),
})

const mittens = (k: Kit): Fitted => ({
    forearm: round(3.5, sheet([-2.5, 3], [-4, -2], [-3, 3], k.trim, 0.8)),
    hand: shape.union(sheet([-2.5, 2.5], [-3, 0.5], [-2.5, 2.5], k.main, 0.6), sheet([-1.5, 0.5], [-2, -0.5], [2, 3.5], k.main, 0.3), sheet([-3, -2.5], [-2.5, 0], [-2, 2], k.strap)),
})

export const fur: Construction = {
    made: "leather",
    named: "",
    kit: m => ({ main: art.of(m, { fleck: 1 }), trim: art.of(m, { base: ["#8a7458", "#a89274", "#c4b092", "#dccbb0"], fleck: 1 }), under: art.of("leather", { base: ["#33241a", "#4a3628", "#614a38", "#785e4a"] }) }),
    pieces: {
        head: { name: "hood", fitted: pelted },
        chest: { name: "coat", fitted: coat },
        legs: { name: "leggings", fitted: leggings },
        feet: { name: "boots", fitted: boots },
        hands: { name: "mittens", fitted: mittens },
    },
}
