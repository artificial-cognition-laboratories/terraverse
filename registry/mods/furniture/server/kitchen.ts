// The kitchen (sprint 201): clay ware first, early as there's clay in a riverbank. Each piece is shaped from clay lumps
// in the grid, unfired (grey, soft), and fired in a kiln to the red ware it is. The rest of a kitchen: boards, pans
// on a wall, a cauldron, a keg, a wine rack, a grain sack and herbs hung to dry.
import { brass, darkIron, oak, oakDark, oakUp } from "./looks"

const box = (at: ShapeVec, size: ShapeVec, material: ArtMaterial) => shape.box({ at: at, size: size, material: material })
const raw = art.material({ matter: "kaolinite", base: ["#7a7468", "#8a8478", "#968f82", "#a29b8d"], pattern: { blotch: 0.3 } })
const fired = art.material({ matter: "terracotta", base: ["#86452c", "#9a5a3a", "#a8664a", "#b47252"], pattern: { blotch: 0.2 } })

/** A thing turned on a wheel: its profile, [y, radius] from the bottom up, each a disc a sixteenth tall, at x, z. */
function lathe(profile: readonly (readonly [number, number])[], m: ArtMaterial, x = 8, z = 8): Shape {
    return shape.union(...profile.map(([y, r]) => shape.cylinder({ at: [x, y + 0.5, z], r: r, h: 1, axis: "y", material: m })))
}
/** A profile from its radii, a sixteenth each from the bottom. */
const rings = (...r: number[]) => r.map((v, y) => [y, v] as const)

/** The ware: each its shape in clay, its pattern of lumps, and whether it's light enough to stand on a table. */
const WARE: readonly { name: string; describe: string; pattern: readonly string[]; shape: (m: ArtMaterial) => Shape }[] = [
    { name: "pot", describe: "pot", pattern: ["c c", "ccc"], shape: m => lathe(rings(3, 4, 4.5, 4.8, 5, 5, 5, 4.8, 4.5, 4.6), m) },
    { name: "jug", describe: "jug", pattern: [" c ", "c c", "ccc"], shape: m => shape.union(
        lathe(rings(2.5, 3, 3.5, 3.6, 3.5, 3.2, 2.6, 2, 1.8, 2, 2.2), m),
        shape.arc({ at: [10.6, 6, 8], radius: 2, r: 0.5, from: -80, to: 80, depth: 1, material: m })) },
    { name: "cup", describe: "cup", pattern: ["c", "c"], shape: m => lathe(rings(1.5, 2, 2, 2.1, 2.2), m) },
    { name: "bowl", describe: "bowl", pattern: ["c c", " c "], shape: m => lathe(rings(2, 3, 4, 4.6), m) },
    { name: "plate", describe: "plate", pattern: ["ccc"], shape: m => lathe(rings(4.5, 5.5), m) },
    { name: "vase", describe: "vase", pattern: [" c ", "c c", " c "], shape: m => lathe(rings(2, 2.6, 3, 3.2, 3.2, 3, 2.6, 2, 1.5, 1.3, 1.3, 1.6, 2), m) },
    { name: "storage_jar", describe: "storage jar", pattern: ["ccc", "c c", "ccc"], shape: m => lathe(rings(4, 5, 5.6, 6, 6.2, 6.2, 6.2, 6, 6, 5.6, 5, 4, 3.4, 3.4, 3.8), m) },
    { name: "flower_pot", describe: "flower pot", pattern: ["c c", "c c", " c "], shape: m => lathe(rings(3, 3.3, 3.6, 3.9, 4.2, 4.6), m) },
    { name: "amphora", describe: "amphora", pattern: ["c c", "ccc", " c "], shape: m => shape.union(
        ...[4.3, 11.7].map(x => shape.capsule({ from: [x, 9, 8], to: [x, 13, 8], r: 0.6, material: m })),
        lathe(rings(1, 1.8, 2.6, 3.4, 4, 4.4, 4.6, 4.6, 4.4, 4, 3.4, 2.6, 1.8, 1.4, 1.4, 1.8), m)) },
]

for (const w of WARE) {
    const unfired = `furniture:unfired_${w.name}` as const, made = `furniture:clay_${w.name}` as const
    content.blocks.create(unfired, { matter: "kaolinite", description: `Unfired clay ${w.describe}`, shape: w.shape(raw), solid: false })
    content.blocks.create(made, { matter: "terracotta", description: `Clay ${w.describe}`, shape: w.shape(fired), solid: false })
    content.recipes.create({ makes: unfired, pattern: w.pattern, key: { c: "materials:clay_lump" } })
    content.recipes.fire({ from: unfired, makes: made, seconds: 10, at: "kiln" })
}

// ── the rest of a kitchen ─────────────────────────────────────────────────────────
/** A cutting board: a thick board with a handle, a knife's scores on it. */
content.blocks.create("furniture:cutting_board", {
    matter: "wood", description: "Cutting board", solid: false,
    shape: shape.union(box([8, 0.75, 7], [10, 1.5, 9], oak), box([8, 0.75, 13], [3, 1.5, 3], oak).cut(box([8, 0.75, 13], [1, 2, 1], oak))),
})
content.recipes.create({ makes: "furniture:cutting_board", count: 2, pattern: ["pp"], key: { p: "materials:oak_planks" } })

/** A bread board with a loaf on it. */
const crust = art.material({ matter: "starch", base: ["#7a4a22", "#9a6230", "#b07a3e", "#c48e4e"], pattern: { blotch: 0.3 } })
content.blocks.create("furniture:bread_board", {
    matter: "wood", description: "Bread board", solid: false,
    shape: shape.union(box([8, 2.5, 8], [7, 2, 4], crust), shape.sphere({ at: [8, 3.4, 8], r: 2.3, material: crust }),
        shape.cylinder({ at: [8, 0.5, 8], r: 6, h: 1, axis: "y", material: oakDark })),
})
content.recipes.create({ makes: "furniture:bread_board", from: ["furniture:cutting_board", "core:wheat"] })

/** Pans hung from an iron rail on a wall, three sizes. Against a wall only. */
content.blocks.create("furniture:hanging_pans", {
    matter: "iron", description: "Hanging pans", mount: "wall", solid: false,
    shape: shape.union(box([8, 14, 1], [14, 1, 1], darkIron),
        ...[[4, 2.5], [8.5, 3], [12.5, 2]].flatMap(([x, r]) => [box([x!, 12, 1.5], [0.8, 3, 0.8], darkIron),
            shape.cylinder({ at: [x!, 10.5 - r!, 2], r: r!, h: 1, axis: "z", material: darkIron })])),
})
content.recipes.create({ makes: "furniture:hanging_pans", pattern: ["nnn", "i i"], key: { n: "materials:iron_nugget", i: "materials:iron_ingot" } })

/** A cauldron: a round iron pot on three feet, a bail handle over it. */
content.blocks.create("furniture:cauldron", {
    matter: "iron", description: "Cauldron", storage: { slots: 9 },
    shape: shape.union(
        shape.arc({ at: [8, 9, 8], radius: 6, r: 0.5, from: 15, to: 165, depth: 1, material: darkIron }),
        lathe(rings(3, 4, 5.5, 6.5, 7, 7.2, 7.2, 7.2, 7, 7, 7.2).map(([y, r]) => [y + 1, r] as const), darkIron),
        ...[[4, 5], [12, 5], [8, 13]].map(([x, z]) => box([x!, 0.5, z!], [1.5, 1, 1.5], darkIron)),
    ),
})
content.recipes.create({ makes: "furniture:cauldron", pattern: ["i i", "i i", "iii"], key: { i: "materials:iron_ingot" } })

/** A keg: a small barrel lying on a cradle, a brass tap at its front. */
content.blocks.create("furniture:keg", {
    matter: "wood", description: "Keg", storage: { slots: 9 },
    shape: shape.union(box([8, 6, 15.5], [1.5, 2, 1], brass),
        ...[4, 12].map(z => shape.cylinder({ at: [8, 8, z], r: 6.2, h: 1, axis: "z", material: darkIron })),
        shape.cylinder({ at: [8, 8, 8], r: 6, h: 15, axis: "z", material: oakUp }),
        ...[3, 13].map(z => box([8, 1, z], [14, 2, 2], oakDark))),
})
content.recipes.create({ makes: "furniture:keg", pattern: ["pnp", "p p", "ppp"], key: { p: "tag:planks", n: "materials:iron_nugget" } })

/** A wine rack: a lattice of boards, a bottle in some of its cells. */
const bottle = art.material({ matter: "glass", base: ["#1e3020", "#2a4028", "#365032"], rough: 0.15 })
content.blocks.create("furniture:wine_rack", {
    matter: "wood", description: "Wine rack", storage: { slots: 9 },
    shape: shape.union(
        ...[[3, 3], [8, 8], [13, 13], [3, 13], [13, 8]].map(([x, y]) => shape.cylinder({ at: [x!, y!, 9], r: 1.6, h: 12, axis: "z", material: bottle })),
        ...[0.5, 5.5, 10.5, 15.5].map(x => box([x, 8, 8], [1, 16, 16], oakUp)),
        ...[0.5, 5.5, 10.5, 15.5].map(y => box([8, y, 8], [16, 1, 16], oakDark)),
    ),
})
content.recipes.create({ makes: "furniture:wine_rack", pattern: ["p p", " p ", "p p"], key: { p: "tag:planks" } })

/** A grain sack: sackcloth slumped full of grain, its top rolled open. */
const sackcloth = art.material({ matter: "cellulose", base: ["#7a6a4c", "#8a7a58", "#9a8a66", "#a89874"], pattern: { blotch: 0.3 } })
const grain = art.material({ matter: "starch", base: ["#a8863e", "#bc9a4a", "#ccaa58"], pattern: { blotch: 0.5 } })
content.blocks.create("furniture:grain_sack", {
    matter: "cellulose", description: "Grain sack", storage: { slots: 9 },
    shape: shape.union(shape.cylinder({ at: [8, 11, 8], r: 4.5, h: 1, axis: "y", material: grain }),
        shape.cylinder({ at: [8, 10.5, 8], r: 5.3, h: 2, axis: "y", material: sackcloth }), shape.cylinder({ at: [8, 5, 8], r: 6, h: 10, axis: "y", material: sackcloth })),
})
content.recipes.create({ makes: "furniture:grain_sack", pattern: ["w w", "lwl"], key: { w: "core:wheat", l: "tag:linen" } })

/** Herbs hung to dry: bunches tied under a beam, heads down. Under a ceiling only. */
const herbs = art.material({ matter: "cellulose", base: ["#3a5228", "#4a6230", "#5a7438", "#6a8442"], pattern: { blotch: 0.5 } })
const dried = art.material({ matter: "cellulose", base: ["#6a6230", "#7a7038", "#8a8042"], pattern: { blotch: 0.5 } })
content.blocks.create("furniture:hanging_herbs", {
    matter: "cellulose", description: "Hanging herbs", mount: "ceiling", solid: false,
    shape: shape.union(box([8, 15.5, 8], [14, 1, 1], oakUp),
        ...[3, 6.5, 10, 13].flatMap((x, k) => [box([x, 14, 8], [0.6, 2, 0.6], oakUp),
            box([x, 11, 8], [1, 3, 1], k % 2 ? dried : herbs), shape.sphere({ at: [x, 8.5, 8], r: 1.6, material: k % 2 ? dried : herbs })])),
})
content.recipes.create({ makes: "furniture:hanging_herbs", from: ["core:stick", "core:fibre", "core:fibre", "core:fibre"] })
