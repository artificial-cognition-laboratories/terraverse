import { err } from "../../../errors"

// What an item or a block is as arms (sprint 154): the numbers a mod gives the engine's mechanisms, checked
// here into rows the engine reads. A shot is a mass at a speed, slowed by the air: a bullet, a pellet, a fragment.

/** A shot as the engine is sent it: what leaves the muzzle, or a grenade's casing. */
export type ShotRow = {
    /** m/s as it leaves */
    readonly speed: number
    readonly grams: number
    /** its diameter, mm: what the air pushes on */
    readonly mm: number
}

/** A gun: what it fires, how fast, how many it holds. */
export type GunRow = {
    /** The item it's loaded with. */
    readonly round: string
    readonly shot: ShotRow
    /** Shots a second at most. */
    readonly rate: number
    /** Fires for as long as it's held, rather than once a press. */
    readonly auto: boolean
    /** Shots each round fires (a shotgun's pellets). */
    readonly pellets: number
    /** Degrees each strays at most from where it's aimed. */
    readonly spread: number
    readonly magazine: number
    /** s to load it again. */
    readonly reload: number
    /** The effects it plays in place of its plain flash and spark (sprint 184): each an effect's name, or null. */
    readonly effects: { readonly muzzle: string | null; readonly impact: string | null }
}

/** A grenade: thrown, it goes off after its fuse. */
export type GrenadeRow = {
    /** s from its throw */
    readonly fuse: number
    readonly joules: number
    /** m/s it's thrown at */
    readonly throw: number
    /** Its casing, flying apart: how many, and each one. */
    readonly fragments: number
    readonly fragment: ShotRow
}

/** A detonator: sets off the charges its holder placed within range (m). */
export type DetonatorRow = { readonly range: number }

/** A charge: a block that goes off with this energy, when it's set off. */
export type ChargeRow = { readonly joules: number }

/** The arms an item declares: each null when it isn't that. */
export type ItemArms = { readonly gun: GunRow | null; readonly grenade: GrenadeRow | null; readonly detonator: DetonatorRow | null }

export const arms = {
    /** What `def` says it is as arms; refused, naming the field, when a number isn't one. */
    item(name: string, def: object): ItemArms {
        const gun = Reflect.get(def, "gun")
        const grenade = Reflect.get(def, "grenade")
        const detonator = Reflect.get(def, "detonator")
        const out: ItemArms = {
            gun: gun === undefined ? null : gunOf(name, gun),
            grenade: grenade === undefined ? null : grenadeOf(name, grenade),
            detonator: detonator === undefined ? null : { range: positive(name, "detonator.range", Reflect.get(object(name, "detonator", detonator), "range")) },
        }
        if ([out.gun, out.grenade, out.detonator].filter(a => a !== null).length > 1)
            throw err("ARGUMENT_INVALID", { detail: `${name}: an item is one of a gun, a grenade or a detonator` })
        if (Reflect.get(def, "form") !== undefined && (out.gun || out.grenade || out.detonator))
            throw err("ARGUMENT_INVALID", { detail: `${name}: a hand tool of a form isn't arms too` })
        return out
    },
    /** What a block's `charge` says; null when it has none. */
    charge(name: string, def: object): ChargeRow | null {
        const charge = Reflect.get(def, "charge")
        if (charge === undefined) return null
        return { joules: positive(name, "charge.joules", Reflect.get(object(name, "charge", charge), "joules")) }
    },
}

function gunOf(name: string, v: unknown): GunRow {
    const gun = object(name, "gun", v)
    const round: unknown = Reflect.get(gun, "round")
    if (typeof round !== "string" || !/^[a-z0-9_]+:[a-z0-9_]+$/.test(round))
        throw err("ARGUMENT_INVALID", { detail: `${name}: gun.round is the item it's loaded with` })
    const auto: unknown = Reflect.get(gun, "auto") ?? false
    if (typeof auto !== "boolean") throw err("ARGUMENT_INVALID", { detail: `${name}: gun.auto is true or false` })
    return {
        round: round,
        shot: shotOf(name, "gun", gun),
        rate: positive(name, "gun.rate", Reflect.get(gun, "rate")),
        auto: auto,
        pellets: whole(name, "gun.pellets", Reflect.get(gun, "pellets") ?? 1),
        spread: atLeast(name, "gun.spread", Reflect.get(gun, "spread") ?? 0, 0, 45),
        magazine: whole(name, "gun.magazine", Reflect.get(gun, "magazine")),
        reload: atLeast(name, "gun.reload", Reflect.get(gun, "reload"), 0, 60),
        effects: gunEffects(name, Reflect.get(gun, "effects")),
    }
}

function gunEffects(name: string, v: unknown): GunRow["effects"] {
    if (v === undefined) return { muzzle: null, impact: null }
    const e = object(name, "gun.effects", v)
    const one = (field: "muzzle" | "impact") => {
        const f: unknown = Reflect.get(e, field) ?? null
        if (f !== null && (typeof f !== "string" || !NAME.test(f))) throw err("ARGUMENT_INVALID", { detail: `${name}: gun.effects.${field} is an effect's name` })
        return f
    }
    return { muzzle: one("muzzle"), impact: one("impact") }
}

const NAME = /^[a-z0-9_]+:[a-z0-9_]+$/

function grenadeOf(name: string, v: unknown): GrenadeRow {
    const grenade = object(name, "grenade", v)
    const fragment = object(name, "grenade.fragment", Reflect.get(grenade, "fragment"))
    return {
        fuse: atLeast(name, "grenade.fuse", Reflect.get(grenade, "fuse"), 0, 60),
        joules: positive(name, "grenade.joules", Reflect.get(grenade, "joules")),
        throw: positive(name, "grenade.throw", Reflect.get(grenade, "throw")),
        fragments: atLeast(name, "grenade.fragments", Reflect.get(grenade, "fragments") ?? 0, 0, 2000),
        fragment: shotOf(name, "grenade.fragment", fragment),
    }
}

function shotOf(name: string, field: string, v: object): ShotRow {
    return {
        speed: atLeast(name, `${field}.speed`, Reflect.get(v, "speed"), 1, 3000),
        grams: atLeast(name, `${field}.grams`, Reflect.get(v, "grams"), 0.01, 1000),
        mm: atLeast(name, `${field}.mm`, Reflect.get(v, "mm"), 0.1, 100),
    }
}

function object(name: string, field: string, v: unknown): object {
    if (typeof v !== "object" || v === null) throw err("ARGUMENT_INVALID", { detail: `${name}: ${field} is an object` })
    return v
}

function positive(name: string, field: string, v: unknown): number {
    if (typeof v !== "number" || !(v > 0) || !Number.isFinite(v)) throw err("ARGUMENT_INVALID", { detail: `${name}: ${field} is a number above 0` })
    return v
}

function whole(name: string, field: string, v: unknown): number {
    if (typeof v !== "number" || !Number.isInteger(v) || v < 1 || v > 1000) throw err("ARGUMENT_INVALID", { detail: `${name}: ${field} is a whole number, 1 to 1000` })
    return v
}

function atLeast(name: string, field: string, v: unknown, lo: number, hi: number): number {
    if (typeof v !== "number" || !(v >= lo && v <= hi)) throw err("ARGUMENT_INVALID", { detail: `${name}: ${field} is a number from ${lo} to ${hi}` })
    return v
}
