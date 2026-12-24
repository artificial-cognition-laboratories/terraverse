// Outdoors and the farm (sprint 201): a well, a trough, hay bales, a scarecrow, planter boxes in the four woods, a
// beehive, a woodpile, a hitching post, a wheelbarrow, a cart wheel and a birdhouse. Furniture for now; what works
// (a well's water, a hive's honey) comes with its system.
import { box, each } from "./kit"
import { darkIron, oak, oakDark, oakUp } from "./looks"

const stone = art.material({ matter: "granite", base: ["#4e4540", "#5e524c", "#766860", "#8c7d74"], pattern: { crystals: { size: 3, mix: 0.6 } } })
const water = art.material({ matter: "water", base: ["#2a4a66", "#345a78", "#3e6a88"], rough: 0.1 })
const hay = art.material({ matter: "cellulose", base: ["#9a7a32", "#b08e3e", "#c4a24a", "#d4b258"], pattern: { grain: { along: "z", scale: 0.6, wobble: 0.7 } } })
const twine = art.material({ matter: "cellulose", base: ["#5a4a30", "#6a5a3c"] })
const soil = art.material({ matter: "humus", base: ["#2e2218", "#3a2c1e", "#463626"], pattern: { blotch: 0.5 } })
const sack = art.material({ matter: "cellulose", base: ["#7a6a4c", "#8a7a58", "#9a8a66"], pattern: { blotch: 0.3 } })
const straw = art.material({ matter: "cellulose", base: ["#a8863e", "#bc9a4a", "#ccaa58"], pattern: { blotch: 0.5 } })
const bark = art.material({ matter: "wood", base: ["#3a2a1c", "#4a3626", "#5a4430", "#6a523a"], pattern: { grain: { along: "x", scale: 1.5, wobble: 0.5 } } })
const ends = art.material({ matter: "wood", base: ["#9a7a52", "#b08e62", "#c4a274"], pattern: { blotch: 0.3 } })
const skep = art.material({ matter: "cellulose", base: ["#8a6a2e", "#a07e38", "#b49042", "#c4a050"], pattern: { grain: { along: "y", scale: 0.5, wobble: 0.3 } } })

/** A well, two blocks tall: a ring of stone round dark water, two posts, a roof, the winch and its bucket. */
content.blocks.create("furniture:well", {
    matter: "granite", description: "Well", size: [1, 2, 1],
    shape: shape.union(
        box([8, 9.5, 8], [3, 3, 3], oakDark), box([8, 11.5, 8], [0.6, 8, 0.6], twine),
        box([8, 16, 8], [14, 1, 1], oakUp), box([15, 16, 9.5], [1, 1, 3], darkIron),
        ...[1.5, 14.5].map(x => box([x, 15.5, 8], [1.5, 15, 1.5], oakUp)),
        box([8, 25, 5], [16, 1, 8], oakDark).turn([30, 0, 0], [8, 25, 8]), box([8, 25, 11], [16, 1, 8], oak).turn([-30, 0, 0], [8, 25, 8]),
        shape.cylinder({ at: [8, 7, 8], r: 5, h: 1, axis: "y", material: water }),
        shape.cylinder({ at: [8, 4, 8], r: 7.5, h: 8, axis: "y", material: stone }).cut(shape.cylinder({ at: [8, 6, 8], r: 5.2, h: 6, axis: "y", material: stone })),
    ),
})
content.recipes.create({ makes: "furniture:well", pattern: ["ppp", "s s", "c c"], key: { p: "tag:planks", s: "core:stick", c: "materials:cobble" } })

/** A trough: a long box of boards, water in it, on two feet. */
content.blocks.create("furniture:trough", {
    matter: "wood", description: "Trough",
    shape: shape.union(box([8, 6.5, 8], [13, 1, 7], water), box([8, 4.5, 8], [15, 5, 9], oak).cut(box([8, 6, 8], [13, 4, 7], oak)),
        ...[2, 14].map(x => box([x, 1, 8], [2, 2, 10], oakDark))),
})
content.recipes.create({ makes: "furniture:trough", pattern: ["p p", "p p"], key: { p: "tag:planks" } })

/** A hay bale: straw packed in a block, tied round twice with twine. */
content.blocks.create("furniture:hay_bale", {
    matter: "cellulose", description: "Hay bale",
    shape: shape.union(...[4.5, 11.5].map(x => box([x, 8, 8], [1, 16, 16], twine)), box([8, 8, 8], [16, 16, 16], hay)),
})
content.recipes.create({ makes: "furniture:hay_bale", pattern: ["www", "www", "www"], key: { w: "core:wheat" } })

/** A scarecrow, two blocks tall: a sack head and a straw-stuffed coat on a cross of poles. */
content.blocks.create("furniture:scarecrow", {
    matter: "wood", description: "Scarecrow", size: [1, 2, 1], solid: false,
    shape: shape.union(
        shape.sphere({ at: [8, 25, 8], r: 3.2, material: sack }), box([8, 28, 8], [7, 1, 7], straw), box([8, 29, 8], [4, 2, 4], straw),
        box([8, 17, 8], [8, 9, 4], sack), box([8, 20.5, 8], [16, 2, 2], oakUp), ...[0.5, 15.5].map(x => box([x, 19.5, 8], [1, 2, 2], straw)),
        box([8, 12, 8], [1.5, 24, 1.5], oakUp),
    ),
})
content.recipes.create({ makes: "furniture:scarecrow", pattern: [" w ", "sls", " s "], key: { w: "core:wheat", s: "core:stick", l: "tag:linen" } })

/** A planter box: a box of boards full of soil, for a garden on a step or a sill. */
each({
    name: "planter_box", describe: "planter box", pattern: ["p p", "pdp"], key: { d: "core:dirt" },
    design: w => shape.union(box([8, 7.5, 8], [13, 1, 13], soil), box([8, 4, 8], [16, 8, 16], w.board).cut(box([8, 5, 8], [14, 8, 14], w.board)),
        ...[0.5, 15.5].map(x => box([x, 4, 8], [1, 8, 16], w.boardDark))),
})

/** A beehive: a straw skep on a board on a post. */
content.blocks.create("furniture:beehive", {
    matter: "cellulose", description: "Beehive",
    shape: shape.union(box([8, 9.5, 14.2], [2, 1.5, 1], twine),
        shape.sphere({ at: [8, 9, 8], r: 6, material: skep }).and(box([8, 12, 8], [16, 8, 16], skep)), box([8, 8.5, 8], [14, 1, 14], oakDark),
        box([8, 4, 8], [2, 8, 2], oakUp)),
})
content.recipes.create({ makes: "furniture:beehive", pattern: ["www", "w w", " p "], key: { w: "core:wheat", p: "tag:planks" } })

/** A woodpile: split logs stacked, their ends out. */
content.blocks.create("furniture:woodpile", {
    matter: "wood", description: "Woodpile",
    shape: shape.union(...[2.5, 7.5, 12.5].flatMap(y => [2.5, 8, 13.5].map((x, k) =>
        shape.cylinder({ at: [x, y, 8], r: 2.5, h: 16, axis: "z", material: k % 2 ? ends : bark })))),
})
content.recipes.create({ makes: "furniture:woodpile", pattern: ["ll", "ll"], key: { l: "tag:log" } })

/** A hitching post: a post with an iron ring at its top. */
content.blocks.create("furniture:hitching_post", {
    matter: "wood", description: "Hitching post",
    shape: shape.union(shape.cylinder({ at: [8, 11, 10], r: 2, h: 0.6, axis: "z", material: darkIron }).cut(shape.cylinder({ at: [8, 11, 10], r: 1.3, h: 2, axis: "z", material: darkIron })),
        box([8, 8, 8], [3, 16, 3], oakUp)),
})
content.recipes.create({ makes: "furniture:hitching_post", pattern: ["n", "s", "s"], key: { n: "materials:iron_nugget", s: "core:stick" } })

/** A wheelbarrow: a tray of boards on one wheel at the front, two handles back. */
content.blocks.create("furniture:wheelbarrow", {
    matter: "wood", description: "Wheelbarrow",
    shape: shape.union(
        shape.cylinder({ at: [8, 3, 12.5], r: 3, h: 1, axis: "x", material: oakDark }),
        box([8, 6.5, 8], [9, 4, 9], oak).cut(box([8, 7.5, 8], [7, 4, 7], oak)),
        ...[4, 12].map(x => box([x, 5.5, 5.5], [1, 1, 9], oakUp)), ...[4, 12].map(x => box([x, 2.5, 4], [1, 5, 1], oakUp)),
    ),
})
content.recipes.create({ makes: "furniture:wheelbarrow", pattern: ["p p", "ppp", " c "], key: { p: "tag:planks", c: "furniture:cart_wheel" } })

/** A cart wheel: a rim of felloes, twelve spokes and a hub, iron-tyred, leant against something. */
content.blocks.create("furniture:cart_wheel", {
    matter: "wood", description: "Cart wheel",
    shape: shape.union(
        shape.cylinder({ at: [8, 8, 8], r: 1.8, h: 3, axis: "z", material: darkIron }),
        ...Array.from({ length: 6 }, (_, k) => box([8, 8, 8], [13, 1, 1], oakUp).turn([0, 0, k * 30], [8, 8, 8])),
        shape.cylinder({ at: [8, 8, 8], r: 7.6, h: 1.6, axis: "z", material: darkIron }).cut(shape.cylinder({ at: [8, 8, 8], r: 7, h: 3, axis: "z", material: darkIron })),
        shape.cylinder({ at: [8, 8, 8], r: 7, h: 1.6, axis: "z", material: oakDark }).cut(shape.cylinder({ at: [8, 8, 8], r: 6, h: 3, axis: "z", material: oakDark })),
    ),
})
content.recipes.create({ makes: "furniture:cart_wheel", pattern: ["sps", "pip", "sps"], key: { s: "core:stick", p: "tag:planks", i: "materials:iron_ingot" } })

/** A birdhouse: a little house of boards with a round door and a perch, on a pole. */
content.blocks.create("furniture:birdhouse", {
    matter: "wood", description: "Birdhouse", solid: false,
    shape: shape.union(
        shape.cylinder({ at: [8, 10, 11], r: 1, h: 0.6, axis: "z", material: darkIron }), box([8, 8.5, 11.5], [0.6, 0.6, 1.5], oakDark),
        box([6.5, 12.5, 8], [5, 1, 7], oakDark).turn([0, 0, 35], [8, 12.5, 8]), box([9.5, 12.5, 8], [5, 1, 7], oak).turn([0, 0, -35], [8, 12.5, 8]),
        box([8, 10, 8], [6, 5, 6], oak), box([8, 3.75, 8], [1.5, 7.5, 1.5], oakUp),
    ),
})
content.recipes.create({ makes: "furniture:birdhouse", pattern: [" p ", "p p", " s "], key: { p: "tag:planks", s: "core:stick" } })
