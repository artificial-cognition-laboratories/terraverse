// What armour's drawn in: the game's own materials (art.of), and what holds any suit together.
import type { Fitted } from "./draw"

/** A suit's materials. */
export type Kit = {
    /** What it's a suit of. */
    readonly main: ArtMaterial
    /** What's solid in it: a cap, a boss, a cuff. Its own, or the steel a gem's set in. */
    readonly solid: ArtMaterial
    /** Rivets, buckles and rims: what a suit's trimmed in. */
    readonly trim: ArtMaterial
    /** Straps, palms and soles. */
    readonly strap: ArtMaterial
    /** What's seen in a gap: the inside of a visor, of a hood. */
    readonly dark: ArtMaterial
    /** What the body is under it, where a joint opens. */
    readonly under: ArtMaterial
}

/** How armour's made, whatever it's made of: what it's called, what it's drawn in, and a piece for each slot. */
export type Construction = {
    /** The engine's name for it: what it's made of and what it stops follow (content.materials.for). */
    readonly made: ArmourConstruction
    /** In a piece's name after its material ("steel plate helm"); "" where the material says it ("leather hood"). */
    readonly named: string
    /** (`gem`: it's a gem, set in a steel suit) */
    kit(material: GearMaterialId, gem: boolean): Partial<Kit>
    readonly pieces: Readonly<Record<WearSlot, { readonly name: string; readonly fitted: (k: Kit) => Fitted }>>
}

/** Hide tanned dark. */
export const strap = art.of("leather", { base: ["#2a1b10", "#40291a", "#5a3b25", "#755034"], fleck: 0.4 })
const brass = art.of("brass", { fleck: 0.2 })
const dark = art.of("iron", { base: ["#101114", "#191b1f", "#24272c"], metal: 0.2, rough: 0.9 })
/** Undyed cloth gone grey, quilted: worn under metal. */
const padding = art.of("wool", { base: ["#24221f", "#37332e", "#4b463f", "#5f5950"] })

/** (Drawn smooth, its form in its ridges and lames: a surface's mottling hides them at this size.) */
export const smooth = (material: GearMaterialId) =>
    material === "wood" ? art.of("wood", { base: ["#4a3420", "#6e5032", "#8c6c48", "#a88862", "#c0a47e"], fleck: 0.6 }) : art.of(material, { pattern: { blotch: 0.04 }, fleck: 0.2 })

/** Brass trims it, but for what brass can't be seen on, and what comes before metal, which is tied. */
const TRIMS: Partial<Record<GearMaterialId, ArtMaterial>> = { brass: art.of("steel", { fleck: 0.2 }), gold: art.of("steel", { fleck: 0.2 }), topaz: art.of("steel", { fleck: 0.2 }), wood: strap, bone: strap }

export const kitOf = (c: Construction, material: GearMaterial): Kit => {
    const gem = material.group === "edge"
    return { main: smooth(material.id), solid: smooth(gem ? "steel" : material.id), trim: TRIMS[material.id] ?? brass, strap: strap, dark: dark, under: padding, ...c.kit(material.id, gem) }
}
