// How the arms' materials look. Each is a substance (what it weighs, and later how it breaks) with a ramp of
// colours, darkest first, kept near the game's own palette so the arms sit beside its blocks and tools.

/** Blued steel: a slide, a barrel, a receiver. Cooler than the tools' forged iron. */
export const steel = art.material({
    matter: "steel",
    base: ["#22242a", "#30333b", "#40444d", "#545963", "#6d727c"],
    metal: 0.8,
    rough: 0.4,
    pattern: { blotch: 0.1 },
    fleck: 0.3,
})

/** Steel left bright: a bolt, a chamber, what rubs. */
export const bright = art.material({
    matter: "steel",
    base: ["#5b5e64", "#7a7e85", "#999da4", "#b6bac0", "#d2d5d9"],
    metal: 0.9,
    rough: 0.35,
    pattern: { blotch: 0.1 },
    fleck: 0.3,
})

/** Phosphate-grey steel, as wartime guns left the works. */
export const parkerized = art.material({
    matter: "steel",
    base: ["#2e302f", "#3e403f", "#4f5150", "#616462", "#777a78"],
    metal: 0.5,
    rough: 0.7,
    pattern: { blotch: 0.2 },
    fleck: 0.4,
})

/** Case-hardened iron, browned with age: a musket's lock and barrel. */
export const iron = art.material({
    matter: "iron",
    base: ["#4a4643", "#625d59", "#7d7772", "#99938d", "#b4aea8"],
    metal: 0.7,
    rough: 0.5,
    pattern: { blotch: 0.3 },
    fleck: 0.4,
})

/** Phosphated steel, matt black: a frame, a magazine, a scope. */
export const blackSteel = art.material({
    matter: "steel",
    base: ["#1b1b1e", "#27272b", "#33343a", "#43444b"],
    metal: 0.45,
    rough: 0.6,
    fleck: 0.3,
})

/** Oiled walnut: a stock, a forend. Its grain runs along each part. */
export const walnut = art.material({
    matter: "wood",
    base: ["#3b2416", "#56351f", "#6e4529", "#875737", "#9c6a45"],
    pattern: { grain: { along: "x", scale: 0.6, wobble: 0.3 } },
    fleck: 0.5,
})

/** Laminated beech or birch, redder and lighter: Russian and German stocks. */
export const beech = art.material({
    matter: "wood",
    base: ["#5a2f17", "#7a4322", "#97572f", "#b26e40", "#c78657"],
    pattern: { grain: { along: "x", scale: 0.6, wobble: 0.25 } },
    fleck: 0.5,
})

/** A moulded grip and furniture. TEMP(2026-12-09): rubber until there's a substance for a hard plastic. */
export const polymer = art.material({
    matter: "rubber",
    base: ["#1d1e1f", "#28292b", "#343537", "#424446"],
    rough: 0.8,
    pattern: { blotch: 0.1 },
    fleck: 0.3,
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

/** A bullet's copper jacket. */
export const copper = art.material({
    matter: "copper",
    base: ["#5c2f1c", "#7f432a", "#a25a3a", "#c07650", "#d89a74"],
    metal: 0.9,
    rough: 0.35,
})

/** Drab green paint, and a marked bullet's tip. */
export const green = art.material({
    matter: "copper",
    base: ["#1f3a26", "#2c5235", "#3c6b47", "#52865c"],
    metal: 0.2,
    rough: 0.6,
})

/** Desert tan: moulded furniture. TEMP(2026-12-29): rubber until there's a substance for a hard plastic. */
export const tan = art.material({
    matter: "rubber",
    base: ["#6a5a40", "#857353", "#9f8c68", "#b6a37f"],
    rough: 0.8,
    fleck: 0.3,
})

/** Olive drab moulded furniture: a sniper's stock. TEMP(2026-12-29): rubber until there's a substance for a hard plastic. */
export const drab = art.material({
    matter: "rubber",
    base: ["#2f3425", "#3e4531", "#4f573f", "#636c50"],
    rough: 0.8,
    fleck: 0.3,
})

/** Stainless steel, brushed. */
export const stainless = art.material({
    matter: "steel",
    base: ["#6a6d72", "#868a90", "#a3a7ad", "#bfc3c8", "#dadde0"],
    metal: 0.85,
    rough: 0.4,
    fleck: 0.25,
})

/** A gun's glass: a scope's lens. */
export const lens = art.material({
    matter: "glass",
    base: ["#15283c", "#22405e", "#386088", "#5f8db8"],
    rough: 0.1,
    metal: 0.4,
})

/** A dowel, a shaft: pale straight-grained wood. */
export const straw = art.material({
    matter: "wood",
    base: ["#8a6c42", "#a88755", "#c4a26b", "#dabd88"],
    pattern: { grain: { along: "x", scale: 0.6, wobble: 0.1 } },
    fleck: 0.4,
})

/** Cartridge paper, tied and greased. */
export const paper = art.material({
    matter: "cellulose",
    base: ["#8f8262", "#ab9d79", "#c5b893", "#dbd0ae"],
    rough: 1,
})

/** Goose feather. */
export const feather = art.material({
    matter: "protein",
    base: ["#8b8d90", "#abadb0", "#c8cacc", "#e2e3e4"],
    rough: 1,
})

/** Yew: heartwood orange under pale sap. A bow. */
export const yew = art.material({
    matter: "wood",
    base: ["#6e3d1b", "#8f5426", "#ad6c34", "#c78849", "#dca768"],
    pattern: { grain: { along: "y", scale: 0.7, wobble: 0.2 } },
    fleck: 0.4,
})

/** Horn, dark and polished: a bow's tips, a grip. */
export const horn = art.material({
    matter: "protein",
    base: ["#2a211b", "#3e3128", "#564438", "#725c4c"],
    rough: 0.4,
    pattern: { blotch: 0.4 },
})

/** Twisted hemp or gut: a bow's string, a sling, a lashing. */
export const cord = art.material({
    matter: "cellulose",
    base: ["#7d6b4c", "#9d8963", "#bba67d", "#d4c29c"],
    rough: 1,
})

/** Tanned leather: a wrapped grip. */
export const leather = art.material({
    matter: "protein",
    base: ["#3a2416", "#523420", "#6c462c", "#885c3b"],
    rough: 0.9,
    pattern: { blotch: 0.3 },
})
