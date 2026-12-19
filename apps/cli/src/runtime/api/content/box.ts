import { err } from "../../../errors"

/** A box in a block, in sixteenths from its corner: [x1, y1, z1, x2, y2, z2], each 0–16. */
export type Box = readonly [number, number, number, number, number, number]

/** A block's shape as the engine is sent it: boxes standing as placed, or mounted on what it was placed against. */
export type BoxRow =
    | { readonly fixed: readonly Box[] }
    | { readonly floor: Box; readonly wall: Box; readonly ceiling: Box }

/** A block's own shape, when it isn't a whole cube (BlockDef's box and light). */
export const box = {
    /** Its shape, or null for a whole cube. */
    of(name: string, value: unknown): BoxRow | null {
        if (value === undefined) return null
        if (Array.isArray(value) && value.length > 0 && Array.isArray(value[0]))
            return { fixed: value.map((b: unknown) => one(name, b)) }
        if (Array.isArray(value)) return { fixed: [one(name, value)] }
        if (typeof value !== "object" || value === null) throw invalid(name)
        const floor = one(name, Reflect.get(value, "floor"))
        const wall = one(name, Reflect.get(value, "wall"))
        const ceiling: unknown = Reflect.get(value, "ceiling")
        // hung from a ceiling, it's what stands on a floor turned upside down, unless it says otherwise
        return { floor: floor, wall: wall, ceiling: ceiling === undefined ? flipped(floor) : one(name, ceiling) }
    },

    /** 0–14: how bright it shines; 0 for a block that doesn't. */
    light(name: string, value: unknown): number {
        if (value === undefined) return 0
        if (typeof value !== "number" || !Number.isInteger(value) || value < 0 || value > 14)
            throw err("ARGUMENT_INVALID", { detail: `${name}: light is a whole number from 0 (none) to 14 (the sun's)` })
        return value
    },
}

function one(name: string, value: unknown): Box {
    if (!isBox(value)) throw invalid(name)
    const [x1, y1, z1, x2, y2, z2] = value
    if (!(x1 < x2 && y1 < y2 && z1 < z2)) throw err("ARGUMENT_INVALID", { detail: `${name}: a box runs from its low corner to its high one` })
    return [x1, y1, z1, x2, y2, z2]
}

function isBox(value: unknown): value is Box {
    return Array.isArray(value) && value.length === 6 && value.every(n => typeof n === "number" && n >= 0 && n <= 16)
}

function flipped(b: Box): Box {
    return [b[0], 16 - b[4], b[2], b[3], 16 - b[1], b[5]]
}

function invalid(name: string) {
    return err("ARGUMENT_INVALID", { detail: `${name}: box is [x1, y1, z1, x2, y2, z2] in sixteenths (0–16), a list of them, or { floor, wall, ceiling? }` })
}
