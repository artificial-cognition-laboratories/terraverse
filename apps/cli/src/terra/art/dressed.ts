import { raster, type Raster, type Rgba } from "../../image"
import { FIGURE, FIRST_PAIR, type FittedRow } from "../../runtime/api/content/fitted"
import type { Voxels } from "../../runtime/api/art/light"
import { iso } from "./iso"

/** An item as it's worn: its slot (from 1) and its pieces. */
export type Worn = { readonly wear: number; readonly fitted: readonly FittedRow[] }

/** What's drawn on the body, in suits: each item in the first with its slot free, so a suit declared together stays together. */
export function outfits(items: readonly Worn[]): Worn[][] {
    const suits: Worn[][] = []
    for (const i of items) {
        if (i.fitted.length === 0) continue
        const free = suits.find(s => s.every(w => w.wear !== i.wear))
        if (free) free.push(i)
        else suits.push([i])
    }
    return suits
}

const GRAIN = 32, K = GRAIN / 16            // cells a metre, and a sixteenth
const HALF = 22, TALL = 80, SCALE = 5       // cells either side of its middle, cells up, screen pixels a cell
const BACKDROP: Rgba = [22, 27, 34, 255]
// as figure::dye has them (the engine's skeleton.cpp)
const DYES = { skin: 0xd8a07a, shirt: 0x0094d2, trousers: 0x3a3f55 } as const

/** Each suit on a figure of its own, two across. */
export function wardrobe(suits: readonly (readonly Worn[])[]): Raster {
    const figures = suits.map(dressed), across = Math.min(2, figures.length)
    const w = Math.max(...figures.map(f => f.width)), h = Math.max(...figures.map(f => f.height))
    const out = raster.blank(w * across, h * Math.ceil(figures.length / across))
    figures.forEach((f, i) => raster.blit(out, f, i % across * w, Math.floor(i / across) * h))
    return out
}

/** A figure standing at rest in what it wears, straight on, then from in front and from behind at a slant: what the
 * game puts on the player's. */
export function dressed(worn: readonly Worn[]): Raster {
    const grid = Grid()
    const linings = new Map(worn.flatMap(w => w.fitted).flatMap(p => p.under === null ? [] : [[p.bone, p.under]]))
    FIGURE.forEach((bone, i) => {
        const lo = bone.size.map((s, a) => bone.at[a]! + bone.centre[a]! - s / 2), hi = bone.size.map((s, a) => lo[a]! + s)
        const cells = (a: number) => [Math.round(lo[a]! * K), Math.round(hi[a]! * K)] as const
        const [x0, x1] = cells(0), [y0, y1] = cells(1), [z0, z1] = cells(2)
        for (let x = x0; x < x1; x++) for (let y = y0; y < y1; y++) for (let z = z0; z < z1; z++) grid.put(x, y, z, linings.get(i) ?? DYES[bone.dye], i >= FIRST_PAIR)
    })
    for (const { fitted } of worn)
        for (const p of fitted) {
            const at = FIGURE[p.bone]!.at, v = p.voxels, k = GRAIN / v.grain
            const [ox, oy, oz] = p.at.map((c, a) => Math.round((c + at[a]!) * K)) as [number, number, number]
            const [sx, sy, sz] = v.size
            for (let z = 0; z < sz * k; z++) for (let y = 0; y < sy * k; y++) for (let x = 0; x < sx * k; x++) {
                const c = v.cells[(Math.floor(z / k) * sy + Math.floor(y / k)) * sx + Math.floor(x / k)]!
                if (c) grid.put(ox + x, oy + y, oz + z, v.palette[c - 1]!, p.bone >= FIRST_PAIR)
            }
        }
    const front = iso.voxels(grid.voxels(1), SCALE), back = iso.voxels(grid.voxels(-1), SCALE)
    const views = [flat(grid.voxels(1), SCALE + 2), front, back]
    const out = raster.blank(views.reduce((w, v) => w + v.width, 0), Math.max(...views.map(v => v.height)))
    raster.rect(out, 0, 0, out.width, out.height, BACKDROP)
    let x = 0
    for (const v of views) {
        raster.blit(out, v, x, out.height - v.height)
        x += v.width
    }
    return out
}

/** Straight on: each column's nearest cell, darker the further back it is and under what stands out over it. */
function flat(v: Voxels, k: number): Raster {
    const [sx, sy, sz] = v.size
    const out = raster.blank(sx * k, sy * k)
    const depth = (x: number, y: number) => {
        for (let z = sz - 1; z >= 0; z--) if (v.cells[(z * sy + y) * sx + x]) return z
        return -1
    }
    for (let y = 0; y < sy; y++) for (let x = 0; x < sx; x++) {
        const z = depth(x, y)
        if (z < 0) continue
        const rgb = v.palette[v.cells[(z * sy + y) * sx + x]! - 1]!
        const over = y + 1 < sy ? depth(x, y + 1) : -1
        const light = Math.max(0.35, Math.min(1, 1 - (HALF + 10 - z) * 0.025)) * (over > z ? 0.7 : over < z ? 1.12 : 1)
        const c = [16, 8, 0].map(s => Math.min(255, Math.round(((rgb >> s) & 255) * light)))
        raster.rect(out, x * k, (sy - 1 - y) * k, k, k, [c[0]!, c[1]!, c[2]!, 255])
    }
    return out
}

/** Cells about the figure's middle, its soles at 0; `paired`, on both sides of it. */
function Grid() {
    const side = HALF * 2
    const cells = new Array<number>(side * TALL * side).fill(0)
    const palette: number[] = [], index = new Map<number, number>()
    function put(x: number, y: number, z: number, rgb: number, paired: boolean): void {
        if (paired) put(-1 - x, y, z, rgb, false)
        const cx = x + HALF, cy = y + K, cz = z + HALF
        if (cx < 0 || cy < 0 || cz < 0 || cx >= side || cy >= TALL || cz >= side) return
        let i = index.get(rgb)
        if (i === undefined) {
            i = palette.push(rgb)
            index.set(rgb, i)
        }
        cells[(cz * TALL + cy) * side + cx] = i
    }
    /** As seen facing it (1), or turned right round (-1). */
    const voxels = (way: 1 | -1): Voxels => ({
        grain: GRAIN, size: [side, TALL, side], palette: palette, matter: [], origin: [0, 0, 0],
        cells: way === 1 ? cells : cells.map((_, i) => {
            const x = i % side, y = Math.floor(i / side) % TALL, z = Math.floor(i / (side * TALL))
            return cells[((side - 1 - z) * TALL + y) * side + (side - 1 - x)]!
        }),
    })
    return { put: put, voxels: voxels }
}
