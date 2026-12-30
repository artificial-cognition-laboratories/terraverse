import { checks } from "./checks"

/** A shot as the engine is sent it: what leaves the muzzle, or a casing's fragment. */
export type ShotRow = {
    /** m/s as it leaves */
    readonly speed: number
    readonly grams: number
    /** its diameter, mm: what the air pushes on */
    readonly mm: number
}

/** What goes off: a grenade's, a rocket's where it lands, a charge's. */
export type BurstRow = {
    readonly joules: number
    /** Its casing, flying apart: how many, each one, and how far off the way it faces they go (180: every way). */
    readonly fragments: number
    readonly fragment: ShotRow
    readonly cone: number
    /** m round it set alight. */
    readonly fire: number
    /** The effect played there, in place of the engine's own blast; null: that one. */
    readonly effect: string | null
    /** What it sounds like: a mod's sound, as a gun's; null: silent. */
    readonly sound: string | null
}

const NO_FRAGMENT: ShotRow = { speed: 1, grams: 0.01, mm: 1 }

/** A burst as a mod writes it, checked. */
export function burstOf(name: string, field: string, v: unknown): BurstRow {
    const b = checks.object(name, field, v)
    const get = (f: string): unknown => Reflect.get(b, f)
    const fragments = checks.within(name, `${field}.fragments`, get("fragments") ?? 0, 0, 2000)
    if (fragments > 0 && get("fragment") === undefined) throw checks.invalid(name, `${field}.fragment is what each of its fragments is`)
    return {
        joules: checks.within(name, `${field}.joules`, get("joules") ?? 0, 0, 1e9),
        fragments: fragments,
        fragment: fragments > 0 ? shotOf(name, `${field}.fragment`, checks.object(name, `${field}.fragment`, get("fragment"))) : NO_FRAGMENT,
        cone: checks.within(name, `${field}.cone`, get("cone") ?? 180, 1, 180),
        fire: checks.within(name, `${field}.fire`, get("fire") ?? 0, 0, 16),
        effect: checks.effect(name, `${field}.effect`, get("effect")),
        sound: checks.sound(name, `${field}.sound`, get("sound")),
    }
}

/** A shot's three numbers, checked. */
export function shotOf(name: string, field: string, v: object): ShotRow {
    return {
        speed: checks.within(name, `${field}.speed`, Reflect.get(v, "speed"), 1, 3000),
        grams: checks.within(name, `${field}.grams`, Reflect.get(v, "grams"), 0.01, 10000),
        mm: checks.within(name, `${field}.mm`, Reflect.get(v, "mm"), 0.1, 200),
    }
}
