// Storage (sprint 201): used with F, each opens its slots beside the player's, kept with the block and spilled when
// it's broken. Eight designs in the four woods (kit.ts), and a sack, a basket and a strongbox. Every chest is tagged
// "chest", so a recipe takes any wood's.
import { box, each, part, type Wood } from "./kit"
import { brass, darkIron } from "./looks"
import { BOOKS } from "./bookish"

/** A chest: a box of boards, light and dark, its lid a little proud; iron bands at each end, a brass latch. */
each({
    name: "chest", describe: "chest", pattern: ["ppp", "p p", "ppp"], rest: { storage: { slots: 27 }, tags: ["chest"] },
    design: w => shape.union(
        box([8, 9, 14.5], [3, 3, 1], brass), box([8, 10.5, 15], [1, 2, 1], darkIron),
        ...[3, 13].map(x => box([x, 6.5, 8], [1, 13, 13.4], darkIron)),
        box([8, 1.5, 8], [14, 3, 12], w.board), box([8, 4.5, 8], [14, 3, 12], w.boardDark), box([8, 7.5, 8], [14, 3, 12], w.board),
        box([8, 10, 8], [15, 2, 13], w.boardDark), box([8, 12, 8], [14.5, 2, 12.5], w.board),
    ),
})

/** A crate: slats nailed to a frame, gaps between them. */
each({
    name: "crate", describe: "crate", pattern: ["psp", "s s", "psp"], rest: { storage: { slots: 18 } },
    design: w => {
        const edges = [1, 15].flatMap(a => [1, 15].flatMap(b => [box([a, 7, b], [2, 14, 2], w.up), box([8, a === 1 ? 1 : 13, b], [12, 2, 2], w.across),
            box([b, a === 1 ? 1 : 13, 8], [2, 2, 12], w.across)]))
        const slats = [4, 7.5, 11].flatMap(y => [box([8, y, 15], [12, 2, 1], w.board), box([8, y, 1], [12, 2, 1], w.board),
            box([15, y, 8], [1, 2, 12], w.boardDark), box([1, y, 8], [1, 2, 12], w.boardDark)])
        return shape.union(...edges, ...slats, box([8, 13.5, 8], [12, 1, 12], w.boardDark), box([8, 1.5, 8], [12, 1, 12], w.boardDark))
    },
})

/** A barrel: staves round, two iron hoops, a lid of boards. */
each({
    name: "barrel", describe: "barrel", pattern: ["p p", "p p", "ppp"], rest: { storage: { slots: 27 } },
    design: w => shape.union(
        ...[3, 13].map(y => shape.cylinder({ at: [8, y, 8], r: 7, h: 1, axis: "y", material: darkIron })),
        shape.cylinder({ at: [8, 15.5, 8], r: 5.8, h: 1, axis: "y", material: w.boardDark }),
        shape.cylinder({ at: [8, 8, 8], r: 6.5, h: 16, axis: "y", material: w.up }),
    ),
})

/** A cupboard: a cabinet of two doors, each a frame round a sunk panel, a brass knob each. */
function doors(w: Wood, y: number, h: number) {
    return [...[7.25, 8.75].map(x => box([x, y, 15.5], [1, 1, 1], brass)),
        ...[4.25, 11.75].map(x => box([x, y, 15], [5, h - 3, 1], w.boardDark)),
        ...[4.25, 11.75].map(x => box([x, y, 14.5], [7, h, 1], w.up))]
}
each({
    name: "cupboard", describe: "cupboard", pattern: ["ppp", "psp", "ppp"], rest: { storage: { slots: 18 } },
    design: w => shape.union(...doors(w, 8, 12), box([8, 15, 8], [16, 2, 15], w.boardDark), box([8, 8, 7.5], [15, 12, 13], w.board),
        box([8, 1, 8], [16, 2, 15], w.boardDark)),
})

/** A wardrobe, two blocks tall: a carcass on a plinth, a cornice, two tall doors. Made from its wood's chest. */
each({
    name: "wardrobe", describe: "wardrobe", pattern: ["ppp", "pcp", "ppp"], key: w => ({ c: `furniture:${w.id}_chest` as BlockName }),
    rest: { size: [1, 2, 1], storage: { slots: 54 } },
    design: w => shape.union(...doors(w, 16, 27), box([8, 1, 8], [16, 2, 15], w.boardDark), box([8, 16, 7.5], [15, 28, 13], w.board),
        box([8, 31, 8], [16, 2, 15], w.boardDark)),
})

/** A bookshelf: a carcass of three shelves, each full of books of every colour. */
each({
    name: "bookshelf", describe: "bookshelf", pattern: ["ppp", "sss", "ppp"], rest: { storage: { slots: 9 } },
    design: w => shape.union(
        ...[1.5, 6.5, 11.5].flatMap((y, row) => BOOKS(y, row)),
        ...[1, 15].map(x => box([x, 8, 8], [2, 16, 16], w.up)),
        ...[0.5, 5.5, 10.5, 15.5].map(y => box([8, y, 8], [12, 1, 16], w.board)),
        box([8, 8, 0.5], [12, 16, 1], w.boardDark),
    ),
})

/** A wall shelf: a board on two iron brackets, its back to the wall. Against a wall only. */
each({
    name: "wall_shelf", describe: "wall shelf", pattern: ["ppp"], count: 2, rest: { mount: "wall", storage: { slots: 9 } },
    design: w => shape.union(box([8, 9.5, 3.5], [16, 1, 7], w.board),
        ...[2.5, 13.5].flatMap(x => [box([x, 7, 0.5], [1, 4, 1], darkIron), box([x, 8.5, 3], [1, 1, 5], darkIron)])),
})

/** A dresser: a chest of three wide drawers, two pulls each, on short feet. */
each({
    name: "dresser", describe: "dresser", pattern: ["psp", "ppp", "ppp"], rest: { storage: { slots: 27 } },
    design: w => shape.union(
        ...[3.5, 7.5, 11.5].flatMap(y => [4.5, 11.5].map(x => box([x, y, 15.5], [2, 1, 1], brass))),
        ...[5.5, 9.5].map(y => box([8, y, 15.5], [14, 1, 1], w.boardDark)),
        part.top(w, { y: 14, h: 1, boards: 2 }),
        box([8, 7.5, 8], [15, 11, 15], w.board),
        part.legs(w.up, { h: 2, t: 2, inset: 0.5 }),
    ),
})

// ── not of a wood ────────────────────────────────────────────────────────────────
const sackcloth = art.material({ matter: "cellulose", base: ["#7a6a4c", "#8a7a58", "#9a8a66", "#a89874"], pattern: { blotch: 0.3 } })
const twine = art.material({ matter: "cellulose", base: ["#5a4a30", "#6a5a3c"] })

/** A sack: linen stuffed full, tied at its neck. */
content.blocks.create("furniture:sack", {
    matter: "cellulose", description: "Sack", storage: { slots: 9 },
    shape: shape.union(box([8, 12.5, 8], [3, 1, 3], twine), shape.sphere({ at: [8, 6, 8], r: 5.9, material: sackcloth }),
        box([8, 12, 8], [4, 3, 4], sackcloth), box([8, 14.5, 8], [5, 2, 5], sackcloth)),
})
content.recipes.create({ makes: "furniture:sack", pattern: ["l l", "l l", "lll"], key: { l: "tag:linen" } })

/** A wicker basket: woven sticks, a handle over it. */
const wicker = art.material({ matter: "wood", base: ["#6a4a28", "#8a6438", "#a07a48", "#b48c58"], pattern: { grain: { along: "y", scale: 0.8, wobble: 0.8 } } })
content.blocks.create("furniture:wicker_basket", {
    matter: "wood", description: "Wicker basket", storage: { slots: 9 },
    shape: shape.union(
        shape.arc({ at: [8, 7, 8], radius: 5, r: 0.6, from: 0, to: 180, depth: 1, material: wicker }),
        shape.cylinder({ at: [8, 3.5, 8], r: 5.5, h: 7, axis: "y", material: wicker }).cut(shape.cylinder({ at: [8, 5, 8], r: 4.5, h: 7, axis: "y", material: wicker })),
    ),
})
content.recipes.create({ makes: "furniture:wicker_basket", pattern: ["s s", "sss"], key: { s: "core:stick" } })

/** An iron-bound strongbox: a small chest banded all over in iron, a lock at its front. */
const strongOak = art.material({ matter: "wood", base: ["#3a2614", "#553820", "#6e4a2b", "#86603a"], pattern: { grain: { along: "x", scale: 2 } } })
content.blocks.create("furniture:strongbox", {
    matter: "wood", description: "Iron-bound strongbox", storage: { slots: 18 },
    shape: shape.union(
        box([8, 6, 13], [2, 3, 1], brass),
        ...[3, 8, 13].map(x => box([x, 5, 8.5], [1, 10, 10], darkIron)),
        box([8, 9.5, 8.5], [12, 1, 10], darkIron),
        box([8, 4.5, 8.5], [12, 9, 9], strongOak),
    ),
})
content.recipes.create({ makes: "furniture:strongbox", pattern: ["iii", "ici", "iii"], key: { i: "materials:iron_ingot", c: "tag:chest" } })

