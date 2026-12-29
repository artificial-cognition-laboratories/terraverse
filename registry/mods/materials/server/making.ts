// What things are made of on the way (sprint 201): thread spun from fibre and woven to linen, dyed; clay in lumps,
// shaped and fired (clay.ts); metals smelted and alloyed (metals.ts); charcoal. Each is an item drawn from its shape; what's fired
// is fired in a kiln or a furnace (@terraverse/stations), which says what burns there.

const box = (at: ShapeVec, size: ShapeVec, material: ArtMaterial) => shape.box({ at: at, size: size, material: material })
const cloth = (base: readonly string[]) => art.material({ matter: "cellulose", base: [...base], pattern: { blotch: 0.2 } })

// ── textiles ───────────────────────────────────────────────────────────────────────
const threadLook = cloth(["#c7bc9f", "#d4caae", "#e0d7bd", "#e9e1ca"])
const spool = art.material({ matter: "wood", base: ["#8a5a32", "#9a6a3e", "#a8784a"], pattern: { grain: { along: "y", scale: 1 } } })
content.items.create("materials:thread", {
    description: "Thread",
    shape: shape.union(
        shape.cylinder({ at: [8, 8, 8], r: 3, h: 6, axis: "y", material: threadLook }),
        shape.cylinder({ at: [8, 4.5, 8], r: 3.8, h: 1, axis: "y", material: spool }),
        shape.cylinder({ at: [8, 11.5, 8], r: 3.8, h: 1, axis: "y", material: spool }),
    ),
    tags: ["thread"],
})
for (const fibre of ["core:flax_fibre", "core:cotton"] as const)
    content.recipes.create({ makes: "materials:thread", from: [fibre, fibre, fibre] })

/** Linen folded in a square, in its colour: a sheet three layers thick, its fold showing. */
function folded(base: readonly string[]) {
    const c = cloth(base)
    return shape.union(box([8, 2, 8], [12, 2, 12], c), box([8, 4, 6], [12, 2, 8], c), box([8, 5.5, 5], [12, 1, 6], c))
}
const LINEN = ["#b9b09a", "#cfc6ae", "#e0d8c2", "#ebe5d2"] as const
content.items.create("materials:linen", { description: "Linen", shape: folded(LINEN), tags: ["linen"] })
content.recipes.create({ makes: "materials:linen", pattern: ["tt", "tt"], key: { t: "materials:thread" } })

/**
 * The eight dyes, each from what grows (or burns) giving that colour, as dyers have: madder's red from beetroot,
 * carrot's orange, squash's yellow, green from plant fibre, woad's blue from its kin the kale, aubergine's purple,
 * onion skins' brown, and charcoal's black. A dye's a small clay dish of it; linen with a dye is that colour.
 */
export const DYES = {
    red: { from: "core:beetroot", base: ["#6e2a24", "#86352c", "#9c4135", "#ad4d3f"] },
    orange: { from: "core:carrot", base: ["#9a5226", "#b0622e", "#c27238", "#cf8042"] },
    yellow: { from: "core:squash", base: ["#a8862e", "#bc9a38", "#cbaa44", "#d6b850"] },
    green: { from: "core:fibre", base: ["#4a6230", "#56703a", "#627e44", "#6e8a4e"] },
    blue: { from: "core:kale", base: ["#2e4468", "#365078", "#405c86", "#4a6892"] },
    purple: { from: "core:aubergine", base: ["#4e2e5c", "#5a386a", "#664278", "#724c84"] },
    brown: { from: "core:onion", base: ["#5a3a24", "#68442a", "#764e32", "#82583a"] },
    black: { from: "materials:charcoal", base: ["#26221e", "#2e2a25", "#36312b", "#3e3831"] },
} as const satisfies Record<string, { from: ItemName | BlockName | string; base: readonly string[] }>

const dish = art.material({ matter: "terracotta", base: ["#9a5a3a", "#a8664a", "#b47252"], pattern: { blotch: 0.15 } })
for (const [colour, d] of Object.entries(DYES)) {
    const Colour = colour[0]!.toUpperCase() + colour.slice(1)
    content.items.create(`materials:${colour}_dye`, {
        description: `${Colour} dye`,
        shape: shape.union(
            shape.cylinder({ at: [8, 2, 8], r: 5, h: 3, axis: "y", material: dish }),
            shape.cylinder({ at: [8, 3.2, 8], r: 4, h: 1, axis: "y", material: cloth(d.base) }),
        ),
        tags: ["dye"],
    })
    content.recipes.create({ makes: `materials:${colour}_dye`, from: [d.from as ItemName] })
    content.items.create(`materials:linen_${colour}`, { description: `Linen (${colour})`, shape: folded(d.base), tags: ["linen"] })
    content.recipes.create({ makes: `materials:linen_${colour}`, from: ["materials:linen", `materials:${colour}_dye` as ItemName] })
}

// ── charcoal and glass ───────────────────────────────────────────────────────────
const charcoalLook = art.material({ matter: "carbon", base: ["#1e1c1a", "#28251f", "#322e27", "#3c372e"], pattern: { blotch: 0.3 } })
content.items.create("materials:charcoal", {
    description: "Charcoal",
    shape: shape.union(box([7, 2.5, 8], [8, 4, 5], charcoalLook), box([10, 5, 9], [4, 2, 3], charcoalLook)),
})

// what kilns and furnaces make of these (their fuel's said where they're built: @terraverse/stations)
content.recipes.fire({ from: "tag:log", makes: "materials:charcoal", seconds: 10, at: "kiln" })
content.recipes.fire({ from: "core:sand", makes: "materials:glass", seconds: 10, at: "furnace" })
