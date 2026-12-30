import { err } from "../../../errors"
import { armsChecks } from "./arms"

// What an item is as a spell (sprint 184): what casting it does, checked here into a row the engine runs. It plays
// an effect, and what it reaches it heats or chills, harms and pushes.

/** A spell as the engine is sent it. */
export type SpellRow = {
    readonly kind: (typeof KINDS)[number]
    /** The effect played where it's cast (a bolt's: following it as it flies). */
    readonly effect: string
    /** A bolt's, played where it lands; null for none. */
    readonly impact: string | null
    /** The sound it makes cast, and where it lands: a mod's sound's name (its media's once sealed); null: silent. */
    readonly sound: string | null
    readonly hitSound: string | null
    /** m: how far what it does reaches */
    readonly reach: number
    /** A bolt's: m it flies at most, m/s it flies at. */
    readonly range: number
    readonly speed: number
    /** K what's reached is brought to; null: it's neither heated nor chilled. */
    readonly temperature: number | null
    readonly harm: number
    /** What its harm is made of: armour and wards are by it (sprint 196). */
    readonly element: (typeof ELEMENTS)[number]
    /** m/s */
    readonly push: number
    /** s */
    readonly cooldown: number
    /** How many: a chain's jumps, a line's novas, a storm's falls, a bolt's loosed at once. */
    readonly count: number
    /** s between each of a line's or storm's. */
    readonly every: number
    /** m: how far round where it's aimed a storm's falls are spread. */
    readonly spread: number
    /** m over where it's aimed a fall starts. */
    readonly height: number
    /** A bolt's (sprint 196): degrees its `count` are fanned over; degrees a second it turns toward a body ahead;
     * bodies it passes through before it lands. */
    readonly fan: number
    readonly homing: number
    readonly pierce: number
}

const ELEMENTS = ["physical", "cold", "fire", "storm"] as const
const KINDS = ["nova", "slam", "bolt", "chain", "line", "fall", "storm"] as const
const NAME = /^[a-z0-9_]+:[a-z0-9_]+$/

export const spells = {
    /** What `def`'s aura is: an effect's name, worn while it's held; null for none. */
    aura(name: string, def: object): string | null {
        const v: unknown = Reflect.get(def, "aura")
        return v === undefined ? null : effect(name, "aura", v)
    },
    /** What `def`'s spell is; null when it has none. Refused, naming the field, when it isn't one. */
    item(name: string, def: object): SpellRow | null {
        const v: unknown = Reflect.get(def, "spell")
        if (v === undefined) return null
        if (typeof v !== "object" || v === null) throw err("ARGUMENT_INVALID", { detail: `${name}: spell is an object` })
        const kind: unknown = Reflect.get(v, "kind")
        if (typeof kind !== "string" || !KINDS.includes(kind as never)) throw err("ARGUMENT_INVALID", { detail: `${name}: spell.kind is one of ${KINDS.join(", ")}` })
        const temperature: unknown = Reflect.get(v, "temperature") ?? null
        return {
            kind: kind as SpellRow["kind"],
            effect: effect(name, "spell.effect", Reflect.get(v, "effect")),
            impact: Reflect.get(v, "impact") === undefined ? null : effect(name, "spell.impact", Reflect.get(v, "impact")),
            sound: armsChecks.sound(name, "spell.sound", Reflect.get(v, "sound")),
            hitSound: armsChecks.sound(name, "spell.hitSound", Reflect.get(v, "hitSound")),
            reach: between(name, "spell.reach", Reflect.get(v, "reach"), 0.5, 32),
            range: between(name, "spell.range", Reflect.get(v, "range") ?? 60, 1, 200),
            speed: between(name, "spell.speed", Reflect.get(v, "speed") ?? 30, 1, 300),
            temperature: temperature === null ? null : between(name, "spell.temperature", temperature, 1, 5000),
            harm: between(name, "spell.harm", Reflect.get(v, "harm") ?? 0, 0, 1000),
            element: elementOf(name, Reflect.get(v, "element") ?? "physical"),
            push: between(name, "spell.push", Reflect.get(v, "push") ?? 0, 0, 100),
            cooldown: between(name, "spell.cooldown", Reflect.get(v, "cooldown"), 0.05, 600),
            count: Math.round(between(name, "spell.count", Reflect.get(v, "count") ?? 1, 1, 64)),
            every: between(name, "spell.every", Reflect.get(v, "every") ?? 0.1, 0, 10),
            spread: between(name, "spell.spread", Reflect.get(v, "spread") ?? 0, 0, 64),
            height: between(name, "spell.height", Reflect.get(v, "height") ?? 30, 1, 200),
            fan: between(name, "spell.fan", Reflect.get(v, "fan") ?? 0, 0, 180),
            homing: between(name, "spell.homing", Reflect.get(v, "homing") ?? 0, 0, 1080),
            pierce: Math.round(between(name, "spell.pierce", Reflect.get(v, "pierce") ?? 0, 0, 32)),
        }
    },
}

function elementOf(name: string, v: unknown): SpellRow["element"] {
    if (typeof v !== "string" || !ELEMENTS.includes(v as never)) throw err("ARGUMENT_INVALID", { detail: `${name}: spell.element is one of ${ELEMENTS.join(", ")}` })
    return v as SpellRow["element"]
}

function effect(name: string, field: string, v: unknown): string {
    if (typeof v !== "string" || !NAME.test(v)) throw err("ARGUMENT_INVALID", { detail: `${name}: ${field} is an effect's name (content.effects)` })
    return v
}

function between(name: string, field: string, v: unknown, lo: number, hi: number): number {
    if (typeof v !== "number" || !(v >= lo && v <= hi)) throw err("ARGUMENT_INVALID", { detail: `${name}: ${field} is a number from ${lo} to ${hi}` })
    return v
}
