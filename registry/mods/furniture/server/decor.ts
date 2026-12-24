// Decor (sprint 201): banners in the eight dyed linens, an antler trophy, a weapon rack, an armour stand, a coat rack, a
// stack of books and a map on a wall; and signs, on a wall or standing, in the four woods. A sign's words come later.
import { box, each } from "./kit"
import { brass, darkIron, oak, oakDark, oakUp } from "./looks"
import { COLOURS } from "./textiles"

const bone = art.material({ matter: "hydroxyapatite", base: ["#a89a80", "#bcae92", "#cec2a6", "#ddd2b8"], pattern: { blotch: 0.2 } })
const parchment = art.material({ matter: "cellulose", base: ["#b9a47a", "#d2bf93", "#e6d6ad"], pattern: { blotch: 0.3 } })
const ink = art.material({ matter: "carbon", base: ["#3a3028", "#4a3e32"] })
const sea = art.material({ matter: "cellulose", base: ["#6a8a8a", "#7a9a98"] })
const steel = art.material({ matter: "iron", base: ["#55575a", "#64676a", "#73767a", "#808488"], metal: 0.8, rough: 0.3 })

for (const [colour, ramp] of Object.entries(COLOURS)) {
    const Colour = colour[0]!.toUpperCase() + colour.slice(1)
    const cloth = art.material({ matter: "cellulose", base: [...ramp], pattern: { blotch: 0.15 } })
    const trim = art.material({ matter: "cellulose", base: ["#a8862e", "#bc9a38", "#cbaa44"] })
    /** A banner: a length of cloth hung from a pole on a wall, its foot cut in a swallowtail, a gold stripe across. */
    content.blocks.create(`furniture:${colour}_banner`, {
        matter: "cellulose", description: `${Colour} banner`, mount: "wall", solid: false,
        shape: shape.union(box([8, 15.5, 1.5], [14, 1, 1], oakUp), box([8, 11, 1.5], [10, 1, 0.8], trim),
            box([8, 8.5, 1.5], [10, 13, 0.6], cloth).cut(shape.prism({ points: [[6, 1.9], [10, 1.9], [8, 4]], depth: 2, z: 1.5, material: cloth }))),
    })
    content.recipes.create({ makes: `furniture:${colour}_banner`, pattern: ["sss", "lll", "l l"], key: { s: "core:stick", l: `materials:linen_${colour}` as ItemName } })
}

/** An antler trophy: a stag's antlers on an oak shield, on a wall. */
const tine = (from: ShapeVec, to: ShapeVec) => shape.capsule({ from: from, to: to, r: 0.6, r2: 0.3, material: bone })
content.blocks.create("furniture:antler_trophy", {
    matter: "hydroxyapatite", description: "Antler trophy", mount: "wall", solid: false,
    shape: shape.union(
        ...[-1, 1].flatMap(s => [tine([8 + s, 8, 2], [8 + 5 * s, 13, 3]), tine([8 + 5 * s, 13, 3], [8 + 6.5 * s, 14.8, 3]),
            tine([8 + 3 * s, 10.5, 2.5], [8 + 2 * s, 14, 3]), tine([8 + 4.5 * s, 12, 3], [8 + 7 * s, 12.5, 3])]),
        box([8, 7.5, 1.5], [2.5, 2, 1], bone),
        shape.prism({ points: [[4, 10], [12, 10], [12, 6], [8, 3], [4, 6]], depth: 1, z: 0.5, material: oak }),
    ),
})
content.recipes.create({ makes: "furniture:antler_trophy", pattern: ["s s", " p "], key: { s: "core:stick", p: "tag:planks" } })

/** A weapon rack: a frame against a wall, two spears and a sword stood in it. */
content.blocks.create("furniture:weapon_rack", {
    matter: "wood", description: "Weapon rack", mount: "wall",
    shape: shape.union(
        ...[4, 8].map(x => box([x, 8, 3], [0.8, 15, 0.8], oakUp)), ...[4, 8].map(x => box([x, 15.5, 3], [1.4, 1, 1], steel)),
        box([12, 7, 3], [1, 11, 0.6], steel), box([12, 2, 3], [3, 0.8, 1], brass), box([12, 0.8, 3], [0.8, 1.6, 0.8], oakDark),
        box([8, 12, 2], [14, 1.5, 2], oakDark), box([8, 1, 2], [14, 2, 3], oakDark), ...[1, 15].map(x => box([x, 7, 1], [2, 14, 2], oak)),
    ),
})
content.recipes.create({ makes: "furniture:weapon_rack", pattern: ["sss", "p p"], key: { s: "core:stick", p: "tag:planks" } })

/** An armour stand, two blocks tall: a post with shoulders, a mail shirt on it, a helm on top, on a round foot. */
content.blocks.create("furniture:armour_stand", {
    matter: "wood", description: "Armour stand", size: [1, 2, 1], solid: false,
    shape: shape.union(
        shape.sphere({ at: [8, 26, 8], r: 3, material: steel }).and(box([8, 27, 8], [8, 6, 8], steel)), box([8, 24, 8], [6.4, 1, 6.4], steel),
        box([8, 18, 8], [8, 10, 4], darkIron), box([8, 22, 8], [14, 1.5, 2], oakUp),
        box([8, 11, 8], [1.5, 22, 1.5], oakUp), shape.cylinder({ at: [8, 0.5, 8], r: 5, h: 1, axis: "y", material: oakDark }),
    ),
})
content.recipes.create({ makes: "furniture:armour_stand", pattern: ["sss", " s ", "ppp"], key: { s: "core:stick", p: "tag:planks" } })

/** A coat rack: a turned pole with pegs, a cloak hung on one. */
const cloak = art.material({ matter: "cellulose", base: ["#3a3028", "#4a3e32", "#5a4a3c"], pattern: { blotch: 0.3 } })
content.blocks.create("furniture:coat_rack", {
    matter: "wood", description: "Coat rack", solid: false,
    shape: shape.union(
        box([10.5, 10, 8], [3, 8, 2], cloak),
        ...[0, 90, 180, 270].map(a => box([10, 14, 8], [3, 0.8, 0.8], oakDark).turn([0, a, 0], [8, 14, 8])),
        shape.cylinder({ at: [8, 8, 8], r: 0.8, h: 16, axis: "y", material: oakUp }),
        ...[0, 120, 240].map(a => box([11, 0.5, 8], [6, 1, 1.2], oakDark).turn([0, a, 0], [8, 0.5, 8])),
    ),
})
content.recipes.create({ makes: "furniture:coat_rack", pattern: ["s s", " s ", "sss"], key: { s: "core:stick" } })

/** A stack of books: three lying, crossed a little, and two standing on them. */
const cover = (c: string) => art.material({ matter: "cellulose", base: [c, c] })
const pages = art.material({ matter: "cellulose", base: ["#d8ccae", "#e6dcc0"] })
content.blocks.create("furniture:book_stack", {
    matter: "cellulose", description: "Book stack", solid: false,
    shape: shape.union(
        box([6, 5, 8], [1, 4, 5], cover("#6e2a24")), box([7.2, 4.5, 8], [1, 3, 4.5], cover("#a8862e")),
        // each cover, then its pages showing a sixteenth past it at the fore-edge
        ...[0, 1, 2].flatMap(k => [box([8 + k * 0.4, 0.5 + k, 8], [7, 1, 5], cover(["#2e4468", "#4a6230", "#4e2e5c"][k]!)),
            box([9 + k * 0.4, 0.5 + k, 8], [7, 1, 4], pages)]),
    ),
})
content.recipes.create({ makes: "furniture:book_stack", from: ["materials:linen", "materials:linen", "materials:linen", "materials:thread"] })

/** A map on a wall: parchment pinned up, its coast and sea drawn. */
content.blocks.create("furniture:wall_map", {
    matter: "cellulose", description: "Wall map", mount: "wall", solid: false,
    shape: shape.union(...[[2.5, 13.5], [13.5, 13.5], [2.5, 2.5], [13.5, 2.5]].map(([x, y]) => box([x!, y!, 1], [1, 1, 1], brass)),
        box([5, 9, 0.6], [4, 5, 0.4], sea), box([11, 6, 0.6], [5, 3, 0.4], sea), box([8, 8, 0.6], [1, 7, 0.4], ink),
        box([8, 8, 0.25], [13, 13, 0.5], parchment)),
})
content.recipes.create({ makes: "furniture:wall_map", pattern: ["sss", "ldl", "sss"], key: { s: "core:stick", l: "materials:linen", d: "materials:black_dye" } })

// ── signs, their words later ───────────────────────────────────────────────────────
/** A wall sign: a board on a wall, framed. */
each({
    name: "wall_sign", describe: "wall sign", pattern: ["ppp", "ppp", " s "], count: 3, rest: { mount: "wall", solid: false },
    design: w => shape.union(box([8, 8, 1], [14, 8, 1], w.board), box([8, 8, 0.5], [16, 10, 1], w.boardDark)),
})
/** A standing sign: a board on a post. */
each({
    name: "standing_sign", describe: "standing sign", pattern: ["ppp", "psp", " s "], count: 3, rest: { solid: false },
    design: w => shape.union(box([8, 11, 8.5], [14, 7, 1], w.board), box([8, 11, 8], [16, 9, 1], w.boardDark), box([8, 3.5, 8], [1.5, 7, 1.5], w.up)),
})

