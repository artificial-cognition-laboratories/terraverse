import { err } from "../../../errors"
import type { RunningT } from "../../running"

/** One plant species as the engine is sent it (sprint 176): its id, and its lineage as JSON, read by the engine. */
export type PlantRow = {
    readonly name: string
    readonly json: string
}

type PlantsOpts = {
    running: RunningT
}

const NAME = /^[a-z0-9_]+:[a-z0-9_]+$/

/**
 * Plants — the species mods declare while they load: what the world's generator grows, where its climate suits
 * each. A species is the floragen lab's lineage (`kind`, `name`, `seed`, `genes`, `cover`, tolerances, `colours`);
 * the engine reads it, refusing what isn't whole. Sealed once every mod has loaded.
 */
export function Plants(opts: PlantsOpts) {
    const rows = new Map<string, PlantRow>()
    let sealed = false

    function create(name: unknown, def: unknown): { readonly name: string } {
        const mod = opts.running.loadingMod()
        if (sealed || !mod) throw err("CONTENT_SEALED", { detail: `${String(name)}: plants are declared while mods load` })
        if (typeof name !== "string" || !NAME.test(name)) throw err("NAME_INVALID", { detail: `${JSON.stringify(name)} isn't prefix:lower_case` })
        if (!name.startsWith(`${mod.prefix}:`)) throw err("NAME_NOT_YOURS", { detail: `${mod.name} creates ${mod.prefix}:…, not ${name}` })
        if (rows.has(name)) throw err("NAME_TAKEN", { detail: `${name} was already declared` })
        if (typeof def !== "object" || def === null || Array.isArray(def)) throw err("ARGUMENT_INVALID", { detail: `${name} needs a definition: a species, as the floragen lab writes one` })
        rows.set(name, { name: name, json: JSON.stringify(def) })
        return Object.freeze({ name: name })
    }

    /** Every species declared, and no more from now on. */
    function seal(): PlantRow[] {
        sealed = true
        return [...rows.values()]
    }

    return { create: create, seal: seal }
}

export type PlantsT = ReturnType<typeof Plants>
