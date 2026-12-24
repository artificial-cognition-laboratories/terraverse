// Fences, walls, panes and bars (sprint 201): blocks that join their neighbours. Each is a post (its shape) and an
// arm (`side`) reaching to the back of its block, turned toward each neighbour it joins: one of its group, a gate, or a
// whole solid block.
import { box, each } from "./kit"
import { bars, darkIron, fieldstone, glass } from "./looks"


/** A fence: a square post, capped, and two rails to the next. */
each({
    name: "fence", describe: "fence", pattern: ["psp", "psp"], count: 3,
    rest: w => ({ connects: { to: "fence", side: shape.union(box([8, 12, 3], [1.5, 2.5, 6], w.board), box([8, 6, 3], [1.5, 2.5, 6], w.board)) } }),
    design: w => shape.union(box([8, 15.5, 8], [5, 1, 5], w.up), box([8, 7.5, 8], [4, 15, 4], w.up)),
})

/** A railing: a slim post and a handrail on balusters to the next, for a stair or a gallery's edge. */
each({
    name: "railing", describe: "railing", pattern: ["sss", "psp"], count: 6,
    rest: w => ({ connects: { to: "railing", side: shape.union(box([8, 14.5, 3], [2, 1.5, 6], w.board), box([8, 7, 4], [1, 14, 1], w.up),
        box([8, 1, 3], [1.5, 1, 6], w.boardDark)) } }),
    design: w => shape.union(box([8, 15.5, 8], [3.5, 1, 3.5], w.boardDark), box([8, 7.5, 8], [2.5, 15, 2.5], w.up)),
})

/** A picket fence: low pointed pales on two rails, a garden's edge. */
each({
    name: "picket_fence", describe: "picket fence", pattern: ["s s", "psp"], count: 6,
    rest: w => ({ connects: { to: "fence", side: shape.union(box([8, 9, 3], [1, 2, 6], w.boardDark), box([8, 3, 3], [1, 2, 6], w.boardDark),
        box([8.5, 5.5, 4], [1, 11, 2], w.board)) } }),
    design: w => shape.union(shape.prism({ points: [[6.5, 11], [9.5, 11], [8, 13]], depth: 3, z: 8, material: w.board }), box([8, 5.5, 8], [3, 11, 3], w.board)),
})

/** A wattle fence: sticks woven between stakes, low and rough. */
const wattle = art.material({ matter: "wood", base: ["#5a4024", "#6e5030", "#82603a", "#946e44"], pattern: { grain: { along: "x", scale: 0.8, wobble: 0.8 } } })
const stake = art.material({ matter: "wood", base: ["#3a2a1c", "#4a3626", "#5a4430"], pattern: { grain: { along: "y", scale: 1.5 } } })
content.blocks.create("furniture:wattle_fence", {
    matter: "wood", description: "Wattle fence",
    shape: box([8, 6.5, 8], [2.5, 13, 2.5], stake),
    connects: { to: "fence", side: shape.union(...[2, 4.5, 7, 9.5].map((y, k) => box([8 + (k % 2 ? 0.5 : -0.5), y, 3], [1.5, 2, 6], wattle))) },
})
content.recipes.create({ makes: "furniture:wattle_fence", count: 3, pattern: ["sfs", "sfs"], key: { s: "core:stick", f: "core:fibre" } })

/** Walls: a broad pier, and a lower course to the next, of each stone the builder has. */
const WALLS = {
    cobble: { from: "materials:cobble", matter: "granite", look: fieldstone, describe: "Cobblestone wall" },
    mossy_cobble: { from: "materials:mossy_cobble", matter: "granite", describe: "Mossy cobblestone wall",
        look: art.material({ matter: "granite", base: ["#3e4a30", "#5e524c", "#6a6e4a", "#8c7d74"], pattern: { crystals: { size: 3, mix: 0.6 } } }) },
    brick: { from: "materials:brick", matter: "brick", describe: "Brick wall",
        look: art.material({ matter: "brick", base: ["#6a3020", "#7e3c28", "#924832", "#a0543a"], pattern: { blotch: 0.3 } }) },
    stone_brick: { from: "materials:granite_bricks", matter: "granite", describe: "Stone brick wall",
        look: art.material({ matter: "granite", base: ["#8a5e56", "#b07a70", "#b67e74", "#bc867b"], pattern: { blotch: 0.2 } }) },
    slate_brick: { from: "materials:slate_bricks", matter: "slate", describe: "Slate brick wall",
        look: art.material({ matter: "slate", base: ["#2e3236", "#3a3e44", "#464c52", "#525860"], pattern: { blotch: 0.2 } }) },
} as const
for (const [name, wl] of Object.entries(WALLS)) {
    content.blocks.create(`furniture:${name}_wall`, {
        matter: wl.matter, description: wl.describe,
        shape: shape.union(box([8, 15.5, 8], [9, 1, 9], wl.look), box([8, 7.5, 8], [8, 15, 8], wl.look)),
        connects: { to: "wall", side: box([8, 6.5, 2], [6, 13, 4], wl.look) },
    })
    content.recipes.create({ makes: `furniture:${name}_wall`, count: 6, pattern: ["ccc", "ccc"], key: { c: wl.from as BlockName } })
}

/** A pane of glass: a thin upright, and the glass to the next. */
content.blocks.create("furniture:glass_pane", {
    matter: "silica", description: "Glass pane",
    shape: box([8, 8, 8], [2, 16, 2], glass),
    connects: { to: "pane", side: box([8, 8, 3], [1, 16, 6], glass) },
})
content.recipes.create({ makes: "furniture:glass_pane", count: 16, pattern: ["ggg", "ggg"], key: { g: "materials:glass" } })

/** Iron bars: a bar, and three to the next. */
content.blocks.create("furniture:iron_bars", {
    matter: "iron", description: "Iron bars",
    shape: box([8, 8, 8], [2, 16, 2], bars),
    connects: { to: "pane", side: shape.union(box([8, 8, 1.5], [1, 16, 1], bars), box([8, 8, 4.5], [1, 16, 1], bars), box([8, 15, 3], [1, 1, 6], bars), box([8, 1, 3], [1, 1, 6], bars)) },
})
content.recipes.create({ makes: "furniture:iron_bars", count: 16, pattern: ["iii", "iii"], key: { i: "materials:iron_ingot" } })

/** An iron railing: a slim iron post, a rail and bars between to the next. */
content.blocks.create("furniture:iron_railing", {
    matter: "iron", description: "Iron railing",
    shape: shape.union(shape.sphere({ at: [8, 15, 8], r: 1, material: darkIron }), box([8, 7, 8], [1.5, 14, 1.5], darkIron)),
    connects: { to: "railing", side: shape.union(box([8, 13.5, 3], [1, 1, 6], darkIron), box([8, 1.5, 3], [1, 1, 6], darkIron),
        ...[2, 5].map(z => box([8, 7.5, z], [0.8, 12, 0.8], darkIron))) },
})
content.recipes.create({ makes: "furniture:iron_railing", count: 6, pattern: ["iii", "n n"], key: { i: "materials:iron_ingot", n: "materials:iron_nugget" } })
