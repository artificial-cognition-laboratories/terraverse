// Modern: plates in a carrier, hung with pouches, over plain clothes; a round helmet, its face open.
import { rivet, round, sheet, type Fitted } from "../draw"
import { smooth, type Construction, type Kit } from "../looks"

const helmet = (k: Kit): Fitted => ({
    head: shape.union(
        // straps down the cheeks to a cup at the chin
        sheet([-4.5, -4], [0, 5], [1, 2.5], k.strap), sheet([4, 4.5], [0, 5], [1, 2.5], k.strap),
        sheet([-4.5, 4.5], [-0.5, 0.5], [1, 2.5], k.strap), sheet([-1.5, 1.5], [-0.5, 1], [3.5, 4.5], k.strap, 0.2),
        sheet([-4.5, -4], [0, 1], [2, 4.5], k.strap), sheet([4, 4.5], [0, 1], [2, 4.5], k.strap),
        // the shell: low at the back and over the ears, cut high in front
        shape.union(
            sheet([-5, 5], [4.5, 9.5], [-5, 5], k.main, 2),
            sheet([-5, 5], [2.5, 6], [-5, 0.5], k.main, 0.75),
            sheet([-4.5, 4.5], [5.5, 6.5], [4.5, 5.5], k.main, 0.2),
        ),
        // rails at its sides, and a mount on its brow
        sheet([-5.5, 5.5], [5, 6], [-2.5, 2], k.dark, 0.2),
        sheet([-1, 1], [6.5, 8.5], [4.5, 5.5], k.dark, 0.2),
    ),
})

const vest = (k: Kit): Fitted => ({
    chest: shape.union(
        sheet([-4.5, 4.5], [0, 8], [-2.5, 2.5], k.strap, 0.3),
        // a plate before and one behind, cornered at the top
        sheet([-3.5, 3.5], [1.5, 7], [2, 3.5], k.main, 0.6), sheet([-3.5, 3.5], [1, 7.5], [-3.5, -2], k.main, 0.6),
        // straps over the shoulders and round the sides
        sheet([-4, -2.5], [6, 8.5], [-3, 3], k.main, 0.2), sheet([2.5, 4], [6, 8.5], [-3, 3], k.main, 0.2),
        sheet([-5, 5], [1.5, 4], [-2, 2], k.main, 0.2),
        // webbing, and three magazines in it
        ...[4.5, 5.75].map(y => sheet([-3, 3], [y, y + 0.5], [3.5, 3.75], k.dark)),
        ...[-3, -0.75, 1.5].flatMap(x => [sheet([x, x + 1.5], [0.5, 3.5], [3, 4.5], k.main, 0.2), sheet([x, x + 1.5], [2.75, 3.5], [3, 4.75], k.dark)]),
        // a radio at the shoulder
        sheet([2, 3], [5, 7], [3.5, 4.5], k.dark), sheet([2.5, 3], [7, 9], [3.5, 4], k.dark),
    ),
    hips: shape.union(
        sheet([-4.5, 4.5], [2.5, 4], [-2.5, 2.5], k.dark), sheet([-1, 1], [2.5, 4], [2.5, 3], k.trim),
        sheet([-5, -3], [1, 3.5], [-1.5, 1.5], k.main, 0.3), sheet([-3.5, -1.5], [1, 3.5], [-4, -2.5], k.main, 0.3), sheet([1.5, 3.5], [1, 3.5], [-4, -2.5], k.main, 0.3),
    ),
    upperArm: round(4, sheet([-2, 2.5], [-4.5, 0.75], [-2.5, 2.5], k.strap, 0.4), sheet([2, 3], [-3, 0.5], [-2, 2], k.main, 0.4)),
    forearm: round(3.5, sheet([-1.5, 2], [-3.5, 0.5], [-2, 2], k.strap), sheet([1.5, 2.5], [-0.75, 0.75], [-2.5, 0], k.main, 0.3)),
})

const trousers = (k: Kit): Fitted => ({
    thigh: round(4,
        sheet([-2, 2.5], [-6, 0], [-2.5, 2.5], k.strap),
        // a pocket on the outside, and a holster strapped under it
        sheet([2.5, 3.5], [-3.5, -1], [-1.5, 1.5], k.strap, 0.2), sheet([2.5, 3.75], [-1.5, -1], [-1.5, 1.5], k.main),
        sheet([-2, 2.75], [-4.5, -4], [-2.75, 2.75], k.dark)),
    shin: round(3.5, sheet([-1.5, 2], [-4, 0.5], [-2, 2], k.strap), sheet([-1.5, 2.5], [-1.5, 1.5], [1.5, 3], k.main, 0.6), sheet([-1.5, 2.25], [-0.5, 0], [-2.5, 2], k.dark)),
})

const boots = (k: Kit): Fitted => ({
    shin: shape.union(
        round(3.5, sheet([-1.5, 2.5], [-5, -2], [-2.5, 2.5], k.dark, 0.2), ...[-2.5, -3.5, -4.5].map(y => sheet([-0.75, 1.25], [y, y + 0.5], [2.5, 3], k.strap))),
        sheet([-1.5, 2.5], [-5.5, -4.5], [-2.5, 4], k.dark, 0.4),
        sheet([-1.5, 2.5], [-6, -5.5], [-2.5, 4.25], k.strap),
    ),
})

const gloves = (k: Kit): Fitted => ({
    forearm: round(3.5, sheet([-2, 2.5], [-4, -3], [-2.5, 2.5], k.dark, 0.2)),
    hand: shape.union(sheet([-2.5, 2.5], [-2.5, 0.5], [-2.5, 2.5], k.dark, 0.3), sheet([2, 3], [-1.5, -0.5], [-2, 2], k.main, 0.3), rivet(k.main, 2.5, 0, 0)),
})

/** Drab cloth over all of it, and black webbing. */
const drab = art.of("wool", { base: ["#26291f", "#383d2e", "#4c523f", "#626952"], pattern: { blotch: 0.4 } })
const black = art.of("leather", { base: ["#121315", "#1c1e21", "#292b2f", "#383b40"], fleck: 0.4 })

/** Woven fibre's worn under a cover: raw, it's as yellow as a lamp. */
const covers: Partial<Record<GearMaterialId, ArtMaterial>> = {
    aramid: art.of("aramid", { base: ["#4a3d26", "#66563a", "#827050", "#9c8a68"], pattern: { weave: { scale: 0.5, mix: 0.15 }, blotch: 0.1 }, fleck: 0.2 }),
}

export const modern: Construction = {
    made: "modern",
    named: "",
    kit: m => ({ main: covers[m] ?? smooth(m), strap: drab, dark: black, trim: black, under: drab }),
    pieces: {
        head: { name: "helmet", fitted: helmet },
        chest: { name: "vest", fitted: vest },
        legs: { name: "trousers", fitted: trousers },
        feet: { name: "boots", fitted: boots },
        hands: { name: "gloves", fitted: gloves },
    },
}
