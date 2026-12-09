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
