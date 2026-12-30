// What's made by hand (sprint 208): bows and what's thrown, then black powder, and the frontier's cartridges. What came
// after wants presses and rolling mills, so it isn't made in a grid: a machine's, when there are machines for it.

type Key = Readonly<Record<string, RecipeThing>>
const STICK: RecipeThing = "core:stick", PLANKS: RecipeThing = "tag:planks", FEATHER: RecipeThing = "fauna:feather"
const THREAD: RecipeThing = "materials:thread", LEATHER: RecipeThing = "fauna:leather", HORN: RecipeThing = "fauna:horn"
const IRON: RecipeThing = "materials:iron_ingot", STEEL: RecipeThing = "materials:steel_ingot", BRONZE: RecipeThing = "materials:bronze_ingot"
const BRASS: RecipeThing = "materials:brass_ingot", LEAD: RecipeThing = "materials:lead_ingot", COPPER: RecipeThing = "materials:copper_ingot"
const FLINT: RecipeThing = "materials:flint_shard", STONE: RecipeThing = "materials:cobble", CHARCOAL: RecipeThing = "materials:charcoal"
const PAPER: RecipeThing = "core:fibre"

const made = (makes: ItemName, pattern: readonly string[], key: Key, count = 1) =>
    content.recipes.create({ makes: makes, count: count, pattern: pattern, key: key })

// ── strung and thrown ───────────────────────────────────────────────────────────
made("arms:bow", [" st", "s t", " st"], { s: STICK, t: THREAD })
made("arms:longbow", [" pt", "p t", " pt"], { p: PLANKS, t: THREAD })
made("arms:recurve_bow", [" ht", "s t", " ht"], { h: HORN, s: STICK, t: THREAD })
made("arms:crossbow", ["sis", "tst", " s "], { s: STICK, i: IRON, t: THREAD })
made("arms:sling", ["t t", " l "], { t: THREAD, l: LEATHER })
made("arms:atlatl", ["  h", " s ", "s  "], { h: HORN, s: STICK })
/** What a point's made of: a shard, a splinter of bone, a nugget beaten out. */
const POINTS: readonly RecipeThing[] = [FLINT, "materials:obsidian_shard", "fauna:bone", "materials:copper_nugget", "materials:bronze_nugget", "materials:iron_nugget", "materials:steel_nugget"]
for (const point of POINTS) {
    made("arms:arrow", ["  p", " s ", "f  "], { p: point, s: STICK, f: FEATHER }, 4)
    made("arms:bolt", ["p", "s", "f"], { p: point, s: STICK, f: FEATHER }, 4)
    made("arms:dart", ["  p", " s ", "sf "], { p: point, s: STICK, f: FEATHER }, 2)
}
content.recipes.create({ makes: "arms:sling_stone", count: 6, from: ["core:gravel"] })
const AXES = { stone: STONE, bronze: BRONZE, iron: IRON, steel: STEEL } as const
for (const [of, head] of Object.entries(AXES)) made(`arms:throwing_axe_${of}` as ItemName, ["mm", " s"], { m: head, s: STICK }, 2)

// ── black powder ────────────────────────────────────────────────────────────────
const grains = (matter: string, base: readonly string[]) => {
    const look = art.material({ matter: matter, base: [...base], pattern: { blotch: 0.45 } })
    return shape.blend(1.4,
        shape.sphere({ at: [8, 3.6, 8], r: 4.4, material: look }),
        shape.sphere({ at: [5, 2.6, 9], r: 2.8, material: look }),
        shape.sphere({ at: [11.4, 2.8, 7.4], r: 2.9, material: look }))
}
const heap = (name: ItemName, called: string, pile: Shape) => content.items.create(name, { description: called, shape: pile, icon: art.icon(pile, { view: "iso" }) })
heap("arms:sulfur", "Sulfur", grains("carbon", ["#8e7a1e", "#ad962a", "#c8b03c", "#ddc858"]))
heap("arms:saltpetre", "Saltpetre", grains("carbon", ["#a8a69c", "#c2c0b6", "#d8d6cc", "#ebe9e0"]))
heap("arms:gunpowder", "Gunpowder", grains("carbon", ["#1c1b1a", "#2a2927", "#383633", "#474440"]))
for (const ore of ["core:sulfur_ore", "core:ore_sulfur", "core:sulfur_crust"] as const)
    content.recipes.fire({ from: ore, makes: "arms:sulfur", count: 2, seconds: 8, at: "furnace" })
// (a nitre bed: earth and straw, leached through ash)
content.recipes.create({ makes: "arms:saltpetre", count: 3, from: ["core:dirt", "core:dirt", PAPER, CHARCOAL] })
// (by weight 75, 15, 10: near enough six to one to one)
const NITRE = Array<RecipeThing>(6).fill("arms:saltpetre")
content.recipes.create({ makes: "arms:gunpowder", count: 8, from: [...NITRE, "arms:sulfur", CHARCOAL] })

const POWDER: RecipeThing = "arms:gunpowder", BALL: RecipeThing = "materials:lead_nugget"
made("arms:musket_ball", ["b", "g", "f"], { b: BALL, g: POWDER, f: PAPER }, 2)
made("arms:pistol_ball", ["bg", " f"], { b: BALL, g: POWDER, f: PAPER }, 3)
made("arms:rifle_ball", ["bf", "g "], { b: BALL, g: POWDER, f: PAPER }, 2)
made("arms:minie_ball", ["bf", "bg"], { b: BALL, g: POWDER, f: PAPER }, 3)
made("arms:36_ball", ["c", "g", "b"], { c: "materials:copper_nugget", g: POWDER, b: BALL }, 4)

made("arms:hand_cannon", ["bbs"], { b: BRONZE, s: STICK })
made("arms:arquebus", ["iii", " pp"], { i: IRON, p: PLANKS })
made("arms:flintlock_pistol", ["if", " p"], { i: IRON, f: FLINT, p: PLANKS })
made("arms:blunderbuss", ["bbf", " pp"], { b: BRASS, f: FLINT, p: PLANKS })
made("arms:brown_bess", ["iif", " pp"], { i: IRON, f: FLINT, p: PLANKS })
made("arms:baker_rifle", ["ssf", " pp"], { s: STEEL, f: FLINT, p: PLANKS })
made("arms:springfield_1861", ["ssc", " pp"], { s: STEEL, c: COPPER, p: PLANKS })
made("arms:colt_navy", ["scc", " bp"], { s: STEEL, c: COPPER, b: BRASS, p: PLANKS })

// ── the frontier: brass cartridges, and what fired them ──────────────────────────
made("arms:45_colt", ["l", "g", "b"], { l: LEAD, g: POWDER, b: BRASS }, 12)
made("arms:44_wcf", ["l ", "gb"], { l: LEAD, g: POWDER, b: BRASS }, 12)
made("arms:45_70", ["lg", "gb"], { l: LEAD, g: POWDER, b: BRASS }, 8)
made("arms:12_gauge", ["lll", "ggg", "fbf"], { l: LEAD, g: POWDER, b: BRASS, f: PAPER }, 12)
made("arms:single_action_army", ["sss", " bp"], { s: STEEL, b: BRASS, p: PLANKS })
made("arms:winchester_1873", ["sss", "bpp"], { s: STEEL, b: BRASS, p: PLANKS })
made("arms:sharps_1874", ["sss", "spp"], { s: STEEL, p: PLANKS })
made("arms:coach_gun", ["ss ", "ssp"], { s: STEEL, p: PLANKS })
made("arms:gatling", ["sss", "bbb", "p p"], { s: STEEL, b: BRASS, p: PLANKS })

// ── for the hand ────────────────────────────────────────────────────────────────
made("arms:baseball_bat", [" p", " p", "s "], { p: PLANKS, s: STICK })
made("arms:crowbar", ["ii", "i ", "i "], { i: STEEL })
made("arms:machete", ["ss", "ss", "l "], { s: STEEL, l: LEATHER })
made("arms:combat_knife", [" s", "l "], { s: STEEL, l: LEATHER })
