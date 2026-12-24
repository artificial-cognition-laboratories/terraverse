// Workplaces that stand (sprint 201): a loom, a spinning wheel, an anvil, a chopping block, a sawhorse, a grindstone, a
// potter's wheel, a tanning rack and a cooking hearth. Each is furniture now, solid within its metre, and becomes a
// station when its process comes (AGENTS.md, Making and moving: one process table for hands and machines).
import { darkIron, frame, iron, oak, oakDark } from "./looks"

const box = (at: ShapeVec, size: ShapeVec, material: ArtMaterial) => shape.box({ at: at, size: size, material: material })
const thread = art.material({ matter: "cellulose", base: ["#b9b09a", "#cfc6ae", "#e0d8c2"] })
const stone = art.material({ matter: "sandstone", base: ["#8a7a62", "#9a8a70", "#ab9a7e", "#bcaa8c"], pattern: { blotch: 0.3 } })
const fieldstone = art.material({ matter: "granite", base: ["#4e4540", "#5e524c", "#766860", "#8c7d74"], pattern: { crystals: { size: 3, mix: 0.6 } } })
const hide = art.material({ matter: "protein", base: ["#6a4a30", "#7a583a", "#8a6644", "#9a744e"], pattern: { blotch: 0.4 } })
const bark = art.material({ matter: "wood", base: ["#3a2a1c", "#4a3626", "#5a4430", "#6a523a"], pattern: { grain: { along: "y", scale: 1.5, wobble: 0.5 } } })
const endWood = art.material({ matter: "wood", base: ["#9a7a52", "#b08e62", "#c4a274"], pattern: { blotch: 0.2 } })
const embers = art.material({ matter: "carbon", base: ["#7a2a12", "#c4471c", "#f39a2c", "#ffd27a"], glow: true, pattern: { flicker: 0.8 } })

/** A loom: a frame with its warp threads strung down it, the beam at the front, a bench before it. */
const loom = shape.union(
    ...[3, 7, 9, 13].map(x => box([x, 8, 6.5], [0.6, 10, 0.6], thread)),
    box([8, 7, 6.5], [12, 1, 1], oak),                           // the beater
    ...[1.5, 14.5].flatMap(x => [box([x, 7.5, 3], [1.5, 15, 1.5], frame), box([x, 5, 12], [1.5, 10, 1.5], frame), box([x, 10, 7.5], [1.5, 1.5, 10], frame)]),
    box([8, 14, 3], [14, 1.5, 1.5], frame), box([8, 3, 6.5], [14, 1.5, 1.5], frame), box([8, 10, 12], [14, 1.5, 2], oakDark),
)
content.blocks.create("stations:loom", { matter: "wood", description: "Loom", shape: loom })
content.recipes.create({ makes: "stations:loom", pattern: ["sss", "ttt", "p p"], key: { s: "core:stick", t: "materials:thread", p: "tag:planks" } })

/** A spinning wheel: the wheel on its upright, the spindle beside it, three legs. */
const spinning = shape.union(
    shape.cylinder({ at: [10, 10, 8], r: 5, h: 1, axis: "x", material: oak }).cut(shape.cylinder({ at: [10, 10, 8], r: 4, h: 2, axis: "x", material: oak })),
    ...[0, 45, 90, 135].map(a => box([10, 10, 8], [1, 0.6, 8], frame).turn([a, 0, 0], [10, 10, 8])),
    box([10, 4.5, 8], [1, 9, 1.5], frame), box([5, 9, 8], [1, 1, 6], darkIron), box([5, 9, 5.5], [1.5, 1.5, 2], thread),
    box([7, 3.5, 8], [10, 1.5, 3], oakDark), ...[[3, 6], [3, 10], [12, 8]].map(([x, z]) => box([x!, 1.5, z!], [1, 3, 1], frame)),
)
content.blocks.create("stations:spinning_wheel", { matter: "wood", description: "Spinning wheel", shape: spinning })
content.recipes.create({ makes: "stations:spinning_wheel", pattern: [" s ", "sps", "s s"], key: { s: "core:stick", p: "tag:planks" } })

/** An anvil: a horned iron head on a waist, set on a stump. */
const anvil = shape.union(
    box([7, 13, 8], [10, 3, 5], iron), shape.capsule({ from: [12, 13, 8], to: [14.5, 13.2, 8], r: 1.1, r2: 0.4, material: iron }),
    box([8, 10.5, 8], [5, 2, 3], darkIron), box([8, 9, 8], [8, 1, 5], darkIron),
    shape.cylinder({ at: [8, 4, 8], r: 5, h: 8, axis: "y", material: bark }), shape.cylinder({ at: [8, 8.25, 8], r: 4.6, h: 0.5, axis: "y", material: endWood }),
)
content.blocks.create("stations:anvil", { matter: "iron", description: "Anvil", shape: anvil })
content.recipes.create({ makes: "stations:anvil", pattern: ["iii", " i ", " l "], key: { i: "materials:iron_ingot", l: "tag:log" } })

/** A chopping block: a stump with an axe sunk in it. */
const chopping = shape.union(
    box([10, 12, 8], [4, 2.5, 0.8], iron), box([8, 13, 8], [1, 1, 1], iron),
    shape.capsule({ from: [8, 12.5, 8], to: [3, 15, 8], r: 0.6, material: oak }),
    shape.cylinder({ at: [8, 11.75, 8], r: 6, h: 0.5, axis: "y", material: endWood }),
    shape.cylinder({ at: [8, 6, 8], r: 6.5, h: 12, axis: "y", material: bark }),
)
content.blocks.create("stations:chopping_block", { matter: "wood", description: "Chopping block", shape: chopping })
content.recipes.create({ makes: "stations:chopping_block", pattern: ["s", "l"], key: { s: "core:stick", l: "tag:log" } })

/** A sawhorse: a beam on two pairs of splayed legs, a saw lying on it. */
const sawhorse = shape.union(
    box([8, 12.5, 9], [10, 0.5, 3], iron), box([2.5, 12.5, 9], [3, 1, 1.5], oakDark),
    box([8, 11, 8], [16, 2, 3], oak),
    ...[2, 14].flatMap(x => [box([x, 5.5, 8], [1.5, 10, 1.5], frame).turn([20, 0, 0], [x, 10, 8]), box([x, 5.5, 8], [1.5, 10, 1.5], frame).turn([-20, 0, 0], [x, 10, 8])]),
)
content.blocks.create("stations:sawhorse", { matter: "wood", description: "Sawhorse", shape: sawhorse })
content.recipes.create({ makes: "stations:sawhorse", pattern: ["ppp", "s s", "s s"], key: { p: "tag:log", s: "core:stick" } })

/** A grindstone: a stone wheel in a frame, its crank at the side, a trough of water under it. */
const grindstone = shape.union(
    box([15, 10, 8], [1, 1, 3], darkIron), box([15.5, 9, 10], [1, 3, 1], frame),
    shape.cylinder({ at: [8, 10, 8], r: 5, h: 3, axis: "x", material: stone }),
    box([8, 10, 8], [14, 1, 1], darkIron),
    ...[2, 14].flatMap(x => [box([x, 6, 4], [1.5, 12, 1.5], frame), box([x, 6, 12], [1.5, 12, 1.5], frame)]),
    box([8, 3, 8], [10, 3, 10], oakDark),
)
content.blocks.create("stations:grindstone", { matter: "sandstone", description: "Grindstone", shape: grindstone })
content.recipes.create({ makes: "stations:grindstone", pattern: ["s s", "sts", "p p"], key: { s: "core:stick", t: "tag:stone", p: "tag:planks" } })

/** A potter's wheel: a turning disc of wood on a shaft, a kick wheel below it, a seat behind. */
const clay = art.material({ matter: "kaolinite", base: ["#7a7468", "#8a8478", "#968f82"], pattern: { blotch: 0.3 } })
const potters = shape.union(
    shape.cylinder({ at: [8, 13, 9], r: 2, h: 2, axis: "y", material: clay }),
    shape.cylinder({ at: [8, 12, 9], r: 4.5, h: 1, axis: "y", material: oak }),
    shape.cylinder({ at: [8, 6.5, 9], r: 0.7, h: 11, axis: "y", material: darkIron }),
    shape.cylinder({ at: [8, 2, 9], r: 6, h: 2, axis: "y", material: oakDark }),
    box([8, 7, 2], [8, 1.5, 3], oak), ...[5, 11].map(x => box([x, 3, 2], [1, 6, 1], frame)),
)
content.blocks.create("stations:potters_wheel", { matter: "wood", description: "Potter's wheel", shape: potters })
content.recipes.create({ makes: "stations:potters_wheel", pattern: ["c", "p", "i"], key: { c: "materials:clay_lump", p: "tag:planks", i: "materials:iron_nugget" } })

/** A tanning rack: a hide stretched on a frame of poles, laced to it. */
const tanning = shape.union(
    box([8, 8, 8], [11, 11, 0.6], hide),
    ...[2, 14].map(x => box([x, 8, 8], [1.5, 16, 1.5], frame)),
    ...[2, 14].map(y => box([8, y, 8], [16, 1.5, 1.5], frame)),
)
content.blocks.create("stations:tanning_rack", { matter: "wood", description: "Tanning rack", shape: tanning })
content.recipes.create({ makes: "stations:tanning_rack", pattern: ["sss", "s s", "sss"], key: { s: "core:stick" } })

/** A cooking hearth: a raised stone hearth, embers in it, an iron spit over them on two forked posts. */
const hearth = shape.union(
    box([8, 8, 8], [15, 0.8, 0.8], darkIron),
    ...[1.5, 14.5].map(x => box([x, 6, 8], [1, 6, 1], darkIron)),
    box([8, 3.25, 8], [10, 0.5, 8], embers),
    box([8, 1.5, 8], [16, 3, 12], fieldstone).cut(box([8, 2.5, 8], [10, 2, 8], fieldstone)),
)
content.blocks.create("stations:cooking_hearth", { matter: "granite", description: "Cooking hearth", shape: hearth, light: 12 })
content.recipes.create({ makes: "stations:cooking_hearth", pattern: ["i i", "ccc"], key: { i: "materials:iron_ingot", c: "materials:cobble" } })
