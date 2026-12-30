import type { MadeForm } from "./shapes"

// What a tool's made from, and what's made with one (sprint 204): a recipe's `with` is a tool in the grid beside what
// it works, kept, and worn by a use.

/** Each form's pattern in the grid: `m` what its head's of, `s` a stick. */
export const PATTERNS = {
    axe: ["mm", "ms", " s"],
    pickaxe: ["mmm", " s ", " s "],
    shovel: ["m", "s", "s"],
    hoe: ["mm", " s", " s"],
    saw: ["mmm", "  s"],
    hammer: ["mmm", "mmm", " s "],
    chisel: ["m ", " s"],
    knife: ["m", "s"],
    sickle: ["mm", " m", "s "],
    scythe: ["mmm", "s  ", "s  "],
    shears: [" m", "m "],
    club: [" m ", "mm ", "s  "],
    mace: [" m ", "mmm", " s "],
    warhammer: ["mmm", "ms ", " s "],
    battleaxe: ["mmm", "msm", " s "],
    dagger: [" m", "sm"],
    shortsword: ["m", "m", "s"],
    longsword: ["  m", " m ", "s  "],
    sabre: [" m", " m", "s "],
    rapier: ["  m", "sm ", "ss "],
    greatsword: [" mm", "mmm", "sm "],
    spear: ["  m", " s ", "s  "],
    halberd: [" mm", " sm", "s  "],
} as const satisfies Record<MadeForm, readonly string[]>

/** Where a material's own pattern would be something else already: a plank on two sticks is a bar stool, six over one a sign. */
const OWN: Partial<Record<GearMaterialId, Partial<Record<MadeForm, readonly string[]>>>> = {
    wood: { shovel: [" m", "s "], hammer: ["mm", "mm", " s"] },
}
export const patternOf = (form: MadeForm, material: GearMaterialId): readonly string[] => OWN[material]?.[form] ?? PATTERNS[form]

const PIECES: Partial<Record<GearMaterialId, RecipeThing>> = {
    wood: "tag:planks",
    bone: "fauna:bone",
    stone: "materials:cobble",
    flint: "materials:flint_shard",
    obsidian: "materials:obsidian_shard",
}
/** What a head of it's made from: a shard, a stone, a gem as it's cut, else its ingot. */
export function pieceOf(material: GearMaterial): RecipeThing {
    const own = PIECES[material.id]
    if (own) return own
    const cut = material.group === "edge" && material.id !== "tungsten_carbide"
    return (cut ? `materials:${material.id}` : `materials:${material.id}_ingot`) as ItemName
}

// ── what's worked with them ────────────────────────────────────────────────────────
/** Stone dressed square by a chisel. */
const DRESSED: Partial<Record<BlockName, BlockName>> = {
    "core:granite": "materials:granite_bricks",
    "core:limestone": "materials:limestone_bricks",
    "core:sandstone": "materials:sandstone_bricks",
    "core:slate": "materials:slate_bricks",
}
for (const [rock, bricks] of Object.entries(DRESSED) as [BlockName, BlockName][])
    content.recipes.create({ makes: bricks, count: 2, from: [rock, rock], with: ["tag:chisel"] })

// a hammer breaks what's hard down: cobble to gravel, gravel to sand
content.recipes.create({ makes: "core:gravel", from: ["materials:cobble"], with: ["tag:hammer"] })
content.recipes.create({ makes: "core:sand", from: ["core:gravel"], with: ["tag:hammer"] })

/** A log sawn, not split: half as many planks again (materials' recipes.ts splits four). */
const SAWN: Partial<Record<BlockName, BlockName>> = {
    "core:log": "materials:oak_planks",
    "core:birch_log": "materials:birch_planks",
    "core:spruce_log": "materials:spruce_planks",
    "core:jungle_log": "materials:dark_planks",
}
for (const [log, planks] of Object.entries(SAWN) as [BlockName, BlockName][])
    content.recipes.create({ makes: planks, count: 6, from: [log], with: ["tag:saw"] })

// a hide scraped and trimmed with a knife all makes leather; tanned as it comes, half of it does (fauna's hides.ts)
content.recipes.create({ makes: "fauna:leather", count: 3, from: ["fauna:hide", "fauna:hide", "tag:log"], with: ["tag:knife"] })
