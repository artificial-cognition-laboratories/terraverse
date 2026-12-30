import { noise, type P3 } from "./noise"

/** How a material's surface varies, checked. Every field optional; none is a plain surface. */
export type Pattern = {
    readonly blotch: number
    readonly grain: { readonly along: 0 | 1 | 2; readonly scale: number; readonly wobble: number; readonly lines: number } | null
    readonly crystals: { readonly size: number; readonly mix: number } | null
    readonly bricks: { readonly w: number; readonly h: number; readonly mortar: number } | null
    readonly speck: number
    readonly flicker: number
    readonly weave?: { readonly scale: number; readonly mix: number }
}

/**
 * pattern — how much a material's surface lifts or sinks the light at a point in its own
 * frame: a shade offset, around 0. Light is the style stage's business, never this one's.
 */
export const pattern = {
    at(pt: Pattern, p: P3, tile: number, seed: number): number {
        let out = pt.blotch * 0.18 * (noise.value(p, [5, 5, 5], tile, seed) - 0.5) * 2
        if (pt.grain) out += grain(pt.grain, p, tile, seed)
        if (pt.crystals) out += (noise.cell(p, pt.crystals.size, tile, seed + 7) - 0.5) * 0.5 * pt.crystals.mix
        if (pt.speck && noise.cell(p, 1, tile, seed + 11) < pt.speck) out -= 0.22
        if (pt.bricks) out += bricks(pt.bricks, p)
        if (pt.weave) out += weave(pt.weave, p)
        return out
    },
}

/** Streaks along an axis, wandering a little, with a darker line every `scale` across. */
function grain(g: NonNullable<Pattern["grain"]>, p: P3, tile: number, seed: number): number {
    const across = g.along === 0 ? 1 : 0
    const scale: [number, number, number] = [g.scale, g.scale, g.scale]
    scale[g.along] = g.scale * 5
    const q: [number, number, number] = [p[0], p[1], p[2]]
    q[across] += g.wobble * 3 * (noise.value(p, [6, 6, 6], tile, seed + 3) - 0.5)
    let out = (noise.value(q, scale, tile, seed + 5) - 0.5) * 0.4
    const period = tile ? tile / Math.max(1, Math.round(tile / g.scale)) : g.scale
    const f = (((q[across] / period) % 1) + 1) % 1
    if (f < g.lines) out -= 0.16
    return out
}

/** Over and under, turn about: each thread's crossing light or dark against the next. */
function weave(w: NonNullable<Pattern["weave"]>, p: P3): number {
    const over = Math.floor(p[0] / w.scale) + Math.floor(p[1] / w.scale) + Math.floor(p[2] / w.scale)
    return (over & 1 ? 0.3 : -0.3) * w.mix
}

/** Courses of bricks, each its own tone, mortar between. */
function bricks(b: NonNullable<Pattern["bricks"]>, p: P3): number {
    const row = Math.floor(p[1] / b.h)
    const off = (row & 1) * b.w / 2
    const inRow = p[1] - row * b.h
    const hx = (((p[0] + off) % b.w) + b.w) % b.w
    const hz = (((p[2] + off) % b.w) + b.w) % b.w
    if (inRow < b.mortar || hx < b.mortar || hz < b.mortar) return -0.28
    return (noise.hash(row, Math.floor((p[0] + off) / b.w), Math.floor((p[2] + off) / b.w), 17) - 0.5) * 0.2
}
