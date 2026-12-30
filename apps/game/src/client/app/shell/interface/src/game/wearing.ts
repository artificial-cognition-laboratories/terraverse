import type { ItemArmour, ItemInfo, ItemTool } from "../bridge"

/** Each grade of rock, soft to past rock itself, by one everyone knows (the engine's gear::rockGrade, 1–4). */
const ROCK = ["soft rock, as chalk", "firm rock, as limestone", "hard rock, as granite", "any rock"] as const
const WHOLE = 65536 // a stack's wear, worn right through

/** What an item that wears is for and how long it has left, a line each; none for anything else. */
export function describeUse(item: Pick<ItemInfo, "tool" | "armour">, wear: number): string[] {
    return [...(item.tool ? tool(item.tool, wear) : []), ...(item.armour ? armour(item.armour, wear) : [])]
}

/** "Bites hard rock, as granite", "About 320 of 500 uses left". */
function tool(t: ItemTool, wear: number): string[] {
    const rock = t.bites === null ? undefined : ROCK[t.bites - 1]
    return [...(rock ? [`Bites ${rock}`] : []), left(t.uses, "uses", wear)]
}

/** "Stops 85% of a cut, 72% of a stab, 50% of a blow", "Weighs 9.3 kg", "About 320 of 600 hits left". */
function armour(a: ItemArmour, wear: number): string[] {
    const share = (of: number) => `${Math.round(of * 100)}%`
    return [
        `Stops ${share(a.stops.cut)} of a cut, ${share(a.stops.pierce)} of a stab, ${share(a.stops.blunt)} of a blow`,
        `Weighs ${a.mass.toFixed(1)} kg`,
        left(a.uses, "hits", wear),
    ]
}

function left(of: number, what: string, wear: number): string {
    return wear > 0 ? `About ${Math.max(1, Math.round(of * (1 - wear / WHOLE)))} of ${of} ${what} left` : `${of} ${what}`
}
