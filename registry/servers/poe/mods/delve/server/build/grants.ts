// What a passive's line, a piece of gear or a potion grants (sprint 196), summed into a hero's build. A line is read
// by the first pattern in LINES it matches: the tree's text is the data, and a line no pattern reads is one the game
// doesn't do yet (the panel shows it as coming).

export type Grant = {
    life: number; lifePct: number; lifeRegen: number
    mana: number; manaPct: number; manaRegenPct: number
    speedPct: number
    /** % more harm struck, by element; `spell` adds to every spell element. */
    physicalPct: number; coldPct: number; firePct: number; stormPct: number; spellPct: number
    /** % of physical harm turned aside (capped), and of each element's. */
    armourPct: number; coldRes: number; fireRes: number; stormRes: number
    xpPct: number; coinPct: number
    potionPct: number; potionCharges: number
}

export const NONE: Grant = {
    life: 0, lifePct: 0, lifeRegen: 0, mana: 0, manaPct: 0, manaRegenPct: 0, speedPct: 0,
    physicalPct: 0, coldPct: 0, firePct: 0, stormPct: 0, spellPct: 0,
    armourPct: 0, coldRes: 0, fireRes: 0, stormRes: 0, xpPct: 0, coinPct: 0, potionPct: 0, potionCharges: 0,
}

type Key = keyof Grant
// a line's pattern, its number the first group (− lines negated), and what it adds to
const LINES: readonly [RegExp, Key[]][] = [
    [/^([+−]\d+) life$/, ["life"]],
    [/^([+−]\d+)% life$/, ["lifePct"]],
    [/^([+−]\d+) life a second$/, ["lifeRegen"]],
    [/^([+−]\d+) mana$/, ["mana"]],
    [/^([+−]\d+)% mana$/, ["manaPct"]],
    [/^([+−]\d+)% mana regeneration$/, ["manaRegenPct"]],
    [/^([+−]\d+)% movement speed$/, ["speedPct"]],
    [/^([+−]\d+)% (?:melee|projectile) damage$/, ["physicalPct"]],
    [/^([+−]\d+)% cold damage$/, ["coldPct"]],
    [/^([+−]\d+)% fire damage$/, ["firePct"]],
    [/^([+−]\d+)% (?:shock|storm) damage$/, ["stormPct"]],
    [/^([+−]\d+)% spell damage$/, ["spellPct"]],
    [/^([+−]\d+)% armour$/, ["armourPct"]],
    [/^([+−]\d+)% cold resistance$/, ["coldRes"]],
    [/^([+−]\d+)% fire resistance$/, ["fireRes"]],
    [/^([+−]\d+)% shock resistance$/, ["stormRes"]],
    [/^([+−]\d+)% to all resistances$/, ["coldRes", "fireRes", "stormRes"]],
    [/^([+−]\d+)% XP$/, ["xpPct"]],
    [/^([+−]\d+)% coin found$/, ["coinPct"]],
    [/^([+−]\d+)% flask effect$/, ["potionPct"]],
    [/^([+−]\d+) flask charges?$/, ["potionCharges"]],
]

/** What a line grants, or null if the game doesn't do it yet. */
export function read(line: string): Partial<Grant> | null {
    for (const [re, keys] of LINES) {
        const m = re.exec(line)
        if (!m) continue
        const n = Number(m[1]!.replace("−", "-"))
        return Object.fromEntries(keys.map(k => [k, n]))
    }
    return null
}

/** Grants added together. */
export function sum(grants: readonly Partial<Grant>[]): Grant {
    const out: Grant = { ...NONE }
    for (const g of grants) for (const k of Object.keys(g) as Key[]) out[k] += g[k] ?? 0
    return out
}
