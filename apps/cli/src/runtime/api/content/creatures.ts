import { err } from "../../../errors"
import type { RunningT } from "../../running"

/** One creature species as the engine is sent it (sprint 177): its id, and its body as JSON, read by the engine. */
export type CreatureRow = {
    readonly name: string
    readonly json: string
}

type CreaturesOpts = {
    running: RunningT
}

const NAME = /^[a-z0-9_]+:[a-z0-9_]+$/

/**
 * Creatures — the species mods declare while they load: what an egg of each hatches. A species is the faunagen
 * lab's specimen (`plan`, `preset`, `genes`, `coat`, `individual`); the engine reads it, refusing what isn't whole.
 * Sealed once every mod has loaded.
 */
export function Creatures(opts: CreaturesOpts) {
    const rows = new Map<string, CreatureRow>()
    let sealed = false

    function create(name: unknown, def: unknown): { readonly name: string } {
        const mod = opts.running.loadingMod()
        if (sealed || !mod) throw err("CONTENT_SEALED", { detail: `${String(name)}: creatures are declared while mods load` })
        if (typeof name !== "string" || !NAME.test(name)) throw err("NAME_INVALID", { detail: `${JSON.stringify(name)} isn't prefix:lower_case` })
        if (!name.startsWith(`${mod.prefix}:`)) throw err("NAME_NOT_YOURS", { detail: `${mod.name} creates ${mod.prefix}:…, not ${name}` })
        if (rows.has(name)) throw err("NAME_TAKEN", { detail: `${name} was already declared` })
        if (typeof def !== "object" || def === null || Array.isArray(def)) throw err("ARGUMENT_INVALID", { detail: `${name} needs a definition: a creature, as the faunagen lab writes one` })
        rows.set(name, { name: name, json: JSON.stringify(def) })
        return Object.freeze({ name: name })
    }

    /** Every species declared, and no more from now on. */
    function seal(): CreatureRow[] {
        sealed = true
        return [...rows.values()]
    }

    return { create: create, seal: seal }
}

export type CreaturesT = ReturnType<typeof Creatures>
