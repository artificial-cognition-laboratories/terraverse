// Textiles (sprint 201): what's made of linen. Rugs and curtains in each of the eight dyed linens
// (@terraverse/materials), a bedroll and a straw mattress to sleep on before there's a bed. Curtains are drawn aside
// with F (an `opens` twin), as shutters are.

const box = (at: ShapeVec, size: ShapeVec, material: ArtMaterial) => shape.box({ at: at, size: size, material: material })

/** The dyed linens, as materials:linen_<colour> is: each colour's ramp, darkest first. */
export const COLOURS = {
    red: ["#6e2a24", "#86352c", "#9c4135", "#ad4d3f"],
    orange: ["#9a5226", "#b0622e", "#c27238", "#cf8042"],
    yellow: ["#a8862e", "#bc9a38", "#cbaa44", "#d6b850"],
    green: ["#4a6230", "#56703a", "#627e44", "#6e8a4e"],
    blue: ["#2e4468", "#365078", "#405c86", "#4a6892"],
    purple: ["#4e2e5c", "#5a386a", "#664278", "#724c84"],
    brown: ["#5a3a24", "#68442a", "#764e32", "#82583a"],
    black: ["#26221e", "#2e2a25", "#36312b", "#3e3831"],
} as const satisfies Record<string, readonly string[]>

const rail = art.material({ matter: "iron", base: ["#232222", "#323130", "#43413e"], metal: 0.7, rough: 0.45 })

for (const [colour, ramp] of Object.entries(COLOURS)) {
    const Colour = colour[0]!.toUpperCase() + colour.slice(1)
    const cloth = art.material({ matter: "cellulose", base: [...ramp], pattern: { blotch: 0.15 } })
    const border = art.material({ matter: "cellulose", base: ramp.map(c => c).reverse() })
    const linen = `materials:linen_${colour}` as ItemName

    /** A rug: a sixteenth thick on the floor, a border round it. Walked over. */
    content.blocks.create(`furniture:${colour}_rug`, {
        matter: "cellulose", description: `${Colour} rug`, solid: false,
        shape: shape.union(box([8, 0.5, 8], [12, 1, 12], cloth), box([8, 0.5, 8], [15, 1, 15], border)),
    })
    content.recipes.create({ makes: `furniture:${colour}_rug`, count: 3, pattern: ["ll"], key: { l: linen } })

    /** Curtains: two drops of cloth hung in folds from an iron rail at the top; used, drawn aside to the sides. */
    const drop = (x: number, w: number) => Array.from({ length: Math.round(w / 2) }, (_, k) =>
        box([x - w / 2 + 1 + k * 2, 7.5, k % 2 ? 1.5 : 2], [2, 15, 1], cloth))
    content.blocks.create(`furniture:${colour}_curtains`, {
        matter: "cellulose", description: `${Colour} curtains`, solid: false,
        shape: shape.union(box([8, 15.5, 1], [16, 1, 1], rail), ...drop(4, 8), ...drop(12, 8)),
        opens: shape.union(box([8, 15.5, 1], [16, 1, 1], rail), ...drop(2, 4), ...drop(14, 4)),
    })
    content.recipes.create({ makes: `furniture:${colour}_curtains`, pattern: ["s", "l", "l"], key: { s: "core:stick", l: linen } })
}

const undyed = art.material({ matter: "cellulose", base: ["#b9b09a", "#cfc6ae", "#e0d8c2", "#ebe5d2"], pattern: { blotch: 0.2 } })
const strap = art.material({ matter: "cellulose", base: ["#4a3a28", "#5a4632"] })
const straw = art.material({ matter: "cellulose", base: ["#a8863e", "#bc9a4a", "#ccaa58", "#d8b866"], pattern: { grain: { along: "z", scale: 0.7, wobble: 0.6 } } })

/** A bedroll, two blocks long: linen rolled out on the ground, its head rolled up, strapped. Slept in. */
content.blocks.create("furniture:bedroll", {
    matter: "cellulose", description: "Bedroll", size: [1, 1, 2], bed: true, seat: { height: 2 }, solid: false,
    shape: shape.union(
        ...[5, 11].map(x => box([x, 2, 3], [1, 4, 4.4], strap)),
        shape.cylinder({ at: [8, 2, 3], r: 2, h: 12, axis: "x", material: undyed }),
        box([8, 0.5, 18], [12, 1, 26], undyed),
    ),
})
content.recipes.create({ makes: "furniture:bedroll", pattern: ["lll"], key: { l: "tag:linen" } })

/** A straw mattress, two blocks long: a tick of linen stuffed with straw, low on the floor. Slept in. */
const wheat = "core:wheat"
content.blocks.create("furniture:straw_mattress", {
    matter: "cellulose", description: "Straw mattress", size: [1, 1, 2], bed: true, seat: { height: 4 },
    shape: shape.union(box([8, 3.5, 5], [10, 1, 5], undyed), box([8, 1.5, 16], [15, 3, 30], straw)),
})
content.recipes.create({ makes: "furniture:straw_mattress", pattern: ["www", "lll"], key: { w: wheat, l: "tag:linen" } })
