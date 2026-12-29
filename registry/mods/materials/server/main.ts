// Building materials: what machines and buildings are made of, as against the ground's dirt
// and stone. Each says only what it is made of and how much of the block that fills (sawn
// timber is wood with air in its grain); how heavy, strong and grippy it is, and whether
// light passes through, follow from its matter (assets/matter/substances.json).
//
// Plain for now: in survival they'll be worked from raw stock (a log sawn, an ingot
// rolled), not found.

const MATERIALS = [
    { name: "flint", matter: "silica", share: 1 },        // hard and brittle: it breaks clean
    { name: "timber", matter: "wood", share: 0.4 },
    { name: "aluminium", matter: "aluminium", share: 1 },
    { name: "steel", matter: "steel", share: 1 },
    { name: "rubber", matter: "rubber", share: 1 },       // a tyre's tread: it grips
    { name: "canvas", matter: "wood", share: 0.33 },      // TEMP(2026-11-18): woven fibre, as wood until there's cellulose
    { name: "glass", matter: "glass", share: 1 },
] as const

for (const m of MATERIALS) {
    content.blocks.create(`materials:${m.name}`, {
        matter: m.matter,
        share: m.share,
        texture: `${m.name}.png`,
    })
}

// ── light ──────────────────────────────────────────────────────────────────────────────
// A torch (sprint 189): a stick of wood burning at its head. It stands on a floor, leans on nothing against a
// wall, and hangs from a ceiling, and comes off as an item when what it's on goes. Each face of its stick shows
// the part of its picture the stick covers: the flame in the top rows, the wood below.
// TEMP(2026-12-19): it burns for ever, and its flame is only paint, until a lit torch is the world's fire

const TORCH = { y: "#ffe27a", o: "#f39a2c", r: "#c4471c", w: "#8a5a32", d: "#5e3b1f", c: "#2b1d12" } as const
const torchSide = art.texture({
    palette: TORCH,
    rows: [
        "................", "................", "................", "................",
        "................", "................", ".......yy.......", ".......oy.......",
        ".......ro.......", ".......cd.......", ".......wd.......", ".......wd.......",
        ".......dw.......", ".......wd.......", ".......wd.......", ".......dd.......",
    ],
})
const torchTop = art.texture({
    palette: TORCH,
    rows: [
        "................", "................", "................", "................",
        "................", "................", "................", ".......yy.......",
        ".......yo.......", "................", "................", "................",
        "................", "................", "................", "................",
    ],
})
const torchEnd = art.texture({
    palette: TORCH,
    rows: [
        "................", "................", "................", "................",
        "................", "................", "................", ".......dw.......",
        ".......wd.......", "................", "................", "................",
        "................", "................", "................", "................",
    ],
})
const torchIcon = art.texture({
    palette: TORCH,
    rows: [
        "................", "................", "......y.........", ".....yyy.y......",
        ".....yoyy.......", "......oo........", "......rr........", "......cd........",
        "......wd........", "......wd........", "......dw........", "......wd........",
        "......wd........", "......dw........", "......wd........", "......dd........",
    ],
})

// held, it burns in the hand: a small flame, and the light it gives round its holder (placed, the block's own light)
const torchFlame = content.effects.create("materials:torch_flame", {
    life: 1,
    loop: true,
    light: { colour: "#ffe7c4", radius: 10, intensity: [[0, 1.0], [0.3, 0.9], [0.6, 1.06], [1, 1.0]], fade: 0.2 },
    emitters: [
        {
            shape: "sphere", radius: 0.04, rate: 90,
            speed: [0.05, 0.2], life: [0.25, 0.5], size: [0.03, 0.06],
            grow: [[0, 1], [0.6, 0.6], [1, 0]],
            colour: [[0, "#fff2b8"], [0.4, "#ffb03a"], [1, "#c4471c"]], emission: [[0, 2.2], [1, 0.4]], blend: "glow",
            forces: { gravity: -1.6, drag: 1.2, churn: 2, churnSize: 0.2 },
        },
    ],
})

content.blocks.create("materials:torch", {
    matter: "wood",
    share: 0.04,
    light: 13,
    solid: false,
    texture: { top: torchTop, bottom: torchEnd, sides: torchSide },
    icon: torchIcon,
    aura: torchFlame.name,
    box: {
        floor: [7, 0, 7, 9, 10, 9],
        wall: [0, 3, 7, 2, 13, 9],
        ceiling: [7, 6, 7, 9, 16, 9],
    },
})
import "./building"
import "./doors"
import "./recipes"
import "./making"
import "./clay"
import "./metals"
import "./stones"
