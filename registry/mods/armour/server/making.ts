// What armour's made from: a pattern for each slot, whatever the construction, `m` what it's of and `p` what's under it.
// Padding goes in the recipe (a mail shirt takes a quilted one), so there's one layer to wear and none to juggle.

const PATTERNS: Record<WearSlot, readonly string[]> = {
    head: ["mmm", "mpm"],
    chest: ["mpm", "mmm", "mmm"],
    legs: ["mmm", "mpm", "m m"],
    feet: ["mpm", "m m"],
    hands: ["mpm"],
}
/** Boots of hide or cloth have nothing under them, so nothing to tell them from the rest: they're as tall as they're wide. */
const PLAIN: Partial<Record<WearSlot, readonly string[]>> = { feet: ["m m", "m m"], hands: ["m m"] }
/** Gems set in a steel piece's scales. */
const GEMS: Record<WearSlot, number> = { head: 2, chest: 5, legs: 4, feet: 2, hands: 1 }

/** What's worn under metal: any cloth quilted for the same slot. */
export const paddedTag = (slot: WearSlot) => `padded_${slot}`

// ── what it's of, ready to work ────────────────────────────────────────────────────
type Look = (material: GearMaterialId) => ArtMaterial
const WOOD: RecipeThing = "tag:planks", BONE: RecipeThing = "fauna:bone"
const HIDES: Partial<Record<GearMaterialId, RecipeThing>> = { leather: "fauna:leather", hardened_leather: "fauna:hardened_leather", fur: "fauna:fur" }
const CLOTHS: Partial<Record<GearMaterialId, RecipeThing>> = { linen: "materials:linen", wool: "fauna:wool" }

/** Rings riveted through each other: a patch of mail, as it's sewn into any piece of it. */
const patch = (m: ArtMaterial) => shape.union(...[0, 1, 2, 3].flatMap(row => [0, 1, 2, 3].map(i => {
    const x = 2.5 + i * 3 + (row % 2) * 1.5, y = 3 + row * 3
    return shape.cylinder({ at: [x, y, 8 + (i % 2) * 0.5], r: 2, h: 1, material: m }).cut(shape.cylinder({ at: [x, y, 8], r: 1.1, h: 3, material: m }))
})))
/** Small plates, holed at the top for lacing. */
const handful = (m: ArtMaterial) => shape.union(...([[4.5, 8.5, 7.5, 12], [11.5, 8.5, 7.5, -14], [8, 6, 9, 0]] as const).map(([x, y, z, turn]) =>
    shape.prism({ points: [[-2.5, 4], [2.5, 4], [2.5, -1.5], [0, -4], [-2.5, -1.5]], depth: 1, bevel: 0.4, material: m })
        .cut(shape.cylinder({ at: [0, 2.6, 0], r: 0.6, h: 3, material: m })).turn(turn, [0, 0, 0]).move([x, y, z])))

/** What a construction's worked from, made of a material once however many pieces take it; undefined: there's no way to yet. */
export function Stock(look: Look) {
    const made = new Map<string, ItemName>()
    /** A metal, wood or bone cut small, by a tool. */
    function worked(material: GearMaterial, kind: "rings" | "scales", from: RecipeThing, tool: `tag:${string}`): RecipeThing {
        const name = `armour:${material.id}_${kind}` as ItemName
        if (!made.has(name)) {
            const drawn = (kind === "rings" ? patch : handful)(look(material.id))
            made.set(name, name)
            content.items.create(name, { description: `${material.name} ${kind}`, shape: drawn })
            content.recipes.create({ makes: name, from: [from], with: [tool] })
        }
        return name
    }
    const ingot = (m: GearMaterial) => `materials:${m.id}_ingot` as ItemName

    return (made: ArmourConstruction, m: GearMaterial): RecipeThing | undefined => {
        if (made === "padded") return CLOTHS[m.id]
        if (made === "leather") return HIDES[m.id]
        if (made === "plate") return ingot(m)
        if (made === "mail") return worked(m, "rings", ingot(m), "tag:hammer")
        if (made === "scale") return m.group === "edge" ? `materials:${m.id}` as ItemName
            : m.group === "metal" ? worked(m, "scales", ingot(m), "tag:chisel")
            : worked(m, "scales", m.id === "wood" ? WOOD : BONE, "tag:knife")
        return undefined
    }
}

/** A piece's recipe: its pattern in what it's of over what's under it, or gems set in the steel one (`onto`). */
export function recipe(makes: ItemName, made: ArmourConstruction, slot: WearSlot, piece: RecipeThing, onto: ItemName | null): void {
    if (onto) {
        content.recipes.create({ makes: makes, from: [onto, ...Array<RecipeThing>(GEMS[slot]).fill(piece)] })
        return
    }
    const under: RecipeThing | undefined = made === "mail" || made === "plate" ? `tag:${paddedTag(slot)}` : made === "scale" ? "fauna:leather" : undefined
    const pattern = under ? PATTERNS[slot] : PLAIN[slot] ?? PATTERNS[slot].map(row => row.replaceAll("p", " "))
    content.recipes.create({ makes: makes, pattern: pattern, key: under ? { m: piece, p: under } : { m: piece } })
}
