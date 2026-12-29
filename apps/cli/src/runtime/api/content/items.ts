import { err } from "../../../errors"
import { tags } from "./tags"
import { arms, type DetonatorRow, type GrenadeRow, type GunRow, type SpoutRow } from "./arms"
import { spells, type SpellRow } from "./spells"
import { gear } from "./gear"
import type { RunningT } from "../../running"
import { describe } from "./blocks"
import type { ArtT } from "../art"
import type { Voxels } from "../art/light"
import { holdOf, type HeldVoxels } from "./hold"
import type { Node } from "../shape"
import type { ShapesT } from "../shape"
import type { DesignRow } from "./machines"
import type { MediaT } from "./media"
import type { PartRow } from "./parts"

/** One item as the engine is sent it: a thing held in the hand, drawn by its icon. */
export type ItemRow = {
    readonly name: string
    readonly description: string
    /** A media name: shown in the inventory, and extruded into a thick sprite when held if it has no voxels. */
    readonly icon: string
    /** Its shape at the world's finest grain or finer, drawn in the hand, and where it's held; null for an item with only an icon. */
    readonly voxels: HeldVoxels | null
    /** Held one at a time, and listed with the tools: an axe, a pick. */
    readonly tool: boolean
    /** The hand tool it is, whatever it's made of: what it does is the form's (the engine's forms.json); null for none. */
    readonly form: string | null
    /** What it's made of (sprint 203): "bronze"; null for steel, or an item of no form. */
    readonly of: string | null
    /** What it is as a machine's part; null for an item that isn't one. */
    readonly part: PartRow | null
    /** What placing it stands there: a machine, or a part alone. */
    readonly design: DesignRow | null
    /** What it is as arms (sprint 154): a gun, a grenade, a detonator; null when it isn't. */
    readonly gun: GunRow | null
    readonly grenade: GrenadeRow | null
    readonly detonator: DetonatorRow | null
    /** A spout (sprint 189): the dig button pours its stream, R fills it; null when it isn't one. */
    readonly spout: SpoutRow | null
    /** What it is as a spell (sprint 184): the dig button casts it; null when it isn't one. */
    readonly spell: SpellRow | null
    /** An effect worn while it's held (sprint 184): a staff's mist, a blade's embers; null for none. */
    readonly aura: string | null
    /** The slot it's worn in: 1 head, 2 chest, 3 legs, 4 feet; 0 if it isn't (sprint 196). */
    readonly wear: number
    /** Right-clicked in hand, it's drunk: one gone, players.on("drink") told. */
    readonly drink: boolean
    /** What it is among others (sprint 201): "linen", "dye"; a recipe takes any with a tag. */
    readonly tags: readonly string[]
    /** A blade imbued: each melee blow also does `harm` of `element` (sprint 196). */
    readonly imbue: { element: string; harm: number } | null
}

/** A part a machine can be made of: its item, its shape, and where its grid's corner is in that shape's axes. */
export type PartOf = { readonly name: string; readonly shape: Node; readonly origin: Voxels["origin"] }
type Placed = { readonly part: PartRow | null; readonly design: DesignRow | null }

const NAME = /^[a-z0-9_]+:[a-z0-9_]+$/

/** Items — the hand-sized things mods declare while they load. Sealed once they all have. */
export function Items(opts: { running: RunningT; media: MediaT; art: ArtT; shapes: ShapesT }) {
    const rows = new Map<string, ItemRow>()
    const parts = new WeakMap<object, PartOf>()
    let sealed = false

    /** A plain item, as a mod declares one. */
    function create(name: unknown, def: unknown): { readonly name: string } {
        return declare(name, def, () => ({ part: null, design: null }))
    }

    /** An item that's placed as something: `placed` says what, given its voxels. */
    function declare(name: unknown, def: unknown, placed: (voxels: Voxels | null) => Placed): { readonly name: string } {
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
        const icon = Reflect.get(def, "icon") ?? (shape === undefined ? undefined : opts.art.api.icon(shape, { view: Reflect.get(def, "view") }))
        if (icon === undefined) throw err("ASSET_MISSING", { detail: `${name}: an item needs a shape, or an icon (a file, or art.texture)` })
        const form: unknown = Reflect.get(def, "form") ?? null
        if (form !== null && !(typeof form === "string" && gear.forms.includes(form))) throw err("ARGUMENT_INVALID", { detail: `${name}: form is one of ${gear.forms.join(", ")}` })
        const of = ofWhat(name, def, form)
        const armed = arms.item(name, def)
        const spell = spells.item(name, def)
        if (spell && (armed.gun || armed.grenade || armed.detonator || armed.spout)) throw err("ARGUMENT_INVALID", { detail: `${name}: an item is a spell or arms, not both` })
        // (a tool of a form is a tool, as are a gun, a spout and a detonator)
        const tool: unknown = Reflect.get(def, "tool") ?? (form !== null || armed.gun !== null || armed.detonator !== null || armed.spout !== null || spell !== null)
        if (typeof tool !== "boolean") throw err("ARGUMENT_INVALID", { detail: `${name}: tool is true or false` })
        if (form !== null && !tool) throw err("ARGUMENT_INVALID", { detail: `${name}: a ${form} is a tool` })
        // what the hand holds: the thing, or a model of what's too big to hold (a machine's own)
        const held = Reflect.get(def, "held") ?? shape
        const grain: unknown = Reflect.get(def, "grain") ?? 16
        if (grain !== 16 && grain !== 32) throw err("ARGUMENT_INVALID", { detail: `${name}: grain is 16 or 32 cells a metre` })
        const voxels = held === undefined ? null : opts.art.held(held, name, grain)
        const as = placed(voxels)
        const hold = holdOf(name, def, voxels)
        // (a machine's part is built at the world's grain: its boxes and joints are sixteenths)
        if (as.part && grain !== 16) throw err("ARGUMENT_INVALID", { detail: `${name}: a part is drawn in sixteenths (grain 16)` })
        rows.set(name, { name: name, description: description, icon: opts.media.texture(mod, icon), voxels: voxels && { ...voxels, hold: hold }, tool: tool, form: form, of: of, part: as.part, design: as.design, gun: armed.gun, grenade: armed.grenade, detonator: armed.detonator, spout: armed.spout, spell: spell, aura: spells.aura(name, def), wear: wearOf(name, def), drink: drinkOf(name, def), imbue: imbueOf(name, def), tags: tags.of(name, def) })
        const type = Object.freeze({ name: name })
        if (as.part && voxels) parts.set(type, { name: name, shape: opts.shapes.of(shape, `${name}'s shape`), origin: voxels.origin })
        return type
    }

    /** Every item declared, and no more from now on. `sound`: a sound's media by its name (throws for one that isn't). */
    function seal(sound: (name: string) => string): ItemRow[] {
        sealed = true
        const media = (v: string | null) => (v === null ? null : sound(v))
        return [...rows.values()].map(row => ({
            ...row,
            gun: row.gun && { ...row.gun, sound: media(row.gun.sound), reloadSound: media(row.gun.reloadSound) },
            grenade: row.grenade && { ...row.grenade, sound: media(row.grenade.sound) },
            spell: row.spell && { ...row.spell, sound: media(row.spell.sound), hitSound: media(row.spell.hitSound) },
        }))
    }

    /** The part behind what content.parts.create returned; null for anything else. */
    function partOf(v: unknown): PartOf | null {
        return typeof v === "object" && v !== null ? parts.get(v) ?? null : null
    }

    return { create: create, declare: declare, partOf: partOf, seal: seal }
}

export type ItemsT = ReturnType<typeof Items>

/** What it's made of: a material its form takes; null if it doesn't say. */
function ofWhat(name: string, def: object, form: string | null): string | null {
    const v: unknown = Reflect.get(def, "of")
    if (v === undefined) return null
    if (form === null) throw err("ARGUMENT_INVALID", { detail: `${name}: of is what a form's made of, and it has no form` })
    const material = gear.get(v)
    const taken = gear.taking(form)
    if (!taken.includes(material)) throw err("ARGUMENT_INVALID", { detail: `${name}: a ${form} can't be made of ${material.id}: it takes ${taken.map(m => m.id).join(", ")}` })
    return material.id
}

const WEAR = ["head", "chest", "legs", "feet"] as const
/** Which slot an item's worn in, 1–4; 0 if it says none. */
function wearOf(name: string, def: object): number {
    const v: unknown = Reflect.get(def, "wear")
    if (v === undefined) return 0
    const i = WEAR.indexOf(v as never)
    if (i < 0) throw err("ARGUMENT_INVALID", { detail: `${name}: wear is one of ${WEAR.join(", ")}` })
    return i + 1
}

function drinkOf(name: string, def: object): boolean {
    const v: unknown = Reflect.get(def, "drink")
    if (v !== undefined && typeof v !== "boolean") throw err("ARGUMENT_INVALID", { detail: `${name}: drink is true or false` })
    return v === true
}

const IMBUES = ["cold", "fire", "storm"] as const
function imbueOf(name: string, def: object): { element: string; harm: number } | null {
    const v: unknown = Reflect.get(def, "imbue")
    if (v === undefined) return null
    const element: unknown = typeof v === "object" && v !== null ? Reflect.get(v, "element") : undefined
    const harm: unknown = typeof v === "object" && v !== null ? Reflect.get(v, "harm") : undefined
    if (typeof element !== "string" || !IMBUES.includes(element as never)) throw err("ARGUMENT_INVALID", { detail: `${name}: imbue.element is one of ${IMBUES.join(", ")}` })
    if (typeof harm !== "number" || !(harm > 0 && harm <= 1000)) throw err("ARGUMENT_INVALID", { detail: `${name}: imbue.harm is a number over 0, at most 1000` })
    return { element: element, harm: harm }
}
