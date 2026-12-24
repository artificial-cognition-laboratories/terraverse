// Building parts (sprint 201): what a building's made of beyond its blocks. Ladders (climbed: walked into, or Space
// held), posts, window frames, each in the four woods (kit.ts); a rope ladder, columns of three stones, scaffolding
// and balustrades.
import { box, each } from "./kit"
import { glass } from "./looks"

/** A ladder: two stiles against the wall, rungs between them every quarter. Against a wall only. */
each({
    name: "ladder", describe: "ladder", pattern: ["s s", "sps", "s s"], count: 3, rest: { mount: "wall", climbable: true, solid: false },
    design: w => shape.union(...[2, 14].map(x => box([x, 8, 1.5], [1.5, 16, 1.5], w.up)), ...[2, 6, 10, 14].map(y => box([8, y, 1.5], [11, 1, 1], w.across))),
})

/** A post: a square timber standing the height of its block, for a frame, a porch or a pergola. */
each({
    name: "post", describe: "post", pattern: ["p", "p", "p"], count: 3,
    design: w => box([8, 8, 8], [6, 16, 6], w.up),
})

/** A window frame: a frame of its wood round four panes, glazing bars between them. */
each({
    name: "window_frame", describe: "window frame", pattern: ["psp", "sgs", "psp"], key: { g: "materials:glass" },
    design: w => shape.union(
        box([8, 8, 8], [16, 1, 1.5], w.boardDark), box([8, 8, 8], [1, 16, 1.5], w.boardDark),
        ...[0.75, 15.25].map(x => box([x, 8, 8], [1.5, 16, 2], w.up)), ...[0.75, 15.25].map(y => box([8, y, 8], [16, 1.5, 2], w.board)),
        box([8, 8, 8], [14, 14, 0.6], glass),
    ),
})

/** A rope ladder: two ropes against the wall, wooden rungs knotted between. Against a wall only. */
const rope = art.material({ matter: "cellulose", base: ["#6a5a3c", "#7a6a48", "#8a7a54"], pattern: { grain: { along: "y", scale: 0.6, wobble: 0.4 } } })
const rung = art.material({ matter: "wood", base: ["#6e4a2b", "#86603a", "#9a7046"], pattern: { grain: { along: "x", scale: 2 } } })
content.blocks.create("furniture:rope_ladder", {
    matter: "cellulose", description: "Rope ladder", mount: "wall", climbable: true, solid: false,
    shape: shape.union(...[3, 13].map(x => box([x, 8, 1], [1, 16, 1], rope)), ...[2, 6, 10, 14].map(y => box([8, y, 1], [10, 1, 1.5], rung))),
})
content.recipes.create({ makes: "furniture:rope_ladder", count: 3, pattern: ["t t", "tst", "t t"], key: { t: "materials:thread", s: "core:stick" } })

/** Columns: a round shaft on a square base, under a square capital, in three stones. */
const COLUMNS = {
    stone_brick: { from: "materials:granite_bricks", matter: "granite", describe: "Stone brick column", base: ["#8a5e56", "#b07a70", "#b67e74", "#bc867b"] },
    slate: { from: "materials:slate_bricks", matter: "slate", describe: "Slate column", base: ["#2e3236", "#3a3e44", "#464c52", "#525860"] },
    sandstone: { from: "materials:sandstone_bricks", matter: "sandstone", describe: "Sandstone column", base: ["#c9a473", "#ecc794", "#f3ce9a", "#f6d6a8"] },
} as const
for (const [name, c] of Object.entries(COLUMNS)) {
    const look = art.material({ matter: c.matter, base: [...c.base], pattern: { blotch: 0.2 } })
    content.blocks.create(`furniture:${name}_column`, {
        matter: c.matter, description: c.describe,
        shape: shape.union(box([8, 15, 8], [14, 2, 14], look), box([8, 13.5, 8], [12, 1, 12], look),
            shape.cylinder({ at: [8, 8, 8], r: 5, h: 10, axis: "y", material: look }), box([8, 2.5, 8], [12, 1, 12], look), box([8, 1, 8], [14, 2, 14], look)),
    })
    content.recipes.create({ makes: `furniture:${name}_column`, count: 2, pattern: ["c", "c"], key: { c: c.from as BlockName } })
}

/** Scaffolding: a cube of poles lashed at the corners, a deck of boards at its foot. Climbed inside. */
const pole = art.material({ matter: "wood", base: ["#8a6a3a", "#a07e48", "#b49058"], pattern: { grain: { along: "y", scale: 1.5 } } })
const lashing = art.material({ matter: "cellulose", base: ["#6a5a3c", "#7a6a48"] })
content.blocks.create("furniture:scaffolding", {
    matter: "wood", description: "Scaffolding", climbable: true,
    shape: shape.union(
        ...[1, 15].flatMap(x => [1, 15].map(z => box([x, 15, z], [2, 1.5, 2], lashing))),
        ...[1, 15].flatMap(x => [1, 15].map(z => box([x, 8, z], [1.5, 16, 1.5], pole))),
        ...[1, 15].flatMap(a => [box([8, 15, a], [12, 1.5, 1.5], pole), box([a, 15, 8], [1.5, 1.5, 12], pole)]),
        box([8, 1, 8], [12, 1, 16], rung),
    ),
})
content.recipes.create({ makes: "furniture:scaffolding", count: 6, pattern: ["sts", "s s", "s s"], key: { s: "core:stick", t: "materials:thread" } })

/** Balustrades: a rail on turned balusters, joined to the next, in two stones. */
const BALUSTRADES = {
    stone: { from: "materials:granite_bricks", matter: "granite", describe: "Stone balustrade", base: ["#8a5e56", "#b07a70", "#b67e74", "#bc867b"] },
    slate: { from: "materials:slate_bricks", matter: "slate", describe: "Slate balustrade", base: ["#2e3236", "#3a3e44", "#464c52", "#525860"] },
} as const
for (const [name, b] of Object.entries(BALUSTRADES)) {
    const look = art.material({ matter: b.matter, base: [...b.base], pattern: { blotch: 0.2 } })
    const baluster = (x: number, z: number) => [box([x, 1, z], [3, 2, 3], look), box([x, 4, z], [1.6, 4, 1.6], look),
        shape.sphere({ at: [x, 7.5, z], r: 1.6, material: look }), box([x, 10.5, z], [1.6, 3, 1.6], look)]
    content.blocks.create(`furniture:${name}_balustrade`, {
        matter: b.matter, description: b.describe,
        shape: shape.union(box([8, 13, 8], [5, 2, 5], look), ...baluster(8, 8)),
        connects: { to: "balustrade", side: shape.union(box([8, 13, 3], [4, 2, 6], look), ...baluster(8, 3)) },
    })
    content.recipes.create({ makes: `furniture:${name}_balustrade`, count: 6, pattern: ["ccc", "c c"], key: { c: b.from as BlockName } })
}
