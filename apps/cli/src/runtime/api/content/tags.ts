import { err } from "../../../errors"

const TAG = /^[a-z0-9_]+$/

/**
 * tags — what a block or item is among others (sprint 201): "planks", "log", "linen", each a word. A recipe takes any
 * thing with a tag where it says "tag:planks". The engine keeps them as the thing's groups.
 */
export const tags = {
    of(name: string, def: object): string[] {
        const t: unknown = Reflect.get(def, "tags") ?? []
        if (!Array.isArray(t) || !t.every(x => typeof x === "string" && TAG.test(x)))
            throw err("ARGUMENT_INVALID", { detail: `${name}: tags are words, lower_case: ["planks"]` })
        return [...new Set(t as string[])]
    },
}
