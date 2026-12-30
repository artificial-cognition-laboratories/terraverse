// What every weapon's drawn with. Side on, its muzzle to the right, in centimetres, as its drawings give it: x along it,
// y up, z out of its right side (toward you). Edges fall on the cells it's drawn in, so a line's straight and a thin part's there.

/** Cells a metre a weapon's drawn in, and a cell's side in centimetres. */
export const GRAIN = 128
const CELL = 100 / GRAIN
const CM = 0.16 // sixteenths of a metre in a centimetre

export type P = readonly [x: number, y: number]
export type Span = readonly [from: number, to: number]

const cell = (v: number) => Math.round(v / CELL) * CELL
/** A span on the cells' edges, a cell at least. */
const snapped = ([a, b]: Span): Span => {
    const lo = cell(Math.min(a, b)), hi = cell(Math.max(a, b))
    return hi - lo < CELL ? [lo, lo + CELL] : [lo, hi]
}
/** A width about the middle, on the cells' edges. */
const wide = (w: number): Span => { const half = Math.max(CELL, cell(w / 2)); return [-half, half] }

/** A block from edge to edge: `z` how wide it is about the middle, or where its sides are. */
export function block(x: Span, y: Span, z: number | Span, material: ArtMaterial, bevel = 0) {
    const s = [snapped(x), snapped(y), typeof z === "number" ? wide(z) : snapped(z)] as const
    const mid = (a: Span) => (a[0] + a[1]) / 2 * CM, long = (a: Span) => (a[1] - a[0]) * CM
    const size = [long(s[0]), long(s[1]), long(s[2])] as const
    return shape.box({ at: [mid(s[0]), mid(s[1]), mid(s[2])], size: size, bevel: Math.min(bevel * CM, Math.min(...size) * 0.45), material: material })
}

/** A tube along the gun: a barrel, a gas tube, a scope. `z` off its middle. */
export function tube(x: Span, y: number, r: number, material: ArtMaterial, z = 0) {
    const [a, b] = snapped(x)
    return shape.cylinder({ at: [(a + b) / 2 * CM, y * CM, z * CM], r: Math.max(r, CELL * 0.8) * CM, h: (b - a) * CM, axis: "x", material: material })
}

/** A tube that tapers, or belled: r at one end, r2 at the other. */
export function taper(x: Span, y: number, r: number, r2: number, material: ArtMaterial) {
    return shape.capsule({ from: [x[0] * CM, y * CM], to: [x[1] * CM, y * CM], r: Math.max(r, CELL * 0.7) * CM, r2: Math.max(r2, CELL * 0.7) * CM, material: material })
}

/** A rod from one point to another, its ends round. */
export function rod(from: readonly [number, number, number?], to: readonly [number, number, number?], r: number, material: ArtMaterial) {
    return shape.capsule({ from: [from[0] * CM, from[1] * CM, (from[2] ?? 0) * CM], to: [to[0] * CM, to[1] * CM, (to[2] ?? 0) * CM], r: Math.max(r, CELL * 0.7) * CM, material: material })
}

/** An outline, `w` wide: a stock, a grip, a magazine. */
export function plate(points: readonly P[], w: number, material: ArtMaterial, bevel = 0) {
    const [lo, hi] = wide(w)
    return shape.prism({ points: points.map(([x, y]) => [x * CM, y * CM] as const), depth: (hi - lo) * CM, bevel: bevel * CM, material: material })
}

export function ball(at: readonly [number, number, number?], r: number, material: ArtMaterial) {
    return shape.sphere({ at: [at[0] * CM, at[1] * CM, (at[2] ?? 0) * CM], r: Math.max(r, CELL * 0.8) * CM, material: material })
}

/** A disc facing you: a drum, a cylinder seen end on. */
export function disc(at: P, r: number, w: number, material: ArtMaterial) {
    return shape.cylinder({ at: [at[0] * CM, at[1] * CM], r: r * CM, h: w * CM, axis: "z", material: material })
}

/** A bar bent round: a trigger guard's bow, a curved magazine. Degrees: 0 ahead, 90 up. */
export function bow(at: P, radius: number, r: number, from: number, to: number, material: ArtMaterial, depth = 1) {
    return shape.arc({ at: [at[0] * CM, at[1] * CM], radius: radius * CM, r: Math.max(r, CELL * 0.55) * CM, from: from, to: to, depth: depth, material: material })
}

/** A curved box magazine, `wide` fore and aft, along an arc `radius` round `at` from one angle to another (0 ahead, 90 up). */
export function curved(at: P, radius: number, wide: number, from: number, to: number, w: number, material: ArtMaterial) {
    const steps = 8
    const along = (r: number, i: number): P => {
        const a = (from + (to - from) * i / steps) * Math.PI / 180
        return [at[0] + Math.cos(a) * r, at[1] + Math.sin(a) * r]
    }
    const side = (r: number) => Array.from({ length: steps + 1 }, (_, i) => along(r, i))
    return plate([...side(radius + wide / 2), ...side(radius - wide / 2).reverse()], w, material)
}

/** A trigger in its guard: a strap round `x`, hung from `top`, `deep` down, and the blade in it. */
export function trigger(x: Span, top: number, deep: number, guard: ArtMaterial, blade: ArtMaterial, w = 1.6) {
    const mid = x[0] + (x[1] - x[0]) * 0.45
    return shape.union(
        block(x, [top - deep, top - deep + CELL], w, guard),
        block([x[1] - CELL, x[1]], [top - deep, top], w, guard),
        block([mid, mid + CELL], [top - deep * 0.75, top], CELL, blade),
    )
}

/** Lines across a side: a slide's serrations, a forend's ribs. */
export function ribs(x: Span, y: Span, z: number, count: number, material: ArtMaterial) {
    const step = (x[1] - x[0]) / count
    return shape.union(...Array.from({ length: count }, (_, i) => block([x[0] + i * step, x[0] + i * step + CELL], y, z, material)))
}

/** Taken away: never seen, so of anything. */
const HOLLOW = art.material({ matter: "steel", base: ["#101114"] })
export const gap = (x: Span, y: Span, z: number | Span) => block(x, y, z, HOLLOW)
export const cutout = (points: readonly P[], w: number) => plate(points, w, HOLLOW)

export const all = (...parts: readonly Shape[]) => shape.union(...parts)

/** A point in centimetres, as an item gives one (hold, moving). */
export const at = (x: number, y: number, z?: number): ShapeVec => (z === undefined ? [x * CM, y * CM] : [x * CM, y * CM, z * CM])
export const high = (y: number) => y * CM
