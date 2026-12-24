// Lighting (sprint 201): what burns to light a home. Each is a block shining its light (0–14) on what's round it:
// candles and a candlestick, a candelabra, a lantern standing and the hanging one (main.ts), a sconce on a wall, a
// chandelier under a ceiling, a brazier, a clay oil lamp and a campfire.
// Candles are thread and spruce resin, until bees give wax and creatures tallow.
// TEMP(2026-12-24): a flame's only paint and its light for ever, as a torch's, until fire is the world's.
import { brass, darkIron, flame, glass, tallow } from "./looks"

const box = (at: ShapeVec, size: ShapeVec, material: ArtMaterial) => shape.box({ at: at, size: size, material: material })
const candle = (x: number, y: number, z: number, h = 3) => [box([x, y + h + 0.5, z], [1, 1, 1], flame), box([x, y + h / 2, z], [1, 1 * h, 1], tallow)]
const terracotta = art.material({ matter: "terracotta", base: ["#7a3e26", "#8e4a2e", "#a05838", "#ae6442"], pattern: { blotch: 0.25 } })
const stone = art.material({ matter: "granite", base: ["#4e4540", "#5e524c", "#766860", "#8c7d74"], pattern: { crystals: { size: 2, mix: 0.6 } } })
const log = art.material({ matter: "wood", base: ["#3a2a1c", "#4a3626", "#5a4430", "#6a523a"], pattern: { grain: { along: "x", scale: 1.5, wobble: 0.5 } } })
const embers = art.material({ matter: "carbon", base: ["#7a2a12", "#c4471c", "#f39a2c", "#ffd27a"], glow: true, pattern: { flicker: 0.8 } })

/** Candles: three of them, of three heights, on the floor or a table. */
content.blocks.create("furniture:candles", {
    matter: "wax", description: "Candles", light: 10, solid: false,
    shape: shape.union(...candle(6, 0, 7, 4), ...candle(9.5, 0, 9, 3), ...candle(8, 0, 5, 2)),
})
content.recipes.create({ makes: "furniture:candles", count: 2, from: ["materials:thread", "core:spruce_log"] })

/** A candlestick: a brass dish on a turned stem, its candle tall. */
content.blocks.create("furniture:candlestick", {
    matter: "copper", description: "Candlestick", light: 11, solid: false,
    shape: shape.union(...candle(8, 6, 8, 4), shape.cylinder({ at: [8, 5.5, 8], r: 2, h: 1, axis: "y", material: brass }),
        shape.cylinder({ at: [8, 3, 8], r: 0.7, h: 5, axis: "y", material: brass }), shape.cylinder({ at: [8, 0.5, 8], r: 2.5, h: 1, axis: "y", material: brass })),
})
content.recipes.create({ makes: "furniture:candlestick", pattern: ["c", "i"], key: { c: "furniture:candles", i: "materials:iron_nugget" } })

/** A candelabra: three arms of brass from one stem, a candle in each. */
content.blocks.create("furniture:candelabra", {
    matter: "copper", description: "Candelabra", light: 13, solid: false,
    shape: shape.union(...candle(8, 9, 8), ...candle(4, 8, 8), ...candle(12, 8, 8),
        box([8, 7.5, 8], [9, 1, 1], brass), ...[4, 12].map(x => box([x, 7.5, 8], [2, 1, 2], brass)),
        shape.cylinder({ at: [8, 4, 8], r: 0.7, h: 8, axis: "y", material: brass }), shape.cylinder({ at: [8, 0.5, 8], r: 3, h: 1, axis: "y", material: brass })),
})
content.recipes.create({ makes: "furniture:candelabra", pattern: ["ccc", " i "], key: { c: "furniture:candles", i: "materials:iron_ingot" } })

/** A lantern standing: an iron cap with a ring, its frame round four panes, a candle burning in it. */
content.blocks.create("furniture:lantern", {
    matter: "iron", description: "Lantern", light: 13,
    shape: shape.union(
        shape.arc({ at: [8, 10, 8], radius: 2, r: 0.5, from: 0, to: 180, depth: 1, material: darkIron }),
        box([8, 9.5, 8], [7, 1, 7], darkIron),
        ...[[5, 5], [11, 5], [5, 11], [11, 11]].map(([x, z]) => box([x!, 5, z!], [1, 8, 1], darkIron)),
        box([8, 5, 8], [6, 8, 6], glass).cut(box([8, 5, 8], [4, 7, 4], glass)),
        ...candle(8, 1, 8, 3),
        box([8, 0.5, 8], [7, 1, 7], darkIron),
    ),
})
content.recipes.create({ makes: "furniture:lantern", pattern: ["nnn", "ncn", "nnn"], key: { n: "materials:iron_nugget", c: "furniture:candles" } })

/** A wall sconce: an iron bracket out from the wall, a dish on it and its candle, a plate behind. Against a wall only. */
content.blocks.create("furniture:wall_sconce", {
    matter: "iron", description: "Wall sconce", light: 12, mount: "wall", solid: false,
    shape: shape.union(...candle(8, 9, 5, 3), box([8, 8.5, 5], [3, 1, 3], darkIron), box([8, 7.5, 2.5], [1, 1, 4], darkIron), box([8, 8, 0.5], [3, 6, 1], brass)),
})
content.recipes.create({ makes: "furniture:wall_sconce", pattern: ["c", "n"], key: { c: "furniture:candles", n: "materials:iron_ingot" } })

/** A chandelier: an iron ring on chains under a ceiling, six candles round it. Under a ceiling only. */
content.blocks.create("furniture:chandelier", {
    matter: "iron", description: "Chandelier", light: 14, mount: "ceiling", solid: false,
    shape: shape.union(
        ...[0, 60, 120, 180, 240, 300].flatMap(a => candle(8 + 5.5 * Math.cos(a * Math.PI / 180), 7, 8 + 5.5 * Math.sin(a * Math.PI / 180), 2)),
        shape.cylinder({ at: [8, 6.5, 8], r: 6.2, h: 1, axis: "y", material: darkIron }).cut(shape.cylinder({ at: [8, 6.5, 8], r: 4.8, h: 2, axis: "y", material: darkIron })),
        ...[[3, 8], [13, 8], [8, 3], [8, 13]].map(([x, z]) => shape.capsule({ from: [x!, 7, z!], to: [8, 13, 8], r: 0.4, material: darkIron })),
        box([8, 14.5, 8], [1, 3, 1], darkIron),
    ),
})
content.recipes.create({ makes: "furniture:chandelier", pattern: [" n ", "ccc", "iii"], key: { n: "materials:iron_nugget", c: "furniture:candles", i: "materials:iron_ingot" } })

/** A brazier: an iron bowl of embers on three legs. */
content.blocks.create("furniture:brazier", {
    matter: "iron", description: "Brazier", light: 13,
    shape: shape.union(
        shape.cylinder({ at: [8, 11, 8], r: 4.5, h: 1, axis: "y", material: embers }),
        shape.cylinder({ at: [8, 10, 8], r: 5.5, h: 3, axis: "y", material: darkIron }),
        ...[[4, 5], [12, 5], [8, 13]].map(([x, z]) => box([x!, 4.5, z!], [1, 9, 1], darkIron)),
    ),
})
content.recipes.create({ makes: "furniture:brazier", pattern: ["i i", "iii", "i i"], key: { i: "materials:iron_ingot" } })

/** A clay oil lamp: a fired dish with a spout, its wick burning at the spout's end. */
content.blocks.create("furniture:oil_lamp", {
    matter: "terracotta", description: "Clay oil lamp", light: 11, solid: false,
    shape: shape.union(box([11.5, 2.5, 8], [1, 1, 1], flame), box([10, 1.5, 8], [3, 1, 2], terracotta),
        shape.cylinder({ at: [7, 1, 8], r: 3, h: 2, axis: "y", material: terracotta }), box([4, 2.5, 8], [1, 1, 1], terracotta)),
})
content.recipes.create({ makes: "furniture:oil_lamp", pattern: ["t", "c"], key: { t: "materials:thread", c: "materials:fired_brick" } })

/** A campfire: logs crossed over embers in a ring of stones. */
content.blocks.create("furniture:campfire", {
    matter: "wood", description: "Campfire", light: 14, solid: false,
    shape: shape.union(
        box([8, 1, 8], [5, 1, 5], embers),
        box([8, 2, 8], [12, 2, 2], log).turn([0, 45, 0], [8, 2, 8]), box([8, 3.5, 8], [12, 2, 2], log).turn([0, -45, 0], [8, 3.5, 8]),
        ...Array.from({ length: 8 }, (_, k) => box([8 + 6 * Math.cos(k * Math.PI / 4), 1, 8 + 6 * Math.sin(k * Math.PI / 4)], [2.5, 2, 2.5], stone)),
        box([8, 5.5, 8], [1, 2, 1], flame),
    ),
})
content.recipes.create({ makes: "furniture:campfire", pattern: [" s ", "sls", "ccc"], key: { s: "core:stick", l: "tag:log", c: "materials:cobble" } })
