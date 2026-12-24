// Building blocks (sprint 197): what houses are made of beyond the ground's own stone and the forest's logs. Sawn
// planks in four woods, a log with its bark off for frames, cobble and dressed stone, fired brick, plaster for the
// infill between timbers, and two roofs: slate bricks and wooden shingles. Each is its matter, so weight and strength
// follow; every face drawn here, from code, in the game's palette (warm, low contrast; made things show their seams).

type Ramp = readonly string[]

// ── wood ─────────────────────────────────────────────────────────────────────────────
const WOODS: Readonly<Record<string, { ramp: Ramp; seam: string; description: string }>> = {
    oak_planks: { ramp: ["#a8743f", "#b5824a", "#c0905a", "#c99b63"], seam: "#7a4f2a", description: "Oak planks" },
    spruce_planks: { ramp: ["#7a4b2c", "#845333", "#8e5c39", "#976440"], seam: "#553220", description: "Spruce planks" },
    dark_planks: { ramp: ["#4e3020", "#553524", "#5c3a27", "#633f2b"], seam: "#36210f", description: "Dark planks" },
    birch_planks: { ramp: ["#d2bd8e", "#dac698", "#e1cea2", "#e8d6ad"], seam: "#a88f62", description: "Birch planks" },
}

/** Boards laid side to side, a seam every four rows, their ends staggered. */
function planks(ramp: Ramp, seam: string, seed: number) {
    const rows = Array.from({ length: 16 }, (_, y) => {
        if (y % 4 === 3) return "s".repeat(16)
        // each board's end, a different place in each course
        const end = [5, 12, 2, 9][Math.floor(y / 4)]!
        return ".".repeat(end) + "s" + ".".repeat(15 - end)
    })
    return art.texture({ palette: { s: seam }, layers: [{ grain: [...ramp], along: "x", seed: seed }, { rows: rows }] })
}

for (const [i, [name, w]] of Object.entries(WOODS).entries())
    content.blocks.create(`materials:${name}`, { matter: "wood", share: 0.9, description: w.description, texture: planks(w.ramp, w.seam, 3 + i), tags: ["planks"] })

// a log with its bark off: smooth pale wood running up it, its end ringed: what a frame's posts and beams are
const strippedSide = art.texture({ layers: [{ grain: ["#9c6d3e", "#a5764a", "#ad7f52", "#b5875a"], along: "y", seed: 21 }] })
const strippedEnd = art.texture({
    palette: { o: "#8e6236", r: "#c49a62", d: "#b08654", c: "#9c7244" },
    rows: [
        "oooooooooooooooo", "oorrrrrrrrrrrroo", "orrddddddddddrro", "ordrrrrrrrrrrdro",
        "ordrddddddddrdro", "ordrdrrrrrrdrdro", "ordrdrddddrdrdro", "ordrdrdccdrdrdro",
        "ordrdrdccdrdrdro", "ordrdrddddrdrdro", "ordrdrrrrrrdrdro", "ordrddddddddrdro",
        "ordrrrrrrrrrrdro", "orrddddddddddrro", "oorrrrrrrrrrrroo", "oooooooooooooooo",
    ],
})
content.blocks.create("materials:stripped_log", {
    matter: "wood", share: 1, description: "Stripped log", grain: true,
    texture: { top: strippedEnd, sides: strippedSide },
})

// ── stone ────────────────────────────────────────────────────────────────────────────
/** Rough stones set in mortar: rounded lumps of different sizes, mortar a step darker. */
const COBBLE_ROWS = [
    "mmmmmmmmmmmmmmmm", "m....mm......m..", "m.....m.......m.", "mm....m......mmm",
    "..mmmmmm....mm..", ".m......mmmmm...", "m........m....mm", "m........m.....m",
    "mmm....mmmm....m", "...mmmm....mmmmm", "..m......m....m.", ".m.......m.....m",
    "m.......mmm....m", "mmm...mm...mmmmm", "...mmm.......m..", "m.....m.......m.",
]
const cobble = art.texture({
    palette: { m: "#6c6a58" },
    layers: [{ noise: ["#8d8c75", "#999880", "#a4a38b"], scale: 3, seed: 31 }, { rows: COBBLE_ROWS }, { bevel: 0.08 }],
})
const mossyCobble = art.texture({
    palette: { m: "#5f6450", g: "#7e8a3e", h: "#8f9a46" },
    layers: [
        { noise: ["#8d8c75", "#999880", "#a4a38b"], scale: 3, seed: 31 },
        { rows: COBBLE_ROWS },
        { rows: [
            "................", "..........gg....", ".........ghg....", "..........g.....",
            "................", "...gg...........", "..ghhg..........", "...gg...........",
            "................", "............g...", "...........ghg..", "......g.....g...",
            ".....ghg........", "......g.........", "................", "................",
        ] },
        { bevel: 0.08 },
    ],
})
content.blocks.create("materials:cobble", { matter: "granite", share: 0.85, description: "Cobblestone", texture: cobble })
content.blocks.create("materials:mossy_cobble", { matter: "granite", share: 0.85, description: "Mossy cobblestone", texture: mossyCobble })

// dressed stone in courses: the offset joints of bricks, wider blocks
const ASHLAR = [
    "mmmmmmmmmmmmmmmm", ".......m........", ".......m........", ".......m........",
    "mmmmmmmmmmmmmmmm", "...m.......m....", "...m.......m....", "...m.......m....",
    "mmmmmmmmmmmmmmmm", ".......m........", ".......m........", ".......m........",
    "mmmmmmmmmmmmmmmm", "...m.......m....", "...m.......m....", "...m.......m....",
]
const STONES: Readonly<Record<string, { matter: string; ramp: Ramp; mortar: string; description: string }>> = {
    granite_bricks: { matter: "granite", ramp: ["#b07a70", "#b67e74", "#bc867b"], mortar: "#8a5e56", description: "Granite bricks" },
    limestone_bricks: { matter: "limestone", ramp: ["#cdc3a6", "#d2c8ab", "#d9cfb2"], mortar: "#a89d82", description: "Limestone bricks" },
    sandstone_bricks: { matter: "sandstone", ramp: ["#ecc794", "#f3ce9a", "#f6d6a8"], mortar: "#c9a473", description: "Sandstone bricks" },
}
for (const [i, [name, s]] of Object.entries(STONES).entries())
    content.blocks.create(`materials:${name}`, {
        matter: s.matter, share: 0.95, description: s.description,
        texture: art.texture({ palette: { m: s.mortar }, layers: [{ noise: [...s.ramp], scale: 6, seed: 41 + i }, { rows: ASHLAR }] }),
    })

// ── brick and plaster ────────────────────────────────────────────────────────────────
// fired clay in small courses, a half brick's offset, pale lime mortar
const brick = art.texture({
    palette: { m: "#b8ab92" },
    layers: [
        { noise: ["#9a4630", "#a54f36", "#ae583c"], scale: 4, seed: 51 },
        { rows: [
            "mmmmmmmmmmmmmmmm", "...m.......m....", "...m.......m....", "mmmmmmmmmmmmmmmm",
            ".......m.......m", ".......m.......m", "mmmmmmmmmmmmmmmm", "...m.......m....",
            "...m.......m....", "mmmmmmmmmmmmmmmm", ".......m.......m", ".......m.......m",
            "mmmmmmmmmmmmmmmm", "...m.......m....", "...m.......m....", "mmmmmmmmmmmmmmmm",
        ] },
    ],
})
content.blocks.create("materials:brick", { matter: "brick", share: 0.9, description: "Brick", texture: brick })
// lime plaster: nearly white, warm, a little uneven; the infill between a frame's timbers
content.blocks.create("materials:plaster", {
    matter: "gypsum_plaster", share: 0.9, description: "Plaster",
    texture: art.texture({ layers: [{ noise: ["#e2dac6", "#e8e0cc", "#ece5d2"], scale: 7, seed: 61 }] }),
})

// ── roofs ────────────────────────────────────────────────────────────────────────────
// slate cut into bricks laid in courses, each offset from the one under it, the joints dark
const slateBricks = art.texture({
    palette: { e: "#3c434e", j: "#454d59" },
    layers: [
        { noise: ["#525c6a", "#56606e", "#5a6472"], scale: 5, seed: 71 },
        { rows: [
            "eeeeeeeeeeeeeeee", "...j.......j....", "...j.......j....", "...j.......j....",
            "eeeeeeeeeeeeeeee", ".......j.......j", ".......j.......j", ".......j.......j",
            "eeeeeeeeeeeeeeee", "...j.......j....", "...j.......j....", "...j.......j....",
            "eeeeeeeeeeeeeeee", ".......j.......j", ".......j.......j", ".......j.......j",
        ] },
    ],
})
content.blocks.create("materials:slate_bricks", { matter: "slate", share: 0.9, description: "Slate bricks", texture: slateBricks })
// wooden shingles: short split boards in courses, grain running down them
const shingles = art.texture({
    palette: { e: "#4a2c1a", j: "#5a3721" },
    layers: [
        { grain: ["#6e4428", "#784b2c", "#825331", "#8a5a36"], along: "y", seed: 81 },
        { rows: [
            "eeeeeeeeeeeeeeee", "..j....j...j....", "..j....j...j....", "..j....j...j....",
            "eeeeeeeeeeeeeeee", "j....j...j....j.", "j....j...j....j.", "j....j...j....j.",
            "eeeeeeeeeeeeeeee", "..j....j...j....", "..j....j...j....", "..j....j...j....",
            "eeeeeeeeeeeeeeee", "j....j...j....j.", "j....j...j....j.", "j....j...j....j.",
        ] },
    ],
})
content.blocks.create("materials:shingles", { matter: "wood", share: 0.8, description: "Wooden shingles", texture: shingles })
