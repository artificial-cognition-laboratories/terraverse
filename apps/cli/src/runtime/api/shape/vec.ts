/** A point or direction, in sixteenths of a metre, in the world's axes: x right, y up, z toward the eye. */
export type V3 = readonly [number, number, number]

/** An axis-aligned box: where a shape can be. */
export type Bounds = { readonly lo: V3; readonly hi: V3 }

/** Degrees, counter-clockwise looking down the axis: about z alone, or about x, then y, then z. */
export type Turn = number | V3

/** vec — the arithmetic shapes and the camera share. */
export const vec = {
    add: (a: V3, b: V3): V3 => [a[0] + b[0], a[1] + b[1], a[2] + b[2]],
    sub: (a: V3, b: V3): V3 => [a[0] - b[0], a[1] - b[1], a[2] - b[2]],
    scale: (a: V3, s: number): V3 => [a[0] * s, a[1] * s, a[2] * s],
    dot: (a: V3, b: V3): number => a[0] * b[0] + a[1] * b[1] + a[2] * b[2],
    len: (a: V3): number => Math.sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]),
    norm(a: V3): V3 {
        const l = vec.len(a) || 1
        return [a[0] / l, a[1] / l, a[2] / l]
    },

    /** p turned by `turn` about the origin. */
    turn(p: V3, turn: Turn): V3 {
        const t: V3 = typeof turn === "number" ? [0, 0, turn] : turn
        return rot(rot(rot(p, 0, rad(t[0])), 1, rad(t[1])), 2, rad(t[2]))
    },

    /** p in the frame of something at `at` turned by `turn`: the inverse of placing it. */
    into(p: V3, at: V3, turn: Turn | null): V3 {
        let q = vec.sub(p, at)
        if (turn === null) return q
        const t: V3 = typeof turn === "number" ? [0, 0, turn] : turn
        q = rot(q, 2, -rad(t[2]))
        q = rot(q, 1, -rad(t[1]))
        return rot(q, 0, -rad(t[0]))
    },
}

/** bounds — boxes round shapes, so a picture can frame what it draws. */
export const bounds = {
    /** How far a point is from the box: 0 in it. */
    away(b: Bounds, p: V3): number {
        const x = Math.max(b.lo[0] - p[0], p[0] - b.hi[0], 0)
        const y = Math.max(b.lo[1] - p[1], p[1] - b.hi[1], 0)
        const z = Math.max(b.lo[2] - p[2], p[2] - b.hi[2], 0)
        return Math.sqrt(x * x + y * y + z * z)
    },

    of(points: readonly V3[], pad: number): Bounds {
        const lo = [0, 1, 2].map(a => Math.min(...points.map(p => p[a]!)) - pad)
        const hi = [0, 1, 2].map(a => Math.max(...points.map(p => p[a]!)) + pad)
        return { lo: [lo[0]!, lo[1]!, lo[2]!], hi: [hi[0]!, hi[1]!, hi[2]!] }
    },
    corners(b: Bounds): V3[] {
        return [0, 1, 2, 3, 4, 5, 6, 7].map(c => [c & 1 ? b.hi[0] : b.lo[0], c & 2 ? b.hi[1] : b.lo[1], c & 4 ? b.hi[2] : b.lo[2]] as V3)
    },
    merge(a: Bounds, b: Bounds): Bounds {
        return bounds.of([a.lo, a.hi, b.lo, b.hi], 0)
    },
    overlap(a: Bounds, b: Bounds): Bounds {
        return {
            lo: [Math.max(a.lo[0], b.lo[0]), Math.max(a.lo[1], b.lo[1]), Math.max(a.lo[2], b.lo[2])],
            hi: [Math.min(a.hi[0], b.hi[0]), Math.min(a.hi[1], b.hi[1]), Math.min(a.hi[2], b.hi[2])],
        }
    },
}

function rot(p: V3, axis: 0 | 1 | 2, a: number): V3 {
    const c = Math.cos(a), s = Math.sin(a)
    if (axis === 0) return [p[0], c * p[1] - s * p[2], s * p[1] + c * p[2]]
    if (axis === 1) return [c * p[0] + s * p[2], p[1], -s * p[0] + c * p[2]]
    return [c * p[0] - s * p[1], s * p[0] + c * p[1], p[2]]
}

function rad(d: number): number {
    return (d * Math.PI) / 180
}
