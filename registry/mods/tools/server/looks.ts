// How the tools' parts look: the game's own materials (art.of), as every mod has them, and the two only tools want.

/** What a tool's drawn in: its haft, its head's body, the edge or face that does the work, and what joins them. */
export type Kit = {
    readonly haft: ArtMaterial
    readonly body: ArtMaterial
    readonly edge: ArtMaterial
    readonly join: ArtMaterial
    /** Knapped and lashed on, not forged and socketed. */
    readonly rough: boolean
}

/** Sawn and shaved oak: a haft. Its grain runs along whatever it's made into. */
const oak = art.of("wood")

/** Rawhide lashing. */
const rawhide = art.of("leather", {
    base: ["#3a2614", "#5e4226", "#86663e", "#a4865a"],
    pattern: { grain: { along: "x", scale: 0.8, lines: 0.35 } },
})

/** Blackened iron: the collar a head's socketed in, a sword's guard and pommel. */
const darkIron = art.of("iron", { base: ["#232222", "#323130", "#43413e", "#57544f"], metal: 0.7, rough: 0.45 })

const ROUGH = new Set(["wood", "bone", "stone", "glass"])

/** A tool of a material: an edge (a gem, carbide) is set in a steel one. */
export function kitOf(material: GearMaterial): Kit {
    const rough = ROUGH.has(material.group)
    const look = art.of(material.id)
    return {
        haft: oak,
        body: material.group === "edge" ? art.of("steel") : look,
        edge: look,
        join: rough ? rawhide : darkIron,
        rough: rough,
    }
}
