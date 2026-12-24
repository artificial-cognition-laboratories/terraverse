// How furniture's materials look: each a substance with a ramp of colours, darkest first, near the game's own
// palette and the stations' (registry/mods/stations/server/looks.ts), so a chest sits beside the workbench.
// TEMP(2026-12-24): every wood is "wood" until assets/matter has oak, spruce and birch apart (sprint 201, phase F).

/** Sawn oak boards. Its grain runs the length of each, along x. */
export const oak = art.material({
    matter: "wood",
    base: ["#5a3a20", "#8a5d34", "#a8743f", "#c0905a", "#d0a46c"],
    pattern: { grain: { along: "x", scale: 2.5, wobble: 0.4 } },
})

/** The same oak a shade darker: the board beside it, so a face reads as boards. */
export const oakDark = art.material({
    matter: "wood",
    base: ["#4e321b", "#7a522d", "#966738", "#ad7f4d", "#bf935f"],
    pattern: { grain: { along: "x", scale: 2.5, wobble: 0.4 } },
})

/** Oak standing up: posts and stiles, grain along y. */
export const oakUp = art.material({
    matter: "wood",
    base: ["#4a301a", "#6e4a2b", "#8a5d34", "#a37040"],
    pattern: { grain: { along: "y", scale: 2, wobble: 0.3 } },
})

/** Oak running back to front: battens and ledges, grain along z. */
export const oakAcross = art.material({
    matter: "wood",
    base: ["#4a301a", "#6e4a2b", "#8a5d34", "#a37040"],
    pattern: { grain: { along: "z", scale: 2, wobble: 0.3 } },
})

/** Blackened iron: bands, hinges and latches. */
export const darkIron = art.material({
    matter: "iron",
    base: ["#232222", "#323130", "#43413e", "#57544f"],
    metal: 0.7,
    rough: 0.45,
})

/** Brass, a little tarnished: a latch's plate. */
export const brass = art.material({
    matter: "copper",
    base: ["#5a4419", "#7d6224", "#a58434", "#c9a650"],
    metal: 0.8,
    rough: 0.3,
})

/** Sheet iron, grey and a little rusted at the edges: an iron trapdoor's plate. */
export const sheetIron = art.material({
    matter: "iron",
    base: ["#3d3b37", "#4f4d47", "#605e56", "#6f6c63", "#7d7a6f"],
    metal: 0.75,
    rough: 0.4,
    pattern: { blotch: 0.25 },
})

/** Spruce, painted a faded green: shutters. */
export const paintedGreen = art.material({
    matter: "wood",
    base: ["#2f4433", "#3b5640", "#47684d", "#557a5a"],
    pattern: { grain: { along: "y", scale: 2, wobble: 0.3 } },
})

/** Window glass, faintly green: a lantern's panes. */
export const glass = art.material({
    matter: "silica",
    base: ["#7f9a98", "#a3b8bd", "#cfdde0"],
    rough: 0.1,
})

/** A candle's flame, lighting itself. */
export const flame = art.material({
    matter: "wood",
    base: ["#d9822b", "#f0b13c", "#ffe08a"],
    glow: true,
    pattern: { flicker: 0.9 },
})

/** Tallow, a candle's: creamy. */
export const tallow = art.material({
    matter: "wood",
    base: ["#c9b98f", "#ddd0a8", "#ece2c0"],
})

/** Spruce, sawn: paler and pinker than oak, a fence's rails. Grain along x, standing posts along y. */
export const spruce = art.material({
    matter: "wood",
    base: ["#6e4a2b", "#86603a", "#9a7046", "#ad8153"],
    pattern: { grain: { along: "x", scale: 2.5, wobble: 0.4 } },
})
export const spruceUp = art.material({
    matter: "wood",
    base: ["#5e3e23", "#765230", "#8a6340", "#9c7450"],
    pattern: { grain: { along: "y", scale: 2, wobble: 0.3 } },
})

/** The dark wood (jungle's), nearly black-brown. */
export const dark = art.material({
    matter: "wood",
    base: ["#33200f", "#4e321b", "#5a3a20", "#6a4628"],
    pattern: { grain: { along: "x", scale: 2.5, wobble: 0.4 } },
})
export const darkUp = art.material({
    matter: "wood",
    base: ["#2a1a0c", "#3f2915", "#4e321b", "#5c3d22"],
    pattern: { grain: { along: "y", scale: 2, wobble: 0.3 } },
})

/** Fieldstone laid dry: a wall's, granite's warm grey-pink in rough facets. */
export const fieldstone = art.material({
    matter: "granite",
    base: ["#5e524c", "#766860", "#8c7d74", "#a19188"],
    pattern: { crystals: { size: 3, mix: 0.6 } },
})

/** Wrought iron bars, black. */
export const bars = art.material({
    matter: "iron",
    base: ["#1e1d1c", "#2c2b29", "#3b3936", "#4c4945"],
    metal: 0.6,
    rough: 0.5,
})

/** Linen, undyed: a mattress's ticking, a pillow. */
export const linen = art.material({
    matter: "cellulose",
    base: ["#b9b09a", "#cfc6ae", "#e0d8c2", "#ebe5d2"],
    pattern: { blotch: 0.2 },
})

/** Linen dyed madder red: a blanket. */
export const madder = art.material({
    matter: "cellulose",
    base: ["#6e2a24", "#86352c", "#9c4135", "#ad4d3f"],
    pattern: { grain: { along: "x", scale: 1, wobble: 0.1 } },
})
