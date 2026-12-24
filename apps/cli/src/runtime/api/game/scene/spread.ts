// Spread: many of something, said once (sprint 197). `repeat` steps along a line at a spacing (lamp posts down a
// street, posts of a fence); `scatter` drops places at random in an area, kept apart and off what's built (crates in a
// yard, rubble in a ruin); `random` is a stream of numbers for a layout's own choices. Every one is seeded by the
// scene and a name of its own, so a scene laid twice is the same, and one spread changed moves no other. Pure.
import { err } from "../../../../errors"
import { picks } from "./mix"
import type { Flat } from "./sides"
import type { Rect } from "./site"

export type RepeatDef = { from: Flat; to: Flat; /** Blocks between each. */ every: number }
export type ScatterDef = {
    /** Corner to corner, on the ground. */
    from: Flat
    to: Flat
    count: number
    /** Blocks at least between any two (default 1). */
    apart?: number
    /** What none may fall in: buildings' footprints, by default every building's. */
    avoid?: readonly Rect[]
    /** Its own name, so its places are its own (default the order it was asked in). */
    seed?: string
}

export function Spread(opts: { seed: number; footprints: () => readonly Rect[] }) {
    let asked = 0

    /** Numbers 0 to 1, the same stream for the same name in the same scene. */
    function random(name: string): () => number {
        let i = 0
        const salt = text(name)
        return () => picks.hash(i++, salt, 0x51ED, opts.seed)
    }

    return {
        random: random,
        /** Each place from `from` toward `to`, `every` apart, both ends included when the spacing lands on them. */
        repeat(def: RepeatDef, fn: (at: Flat, i: number) => void): void {
            if (!(def.every > 0)) throw err("SCENE_INVALID", { detail: `repeat: every is above 0, not ${def.every}` })
            const [dx, dz] = [def.to[0] - def.from[0], def.to[1] - def.from[1]]
            const length = Math.hypot(dx, dz)
            const steps = Math.floor(length / def.every + 1e-9)
            for (let i = 0; i <= steps; i++) {
                const t = length === 0 ? 0 : (i * def.every) / length
                fn([Math.round(def.from[0] + dx * t), Math.round(def.from[1] + dz * t)], i)
            }
        },
        /** Up to `count` places in the area, `apart` from each other and out of what's avoided; fewer where they don't fit. */
        scatter(def: ScatterDef, fn: (at: Flat, i: number, random: () => number) => void): void {
            const next = random(def.seed ?? `scatter ${asked++}`)
            const [x0, x1] = [Math.min(def.from[0], def.to[0]), Math.max(def.from[0], def.to[0])]
            const [z0, z1] = [Math.min(def.from[1], def.to[1]), Math.max(def.from[1], def.to[1])]
            const apart = def.apart ?? 1
            const avoid = def.avoid ?? opts.footprints()
            const placed: Flat[] = []
            // a few tries a place: where they crowd, fewer are placed, never an endless search
            for (let tries = 0; placed.length < def.count && tries < def.count * 30; tries++) {
                const at: Flat = [x0 + Math.floor(next() * (x1 - x0 + 1)), z0 + Math.floor(next() * (z1 - z0 + 1))]
                if (avoid.some(r => at[0] >= r.x0 && at[0] <= r.x1 && at[1] >= r.z0 && at[1] <= r.z1)) continue
                if (placed.some(p => Math.hypot(p[0] - at[0], p[1] - at[1]) < apart)) continue
                placed.push(at)
                fn(at, placed.length - 1, next)
            }
        },
    }
}

export type SpreadT = ReturnType<typeof Spread>

/** A name as a number, the same every time. */
export function text(name: string): number {
    let h = 0x811C9DC5
    for (let i = 0; i < name.length; i++) h = Math.imul(h ^ name.charCodeAt(i), 0x01000193) >>> 0
    return h
}
