// What's knapped and cut (sprint 203): shards struck off flint and obsidian, and the gems, each freed from the rock it
// grew in and cut, to be set as an edge.
export {}

/** A flake struck off: thin, pointed, one side curved. */
const flake = (m: ArtMaterial) => shape.prism({ points: [[3, 3], [7.5, 1.5], [12, 5], [13, 11], [10, 14.5], [5.5, 10]], depth: 2, bevel: 0.9, material: m })
/** How each gem's cut, by how it grows and what suits it: its outline, and how far its facets slope in. */
const CUTS = {
    brilliant: { points: [[4.6, 13], [11.4, 13], [14.4, 9.6], [8, 1.8], [1.6, 9.6]], depth: 6, bevel: 2.2 },
    cushion: { points: [[4.6, 13.6], [11.4, 13.6], [13.8, 11], [13.8, 5], [11.4, 2.4], [4.6, 2.4], [2.2, 5], [2.2, 11]], depth: 5.6, bevel: 2.4 },
    oval: { points: [[8, 14], [11, 13], [13, 10.6], [13.6, 8], [13, 5.4], [11, 3], [8, 2], [5, 3], [3, 5.4], [2.4, 8], [3, 10.6], [5, 13]], depth: 6, bevel: 2.6 },
    step: { points: [[5.2, 14.4], [10.8, 14.4], [12.6, 12.6], [12.6, 3.4], [10.8, 1.6], [5.2, 1.6], [3.4, 3.4], [3.4, 12.6]], depth: 5, bevel: 1.9 },
    hexagon: { points: [[8, 14.4], [13.6, 11.2], [13.6, 4.8], [8, 1.6], [2.4, 4.8], [2.4, 11.2]], depth: 6, bevel: 2.4 },
    pear: { points: [[8, 15], [10.6, 11], [12.8, 7.4], [12.4, 4], [10, 1.8], [6, 1.8], [3.6, 4], [3.2, 7.4], [5.4, 11]], depth: 5.6, bevel: 2.3 },
} as const

const SHARDS = { flint: ["core:chalk_flint", "core:ore_flint"], obsidian: ["core:obsidian"] } as const satisfies Partial<Record<GearMaterialId, readonly BlockName[]>>
for (const [id, rocks] of Object.entries(SHARDS) as [keyof typeof SHARDS, readonly BlockName[]][]) {
    const shard = `materials:${id}_shard` as const
    content.items.create(shard, { description: `${content.materials.get(id).name} shard`, shape: flake(art.of(id)), tags: ["shard"] })
    for (const rock of rocks) content.recipes.create({ makes: shard, count: 4, from: [rock] })
}

/** Each gem: how it's cut, and the rocks it's found in. */
const GEMS = {
    diamond: { cut: "brilliant", from: ["core:diamond_ore"] },
    ruby: { cut: "cushion", from: ["core:ruby_marble"] },
    sapphire: { cut: "oval", from: ["core:sapphire_gneiss"] },
    emerald: { cut: "step", from: ["core:emerald_schist"] },
    garnet: { cut: "hexagon", from: ["core:garnet_gneiss", "core:garnet_schist"] },
    topaz: { cut: "pear", from: ["core:topaz_pegmatite"] },
} as const satisfies Partial<Record<GearMaterialId, { cut: keyof typeof CUTS; from: readonly BlockName[] }>>
for (const [id, gem] of Object.entries(GEMS) as [keyof typeof GEMS, (typeof GEMS)[keyof typeof GEMS]][]) {
    content.items.create(`materials:${id}`, { description: content.materials.get(id).name, shape: shape.prism({ ...CUTS[gem.cut], material: art.of(id) }), tags: ["gem"] })
    for (const rock of gem.from) content.recipes.create({ makes: `materials:${id}`, from: [rock] })
}
