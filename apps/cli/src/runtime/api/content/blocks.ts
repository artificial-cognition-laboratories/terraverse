import { err } from "../../../errors"
import type { ManifestMod } from "../../../terra"
import type { RunningT } from "../../running"
import { checks } from "../checks"
import { arms, type ChargeRow } from "./arms"
import { box, type BoxRow } from "./box"
import { spells } from "./spells"
import type { MediaT } from "./media"

/** One block as the engine is sent it. */
export type BlockRow = {
    readonly name: string
    readonly description: string
    /** top, bottom, then the four sides: media names. */
    readonly tiles: readonly string[]
    readonly matter: string
    readonly share: number
    /** What it goes off with when it's set off (sprint 154); null for a block that doesn't. */
    readonly charge: ChargeRow | null
    /** 0–14: how bright it shines (sprint 189); 0 for none. */
    readonly light: number
    /** Its shape when it isn't a whole cube: a torch's stick; null for a cube. */
    readonly box: BoxRow | null
    /** Whether bodies stand on it and bump into it, as against walking through it. */
    readonly solid: boolean
    /** A media name shown in the inventory and held, for a block that doesn't read as a cube; null to draw it from its faces. */
    readonly icon: string | null
    /** An effect worn while it's held (sprint 189): a torch's flame, and its light; null for none. */
    readonly aura: string | null
}

type BlocksOpts = {
    running: RunningT
    media: MediaT
}

const NAME = /^[a-z0-9_]+:[a-z0-9_]+$/

/** Blocks — the blocks mods declare while they load. Sealed once they all have. */
export function Blocks(opts: BlocksOpts) {
    const rows = new Map<string, BlockRow>()
    let sealed = false

    function create(name: unknown, def: unknown): { readonly name: string } {
        const mod = opts.running.loadingMod()
        if (sealed || !mod) throw err("CONTENT_SEALED", { detail: `${String(name)}: blocks are declared while mods load` })
        if (typeof name !== "string" || !NAME.test(name)) throw err("NAME_INVALID", { detail: `${JSON.stringify(name)} isn't prefix:lower_case` })
        if (!name.startsWith(`${mod.prefix}:`)) throw err("NAME_NOT_YOURS", { detail: `${mod.name} creates ${mod.prefix}:…, not ${name}` })
        if (rows.has(name)) throw err("NAME_TAKEN", { detail: `${name} was already declared` })
        const row = shape(mod, name, def)
        rows.set(name, row)
        return Object.freeze({ name: name })
    }

    /** Every block declared, and no more from now on. */
    function seal(): BlockRow[] {
        sealed = true
        return [...rows.values()]
    }

    function shape(mod: ManifestMod, name: string, def: unknown): BlockRow {
        if (typeof def !== "object" || def === null) throw err("ARGUMENT_INVALID", { detail: `${name} needs a definition` })
        const matter: unknown = Reflect.get(def, "matter")
        const share: unknown = Reflect.get(def, "share") ?? 1
        const texture: unknown = Reflect.get(def, "texture")
        if (typeof matter !== "string") throw err("MATTER_UNKNOWN", { detail: `${name}: say what it's made of (matter)` })
        if (typeof share !== "number" || !(share > 0 && share <= 1)) throw err("ARGUMENT_INVALID", { detail: `${name}: share is more than 0, up to 1` })
        if (Reflect.get(def, "sounds") !== undefined) checks.unwired("a block's sounds")
        if (Reflect.get(def, "on") !== undefined) checks.unwired("a block's handlers (on)")
        const description: unknown = Reflect.get(def, "description") ?? describe(name)
        if (typeof description !== "string" || description === "") throw err("ARGUMENT_INVALID", { detail: `${name}: description is what players see it called` })
        const solid: unknown = Reflect.get(def, "solid") ?? true
        if (typeof solid !== "boolean") throw err("ARGUMENT_INVALID", { detail: `${name}: solid is true or false` })
        const icon: unknown = Reflect.get(def, "icon")
        return {
            name: name, description: description, tiles: tiles(mod, texture), matter: matter, share: share, charge: arms.charge(name, def),
            light: box.light(name, Reflect.get(def, "light")),
            box: box.of(name, Reflect.get(def, "box")),
            solid: solid,
            icon: icon === undefined ? null : opts.media.texture(mod, icon),
            aura: spells.aura(name, def),
        }
    }

    function tiles(mod: ManifestMod, texture: unknown): string[] {
        // one texture on every face: a file, or what art drew
        if (typeof texture !== "object" || texture === null || !("sides" in texture))
            return Array<string>(6).fill(opts.media.texture(mod, texture))
        const sides = opts.media.texture(mod, Reflect.get(texture, "sides"))
        const top: unknown = Reflect.get(texture, "top")
        const bottom: unknown = Reflect.get(texture, "bottom")
        return [
            top === undefined ? sides : opts.media.texture(mod, top),
            bottom === undefined ? sides : opts.media.texture(mod, bottom),
            sides, sides, sides, sides,
        ]
    }

    return { create: create, seal: seal }
}

export type BlocksT = ReturnType<typeof Blocks>

/** "kilns:granite_brick" → "Granite brick", unless the mod says its own. */
export function describe(name: string): string {
    const words = name.slice(name.indexOf(":") + 1).replaceAll("_", " ")
    return words.charAt(0).toUpperCase() + words.slice(1)
}
