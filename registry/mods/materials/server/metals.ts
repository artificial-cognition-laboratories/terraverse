// Metals (sprint 203): each an ingot and nine nuggets of it, smelted from its ore, or an alloy melted together in a
// crucible by its real proportions, an ingot out for each in. What they're like to make things of is the matter
// table's (content.materials); how they look, art.of.
import { fired, rawClay } from "./clay"

const metal = (matter: string, base: readonly string[]) => art.material({ matter: matter, base: [...base], metal: 0.85, rough: 0.35, pattern: { blotch: 0.2 } })

/** Every metal, by its ingot's name: what it's called and how it looks. */
const METALS = {
    copper: { name: "Copper", look: art.of("copper") },
    tin: { name: "Tin", look: metal("tin", ["#5e6062", "#84868a", "#a8abae", "#c8cacc", "#e2e4e4"]) },
    bronze: { name: "Bronze", look: art.of("bronze") },
    zinc: { name: "Zinc", look: metal("zinc", ["#4a5058", "#6a727c", "#8c949e", "#acb4bc", "#ccd2d8"]) },
    brass: { name: "Brass", look: art.of("brass") },
    iron: { name: "Iron", look: art.of("iron") },
    cast_iron: { name: "Cast iron", look: art.of("cast_iron") },
    steel: { name: "Steel", look: art.of("steel") },
    chromium: { name: "Chromium", look: metal("chromium", ["#3c444c", "#64707a", "#94a0aa", "#c0cad2", "#eaf0f4"]) },
    nickel: { name: "Nickel", look: metal("nickel", ["#4c4a40", "#6e6c5e", "#94917f", "#b6b3a0", "#d8d5c4"]) },
    stainless_steel: { name: "Stainless steel", look: art.of("stainless_steel") },
    lead: { name: "Lead", look: art.of("lead") },
    silver: { name: "Silver", look: art.of("silver") },
    gold: { name: "Gold", look: art.of("gold") },
    platinum: { name: "Platinum", look: art.of("platinum") },
    tungsten: { name: "Tungsten", look: art.of("tungsten") },
    tungsten_carbide: { name: "Tungsten carbide", look: art.of("tungsten_carbide") },
    // (no way to make these yet: titanium wants chlorine and magnesium, aluminium a great deal of electricity)
    titanium: { name: "Titanium", look: art.of("titanium") },
    aluminium: { name: "Aluminium", look: art.of("aluminium") },
} as const
type Metal = keyof typeof METALS
const ingot = (m: Metal) => `materials:${m}_ingot` as ItemName

/** A cast bar: wide at its foot, its top narrower, as it slid from its mould. */
const bar = (m: ArtMaterial) => shape.union(
    shape.box({ at: [8, 1, 8], size: [14, 2, 7], material: m }),
    shape.box({ at: [8, 3, 8], size: [12, 2, 5], material: m }),
)
/** A knob of it, as it ran and set. */
const lump = (m: ArtMaterial) => shape.blend(1.2,
    shape.sphere({ at: [6.8, 7, 8], r: 3.4, material: m }),
    shape.sphere({ at: [10, 8.4, 8.6], r: 2.6, material: m }),
    shape.sphere({ at: [8.4, 5.4, 9.4], r: 2.4, material: m }),
)

for (const [id, m] of Object.entries(METALS) as [Metal, (typeof METALS)[Metal]][]) {
    const nugget = `materials:${id}_nugget` as const
    content.items.create(ingot(id), { description: `${m.name} ingot`, shape: bar(m.look), icon: art.icon(bar(m.look), { view: "iso" }), tags: ["ingot"] })
    content.items.create(nugget, { description: `${m.name} nugget`, shape: lump(m.look), tags: ["nugget"] })
    content.recipes.create({ makes: nugget, count: 9, from: [ingot(id)] })
    content.recipes.create({ makes: ingot(id), pattern: ["nnn", "nnn", "nnn"], key: { n: nugget } })
}

// ── smelting ───────────────────────────────────────────────────────────────────────
// Each metal's ores, as the world places them (`core:iron_ore`) and as older worlds have them (`core:ore_iron`)
const ORES: Partial<Record<Metal, readonly BlockName[]>> = {
    copper: ["core:copper_ore", "core:ore_copper", "core:native_copper"],
    tin: ["core:tin_ore", "core:ore_tin"],
    zinc: ["core:zinc_ore"],
    iron: ["core:iron_ore", "core:ore_iron", "core:magnetite_ore", "core:ore_magnetite", "core:bog_iron"],
    lead: ["core:lead_ore", "core:ore_lead"],
    silver: ["core:silver_ore"],
    gold: ["core:gold_ore", "core:ore_gold", "core:gold_placer"],
    platinum: ["core:platinum_placer"],
}
for (const [id, ores] of Object.entries(ORES) as [Metal, readonly BlockName[]][])
    for (const ore of ores) content.recipes.fire({ from: ore, makes: ingot(id), seconds: 10, at: "furnace" })

// ── alloys ─────────────────────────────────────────────────────────────────────────
const STAVES = 20 // (its round wall, close enough to melt into one)
/** A small deep pot of clay, its foot narrow and its mouth wide, `filled` with what's to be melted. */
function crucible(clay: ArtMaterial, filled?: ArtMaterial) {
    const staves = Array.from({ length: STAVES }, (_, k) => {
        const x = Math.cos((k / STAVES) * 2 * Math.PI), z = Math.sin((k / STAVES) * 2 * Math.PI)
        return shape.capsule({ from: [8 + 3 * x, 2, 8 + 3 * z], to: [8 + 5 * x, 12, 8 + 5 * z], r: 1.1, material: clay })
    })
    return shape.union(
        shape.blend(1, ...staves),
        shape.cylinder({ at: [8, 1.6, 8], r: 3.6, h: 1.6, axis: "y", material: clay }),
        ...(filled ? [shape.cylinder({ at: [8, 9, 8], r: 4.2, h: 4, axis: "y", material: filled })] : []),
    )
}
const pot = (name: ItemName, description: string, s: Shape) => content.items.create(name, { description: description, shape: s, icon: art.icon(s, { view: "iso" }) })
pot("materials:crucible_unfired", "Crucible (unfired)", crucible(rawClay))
pot("materials:crucible", "Crucible", crucible(fired))
content.recipes.create({ makes: "materials:crucible_unfired", pattern: ["c c", "c c", "ccc"], key: { c: "materials:clay_lump" } })
content.recipes.fire({ from: "materials:crucible_unfired", makes: "materials:crucible", seconds: 10, at: "kiln" })

const CHARCOAL = "materials:charcoal" as ItemName
/** What's melted together, how many ingots it pours, and how long it's in the furnace (s). The crucible's used up. */
const CHARGES: Partial<Record<Metal, { of: readonly (readonly [ItemName | BlockName, number])[]; pours: number; seconds: number }>> = {
    bronze: { of: [[ingot("copper"), 7], [ingot("tin"), 1]], pours: 8, seconds: 40 },
    brass: { of: [[ingot("copper"), 4], [ingot("zinc"), 2]], pours: 6, seconds: 30 },
    cast_iron: { of: [[ingot("iron"), 4], [CHARCOAL, 2]], pours: 4, seconds: 30 },
    steel: { of: [[ingot("iron"), 4], [CHARCOAL, 1]], pours: 4, seconds: 60 },
    chromium: { of: [["core:chromite_ore", 2], [CHARCOAL, 2]], pours: 2, seconds: 40 },
    nickel: { of: [["core:nickel_ore", 2], [CHARCOAL, 1]], pours: 2, seconds: 30 },
    stainless_steel: { of: [[ingot("steel"), 5], [ingot("chromium"), 2], [ingot("nickel"), 1]], pours: 8, seconds: 80 },
    tungsten: { of: [["core:tungsten_ore", 2], [CHARCOAL, 2]], pours: 2, seconds: 80 },
    tungsten_carbide: { of: [[ingot("tungsten"), 4], [CHARCOAL, 1]], pours: 4, seconds: 80 },
}
for (const [id, c] of Object.entries(CHARGES) as [Metal, NonNullable<(typeof CHARGES)[Metal]>][]) {
    const charge = `materials:${id}_charge` as ItemName
    pot(charge, `${METALS[id].name} charge (unmelted)`, crucible(fired, METALS[id].look))
    content.recipes.create({ makes: charge, from: ["materials:crucible", ...c.of.flatMap(([what, n]) => Array<ItemName | BlockName>(n).fill(what))] })
    content.recipes.fire({ from: charge, makes: ingot(id), count: c.pours, seconds: c.seconds, at: "furnace" })
}
