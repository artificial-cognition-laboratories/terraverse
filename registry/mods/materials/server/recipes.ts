// What the materials are made into at the crafting grid (sprint 200): planks from a log, in the inventory's 2 × 2;
// a door from six planks, two across and three high, so only at a bench.
export {}

/** Each log's planks: the pale woods as oak, spruce as spruce, the dark jungle wood as dark planks. */
const PLANKS: Record<BlockName, BlockName> = {
    "core:log": "materials:oak_planks",
    "core:birch_log": "materials:birch_planks",
    "core:acacia_log": "materials:oak_planks",
    "core:palm_log": "materials:oak_planks",
    "core:willow_log": "materials:oak_planks",
    "core:spruce_log": "materials:spruce_planks",
    "core:jungle_log": "materials:dark_planks",
}
for (const [log, planks] of Object.entries(PLANKS) as [BlockName, BlockName][])
    content.recipes.create({ makes: planks, count: 4, from: [log] })

// (each wood's doors, in each style, are declared with them: doors.ts)
content.recipes.create({ makes: "materials:iron_door", count: 3, pattern: ["ii", "ii", "ii"], key: { i: "materials:iron_ingot" } })

// sticks: two planks of any wood, one over the other (sprint 201)
content.recipes.create({ makes: "core:stick", count: 4, pattern: ["p", "p"], key: { p: "tag:planks" } })
// cobble: stone of any kind knocked rough, four to four
content.recipes.create({ makes: "materials:cobble", count: 4, pattern: ["ss", "ss"], key: { s: "tag:stone" } })
// moss on cobble: plant fibre worked in
content.recipes.create({ makes: "materials:mossy_cobble", from: ["materials:cobble", "core:fibre"] })
