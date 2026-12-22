import { err } from "../../../errors"
import type { RunningT } from "../../running"
import { checks } from "../checks"
import type { ThingT } from "../game/scene"

const NAME = /^[a-z0-9_]+:[a-z0-9_]+$/

/**
 * Things — the things mods declare while they load (sprint 190): something made of blocks, placed whole in a scene and
 * turned to face a side (`scene.thing("lamp 1", "props:lamp_post", { at })`). Its cells are offsets from where it's
 * put: x to its right, y up, z ahead. Known only to the runtime: the engine sees the blocks a scene lays.
 */
export function Things(opts: { running: RunningT }) {
    const things = new Map<string, ThingT>()
    let sealed = false

    function create(name: unknown, def: unknown): { readonly name: string } {
        const mod = opts.running.loadingMod()
        if (sealed || !mod) throw err("CONTENT_SEALED", { detail: `${String(name)}: things are declared while mods load` })
        if (typeof name !== "string" || !NAME.test(name)) throw err("NAME_INVALID", { detail: `${JSON.stringify(name)} isn't prefix:lower_case` })
        if (!name.startsWith(`${mod.prefix}:`)) throw err("NAME_NOT_YOURS", { detail: `${mod.name} creates ${mod.prefix}:…, not ${name}` })
        if (things.has(name)) throw err("NAME_TAKEN", { detail: `${name} was already declared` })
        const cells = (def as { cells?: unknown } | null)?.cells
        if (!Array.isArray(cells) || !cells.length) throw err("ARGUMENT_INVALID", { detail: `${name}: a thing is { cells: [{ at, block }, …] }, at least one` })
        const read = cells.map((c: unknown, i) => {
            const cell = c as { at?: unknown; block?: unknown } | null
            const at = checks.vec3(cell?.at)
            if (!at.every(Number.isInteger)) throw err("ARGUMENT_INVALID", { detail: `${name}: cells[${i}].at is whole blocks` })
            return Object.freeze({ at: at, block: checks.block(cell?.block) })
        })
        things.set(name, Object.freeze({ name: name, cells: Object.freeze(read) }))
        return Object.freeze({ name: name })
    }

    return {
        create: create,
        get(name: unknown): ThingT {
            const found = typeof name === "string" ? things.get(name) : undefined
            if (!found) throw err("THING_UNKNOWN", { detail: `there's no thing ${String(name)}` })
            return found
        },
        seal(): void { sealed = true },
    }
}

export type ThingsT = ReturnType<typeof Things>
