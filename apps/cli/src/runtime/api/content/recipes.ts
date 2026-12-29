import { err } from "../../../errors"
import type { RunningT } from "../../running"

/** One recipe as the engine is sent it: what it makes ("name count"), and the grid's things row by row, `width` across ("" empty), or in any slots. */
export type RecipeRow = {
    readonly output: string
    readonly width: number
    readonly items: readonly string[]
    readonly shapeless: boolean
    /** Of the items, those it's made with: kept, and worn by a use (sprint 204). */
    readonly tools: readonly string[]
}

/** What a kiln or a furnace makes of a thing put in it (sprint 201): `from` fired for `seconds`, giving `output`. */
export type FiringRow = {
    readonly at: Oven
    readonly from: string
    readonly output: string
    readonly seconds: number
}

/** What burns in a kiln or a furnace, and for how long. */
export type FuelRow = {
    readonly from: string
    readonly seconds: number
}

/** Where things are fired: a kiln (clay, brick), a furnace (ore, glass). */
export type Oven = "kiln" | "furnace"
export const OVENS: readonly Oven[] = ["kiln", "furnace"]

const NAME = /^[a-z0-9_]+:[a-z0-9_]+$/
const TAG = /^tag:[a-z0-9_]+$/
const SIDE = 3   // the crafting grid's: a bench's 3 × 3 (the inventory's 2 × 2 makes what fits in it)

/**
 * Recipes (sprint 200) — what's made in the crafting grid: things put in a pattern (or anywhere, shapeless), and
 * what comes out to be taken. Any mod declares them, for its own things or another's; the engine checks every
 * name is a thing there is when the world starts.
 */
export function Recipes(opts: { running: RunningT }) {
    const rows: RecipeRow[] = []
    const firings: FiringRow[] = []
    const fuels: FuelRow[] = []
    let sealed = false

    function loading(): void {
        if (sealed || !opts.running.loadingMod()) throw err("CONTENT_SEALED", { detail: "recipes are declared while mods load" })
    }

    /** `from` fired in a kiln or a furnace (`at`) for `seconds`, making `makes` (`count` of it). */
    function fire(def: unknown): void {
        loading()
        if (typeof def !== "object" || def === null) throw invalid("a firing is { from, makes, count?, seconds, at }")
        const makes = nameOf(Reflect.get(def, "makes"), "makes", false)
        const at: unknown = Reflect.get(def, "at")
        if (!OVENS.includes(at as Oven)) throw invalid(`${makes}: at is where it's fired, ${OVENS.join(" or ")}`)
        firings.push({ at: at as Oven, from: nameOf(Reflect.get(def, "from"), "from"), output: outputOf(makes, def), seconds: secondsOf(makes, def) })
    }

    /** `from` burns in a kiln or a furnace for `seconds`. */
    function fuel(def: unknown): void {
        loading()
        if (typeof def !== "object" || def === null) throw invalid("a fuel is { from, seconds }")
        const from = nameOf(Reflect.get(def, "from"), "from")
        fuels.push({ from: from, seconds: secondsOf(from, def) })
    }

    function create(def: unknown): void {
        loading()
        if (typeof def !== "object" || def === null) throw invalid("a recipe is { makes, count?, pattern, key } or { makes, count?, from }")
        const makes = nameOf(Reflect.get(def, "makes"), "makes", false)
        const output = outputOf(makes, def)
        const from: unknown = Reflect.get(def, "from")
        const pattern: unknown = Reflect.get(def, "pattern")
        if ((from === undefined) === (pattern === undefined))
            throw invalid(`${makes}: a recipe takes a pattern (and its key), or what it's made from in any order (from); one of them`)
        const using: unknown = Reflect.get(def, "with") ?? []
        if (from !== undefined) {
            if (!Array.isArray(from) || !Array.isArray(using) || from.length < 1 || from.length + using.length > SIDE * SIDE)
                throw invalid(`${makes}: from is what goes in the grid and with the tools it's made with, 1–9 things in all`)
            const tools = using.map(t => nameOf(t, "with"))
            rows.push({ output: output, width: 0, items: [...from.map(f => nameOf(f, "from")), ...tools], shapeless: true, tools: tools })
            return
        }
        if (Reflect.get(def, "with") !== undefined) throw invalid(`${makes}: with (its tools) goes with from, not a pattern`)
        rows.push(shaped(makes, output, pattern, Reflect.get(def, "key")))
    }

    /** Every recipe declared, and no more from now on. */
    function seal(): { grid: RecipeRow[]; firings: FiringRow[]; fuels: FuelRow[] } {
        sealed = true
        return { grid: rows, firings: firings, fuels: fuels }
    }

    return { create: create, fire: fire, fuel: fuel, seal: seal }
}

/** "name" or "name count", as `def.count` says. */
function outputOf(makes: string, def: object): string {
    const count: unknown = Reflect.get(def, "count") ?? 1
    if (typeof count !== "number" || !Number.isInteger(count) || count < 1 || count > 99)
        throw invalid(`${makes}: count is how many it makes, 1–99`)
    return count === 1 ? makes : `${makes} ${count}`
}

function secondsOf(what: string, def: object): number {
    const seconds: unknown = Reflect.get(def, "seconds")
    if (typeof seconds !== "number" || !(seconds > 0 && seconds <= 3600)) throw invalid(`${what}: seconds is how long, more than 0, up to an hour`)
    return seconds
}

export type RecipesT = ReturnType<typeof Recipes>

/** A pattern's rows, each a letter a slot (a space: empty), and the key saying what each letter is. */
function shaped(makes: string, output: string, pattern: unknown, key: unknown): RecipeRow {
    if (!Array.isArray(pattern) || pattern.length < 1 || pattern.length > SIDE || !pattern.every(r => typeof r === "string"))
        throw invalid(`${makes}: a pattern is 1–3 rows, each a string of a letter a slot`)
    const width = (pattern[0] as string).length
    if (width < 1 || width > SIDE || pattern.some(r => (r as string).length !== width))
        throw invalid(`${makes}: a pattern's rows are each as long, 1–3 slots`)
    if (typeof key !== "object" || key === null) throw invalid(`${makes}: a pattern needs its key, { letter: thing }`)
    const items = (pattern as string[]).flatMap(r => [...r]).map(letter => {
        if (letter === " ") return ""
        const named: unknown = Reflect.get(key, letter)
        if (named === undefined) throw invalid(`${makes}: the pattern has ${JSON.stringify(letter)}, which its key doesn't say`)
        return nameOf(named, `key's ${letter}`)
    })
    if (items.every(i => i === "")) throw invalid(`${makes}: a pattern of nothing`)
    return { output: output, width: width, items: items, shapeless: false, tools: [] }
}

/** A thing's name: as written, or what content.blocks or content.items gave; or any thing with a tag ("tag:planks"),
 * as the engine's group, unless it must be one thing (what's made). */
function nameOf(value: unknown, what: string, tags = true): string {
    const name: unknown = typeof value === "object" && value !== null ? Reflect.get(value, "name") : value
    if (tags && typeof name === "string" && TAG.test(name)) return `group:${name.slice(4)}`
    if (typeof name !== "string" || !NAME.test(name) || TAG.test(name))
        throw invalid(`a recipe's ${what} is a thing, prefix:name${tags ? `, or any with a tag, "tag:name"` : ""}; not ${JSON.stringify(name)}`)
    return name
}

function invalid(detail: string) {
    return err("ARGUMENT_INVALID", { detail: detail })
}
