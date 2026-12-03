// How the vehicles' materials look: each a substance and a ramp of colours, darkest first.

/** Painted steel tube and panel. */
export const paint = art.material({
    matter: "steel",
    base: ["#6e2f16", "#964420", "#b85a2a", "#cc7038", "#dc8a50"],
    worn: "#8b8a86",
    rough: 0.5,
    metal: 0.2,
    pattern: { blotch: 0.25 },
})

/** The cage and the suspension: dark, worn steel. */
export const tube = art.material({
    matter: "steel",
    base: ["#24262a", "#34373c", "#474b51", "#5e636a", "#7c8289"],
    rough: 0.4,
    metal: 0.7,
    pattern: { blotch: 0.3 },
})

/** Cast and machined: an engine's block, a wheel's rim. */
export const alloy = art.material({
    matter: "aluminium",
    base: ["#55585c", "#73777b", "#92969a", "#b0b3b5", "#cfd1d0"],
    rough: 0.35,
    metal: 0.85,
    pattern: { blotch: 0.3 },
})

export const rubber = art.material({
    matter: "rubber",
    base: ["#0f0f11", "#1b1b1d", "#29292b", "#3a3938", "#504d4a", "#67625c"],
    rough: 0.95,
    pattern: { blotch: 0.4 },
})

/** A seat's cover. TEMP(2026-12-03): rubber until there's a substance for cloth. */
export const cover = art.material({
    matter: "rubber",
    base: ["#2c2620", "#40372d", "#574a3b", "#6d5e4b"],
    rough: 0.9,
    pattern: { grain: { along: "y", scale: 1.2, lines: 0.3 } },
})

export const lamp = art.material({ matter: "glass", base: ["#d8c98a", "#efe2ab", "#fbf4d0"], glow: true })

/** The second buggy's body. */
export const teal = art.material({
    matter: "steel",
    base: ["#0f2e33", "#17434a", "#205b62", "#2d757b", "#459196", "#6cadae"],
    worn: "#8b8a86",
    rough: 0.45,
    metal: 0.2,
    pattern: { blotch: 0.25 },
})

/** Its stripe and nose. */
export const cream = art.material({
    matter: "steel",
    base: ["#7d6f54", "#a08f6d", "#bfae89", "#d6c8a5", "#e8dec2"],
    worn: "#8b8a86",
    rough: 0.5,
    pattern: { blotch: 0.3 },
})

/** Springs. */
export const coil = art.material({ matter: "steel", base: ["#5c1512", "#842019", "#ab3225", "#c94f3a"], rough: 0.5, metal: 0.2 })

/** Dark openings: a grille, a floor. */
export const black = art.material({ matter: "steel", base: ["#0c0d0f", "#15171a", "#202327", "#2e3237"], rough: 0.8, pattern: { blotch: 0.3 } })

export const tail = art.material({ matter: "glass", base: ["#8e1d14", "#c8321f", "#e85a3c"], glow: true })
