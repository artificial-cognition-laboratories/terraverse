import { err } from "../../../../errors"

const NAME = /^[a-z0-9_]+:[a-z0-9_]+$/

const invalid = (name: string, detail: string) => err("ARGUMENT_INVALID", { detail: `${name}: ${detail}` })

/** checks — what a mod wrote of a weapon, a field at a time, into what the engine reads; each refusal names the item and the field. */
export const checks = {
    invalid: invalid,
    object(name: string, field: string, v: unknown): object {
        if (typeof v !== "object" || v === null) throw invalid(name, `${field} is an object`)
        return v
    },
    positive(name: string, field: string, v: unknown): number {
        if (typeof v !== "number" || !(v > 0) || !Number.isFinite(v)) throw invalid(name, `${field} is a number above 0`)
        return v
    },
    whole(name: string, field: string, v: unknown): number {
        if (typeof v !== "number" || !Number.isInteger(v) || v < 1 || v > 1000) throw invalid(name, `${field} is a whole number, 1 to 1000`)
        return v
    },
    within(name: string, field: string, v: unknown, lo: number, hi: number): number {
        if (typeof v !== "number" || !(v >= lo && v <= hi)) throw invalid(name, `${field} is a number from ${lo} to ${hi}`)
        return v
    },
    flag(name: string, field: string, v: unknown): boolean {
        if (v !== undefined && typeof v !== "boolean") throw invalid(name, `${field} is true or false`)
        return v === true
    },
    oneOf<T extends string>(name: string, field: string, v: unknown, all: readonly T[]): T {
        const found = all.find(a => a === v)
        if (found === undefined) throw invalid(name, `${field} is one of ${all.join(", ")}`)
        return found
    },
    /** An effect a mod names (prefix:name); null when it's left out. */
    effect(name: string, field: string, v: unknown): string | null {
        if (v === undefined || v === null) return null
        if (typeof v !== "string" || !NAME.test(v)) throw invalid(name, `${field} is an effect's name`)
        return v
    },
    /** A sound a mod names (prefix:name); null when it's left out. Its file's checked once every mod's sounds are known (Items.seal). */
    sound(name: string, field: string, v: unknown): string | null {
        if (v === undefined) return null
        if (typeof v !== "string" || !NAME.test(v)) throw invalid(name, `${field} is a sound's name, prefix:name`)
        return v
    },
    item(name: string, field: string, v: unknown, what: string): string {
        if (typeof v !== "string" || !NAME.test(v)) throw invalid(name, `${field} is ${what}`)
        return v
    },
}
