// How the stations' materials look: each a substance with a ramp of colours, darkest first, near the game's own
// palette and the tools' (registry/mods/tools/server/looks.ts), so a station sits beside its blocks and what's on it.

/** Sawn oak, planed: a worktop's boards. Its grain runs the length of each. */
export const oak = art.material({
    matter: "wood",
    base: ["#5a3a20", "#8a5d34", "#a8743f", "#c0905a", "#d0a46c"],
    pattern: { grain: { along: "x", scale: 2.5, wobble: 0.4 } },
})

/** The same oak a shade darker: the board beside it, so the worktop reads as boards. */
export const oakDark = art.material({
    matter: "wood",
    base: ["#4e321b", "#7a522d", "#966738", "#ad7f4d", "#bf935f"],
    pattern: { grain: { along: "x", scale: 2.5, wobble: 0.4 } },
})

/** Oak weathered and oiled: legs and rails, darker for taking the knocks. */
export const frame = art.material({
    matter: "wood",
    base: ["#3a2614", "#553820", "#6e4a2b", "#86603a"],
    pattern: { grain: { along: "y", scale: 2, wobble: 0.3 } },
})

/** Forged iron: a hammer's head, a vice. Warm grey, as the tools' is. */
export const iron = art.material({
    matter: "iron",
    base: ["#302f2c", "#46453f", "#605e56", "#7d7a6f", "#9b978a"],
    metal: 0.85,
    rough: 0.35,
    pattern: { blotch: 0.2 },
})

/** Blackened iron: hoops and a vice's jaws. */
export const darkIron = art.material({
    matter: "iron",
    base: ["#232222", "#323130", "#43413e", "#57544f"],
    metal: 0.7,
    rough: 0.45,
})

/** A sheet of plans. TEMP(2026-12-24): wood until there's a substance for paper. */
export const paper = art.material({
    matter: "wood",
    base: ["#b9a47a", "#d2bf93", "#e6d6ad", "#f2e6c4"],
})

/** Unfired clay, daubed thick: a kiln's walls, grey-brown and lumpy. */
export const daub = art.material({
    matter: "kaolinite",
    base: ["#6a5e50", "#7a6c5c", "#8a7b69", "#988874"],
    pattern: { blotch: 0.45 },
})

/** The same clay where the fire's baked it: round a kiln's mouth, red. */
export const baked = art.material({
    matter: "terracotta",
    base: ["#7a3e26", "#8e4a2e", "#a05838", "#ae6442"],
    pattern: { blotch: 0.3 },
})

/** Rough stone laid dry: a furnace's walls. */
export const fieldstone = art.material({
    matter: "granite",
    base: ["#4e4540", "#5e524c", "#766860", "#8c7d74"],
    pattern: { crystals: { size: 3, mix: 0.6 } },
})

/** Embers in an oven's mouth, lighting themselves. */
export const embers = art.material({
    matter: "carbon",
    base: ["#7a2a12", "#c4471c", "#f39a2c", "#ffd27a"],
    glow: true,
    pattern: { flicker: 0.8 },
})

/** Soot: inside a mouth, round its flue. */
export const soot = art.material({ matter: "carbon", base: ["#141210", "#1c1916", "#24201c"] })
