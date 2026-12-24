// What Delve's armour is made of (sprint 196): each set a material, ramps darkest first near the game's palette.

/** Tanned leather. TEMP(2026-12-23): wood until there's a substance for hide (as the tools' lashing). */
export const leather = art.material({
    matter: "wood",
    base: ["#3a2414", "#5a3a20", "#7a5230", "#946a40", "#a88050"],
    pattern: { blotch: 0.3 },
})
/** Cast bronze, warm and a little green in its shadows. */
export const bronze = art.material({
    matter: "copper",
    base: ["#3a2a14", "#6a4a20", "#9a6e30", "#c49248", "#dcb068"],
    metal: 0.8,
    rough: 0.35,
    pattern: { blotch: 0.2 },
})
/** Forged iron. */
export const iron = art.material({
    matter: "iron",
    base: ["#302f2c", "#46453f", "#605e56", "#7d7a6f", "#9b978a"],
    metal: 0.85,
    rough: 0.35,
    pattern: { blotch: 0.2 },
})
/** Rivets, buckles and trim. */
export const trim = art.material({
    matter: "iron",
    base: ["#232222", "#323130", "#43413e", "#57544f"],
    metal: 0.7,
    rough: 0.45,
})
