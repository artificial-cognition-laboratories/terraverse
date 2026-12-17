// How the magic's materials look: each a substance with a ramp of colours, darkest first.

/** Black ash wood, a staff's shaft. */
export const ashwood = art.material({
    matter: "wood",
    base: ["#1d1512", "#2a1f1a", "#3a2b22", "#4b382c"],
    pattern: { grain: { along: "y", scale: 2, wobble: 0.3 } },
})

/** Rime, clear and cold: a winter staff's crystal. TEMP(2026-12-17): glass until ice is a substance of its own (it's water's solid). */
export const rime = art.material({
    matter: "glass",
    base: ["#2f6fb8", "#4c97d8", "#7cc2ef", "#b6e4fb", "#eefaff"],
    rough: 0.1,
})

/** An ember held in iron: the fire staff's heart. */
export const ember = art.material({
    matter: "obsidian",
    base: ["#5a0e04", "#a02808", "#e0500f", "#ffa030", "#ffe8b0"],
    rough: 0.3,
})

/** Blackened, fire-scaled steel: Ashbringer's blade. */
export const ashsteel = art.material({
    matter: "steel",
    base: ["#141416", "#222226", "#34343a", "#4a4a52", "#6a6a74"],
    metal: 0.7,
    rough: 0.45,
    pattern: { blotch: 0.25 },
})

/** Pale steel gone white with frost: Rimecleaver's head. */
export const frostSteel = art.material({
    matter: "steel",
    base: ["#4a5866", "#6a7c8c", "#8ea4b6", "#b8cede", "#e4f2fa"],
    metal: 0.8,
    rough: 0.3,
})

/** Gold fittings: a guard, a pommel, a collar. */
export const gold = art.material({
    matter: "gold",
    base: ["#5a3a08", "#8a5c12", "#b8861e", "#e0b440", "#fde58a"],
    metal: 0.9,
    rough: 0.3,
})

/** A grip wrapped in dark leather. TEMP(2026-12-17): wood until there's a substance for leather. */
export const wrap = art.material({
    matter: "wood",
    base: ["#1a1210", "#2a1c16", "#3a2820"],
    pattern: { grain: { along: "x", scale: 1 } },
})

/** A storm caught in glass: a lightning staff's orb. */
export const storm = art.material({
    matter: "glass",
    base: ["#1a2a6a", "#2a4cc8", "#5a8cff", "#9cc4ff", "#e8f2ff"],
    rough: 0.1,
})
