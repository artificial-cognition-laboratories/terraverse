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

/** Forged iron: a blade, a head. Warm grey, as the game's stone leans warm. */
export const iron = art.material({
    matter: "iron",
    base: ["#302f2c", "#46453f", "#605e56", "#7d7a6f", "#9b978a"],
    metal: 0.85,
    rough: 0.35,
    pattern: { blotch: 0.2 },
})

/** Blackened iron: the collar a head's socketed in, a sword's guard and pommel. */
export const darkIron = art.material({
    matter: "iron",
    base: ["#232222", "#323130", "#43413e", "#57544f"],
    metal: 0.7,
    rough: 0.45,
})

/** Rawhide lashing. TEMP(2026-11-29): wood until there's a substance for hide. */
export const hide = art.material({
    matter: "wood",
    base: ["#3a2614", "#5e4226", "#86663e", "#a4865a"],
    pattern: { grain: { along: "x", scale: 0.8, lines: 0.35 } },
})
