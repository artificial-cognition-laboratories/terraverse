import { err, type ErrorCode } from "../../errors"
import type { Rgba } from "../../image"

/**
 * read — the checks a mod's argument gets at the seam, each throwing `code` with where it
 * went wrong. Past these, nothing re-checks.
 */
export function reader(code: ErrorCode) {
    const invalid = (detail: string) => err(code, { detail: detail })

    function object(v: unknown, what: string): Record<string, unknown> {
        if (typeof v !== "object" || v === null || Array.isArray(v)) throw invalid(what)
        return v as Record<string, unknown>
    }

    /** An object with no keys but these: a misspelt one is said, not ignored. */
    function only(v: unknown, what: string, keys: readonly string[]): Record<string, unknown> {
        const d = object(v, `${what} is { ${keys.join(", ")} }`)
        for (const k of Object.keys(d)) if (!keys.includes(k)) throw invalid(`${what} has no ${k}: it takes ${keys.join(", ")}`)
        return d
    }

    function number(v: unknown, at: string, min: number, max: number): number {
        if (typeof v !== "number" || !Number.isFinite(v) || v < min || v > max) throw invalid(`${at} is a number from ${min} to ${max}, not ${JSON.stringify(v)}`)
        return v
    }

    function hex(v: unknown, at: string): Rgba {
        const m = typeof v === "string" ? /^#([0-9a-f]{3}|[0-9a-f]{6}|[0-9a-f]{8})$/i.exec(v) : null
        if (!m) throw invalid(`${at} is #rgb, #rrggbb or #rrggbbaa, not ${JSON.stringify(v)}`)
        const h = m[1]!.length === 3 ? [...m[1]!].map(c => c + c).join("") : m[1]!
        const n = (i: number) => parseInt(h.slice(i, i + 2), 16)
        return [n(0), n(2), n(4), h.length === 8 ? n(6) : 255]
    }

    /** A point or size: [x, y] (z is 0) or [x, y, z], each within ±limit. */
    function vec(v: unknown, at: string, limit: number): [number, number, number] {
        if (!Array.isArray(v) || (v.length !== 2 && v.length !== 3)) throw invalid(`${at} is [x, y] or [x, y, z], not ${JSON.stringify(v)}`)
        const n = v.map((c: unknown, i) => number(c, `${at}[${i}]`, -limit, limit))
        return [n[0]!, n[1]!, n[2] ?? 0]
    }

    function oneOf<T extends string | number>(v: unknown, at: string, options: readonly T[]): T {
        if (!options.includes(v as T)) throw invalid(`${at} is ${options.map(o => JSON.stringify(o)).join(" or ")}, not ${JSON.stringify(v)}`)
        return v as T
    }

    return { invalid: invalid, object: object, only: only, number: number, hex: hex, vec: vec, oneOf: oneOf }
}

export type Reader = ReturnType<typeof reader>
