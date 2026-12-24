import { err } from "../../../errors"
import { raster, type Raster } from "../../../image"
import type { Voxels } from "./light"
import { pieces, type Box16 } from "./pieces"

/** A block's shape as the engine draws it: a mesh (.obj text), the picture its faces take their colours from, and the box round it. */
export type Model = {
    readonly obj: string
    readonly atlas: Raster
    /** [x1, y1, z1, x2, y2, z2] in sixteenths from the block's corner: what's selected and bumped into. */
    readonly box: readonly [number, number, number, number, number, number]
    /** How much of its metre it fills, 0–1: its share of the block's matter (sprint 201). */
    readonly fill: number
    /** What it's bumped into (sprint 201): a few boxes round what's filled, as `box` is written. */
    readonly boxes: readonly Box16[]
}

const TILE = 8               // pixels a colour: a square, so mipmaps keep it pure a few levels down
const ACROSS = 16            // colours a row: 255 fit in 16 × 16
const SIDE = TILE * ACROSS   // the atlas, 128 square
// each axis's two others, (u, v) with u × v = the axis: a quad's corners p, p + u, p + u + v, p + v go round it
// counter-clockwise seen from the axis's + side
const PLANES = [[1, 2], [2, 0], [0, 1]] as const

/**
 * model — a shape made a block (sprint 200): its voxels, at the world's sixteenths, within its metre cube, meshed
 * as faces where a filled cell meets an empty one, those of a colour side by side merged into one quad (greedy).
 * Each quad takes its colour from its square of the atlas. Pure.
 */
export const model = {
    of(v: Voxels, name: string): Model {
        if (v.grain !== 16) throw err("ARGUMENT_INVALID", { detail: `${name}: a block's shape is drawn at the world's grain, 16 a metre` })
        for (let a = 0; a < 3; a++)
            if (v.origin[a]! < 0 || v.origin[a]! + v.size[a]! > 16)
                throw err("ARGUMENT_INVALID", { detail: `${name}: a block's shape stays within its metre, 0–16 each way (it reaches ${v.origin[a]} to ${v.origin[a]! + v.size[a]!} in ${"xyz"[a]})` })
        const lines: string[] = []
        const faces: string[] = []
        const uvs = v.palette.map((_, i) => uvOf(i))
        for (const uv of uvs) lines.push(`vt ${uv[0]} ${uv[1]}`)
        let normal = 0, at = 0
        for (let axis = 0; axis < 3; axis++)
            for (const sign of [1, -1] as const) {
                const n = [0, 0, 0]
                n[axis] = sign
                lines.push(`vn ${-n[0]!} ${n[1]} ${-n[2]!}`)
                normal++
                for (const q of quads(v, axis, sign)) {
                    for (const c of q.corners) lines.push(`v ${objOf(c, v.origin)}`)
                    faces.push(`f ${[1, 2, 3, 4].map(k => `${at + k}/${q.colour}/${normal}`).join(" ")}`)
                    at += 4
                }
            }
        const fill = v.cells.reduce((n, c) => n + (c ? 1 : 0), 0) / 4096
        return { obj: [...lines, ...faces].join("\n") + "\n", atlas: atlasOf(v.palette), box: boxOf(v), fill: fill, boxes: pieces.collision(v) }
    },
}

/** How a block's voxels are turned before they're meshed (sprint 201): as drawn, flipped up about its back edge
 * (a trapdoor opened), or raised to the top of its metre (a trapdoor placed high). */
export type Turn = "none" | "up" | "high"

/** The shape's voxels turned: shape space, z toward you, so the back edge is z = 0. Pure. */
export function turned(v: Voxels, turn: Turn): Voxels {
    if (turn === "none") return v
    if (turn === "high") return { ...v, origin: [v.origin[0], 16 - v.size[1], v.origin[2]] }
    // up: lying flat, its top turns to face the back (−z), standing against z = 0: (x, y, z) → (x, z, h − 1 − y)
    const [sx, sy, sz] = v.size
    const cells = new Array<number>(sx * sy * sz).fill(0)
    for (let z = 0; z < sz; z++)
        for (let y = 0; y < sy; y++)
            for (let x = 0; x < sx; x++) {
                const c = v.cells[x + sx * (y + sy * z)]!
                if (!c) continue
                const ny = z, nz = sy - 1 - y
                cells[x + sx * (ny + sz * nz)] = c
            }
    return { ...v, size: [sx, sz, sy], origin: [v.origin[0], v.origin[2], 0], cells: cells }
}

type Quad = { readonly corners: readonly (readonly [number, number, number])[]; readonly colour: number }

/** The quads facing `sign` along `axis`: each slice's exposed cells, merged by colour. */
function quads(v: Voxels, axis: number, sign: 1 | -1): Quad[] {
    const [u, w] = PLANES[axis]!
    const out: Quad[] = []
    const su = v.size[u]!, sw = v.size[w]!
    for (let d = 0; d < v.size[axis]!; d++) {
        const mask = new Array<number>(su * sw).fill(0)
        for (let j = 0; j < sw; j++)
            for (let i = 0; i < su; i++) {
                const p = [0, 0, 0]
                p[axis] = d; p[u] = i; p[w] = j
                const c = cell(v, p)
                p[axis] = d + sign
                if (c && !cell(v, p)) mask[i + j * su] = c
            }
        for (let j = 0; j < sw; j++)
            for (let i = 0; i < su;) {
                const c = mask[i + j * su]!
                if (!c) { i++; continue }
                let width = 1
                while (i + width < su && mask[i + width + j * su] === c) width++
                let height = 1
                grow: while (j + height < sw) {
                    for (let k = 0; k < width; k++)
                        if (mask[i + k + (j + height) * su] !== c) break grow
                    height++
                }
                for (let y = 0; y < height; y++)
                    for (let k = 0; k < width; k++) mask[i + k + (j + y) * su] = 0
                const plane = sign > 0 ? d + 1 : d
                const corner = (a: number, b: number): [number, number, number] => {
                    const p: [number, number, number] = [0, 0, 0]
                    p[axis] = plane; p[u] = a; p[w] = b
                    return p
                }
                const ring = [corner(i, j), corner(i + width, j), corner(i + width, j + height), corner(i, j + height)]
                out.push({ corners: sign > 0 ? ring : ring.reverse(), colour: c })
                i += width
            }
    }
    return out
}

/** A cell's colour index + 1, or 0: empty, and everything outside the grid. */
function cell(v: Voxels, p: readonly number[]): number {
    const [x, y, z] = p as [number, number, number]
    if (x < 0 || y < 0 || z < 0 || x >= v.size[0] || y >= v.size[1] || z >= v.size[2]) return 0
    return v.cells[x + v.size[0] * (y + v.size[1] * z)]!
}

/**
 * A corner (cells from the grid's) as the .obj has it: in nodes from the block's middle. The shape's front (+z,
 * toward you) is the node's -z, which faces whoever placed it; the loader turns x round (Irrlicht's hand), so
 * x and z are both turned: a half-turn about y, which keeps every face's winding.
 */
function objOf(c: readonly number[], origin: readonly number[]): string {
    const at = c.map((n, a) => (n + origin[a]!) / 16 - 0.5)
    return `${fmt(-at[0]!)} ${fmt(at[1]!)} ${fmt(-at[2]!)}`
}

function fmt(n: number): string {
    return (Math.round(n * 1e5) / 1e5 || 0).toString()
}

/** The middle of colour i's square, v as .obj counts it (from the bottom; the loader turns it). */
function uvOf(i: number): [number, number] {
    const x = (i % ACROSS) * TILE + TILE / 2, y = Math.floor(i / ACROSS) * TILE + TILE / 2
    return [x / SIDE, 1 - y / SIDE]
}

function atlasOf(palette: readonly number[]): Raster {
    const r = raster.blank(SIDE, SIDE)
    palette.forEach((rgb, i) => {
        const x0 = (i % ACROSS) * TILE, y0 = Math.floor(i / ACROSS) * TILE
        for (let y = 0; y < TILE; y++)
            for (let x = 0; x < TILE; x++) raster.set(r, x0 + x, y0 + y, [(rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, 255])
    })
    return r
}

/** What's filled, as one box in sixteenths from the block's corner, in the node's frame: the shape's z turned round. */
function boxOf(v: Voxels): Model["box"] {
    const lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity]
    for (let z = 0; z < v.size[2]; z++)
        for (let y = 0; y < v.size[1]; y++)
            for (let x = 0; x < v.size[0]; x++) {
                if (!cell(v, [x, y, z])) continue
                const p = [x, y, z]
                for (let a = 0; a < 3; a++) {
                    lo[a] = Math.min(lo[a]!, p[a]! + v.origin[a]!)
                    hi[a] = Math.max(hi[a]!, p[a]! + 1 + v.origin[a]!)
                }
            }
    return [lo[0]!, lo[1]!, 16 - hi[2]!, hi[0]!, hi[1]!, 16 - lo[2]!]
}
