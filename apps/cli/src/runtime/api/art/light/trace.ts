import type { Material } from "../material"
import { noise, pattern } from "../material"
import { vec, type Node, type V3 } from "../../shape"
import type { Camera } from "./camera"

/** One pixel, its subsamples taken: the material most of it shows, how lit, and how far. */
export type Px = { readonly mat: Material | null; readonly shade: number; readonly depth: number }

const SS = 4   // subsamples a side

/**
 * trace — what a camera sees through each pixel: rays marched through the distance field,
 * lit from the top-left, with shadows and occlusion so a recess reads.
 */
export const trace = {
    pixel(n: Node, cam: Camera, x: number, y: number): Px {
        const tally = new Map<Material, { n: number; shade: number; depth: number }>()
        let hits = 0
        for (let j = 0; j < SS; j++) for (let i = 0; i < SS; i++) {
            const h = ray(n, cam, x + (i + 0.5) / SS, y + (j + 0.5) / SS)
            if (!h) continue
            hits++
            const t = tally.get(h.mat) ?? { n: 0, shade: 0, depth: 0 }
            tally.set(h.mat, { n: t.n + 1, shade: t.shade + h.shade, depth: t.depth + h.t })
        }
        if (hits < (SS * SS) / 2) return { mat: null, shade: 0, depth: Infinity }
        let best: Material | null = null, bt = { n: 0, shade: 0, depth: 0 }
        for (const [m, t] of tally) if (t.n > bt.n) { best = m; bt = t }
        return { mat: best, shade: bt.shade / bt.n, depth: bt.depth / bt.n }
    },
}

function ray(n: Node, cam: Camera, x: number, y: number): { mat: Material; shade: number; t: number } | null {
    const o = cam.origin(x, y)
    const left = leaves(n, o, cam.f)
    let t = 0
    for (let i = 0; i < 200 && t < left; i++) {
        const p = vec.add(o, vec.scale(cam.f, t))
        const h = n.sdf(p)
        if (h.d < HIT) return { mat: h.mat, shade: lit(n, cam, p, h.mat, h.local), t: t }
        t += Math.max(h.d * 0.9, 0.002)
    }
    return null
}

const HIT = 0.004     // near enough a surface to be on it
/** How far along a ray it's past the last of a thing, and can't meet it; 0 for one that never does. */
function leaves(n: Node, o: V3, f: V3): number {
    let into = 0, out = Infinity
    for (let a = 0; a < 3; a++) {
        const lo = n.bounds.lo[a]! - 2 * HIT - o[a]!, hi = n.bounds.hi[a]! + 2 * HIT - o[a]!
        if (f[a] === 0) {
            if (lo > 0 || hi < 0) return 0
            continue
        }
        into = Math.max(into, Math.min(lo / f[a]!, hi / f[a]!))
        out = Math.min(out, Math.max(lo / f[a]!, hi / f[a]!))
    }
    return into <= out ? out : 0
}

/** How lit a point is: 0 dark, 1 full. Occlusion goes below 0, into the material's shadow tones. */
function lit(n: Node, cam: Camera, p: V3, m: Material, local: V3): number {
    const surface = pattern.at(m.pattern, local, 0, m.seed)
    if (m.glow) return 0.6 + surface + m.pattern.flicker * (noise.value(local, [2, 3, 2], 0, m.seed + 9) - 0.5)
    const e = 0.01, d = (q: V3) => n.sdf(q).d
    const normal = vec.norm([
        d([p[0] + e, p[1], p[2]]) - d([p[0] - e, p[1], p[2]]),
        d([p[0], p[1] + e, p[2]]) - d([p[0], p[1] - e, p[2]]),
        d([p[0], p[1], p[2] + e]) - d([p[0], p[1], p[2] - e]),
    ])
    // occlusion reaching a few sixteenths: a recess darkens toward its back
    let ao = 1
    for (let k = 1; k <= 5; k++) ao -= Math.max(0, 0.7 * k - d(vec.add(p, vec.scale(normal, 0.7 * k)))) * (0.22 / k)
    ao = Math.max(0.3, Math.min(1, ao))
    const diff = Math.max(0, vec.dot(normal, cam.light)) * shadow(n, vec.add(p, vec.scale(normal, 0.05)), cam.light, cam.far)
    const half = vec.norm(vec.sub(cam.light, cam.f))
    const spec = m.metal * 0.7 * Math.max(0, vec.dot(normal, half)) ** (2 + 40 * (1 - m.rough))
    return (0.22 + 0.78 * diff) * ao - 0.6 * (1 - ao) + spec + surface
}

/** A soft shadow toward the light: 1 open sky, 0.3 behind something. */
function shadow(n: Node, p: V3, l: V3, far: number): number {
    let t = 0.1, k = 1
    for (let i = 0; i < 64 && t < far; i++) {
        const h = n.sdf(vec.add(p, vec.scale(l, t))).d
        if (h < 0.002) return 0.3
        k = Math.min(k, 0.3 + 0.7 * Math.min(1, (6 * h) / t))
        t += Math.max(h, 0.05)
    }
    return k
}
