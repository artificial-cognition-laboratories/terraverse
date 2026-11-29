// How the tools' materials look. Each is a substance (what it weighs and how it breaks) with
// a ramp of colours, darkest first, taken near the game's own palette so the tools sit beside
// its blocks.

/** Sawn and shaved oak: a haft. Its grain runs along whatever it's made into. */
export const oak = art.material({
    matter: "wood",
    base: ["#5a3a20", "#8a5d34", "#a8743f", "#c0905a", "#d0a46c"],
    pattern: { grain: { along: "y", scale: 2.5, wobble: 0.4 } },
})

/** Knapped flint: dark, faceted, a little glassy. */
export const flint = art.material({
    matter: "silica",
    base: ["#26262c", "#3c3c45", "#55555f", "#727280", "#9a9aa6"],
    rough: 0.25,
    metal: 0.25,
    pattern: { crystals: { size: 1.6, mix: 0.9 }, blotch: 0.2 },
})

export const bronze = art.material({
    matter: "bronze",
    base: ["#4a2a14", "#7a4c22", "#a86e34", "#cf9a52", "#ecc887"],
    metal: 0.9,
    rough: 0.35,
    pattern: { blotch: 0.3 },
})

/** Rawhide lashing. TEMP(2026-11-29): wood until there's a substance for hide. */
export const hide = art.material({
    matter: "wood",
    base: ["#3a2614", "#5e4226", "#86663e", "#a4865a"],
    pattern: { grain: { along: "x", scale: 0.8, lines: 0.35 } },
})
