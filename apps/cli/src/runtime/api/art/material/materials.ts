import type { Rgba } from "../../../../image"
import { key } from "../../key"
import { reader } from "../../read"
import type { Pattern } from "./pattern"

/** A material: a substance, and how it looks. What it weighs and how it breaks come from the substance. */
export type Material = {
    readonly matter: string
    readonly ramp: readonly Rgba[]      // darkest first
    readonly worn: Rgba | null          // what shows where its edges are rubbed
    readonly rough: number
    readonly metal: number
    readonly glow: boolean
    readonly fleck: number              // 0–1: how much a shape's cell differs from the next
    readonly pattern: Pattern
    readonly seed: number
    /** The world's block it is, laid (art.block): a shape of it laid into the world fills its sixteenths with this */
    readonly block: string | null
    /** What it is (key.ts): its checked definition. A shape of it, and a face drawn of it, are keyed by this. */
    readonly key: string
}

const read = reader("ART_INVALID")
const AXES = { x: 0, y: 1, z: 2 } as const
const KEYS = new Set(["matter", "base", "worn", "pattern", "rough", "metal", "glow", "fleck", "seed"])
const PATTERNS = new Set(["blotch", "grain", "crystals", "bricks", "speck", "flicker", "weave"])

/**
 * Materials — what art.material makes: a handle the mod holds and passes to shapes and
 * faces, and the checked Material behind it. A handle is only ever one we made.
 */
export function Materials(_opts: Record<string, never>) {
    const known = new WeakMap<object, Material>()

    function create(def: unknown): object {
        const d = read.object(def, "art.material takes { matter, base, worn?, pattern?, rough?, metal?, glow?, fleck?, seed? }")
        for (const k of Object.keys(d)) if (!KEYS.has(k)) throw read.invalid(`art.material has no ${k}: it takes ${[...KEYS].join(", ")}`)
        if (typeof d.matter !== "string" || !/^[a-z0-9_:]+$/.test(d.matter)) throw read.invalid(`matter is the substance it's made of ("wood", "bronze"), not ${JSON.stringify(d.matter)}`)
        if (!Array.isArray(d.base) || d.base.length < 1 || d.base.length > 8) throw read.invalid("base is 1 to 8 colours, darkest first")
        const looks = {
            matter: d.matter,
            ramp: d.base.map((c: unknown, i) => read.hex(c, `base[${i}]`)),
            worn: d.worn === undefined ? null : read.hex(d.worn, "worn"),
            rough: read.number(d.rough ?? 0.8, "rough", 0, 1),
            metal: read.number(d.metal ?? 0, "metal", 0, 1),
            glow: flag(d.glow, "glow"),
            pattern: pattern(d.pattern),
            seed: read.number(d.seed ?? 1, "seed", 0, 1e9),
        }
        const fleck = read.number(d.fleck ?? 1, "fleck", 0, 1)
        // (one that doesn't say keeps the key it had before there was a fleck: what's baked of it is found)
        const m: Material = { ...looks, fleck: fleck, block: null, key: key("material", fleck === 1 ? looks : { ...looks, fleck: fleck }) }
        const handle = Object.freeze({ matter: m.matter })
        known.set(handle, m)
        return handle
    }

    /** A block of the world as a material (art.block): what a shape laid into the world is made of. Drawn grey. */
    function block(name: unknown): object {
        if (typeof name !== "string" || !/^[a-z0-9_]+:[a-z0-9_]+$/.test(name)) throw read.invalid(`art.block takes a block's name ("core:stone_bricks"), not ${JSON.stringify(name)}`)
        const looks = { matter: name, ramp: [read.hex("#8c8c8c", "grey")], worn: null, rough: 0.8, metal: 0, glow: false, fleck: 1, pattern: pattern(undefined), seed: 1 }
        const m: Material = { ...looks, block: name, key: key("block", { name: name }) }
        const handle = Object.freeze({ block: name })
        known.set(handle, m)
        return handle
    }

    /** The material behind a handle, or `fail` saying where it was expected. */
    function of(v: unknown, fail: (detail: string) => Error, at: string): Material {
        const m = typeof v === "object" && v !== null ? known.get(v) : undefined
        if (!m) throw fail(`${at} is what art.material returns`)
        return m
    }

    return { create: create, block: block, of: of }
}

export type MaterialsT = ReturnType<typeof Materials>

function flag(v: unknown, at: string): boolean {
    if (v !== undefined && typeof v !== "boolean") throw read.invalid(`${at} is true or false`)
    return v === true
}

function pattern(v: unknown): Pattern {
    if (v === undefined) return { blotch: 0.5, grain: null, crystals: null, bricks: null, speck: 0, flicker: 0 }
    const p = read.object(v, "pattern is { blotch?, grain?, crystals?, bricks?, speck?, flicker?, weave? }")
    for (const k of Object.keys(p)) if (!PATTERNS.has(k)) throw read.invalid(`pattern has no ${k}: it takes ${[...PATTERNS].join(", ")}`)
    const g = p.grain === undefined ? null : read.object(p.grain, "pattern.grain is { along, scale, wobble?, lines? }")
    const c = p.crystals === undefined ? null : read.object(p.crystals, "pattern.crystals is { size, mix }")
    const b = p.bricks === undefined ? null : read.object(p.bricks, "pattern.bricks is { w, h, mortar? }")
    const w = p.weave === undefined ? null : read.object(p.weave, "pattern.weave is { scale, mix? }")
    return {
        // (only when it's given: one without keeps the key it had before there was a weave)
        ...(w && { weave: { scale: read.number(w.scale ?? 0.5, "pattern.weave.scale", 0.25, 16), mix: read.number(w.mix ?? 0.5, "pattern.weave.mix", 0, 1) } }),
        blotch: read.number(p.blotch ?? 0.5, "pattern.blotch", 0, 1),
        grain: g && {
            along: AXES[read.oneOf(g.along ?? "y", "pattern.grain.along", ["x", "y", "z"] as const)],
            scale: read.number(g.scale ?? 2.5, "pattern.grain.scale", 0.5, 16),
            wobble: read.number(g.wobble ?? 0.3, "pattern.grain.wobble", 0, 1),
            lines: read.number(g.lines ?? 0.2, "pattern.grain.lines", 0, 1),
        },
        crystals: c && { size: read.number(c.size ?? 1.5, "pattern.crystals.size", 0.5, 16), mix: read.number(c.mix ?? 0.5, "pattern.crystals.mix", 0, 1) },
        bricks: b && {
            w: read.number(b.w ?? 4, "pattern.bricks.w", 1, 16),
            h: read.number(b.h ?? 2.5, "pattern.bricks.h", 1, 16),
            mortar: read.number(b.mortar ?? 0.5, "pattern.bricks.mortar", 0, 4),
        },
        speck: read.number(p.speck ?? 0, "pattern.speck", 0, 1),
        flicker: read.number(p.flicker ?? 0, "pattern.flicker", 0, 1),
    }
}
