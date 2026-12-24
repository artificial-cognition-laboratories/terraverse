// Draw: a scene's grid as pictures. A plan from above, north up, each column its top block shaded by its height,
// with the scene's marks over it; and the scene in isometric from one corner, the faces toward it lit by how they face.
import type { GridT, SceneT } from "../../runtime/api/game/scene"
import type { Area } from "../../runtime/api/game/scene"
import { Picture, type PictureT, type Rgb } from "./picture"

const NIGHT: Rgb = [14, 18, 24]

/** A block's colour: the first entry its name contains, else one made from its name, always the same. */
const COLOURS: readonly (readonly [string, Rgb])[] = [
    ["stone_bricks", [138, 136, 130]],
    ["sandstone", [200, 178, 128]],
    ["brick", [150, 82, 64]],
    ["stone", [112, 114, 116]],
    ["timber", [140, 92, 52]],
    ["wood", [140, 92, 52]],
    ["steel", [92, 108, 124]],
    ["glass", [150, 200, 220]],
    ["lava", [235, 90, 30]],
    ["water", [50, 100, 200]],
    ["grass", [80, 130, 60]],
    ["slate", [70, 76, 88]],
    ["sandstone", [200, 178, 128]],
    ["limestone", [196, 190, 172]],
    ["granite", [150, 120, 112]],
    ["basalt", [60, 60, 64]],
    ["gravel", [128, 122, 114]],
    ["dirt", [110, 82, 56]],
    ["log", [96, 66, 40]],
    ["lantern", [255, 214, 110]],
    ["lamp_post", [40, 42, 48]],
    ["ceiling_lamp", [255, 230, 150]],
    ["barrel", [120, 66, 36]],
    ["fire", [255, 130, 40]],
    ["ground", [96, 84, 70]],
]
export function colourOf(block: string): Rgb {
    // the longest name it contains: "limestone" before "stone"
    const named = COLOURS.filter(([part]) => block.includes(part)).sort((a, b) => b[0].length - a[0].length)[0]
    if (named) return named[1]
    let h = 0
    for (const c of block) h = (h * 31 + c.charCodeAt(0)) >>> 0
    return [80 + (h & 127), 80 + ((h >> 7) & 127), 80 + ((h >> 14) & 127)]
}
const shade = (c: Rgb, k: number): Rgb => [Math.min(255, c[0] * k), Math.min(255, c[1] * k), Math.min(255, c[2] * k)]

/**
 * From above, north up, `scale` pixels a block: each column's top block under `below` (a world height: cut there,
 * a storey's rooms show under its roof; default the sky), darker the lower it is, and the marks.
 */
export function plan(grid: GridT, scene: SceneT, opts: { below?: number; above?: number; scale?: number } = {}): PictureT {
    const scale = opts.scale ?? 10
    const below = opts.below ?? Infinity
    // marks drawn only between these: a floor's own (its openings, its stairs), not the ones under it
    const above = opts.above ?? -Infinity
    const here = (a: Area) => a.min[1] < below && a.max[1] >= above
    const b = grid.bounds
    if (!b) throw new Error("the scene laid nothing to draw")
    const [x0, y0, z0] = b.min, [x1, y1, z1] = b.max
    const pic = Picture((x1 - x0 + 1) * scale, (z1 - z0 + 1) * scale, NIGHT)
    const px = (x: number) => (x - x0) * scale
    const pz = (z: number) => (z1 - z) * scale // north up
    const tops = new Map<string, [number, string]>()
    for (const [[x, y, z], block] of grid.each()) {
        if (y >= below) continue
        const top = tops.get(`${x},${z}`)
        if (!top || y > top[0]) tops.set(`${x},${z}`, [y, block])
    }
    for (const [k, [y, block]] of tops) {
        const [x, z] = k.split(",").map(Number) as [number, number]
        pic.rect(px(x), pz(z), scale, scale, shade(colourOf(block), 0.55 + 0.45 * (y - y0) / Math.max(1, y1 - y0)))
    }
    // the marks: openings outlined (doors gold, windows blue), the horde's way in a dot outside, points red, patches orange
    const outline = (a: Area, c: Rgb) => {
        const l = px(a.min[0]), t = pz(a.max[2]), w = (a.max[0] - a.min[0] + 1) * scale, h = (a.max[2] - a.min[2] + 1) * scale
        pic.rect(l, t, w, 2, c); pic.rect(l, t + h - 2, w, 2, c); pic.rect(l, t, 2, h, c); pic.rect(l + w - 2, t, 2, h, c)
    }
    // named patches (regions, stairs, wall marks) in orange; openings only on the floor cut through
    for (const [, a] of scene.areas) if (here(a)) outline(a, [240, 140, 40])
    for (const o of scene.openings) {
        if (!here(o.area)) continue
        outline(o.area, o.kind === "door" ? [240, 190, 60] : [90, 170, 240])
        if (o.kind === "window") pic.rect(px(o.outside[0]) + scale * 0.25, pz(o.outside[2]) + scale * 0.25, scale / 2, scale / 2, [220, 80, 220])
    }
    for (const [, at] of scene.points) pic.rect(px(at[0]) + 1, pz(at[2]) + 1, scale - 2, scale - 2, [230, 60, 60])
    return pic
}

/**
 * In isometric from a corner ("sw": looking north-east, its south and west faces seen; "ne" the other way),
 * `scale` pixels a block's half width. Drawn in quarters (a stair's steps, a pane's thinness), far to near, low to
 * high, only faces open to the air; a block buried whole on every side isn't drawn at all.
 */
export function iso(grid: GridT, from: "sw" | "ne", scale = 8): PictureT {
    // turned so the corner looked from is always the low one: its near faces are the -x and -z ones
    const turn = from === "sw" ? 1 : -1
    const Q = 4
    // each block's quarters as two 32-bit halves (bit x + 4z + 16y), for testing a quarter fast
    const halves = new Map<string, [number, number, string]>()
    for (const [[x, y, z], block, q] of grid.each()) halves.set(`${x * turn},${y},${z * turn}`, [Number(q & 0xFFFFFFFFn), Number(q >> 32n), block])
    const at4 = (v: number) => Math.floor(v / Q)
    // a quarter's index inside its block, turned back to the block's own frame when looked at from the north-east
    const bit = (qx: number, qy: number, qz: number) => {
        const lx = ((qx % Q) + Q) % Q, ly = ((qy % Q) + Q) % Q, lz = ((qz % Q) + Q) % Q
        return (turn === 1 ? lx : Q - 1 - lx) + Q * (turn === 1 ? lz : Q - 1 - lz) + Q * Q * ly
    }
    const solid = (qx: number, qy: number, qz: number) => {
        const h = halves.get(`${at4(qx)},${at4(qy)},${at4(qz)}`)
        if (!h) return false
        const b = bit(qx, qy, qz)
        return b < 32 ? ((h[0] >>> b) & 1) === 1 : ((h[1] >>> (b - 32)) & 1) === 1
    }
    const whole = (k: string) => { const h = halves.get(k); return !!h && h[0] === -1 >>> 0 && h[1] === -1 >>> 0 }
    const cubes: [number, number, number, string][] = []
    for (const [k, [lo, hi, block]] of halves) {
        const [x, y, z] = k.split(",").map(Number) as [number, number, number]
        if (whole(k) && whole(`${x + 1},${y},${z}`) && whole(`${x - 1},${y},${z}`) && whole(`${x},${y + 1},${z}`) && whole(`${x},${y - 1},${z}`) && whole(`${x},${y},${z + 1}`) && whole(`${x},${y},${z - 1}`)) continue
        for (let ly = 0; ly < Q; ly++) for (let lz = 0; lz < Q; lz++) for (let lx = 0; lx < Q; lx++) {
            const [qx, qy, qz] = [x * Q + lx, y * Q + ly, z * Q + lz]
            const b = bit(qx, qy, qz)
            if (((b < 32 ? lo >>> b : hi >>> (b - 32)) & 1) === 1) cubes.push([qx, qy, qz, block])
        }
    }
    if (!cubes.length) throw new Error("the scene laid nothing to draw")
    const s = scale / Q
    const sx = (x: number, z: number) => (x - z) * s
    const sy = (x: number, y: number, z: number) => -(x + z) * s / 2 - y * s
    let [l, r, t, b] = [Infinity, -Infinity, Infinity, -Infinity]
    for (const [x, y, z] of cubes) {
        l = Math.min(l, sx(x, z + 1)); r = Math.max(r, sx(x + 1, z))
        t = Math.min(t, sy(x + 1, y + 1, z + 1)); b = Math.max(b, sy(x, y, z))
    }
    const left = l - scale, top = t - scale
    const pic = Picture(Math.ceil(r - left + scale), Math.ceil(b - top + scale), NIGHT)
    const at = (x: number, y: number, z: number): [number, number] => [sx(x, z) - left, sy(x, y, z) - top]
    cubes.sort((a, c) => (c[0] + c[2]) - (a[0] + a[2]) || a[1] - c[1])
    for (const [x, y, z, block] of cubes) {
        const c = colourOf(block)
        if (!solid(x, y + 1, z)) pic.polygon([at(x, y + 1, z), at(x + 1, y + 1, z), at(x + 1, y + 1, z + 1), at(x, y + 1, z + 1)], c)
        if (!solid(x - 1, y, z)) pic.polygon([at(x, y, z), at(x, y, z + 1), at(x, y + 1, z + 1), at(x, y + 1, z)], shade(c, 0.62))
        if (!solid(x, y, z - 1)) pic.polygon([at(x, y, z), at(x + 1, y, z), at(x + 1, y + 1, z), at(x, y + 1, z)], shade(c, 0.8))
    }
    return pic
}
