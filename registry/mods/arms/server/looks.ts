// How the arms' materials look. Each is a substance (what it weighs, and later how it breaks) with a ramp of
// colours, darkest first, kept near the game's own palette so the arms sit beside its blocks and tools.

/** Blued steel: a slide, a barrel, a receiver. Cooler than the tools' forged iron. */
export const steel = art.material({
    matter: "steel",
    base: ["#1e1f22", "#2b2d31", "#3a3c41", "#4d5056", "#666970"],
    metal: 0.8,
    rough: 0.4,
    pattern: { blotch: 0.15 },
})

/** Phosphated steel, matt black: a frame, a magazine, a scope. */
export const blackSteel = art.material({
    matter: "steel",
    base: ["#18181a", "#222225", "#2d2d31", "#3b3b40"],
    metal: 0.45,
    rough: 0.6,
})

/** Oiled walnut: a stock, a forend. Its grain runs along each part. */
export const walnut = art.material({
    matter: "wood",
    base: ["#3b2416", "#56351f", "#6e4529", "#875737", "#9c6a45"],
    pattern: { grain: { along: "x", scale: 2, wobble: 0.3 } },
})

/** A moulded grip and furniture. TEMP(2026-12-09): rubber until there's a substance for a hard plastic. */
export const polymer = art.material({
    matter: "rubber",
    base: ["#1c1d1c", "#262826", "#313331", "#3e403d"],
    rough: 0.8,
    pattern: { blotch: 0.1 },
})

/** A grenade's painted steel body. */
export const olive = art.material({
    matter: "steel",
    base: ["#2a2e1e", "#3a3f28", "#4b5233", "#5e6640", "#737c4f"],
    metal: 0.3,
    rough: 0.6,
})

/** A cartridge's case. TEMP(2026-12-09): copper until there's a substance for brass. */
export const brass = art.material({
    matter: "copper",
    base: ["#5e4317", "#80602a", "#a3803c", "#c4a253", "#ddc070"],
    metal: 0.9,
    rough: 0.3,
})

/** A bullet's lead. */
export const lead = art.material({
    matter: "lead",
    base: ["#2f3033", "#45464b", "#5c5d63", "#74757c"],
    metal: 0.6,
    rough: 0.5,
})

/** A shotgun shell's hull. TEMP(2026-12-09): rubber until there's a substance for a hard plastic. */
export const hull = art.material({
    matter: "rubber",
    base: ["#4d1712", "#6b2219", "#8a2f22", "#a6402f"],
    rough: 0.7,
})

/** A detonator's firing button. */
export const red = art.material({
    matter: "rubber",
    base: ["#5a1410", "#7d1d16", "#a3281e", "#c43a2c"],
    rough: 0.6,
})

/** A water gun's moulded body. TEMP(2026-12-19): rubber until there's a substance for a hard plastic. */
export const toyBlue = art.material({
    matter: "rubber",
    base: ["#123a6b", "#1b5194", "#2a6cbd", "#4a8ddb", "#74adec"],
    rough: 0.5,
})

/** Its pump and trim. */
export const toyOrange = art.material({
    matter: "rubber",
    base: ["#7a2e08", "#a8430f", "#d65d18", "#f07d2e", "#ffa057"],
    rough: 0.5,
})

/** Its clear tank, with the water in it. */
export const tankWater = art.material({
    matter: "glass",
    base: ["#3d7fa8", "#5aa1c9", "#82c3e3", "#b5e2f5"],
    rough: 0.2,
})

/** A lava thrower's tank lining, seen through its window: the melt inside. */
export const melt = art.material({
    matter: "basalt",
    base: ["#7a1a04", "#c23a08", "#f06a12", "#ffa23a", "#ffd27a"],
    glow: true,
    pattern: { blotch: 0.6 },
})

/** Its fired-clay jacket, keeping the heat in. TEMP(2026-12-19): silica until there's a ceramic. */
export const ceramic = art.material({
    matter: "silica",
    base: ["#4a3f36", "#62544a", "#7b6c60", "#958677"],
    rough: 0.9,
    pattern: { blotch: 0.3 },
})
