import type { Material } from "../art/material"
import { key } from "../key"
import { nearest } from "./nearest"
import { bounds, vec, type Bounds, type Turn, type V3 } from "./vec"

/** What a shape says about a point: how far to its surface (negative inside), what's there, and where in that part's own frame. */
export type Hit = { readonly d: number; readonly mat: Material; readonly local: V3 }

/** A shape as the renderer sees it: a distance field, and the box it stays inside. */
export type Node = {
    readonly sdf: (p: V3) => Hit
    readonly bounds: Bounds
    /** Outside its bounds, its `d` is at least this share of how far they are (1: a true distance). */
    readonly least: number
    /** What it is (key.ts): its kind, its values and its parts' keys. What's drawn of it is found by this. */
    readonly key: string
}

/**
 * node — shapes as signed distance fields, built from checked values. Each primitive's
 * `local` is its own frame, so a material's grain runs along a haft however it's turned.
 */
export const node = {
    box(o: { at: V3; size: V3; bevel: number; turn: Turn | null; mat: Material }): Node {
        const half = vec.scale(o.size, 0.5), b = o.bevel
        const [hx, hy, hz] = half, [ax, ay, az] = o.at
        const at = (x: number, y: number, z: number): Hit => {
            const qx = Math.abs(x) - hx + b, qy = Math.abs(y) - hy + b, qz = Math.abs(z) - hz + b
            const ox = Math.max(qx, 0), oy = Math.max(qy, 0), oz = Math.max(qz, 0)
            return { d: Math.sqrt(ox * ox + oy * oy + oz * oz) + Math.min(Math.max(qx, qy, qz), 0) - b, mat: o.mat, local: [x + hx, y + hy, z + hz] }
        }
        return {
            // (nearly every part of anything is a box, most of them square on: in plain numbers, asked millions of times a picture)
            sdf: o.turn === null ? (p) => at(p[0] - ax, p[1] - ay, p[2] - az) : (p) => at(...vec.into(p, o.at, o.turn)),
            bounds: placed(bounds.of([vec.scale(half, -1), half], 0), o.at, o.turn),
            least: 1,
            key: key("box", { ...o, mat: o.mat.key }),
        }
    },

    /** A rod from one point to another, its radius going from r to r2. Its frame runs along it in y. */
    capsule(o: { from: V3; to: V3; r: number; r2: number; mat: Material }): Node {
        const ba = vec.sub(o.to, o.from), bb = vec.dot(ba, ba), L = Math.sqrt(bb)
        const side = vec.norm([-ba[1], ba[0], 0])
        return {
            sdf: (p) => {
                const pa = vec.sub(p, o.from)
                const h = Math.min(1, Math.max(0, vec.dot(pa, ba) / bb))
                const r = o.r + (o.r2 - o.r) * h
                return { d: (vec.len(vec.sub(pa, vec.scale(ba, h))) - r) * 0.95, mat: o.mat, local: [vec.dot(pa, side), h * L, pa[2]] }
            },
            bounds: bounds.of([o.from, o.to], Math.max(o.r, o.r2)),
            least: 0.95,
            key: key("capsule", { ...o, mat: o.mat.key }),
        }
    },

    cylinder(o: { at: V3; r: number; h: number; axis: 0 | 1 | 2; turn: Turn | null; mat: Material }): Node {
        return {
            sdf: (p) => {
                const l = vec.into(p, o.at, o.turn)
                const dr = Math.hypot(l[(o.axis + 1) % 3]!, l[(o.axis + 2) % 3]!) - o.r, dh = Math.abs(l[o.axis]) - o.h / 2
                return { d: Math.min(Math.max(dr, dh), 0) + Math.hypot(Math.max(dr, 0), Math.max(dh, 0)), mat: o.mat, local: l }
            },
            // its own box (half its length along its axis, its radius across), turned and placed as a box's is
            bounds: placed(bounds.of([halfOf(o), vec.scale(halfOf(o), -1)], 0), o.at, o.turn),
            least: 1,
            key: key("cylinder", { ...o, mat: o.mat.key }),
        }
    },

    sphere(o: { at: V3; r: number; mat: Material }): Node {
        return { sdf: (p) => ({ d: vec.len(vec.sub(p, o.at)) - o.r, mat: o.mat, local: vec.sub(p, o.at) }), bounds: bounds.of([o.at], o.r), least: 1, key: key("sphere", { ...o, mat: o.mat.key }) }
    },

    /** A bar bent round a centre in x,y from one angle to another (degrees, 0 right, 90 up), thinning toward both ends. */
    arc(o: { at: V3; radius: number; r: number; from: number; to: number; taper: number; depth: number; mat: Material }): Node {
        const a0 = (o.from * Math.PI) / 180, a1 = (o.to * Math.PI) / 180, mid = (a0 + a1) / 2
        const lo = Math.min(a0, a1), hi = Math.max(a0, a1)
        return {
            sdf: (p) => {
                const q = vec.sub(p, o.at)
                let a = Math.atan2(q[1], q[0])
                while (a - mid > Math.PI) a -= 2 * Math.PI
                while (a - mid < -Math.PI) a += 2 * Math.PI
                const ac = Math.min(Math.max(a, lo), hi)
                const t = (ac - a0) / (a1 - a0)
                const e = vec.sub(q, [Math.cos(ac) * o.radius, Math.sin(ac) * o.radius, 0])
                const r = o.r * (1 - o.taper * Math.abs(2 * t - 1) ** 2)
                const d = vec.len([e[0], e[1], e[2] / o.depth]) * Math.min(1, o.depth) - r
                return { d: d * 0.8, mat: o.mat, local: [Math.hypot(e[0], e[1]), t * o.radius * (hi - lo), q[2]] }
            },
            // the swept arc, sampled: its whole circle would frame a pick's head far too loosely
            bounds: bounds.of(Array.from({ length: 33 }, (_, i) => {
                const a = a0 + ((a1 - a0) * i) / 32
                return vec.add(o.at, [Math.cos(a) * o.radius, Math.sin(a) * o.radius, 0])
            }), o.r * Math.max(1, o.depth)),
            least: 0.8 * Math.min(1, o.depth),
            key: key("arc", { ...o, mat: o.mat.key }),
        }
    },

    /** An outline in x,y, its points in order either way round, given depth in z and its edges rounded by bevel. */
    prism(o: { points: readonly (readonly [number, number])[]; depth: number; bevel: number; z: number; mat: Material }): Node {
        const v = o.points, b = o.bevel
        const box = bounds.of(v.map(([x, y]) => [x, y, o.z] as V3), 0)
        return {
            sdf: (p) => {
                let d = Infinity, sign = 1
                for (let i = 0, j = v.length - 1; i < v.length; j = i++) {
                    const [xi, yi] = v[i]!, [xj, yj] = v[j]!
                    const ex = xj - xi, ey = yj - yi, wx = p[0] - xi, wy = p[1] - yi
                    const h = Math.max(0, Math.min(1, (wx * ex + wy * ey) / (ex * ex + ey * ey)))
                    d = Math.min(d, (wx - ex * h) ** 2 + (wy - ey * h) ** 2)
                    const c1 = p[1] >= yi, c2 = p[1] < yj, c3 = ex * wy > ey * wx
                    if ((c1 && c2 && c3) || (!c1 && !c2 && !c3)) sign = -sign
                }
                const wx = sign * Math.sqrt(d) + b, wz = Math.abs(p[2] - o.z) - o.depth / 2 + b
                const out = Math.min(Math.max(wx, wz), 0) + Math.hypot(Math.max(wx, 0), Math.max(wz, 0)) - b
                return { d: out, mat: o.mat, local: [p[0] - box.lo[0], p[1] - box.lo[1], p[2] - o.z] }
            },
            bounds: { lo: [box.lo[0], box.lo[1], o.z - o.depth / 2], hi: [box.hi[0], box.hi[1], o.z + o.depth / 2] },
            least: 1,
            key: key("prism", { ...o, mat: o.mat.key }),
        }
    },

    union(parts: readonly Node[]): Node {
        return {
            sdf: nearest(parts),
            bounds: parts.map(n => n.bounds).reduce(bounds.merge),
            least: Math.min(...parts.map(n => n.least)),
            key: key("union", parts.map(n => n.key)),
        }
    },

    /** A union whose parts melt together over k. */
    blend(k: number, parts: readonly Node[]): Node {
        return {
            sdf: (p) => {
                let best = parts[0]!.sdf(p)
                for (let i = 1; i < parts.length; i++) {
                    const h = parts[i]!.sdf(p)
                    const m = Math.max(0, Math.min(1, 0.5 + (0.5 * (h.d - best.d)) / k))
                    const d = h.d * (1 - m) + best.d * m - k * m * (1 - m)
                    best = m < 0.5 ? { d: d, mat: h.mat, local: h.local } : { d: d, mat: best.mat, local: best.local }
                }
                return best
            },
            bounds: grow(parts.map(n => n.bounds).reduce(bounds.merge), k),
            least: Math.min(...parts.map(n => n.least)),
            key: key("blend", { k: k, parts: parts.map(n => n.key) }),
        }
    },

    /** a with b taken away. The cut face is a's. */
    cut(a: Node, b: Node): Node {
        return {
            sdf: (p) => {
                const ha = a.sdf(p), hb = b.sdf(p)
                return -hb.d > ha.d ? { d: -hb.d, mat: ha.mat, local: ha.local } : ha
            },
            bounds: a.bounds,
            least: a.least,
            key: key("cut", [a.key, b.key]),
        }
    },

    /** Only where a and b both are. It's a's. */
    and(a: Node, b: Node): Node {
        return {
            sdf: (p) => {
                const ha = a.sdf(p), hb = b.sdf(p)
                return hb.d > ha.d ? { d: hb.d, mat: ha.mat, local: ha.local } : ha
            },
            bounds: bounds.overlap(a.bounds, b.bounds),
            least: 0,   // (its box is tighter than either's distance knows)
            key: key("and", [a.key, b.key]),
        }
    },

    turn(n: Node, turn: Turn, about: V3): Node {
        return { sdf: (p) => n.sdf(vec.add(vec.into(p, about, turn), about)), bounds: placed(shift(n.bounds, vec.scale(about, -1)), about, turn), least: n.least, key: key("turn", { n: n.key, turn: turn, about: about }) }
    },

    move(n: Node, by: V3): Node {
        return { sdf: (p) => n.sdf(vec.sub(p, by)), bounds: shift(n.bounds, by), least: n.least, key: key("move", { n: n.key, by: by }) }
    },

    /** Its reflection across x = 0: the other of a pair. */
    mirror(n: Node): Node {
        return {
            sdf: (p) => n.sdf([-p[0], p[1], p[2]]),
            bounds: { lo: [-n.bounds.hi[0], n.bounds.lo[1], n.bounds.lo[2]], hi: [-n.bounds.lo[0], n.bounds.hi[1], n.bounds.hi[2]] },
            least: n.least,
            key: key("mirror", n.key),
        }
    },

    /** k times the size about the origin: a model of it (sprint 143: a machine too big to hold). */
    scale(n: Node, k: number): Node {
        return {
            sdf: (p) => {
                const h = n.sdf(vec.scale(p, 1 / k))
                return { d: h.d * k, mat: h.mat, local: h.local }
            },
            bounds: { lo: vec.scale(n.bounds.lo, k), hi: vec.scale(n.bounds.hi, k) },
            least: n.least * k,
            key: key("scale", { n: n.key, k: k }),
        }
    },
}

// a box in some frame, turned and set down at `at`: the box round its corners
function placed(b: Bounds, at: V3, turn: Turn | null): Bounds {
    const corners = bounds.corners(b).map(c => vec.add(turn === null ? c : vec.turn(c, turn), at))
    return bounds.of(corners, 0)
}

function shift(b: Bounds, by: V3): Bounds {
    return { lo: vec.add(b.lo, by), hi: vec.add(b.hi, by) }
}

function grow(b: Bounds, k: number): Bounds {
    return { lo: vec.sub(b.lo, [k, k, k]), hi: vec.add(b.hi, [k, k, k]) }
}

/** A cylinder's half extents: half its length along its axis, its radius across it. */
function halfOf(o: { r: number; h: number; axis: 0 | 1 | 2 }): V3 {
    const half = (a: number) => (a === o.axis ? o.h / 2 : o.r)
    return [half(0), half(1), half(2)]
}
