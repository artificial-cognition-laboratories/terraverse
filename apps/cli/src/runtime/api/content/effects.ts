import { err } from "../../../errors"
import type { RunningT } from "../../running"

/** One effect as the engine is sent it (sprint 183): its name, and its definition as JSON, read by the engine. */
export type EffectRow = {
    readonly name: string
    readonly json: string
}

type EffectsOpts = {
    running: RunningT
}

const NAME = /^[a-z0-9_]+:[a-z0-9_]+$/

/**
 * Effects — the voxel effects mods declare while they load (sprint 183): what spells and guns play. A definition is
 * the effects lab's (`emitters`, each a shape, forces and curves); the engine reads it when the world starts,
 * refusing what isn't right and saying where. Sealed once every mod has loaded.
 */
export function Effects(opts: EffectsOpts) {
    const rows = new Map<string, EffectRow>()
    let sealed = false

    function create(name: unknown, def: unknown): { readonly name: string } {
        const mod = opts.running.loadingMod()
        if (sealed || !mod) throw err("CONTENT_SEALED", { detail: `${String(name)}: effects are declared while mods load` })
        if (typeof name !== "string" || !NAME.test(name)) throw err("NAME_INVALID", { detail: `${JSON.stringify(name)} isn't prefix:lower_case` })
        if (!name.startsWith(`${mod.prefix}:`)) throw err("NAME_NOT_YOURS", { detail: `${mod.name} creates ${mod.prefix}:…, not ${name}` })
        if (rows.has(name)) throw err("NAME_TAKEN", { detail: `${name} was already declared` })
        if (typeof def !== "object" || def === null || Array.isArray(def)) throw err("ARGUMENT_INVALID", { detail: `${name} needs a definition: an effect, as the effects lab writes one` })
        rows.set(name, { name: name, json: JSON.stringify({ ...def, name: name }) })
        return Object.freeze({ name: name })
    }

    /** Every species declared, and no more from now on. */
    function seal(): EffectRow[] {
        sealed = true
        return [...rows.values()]
    }

    return { create: create, seal: seal }
}

export type EffectsT = ReturnType<typeof Effects>
