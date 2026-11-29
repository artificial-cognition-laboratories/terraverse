import { err } from "../../../errors"
import type { RunningT } from "../../running"
import { describe } from "./blocks"
import type { ArtT } from "../art"
import type { Voxels } from "../art/light"
import type { MediaT } from "./media"

/** One item as the engine is sent it: a thing held in the hand, drawn by its icon. */
export type ItemRow = {
    readonly name: string
    readonly description: string
    /** A media name: shown in the inventory, and extruded into a thick sprite when held if it has no voxels. */
    readonly icon: string
    /** Its shape at the world's finest grain, drawn in the hand; null for an item with only an icon. */
    readonly voxels: Voxels | null
    /** Held one at a time, and listed with the tools: an axe, a pick. */
    readonly tool: boolean
}

const NAME = /^[a-z0-9_]+:[a-z0-9_]+$/

/** Items — the hand-sized things mods declare while they load. Sealed once they all have. */
export function Items(opts: { running: RunningT; media: MediaT; art: ArtT }) {
    const rows = new Map<string, ItemRow>()
    let sealed = false

    function create(name: unknown, def: unknown): { readonly name: string } {
        const mod = opts.running.loadingMod()
        if (sealed || !mod) throw err("CONTENT_SEALED", { detail: `${String(name)}: items are declared while mods load` })
        if (typeof name !== "string" || !NAME.test(name)) throw err("NAME_INVALID", { detail: `${JSON.stringify(name)} isn't prefix:lower_case` })
        if (!name.startsWith(`${mod.prefix}:`)) throw err("NAME_NOT_YOURS", { detail: `${mod.name} creates ${mod.prefix}:…, not ${name}` })
        if (rows.has(name)) throw err("NAME_TAKEN", { detail: `${name} was already declared` })
        if (typeof def !== "object" || def === null) throw err("ARGUMENT_INVALID", { detail: `${name} needs a definition` })
        const description: unknown = Reflect.get(def, "description") ?? describe(name)
        if (typeof description !== "string" || description === "") throw err("ARGUMENT_INVALID", { detail: `${name}: description is what players see it called` })
        // a shape is what the thing is; its icon is drawn from it unless the mod draws its own
        const shape = Reflect.get(def, "shape")
        const icon = Reflect.get(def, "icon") ?? (shape === undefined ? undefined : opts.art.api.icon(shape))
        if (icon === undefined) throw err("ASSET_MISSING", { detail: `${name}: an item needs a shape, or an icon (a file, or art.texture)` })
        const tool: unknown = Reflect.get(def, "tool") ?? false
        if (typeof tool !== "boolean") throw err("ARGUMENT_INVALID", { detail: `${name}: tool is true or false` })
        const voxels = shape === undefined ? null : opts.art.held(shape, name)
        rows.set(name, { name: name, description: description, icon: opts.media.texture(mod, icon), voxels: voxels, tool: tool })
        return Object.freeze({ name: name })
    }

    /** Every item declared, and no more from now on. */
    function seal(): ItemRow[] {
        sealed = true
        return [...rows.values()]
    }

    return { create: create, seal: seal }
}

export type ItemsT = ReturnType<typeof Items>
