import { err, type ErrorCode } from "../../../errors"
import type { RunningT } from "../../running"

const NAME = /^[a-z0-9_]+:[a-z0-9_]+$/

/**
 * Declared — a kind of content a mod names while it loads and a scene finds by that name (sprint 197): styles and
 * prefabs. Named prefix:lower_case in the declaring mod's prefix, once; `read` checks a definition into its shape at
 * the seam. Known only to the runtime: the engine sees the blocks a scene lays with them.
 */
export function Declared<T>(opts: { running: RunningT; what: string; unknown: ErrorCode; read: (def: unknown, name: string) => T }) {
    const known = new Map<string, T>()
    let sealed = false
    return {
        create(name: unknown, def: unknown): { readonly name: string } {
            const mod = opts.running.loadingMod()
            if (sealed || !mod) throw err("CONTENT_SEALED", { detail: `${String(name)}: ${opts.what} are declared while mods load` })
            if (typeof name !== "string" || !NAME.test(name)) throw err("NAME_INVALID", { detail: `${JSON.stringify(name)} isn't prefix:lower_case` })
            if (!name.startsWith(`${mod.prefix}:`)) throw err("NAME_NOT_YOURS", { detail: `${mod.name} creates ${mod.prefix}:…, not ${name}` })
            if (known.has(name)) throw err("NAME_TAKEN", { detail: `${name} was already declared` })
            known.set(name, opts.read(def, name))
            return Object.freeze({ name: name })
        },
        get(name: unknown): T {
            const found = typeof name === "string" ? known.get(name) : undefined
            if (found === undefined) throw err(opts.unknown, { detail: `there's no ${opts.what.slice(0, -1)} ${String(name)}` })
            return found
        },
        list: (): readonly T[] => [...known.values()],
        seal(): void { sealed = true },
    }
}
