// Ceramic: hard tiles over the fibre that catches what's left of a bullet. Heavier than fibre alone, and all plates.
import { round, sheet, type Fitted, type Span } from "../draw"
import { smooth, type Construction, type Kit } from "../looks"
import { modern } from "./modern"

/** Tiles over a face on a dark `back`, which shows in the joints between them. */
const tiles = (x: Span, y: Span, z: Span, back: Span, k: Kit): Shape[] => {
    const wide = 2.5, out = [sheet(x, y, back, k.dark)]
    for (let b = y[0]; b < y[1]; b += 2)
        for (let a = x[0]; a < x[1]; a += wide) out.push(sheet([a, Math.min(a + wide - 0.5, x[1])], [b, Math.min(b + 1.5, y[1])], z, k.main))
    return out
}

const helmet = (k: Kit): Fitted => ({
    head: shape.union(
        // a shell down over the ears, plated at the brow, the crown and the jaw
        shape.union(sheet([-5, 5], [-0.5, 9.5], [-5, 5], k.strap, 1.75)).cut(sheet([-3.5, 3.5], [3, 5.5], [2.5, 7], k.main)),
        sheet([-3.5, 3.5], [3, 5.5], [2, 2.5], k.dark),
        sheet([-4, 4], [5.5, 8], [4, 5.5], k.main, 0.5),
        sheet([-3.5, 3.5], [8.5, 10], [-3.5, 3.5], k.main, 0.6),
        sheet([-3.5, -0.25], [-0.5, 2.5], [4, 5.5], k.main, 0.4), sheet([0.25, 3.5], [-0.5, 2.5], [4, 5.5], k.main, 0.4),
        sheet([-5.5, 5.5], [2, 5.5], [-2, 2], k.main, 0.4),
        // a visor of smoked glass
        sheet([-3.5, 3.5], [3, 5.5], [3.5, 4], k.trim),
    ),
})

const vest = (k: Kit): Fitted => ({
    chest: shape.union(
        sheet([-4.5, 4.5], [0, 8], [-2.5, 2.5], k.strap, 0.3),
        ...tiles([-3.5, 3.5], [1, 7], [2.5, 4], [2.5, 3.5], k), ...tiles([-3.5, 3.5], [1, 7], [-4, -2.5], [-3.5, -2.5], k),
        sheet([-4, -2.5], [6.5, 8.5], [-3, 3], k.dark, 0.2), sheet([2.5, 4], [6.5, 8.5], [-3, 3], k.dark, 0.2),
        // side plates, and a collar
        sheet([-5, 5], [1, 5], [-1.75, 1.75], k.main, 0.3),
        sheet([-3.5, 3.5], [7.5, 9], [-3, 3], k.strap, 0.4),
    ),
    hips: shape.union(
        sheet([-4.5, 4.5], [0, 4], [-2.5, 2.5], k.strap), sheet([-4.5, 4.5], [2.5, 4], [-3, 3], k.dark),
        sheet([-2, 2], [0, 2.25], [2.5, 3.5], k.main, 0.3),
        sheet([-5, -4], [0.5, 2.25], [-2, 2], k.main, 0.2), sheet([4, 5], [0.5, 2.25], [-2, 2], k.main, 0.2),
    ),
    upperArm: round(4, sheet([-2, 2.5], [-4.5, 0.75], [-2.5, 2.5], k.strap, 0.4), sheet([-1.5, 3.5], [-1.25, 1.25], [-3, 3], k.main, 0.7), sheet([2, 3], [-3.5, -1.75], [-2, 2], k.main, 0.3)),
    forearm: round(3.5, sheet([-1.5, 2], [-3.5, 0.5], [-2, 2], k.strap), sheet([1.5, 3], [-3, 0], [-1.5, 1.5], k.main, 0.3)),
})

const trousers = (k: Kit): Fitted => ({
    thigh: round(4, sheet([-2, 2.5], [-6, 0], [-2.5, 2.5], k.strap), sheet([-1.5, 2], [-4.5, -0.75], [2, 3.5], k.main, 0.4), sheet([2, 3.25], [-4, -1], [-1.5, 1.5], k.main, 0.3), sheet([-2, 2.75], [-5, -4.5], [-2.75, 2.75], k.dark)),
    shin: round(3.5, sheet([-1.5, 2], [-4, 0.5], [-2, 2], k.strap), sheet([-1.5, 2.5], [-1.5, 1.5], [1.5, 3.5], k.main, 0.6), sheet([-1.5, 2.25], [-0.5, 0], [-2.5, 2], k.dark)),
})

const boots = (k: Kit): Fitted => ({
    shin: shape.union(
        round(3.5, sheet([-1.5, 2.5], [-5, -1.5], [-2.5, 2.5], k.dark, 0.2), sheet([-1, 2], [-4.5, -1.5], [2, 3.5], k.main, 0.4)),
        sheet([-1.5, 2.5], [-5.5, -4.5], [-2.5, 4], k.dark, 0.4), sheet([-1, 2], [-5.25, -4.25], [2.5, 4.25], k.main, 0.3),
        sheet([-1.5, 2.5], [-6, -5.5], [-2.5, 4.25], k.strap),
    ),
})

const gloves = (k: Kit): Fitted => ({
    forearm: round(3.5, sheet([-2, 2.5], [-4, -2.5], [-2.5, 2.5], k.dark, 0.2), sheet([2, 3], [-4, -2.5], [-1.5, 1.5], k.main, 0.2)),
    hand: shape.union(sheet([-2.5, 2.5], [-2.5, 0.5], [-2.5, 2.5], k.dark, 0.3), sheet([2, 3], [-1, 0.5], [-2, 2], k.main, 0.3), ...[-2, -0.5, 1].map(z => sheet([2, 3], [-2.25, -1.25], [z, z + 1], k.main))),
})

const smoked = art.of("obsidian", { base: ["#14181c", "#222a30", "#34404a", "#566874"] })
/** Cloth gone dark, so the tiles read against it. */
const slate = art.of("wool", { base: ["#1d2126", "#2b3138", "#3b434c", "#4c5661"], pattern: { blotch: 0.3 } })

export const ceramic: Construction = {
    made: "modern",
    named: "",
    kit: (m, gem) => ({ ...modern.kit(m, gem), main: smooth(m), strap: slate, trim: smoked, under: slate }),
    pieces: {
        head: { name: "helmet", fitted: helmet },
        chest: { name: "vest", fitted: vest },
        legs: { name: "trousers", fitted: trousers },
        feet: { name: "boots", fitted: boots },
        hands: { name: "gloves", fitted: gloves },
    },
}
