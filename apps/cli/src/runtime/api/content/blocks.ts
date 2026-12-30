import { err } from "../../../errors"
import type { ManifestMod } from "../../../terra"
import type { RunningT } from "../../running"
import type { ArtT } from "../art"
import type { ShapesT } from "../shape"
import { checks } from "../checks"
import { arms, type ChargeRow } from "./arms"
import { box, type BoxRow } from "./box"
import { Shaped } from "./shaped"
import { tags } from "./tags"
import { spells } from "./spells"
import type { MediaT } from "./media"

/** One block as the engine is sent it. */

type Station = "crafting" | "kiln" | "furnace"
const STATIONS: readonly Station[] = ["crafting", "kiln", "furnace"]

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
    /** It lies along x, y or z (a log, a beam), turned as it's put down; its top and bottom faces are its ends (sprint 197). */
    readonly grain: boolean
    /** A door (sprint 199): used, it turns a quarter about the end of its box it's hinged at. */
    readonly swings: boolean
    /** Two tall (sprint 199): its upper half's faces, as tiles; null for a block one tall. */
    readonly upper: readonly string[] | null
    /** Made from a shape (sprint 200): its mesh, a media name, drawn facing whoever placed it; its tiles the
     * picture its faces are coloured from, its box what's filled. Null for a block of faces. */
    readonly mesh: string | null
    /** A station (sprint 200): what it opens when it's used. "crafting": a bench's 3 × 3 grid; "kiln" or "furnace" (sprint 201): an oven, what's put in it fired. Null for none. */
    readonly station: Station | null
    /** What it turns into when it's used (sprint 201): a trapdoor's open twin and back, a gate's; null for none. */
    readonly toggles: string | null
    /** Its twin placed instead when it's put high, against the upper half of a face or under a ceiling: a trapdoor's. */
    readonly high: string | null
    /** Used to open, it turns to open away from whoever opened it: a gate. */
    readonly away: boolean
    /** A twin of another block (its open or high form): hidden in the catalogue, giving that block when it's dug. */
    readonly twinOf: string | null
    /** A store's own slots (sprint 201): a chest's 27, opened with F; 0 for none. */
    readonly storage: number
    /** A big piece's other blocks (sprint 201), each its offset from this one in the node's frame as placed facing 0:
     * x right, y up, z away from whoever placed it. Empty for a block of one. */
    readonly pieces: readonly { readonly name: string; readonly offset: readonly [number, number, number] }[]
    /** One of a big piece's other blocks: the piece's block, and where this one is from it. Null for none. */
    readonly piece: { readonly of: string; readonly offset: readonly [number, number, number] } | null
    /** Where it may be put (sprint 201): against a wall, its back to it; under a ceiling, hanging; null for anywhere. */
    readonly mount: "wall" | "ceiling" | null
    /** Joining its neighbours (sprint 201): its group, and its sixteen ways by which it joins (connected.ts: a bit each
     * toward +z, +x, −z, −x), the first the block alone; no ways for a block only others join (a gate). Null for none. */
    readonly connects: { readonly to: string; readonly ways: readonly string[] } | null
    /** A body goes up it (sprint 201): a ladder, a vine. */
    readonly climbable: boolean
    /** Sat on with F (sprint 201): its seat's height, sixteenths from its bottom; 0 for none. */
    readonly seat: number
    /** Lain in with F (sprint 201): where its sleeper wakes, and at night they sleep. */
    readonly bed: boolean
    /** What it is among others (sprint 201): "planks", "log"; a recipe takes any with a tag. */
    readonly tags: readonly string[]
}

/** What every block's row starts from: nothing it's not told. */
export const PLAIN = {
    tiles: [] as readonly string[], box: null, grain: false, swings: false, upper: null, mesh: null, station: null,
    toggles: null, high: null, away: false, twinOf: null, storage: 0, pieces: [], piece: null, mount: null, connects: null, climbable: false, seat: 0, bed: false, tags: [] as readonly string[],
} satisfies Partial<BlockRow>

/** What every block says, whatever it looks like, before its look's added. */
export type Common = BlockRow

type BlocksOpts = {
    running: RunningT
    media: MediaT
    art: ArtT
    shapes: ShapesT
}

const NAME = /^[a-z0-9_]+:[a-z0-9_]+$/

/** Blocks — the blocks mods declare while they load. Sealed once they all have. */
export function Blocks(opts: BlocksOpts) {
    const rows = new Map<string, BlockRow>()
    const shaped = Shaped({ media: opts.media, art: opts.art, shapes: opts.shapes })
    let sealed = false

    function create(name: unknown, def: unknown): { readonly name: string } {
        const mod = opts.running.loadingMod()
        if (sealed || !mod) throw err("CONTENT_SEALED", { detail: `${String(name)}: blocks are declared while mods load` })
        if (typeof name !== "string" || !NAME.test(name)) throw err("NAME_INVALID", { detail: `${JSON.stringify(name)} isn't prefix:lower_case` })
        if (!name.startsWith(`${mod.prefix}:`)) throw err("NAME_NOT_YOURS", { detail: `${mod.name} creates ${mod.prefix}:…, not ${name}` })
        if (rows.has(name)) throw err("NAME_TAKEN", { detail: `${name} was already declared` })
        for (const row of shape(mod, name, def)) {
            if (rows.has(row.name)) throw err("NAME_TAKEN", { detail: `${row.name} (${name}'s) was already declared` })
            rows.set(row.name, row)
        }
        return Object.freeze({ name: name })
    }

    /** Every block declared, and no more from now on. `sound`: a sound's media by its name (throws for one that isn't). */
    function seal(sound: (name: string) => string): BlockRow[] {
        sealed = true
        return [...rows.values()].map(row => row.charge ? { ...row, charge: arms.heard.burst(row.charge, v => (v === null ? null : sound(v))) } : row)
    }

    /** A block's rows: itself, and for a shape block, its twins (shaped.ts). */
    function shape(mod: ManifestMod, name: string, def: unknown): BlockRow[] {
        if (typeof def !== "object" || def === null) throw err("ARGUMENT_INVALID", { detail: `${name} needs a definition` })
        const base = common(mod, name, def)
        if (Reflect.get(def, "shape") !== undefined) return shaped.rows(mod, name, def, base)
        return [faced(mod, name, def, base)]
    }

    /** What every block says, whatever it looks like. */
    function common(mod: ManifestMod, name: string, def: object): Common {
        const matter: unknown = Reflect.get(def, "matter")
        const share: unknown = Reflect.get(def, "share")
        if (typeof matter !== "string") throw err("MATTER_UNKNOWN", { detail: `${name}: say what it's made of (matter)` })
        if (share !== undefined && (typeof share !== "number" || !(share > 0 && share <= 1))) throw err("ARGUMENT_INVALID", { detail: `${name}: share is more than 0, up to 1` })
        if (Reflect.get(def, "sounds") !== undefined) checks.unwired("a block's sounds")
        if (Reflect.get(def, "on") !== undefined) checks.unwired("a block's handlers (on)")
        const description: unknown = Reflect.get(def, "description") ?? describe(name)
        if (typeof description !== "string" || description === "") throw err("ARGUMENT_INVALID", { detail: `${name}: description is what players see it called` })
        const solid: unknown = Reflect.get(def, "solid") ?? true
        if (typeof solid !== "boolean") throw err("ARGUMENT_INVALID", { detail: `${name}: solid is true or false` })
        const station: unknown = Reflect.get(def, "station") ?? null
        if (station !== null && !STATIONS.includes(station as Station)) throw err("ARGUMENT_INVALID", { detail: `${name}: station is ${STATIONS.map(s => `"${s}"`).join(", ")}` })
        const icon: unknown = Reflect.get(def, "icon")
        const storage: unknown = Reflect.get(def, "storage") ?? null
        const slots: unknown = storage === null ? 0 : typeof storage === "object" ? Reflect.get(storage, "slots") : undefined
        if (typeof slots !== "number" || !Number.isInteger(slots) || slots < 0 || slots > 108)
            throw err("ARGUMENT_INVALID", { detail: `${name}: storage is { slots }, 1–108 (a chest's 27)` })
        if (slots > 0 && station !== null) throw err("ARGUMENT_INVALID", { detail: `${name}: a block is a store or a station, not both` })
        const climbable: unknown = Reflect.get(def, "climbable") ?? false
        if (typeof climbable !== "boolean") throw err("ARGUMENT_INVALID", { detail: `${name}: climbable is true or false` })
        const seat: unknown = Reflect.get(def, "seat") ?? null
        const height: unknown = seat === null ? 0 : typeof seat === "object" ? Reflect.get(seat, "height") : undefined
        if (typeof height !== "number" || !Number.isInteger(height) || height < 0 || height > 16)
            throw err("ARGUMENT_INVALID", { detail: `${name}: seat is { height }, in sixteenths, 1–16 (a chair's 7)` })
        const bed: unknown = Reflect.get(def, "bed") ?? false
        if (typeof bed !== "boolean") throw err("ARGUMENT_INVALID", { detail: `${name}: bed is true or false` })
        const mount: unknown = Reflect.get(def, "mount") ?? null
        if (mount !== null && mount !== "wall" && mount !== "ceiling") throw err("ARGUMENT_INVALID", { detail: `${name}: mount is "wall" or "ceiling"` })
        return {
            ...PLAIN,
            name: name, description: description, matter: matter, share: share ?? 1, charge: arms.charge(name, def),
            light: box.light(name, Reflect.get(def, "light")), solid: solid, aura: spells.aura(name, def), station: station as Station | null, storage: slots, mount: mount, climbable: climbable, seat: height, bed: bed, tags: tags.of(name, def),
            icon: icon === undefined ? null : opts.media.texture(mod, icon),
        }
    }

    /** A block of faces: a texture on a cube, or on its boxes; a door's. */
    function faced(mod: ManifestMod, name: string, def: object, base: Common): BlockRow {
        const texture: unknown = Reflect.get(def, "texture")
        const grain: unknown = Reflect.get(def, "grain") ?? false
        if (typeof grain !== "boolean") throw err("ARGUMENT_INVALID", { detail: `${name}: grain is true or false` })
        const boxed = box.of(name, Reflect.get(def, "box"))
        const swings: unknown = Reflect.get(def, "swings") ?? false
        if (typeof swings !== "boolean") throw err("ARGUMENT_INVALID", { detail: `${name}: swings is true or false, or "flat" for a block made from a shape` })
        if (swings && (boxed === null || !("fixed" in boxed) || grain))
            throw err("ARGUMENT_INVALID", { detail: `${name}: what swings is a box (a door's, along one edge), without a grain` })
        for (const only of ["opens", "away"])
            if (Reflect.get(def, only) !== undefined) throw err("ARGUMENT_INVALID", { detail: `${name}: ${only} is for a block made from a shape` })
        const height: unknown = Reflect.get(def, "height") ?? 1
        if (height !== 1 && height !== 2) throw err("ARGUMENT_INVALID", { detail: `${name}: height is 1 or 2 blocks` })
        const halves = height === 2 ? split(name, texture) : null
        return {
            ...base,
            tiles: tiles(mod, halves ? halves.lower : texture),
            box: boxed,
            grain: grain,
            swings: swings,
            upper: halves ? tiles(mod, halves.upper) : null,
        }
    }

    /** Two tall: its texture is each half's, { lower, upper }. */
    function split(name: string, texture: unknown): { lower: unknown; upper: unknown } {
        const lower: unknown = typeof texture === "object" && texture !== null ? Reflect.get(texture, "lower") : undefined
        const upper: unknown = typeof texture === "object" && texture !== null ? Reflect.get(texture, "upper") : undefined
        if (lower === undefined || upper === undefined)
            throw err("ARGUMENT_INVALID", { detail: `${name}: a block two tall has a texture for each half, { lower, upper }` })
        return { lower: lower, upper: upper }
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
