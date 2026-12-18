import { err } from "../../errors"

/** What a mod passes the API, checked where it arrives: mods are someone else's code. */
export const checks = {
    function<F>(value: F, what: string): F {
        if (typeof value !== "function") throw err("ARGUMENT_INVALID", { detail: `${what} must be a function` })
        return value
    },

    /** A Duration, in seconds. */
    seconds(d: unknown): number {
        if (typeof d !== "object" || d === null) throw err("ARGUMENT_INVALID", { detail: "a duration is { seconds?, minutes?, hours? }" })
        const part = (key: string): number => {
            const v: unknown = Reflect.get(d, key) ?? 0
            if (typeof v !== "number") throw err("ARGUMENT_INVALID", { detail: `a duration's ${key} is a number` })
            return v
        }
        const s = part("seconds") + part("minutes") * 60 + part("hours") * 3600
        if (!Number.isFinite(s) || s < 0) throw err("ARGUMENT_INVALID", { detail: `a duration can't be ${JSON.stringify(d)}` })
        return s
    },

    /** A permission's name: "kilns:light", a mod's prefix and its own name; or core's. */
    permission(name: unknown): string {
        if (typeof name !== "string" || !/^[a-z0-9_]+:[a-z0-9_]+$/.test(name))
            throw err("ARGUMENT_INVALID", { detail: `a permission is named prefix:name, like "kilns:light", not ${JSON.stringify(name)}` })
        return name
    },

    /** A position: three finite numbers, in blocks. */
    vec3(pos: unknown): readonly [number, number, number] {
        if (!Array.isArray(pos) || pos.length !== 3 || !pos.every(n => typeof n === "number" && Number.isFinite(n)))
            throw err("ARGUMENT_INVALID", { detail: `a position is [x, y, z], not ${JSON.stringify(pos)}` })
        return [pos[0], pos[1], pos[2]]
    },

    /** Plain data, as the store and schedules keep it: its JSON. Throws NOT_DATA naming what isn't. */
    data(value: unknown, what: string): string {
        const seen = new Set<object>()
        const walk = (v: unknown, path: string): void => {
            if (v === null || typeof v === "string" || typeof v === "boolean") return
            if (typeof v === "number") {
                if (!Number.isFinite(v)) throw err("NOT_DATA", { detail: `${path} is ${v}` })
                return
            }
            if (typeof v !== "object") throw err("NOT_DATA", { detail: `${path} is ${typeof v}` })
            if (seen.has(v)) throw err("NOT_DATA", { detail: `${path} refers to itself` })
            const proto: unknown = Object.getPrototypeOf(v)
            if (!Array.isArray(v) && proto !== Object.prototype && proto !== null)
                throw err("NOT_DATA", { detail: `${path} is a ${v.constructor?.name ?? "class instance"}` })
            seen.add(v)
            for (const [k, item] of Object.entries(v)) walk(item, Array.isArray(v) ? `${path}[${k}]` : `${path}.${k}`)
            seen.delete(v)
        }
        walk(value, what)
        return JSON.stringify(value)
    },

    /** An area: { min, max } in blocks, each corner included, as the six numbers the wire takes. */
    area(area: unknown): readonly number[] {
        if (typeof area !== "object" || area === null) throw err("ARGUMENT_INVALID", { detail: "an area is { min: [x, y, z], max: [x, y, z] }" })
        const min = checks.vec3(Reflect.get(area, "min"))
        const max = checks.vec3(Reflect.get(area, "max"))
        return [...min, ...max]
    },

    /** A block's name: "kilns:brick", or "air". */
    block(name: unknown): string {
        if (typeof name !== "string" || !(name === "air" || /^[a-z0-9_]+:[a-z0-9_]+$/.test(name)))
            throw err("ARGUMENT_INVALID", { detail: `a block is named prefix:name, like "kilns:brick", or "air", not ${JSON.stringify(name)}` })
        return name
    },

    unwired(what: string): never {
        throw err("NOT_WIRED", { detail: `${what} isn't wired yet` })
    },
}
