import { err } from "../../../errors"
import type { Voxels } from "./light"

/** A box in sixteenths from a block's corner, in the node's frame: [x1, y1, z1, x2, y2, z2]. */
export type Box16 = readonly [number, number, number, number, number, number]

const MOST_BOXES = 10   // what a block's bumped into is at most this many boxes: past it, coarser

/**
 * pieces — a block's shape cut and fitted (sprint 201). A big piece's voxels cut into a block each (a bed's two, a
 * wardrobe's), and what a block is bumped into fitted as a few boxes round what's filled, so a table's legs are walked
 * between and a chair's back stands up from its seat, not one box round it all. Pure.
 */
export const pieces = {
    /**
     * `v`, `size` blocks across, high and deep, cut into a block each: shape space (x right, y up, z toward you),
     * each its offset in blocks and its own voxels, as a block's are, within its metre. Every block must have
     * something in it.
     */
    split(v: Voxels, size: readonly [number, number, number], name: string): { offset: [number, number, number]; voxels: Voxels }[] {
        for (let a = 0; a < 3; a++)
            if (v.origin[a]! < 0 || v.origin[a]! + v.size[a]! > 16 * size[a]!)
                throw err("ARGUMENT_INVALID", { detail: `${name}: its shape stays within its ${size.join(" × ")} blocks (it reaches ${v.origin[a]} to ${v.origin[a]! + v.size[a]!} sixteenths in ${"xyz"[a]})` })
        const out: { offset: [number, number, number]; voxels: Voxels }[] = []
        for (let dz = 0; dz < size[2]; dz++)
            for (let dy = 0; dy < size[1]; dy++)
                for (let dx = 0; dx < size[0]; dx++) {
                    const part = cut(v, [dx, dy, dz])
                    if (!part) throw err("ARGUMENT_INVALID", { detail: `${name}: its block ${dx}, ${dy}, ${dz} (of ${size.join(" × ")}) has nothing in it` })
                    out.push({ offset: [dx, dy, dz], voxels: part })
                }
        return out
    },

    /** What a block is bumped into: boxes round what's filled, at sixteenths if they're few, coarser if not. */
    collision(v: Voxels): Box16[] {
        for (const step of [1, 2, 4]) {
            const boxes = fitted(v, step)
            if (boxes.length <= MOST_BOXES) return boxes
        }
        return [bounds(v)]
    },
}

/** The voxels of the block `d` blocks in, as its own: none if it has nothing in it. */
function cut(v: Voxels, d: readonly [number, number, number]): Voxels | null {
    const lo = [0, 1, 2].map(a => Math.max(0, 16 * d[a]! - v.origin[a]!))
    const hi = [0, 1, 2].map(a => Math.min(v.size[a]!, 16 * d[a]! + 16 - v.origin[a]!))
    if (lo.some((l, a) => l >= hi[a]!)) return null
    const size = [hi[0]! - lo[0]!, hi[1]! - lo[1]!, hi[2]! - lo[2]!] as const
    const cells = new Array<number>(size[0] * size[1] * size[2]).fill(0)
    let any = false
    for (let z = 0; z < size[2]; z++)
        for (let y = 0; y < size[1]; y++)
            for (let x = 0; x < size[0]; x++) {
                const c = v.cells[(x + lo[0]!) + v.size[0] * ((y + lo[1]!) + v.size[1] * (z + lo[2]!))]!
                cells[x + size[0] * (y + size[1] * z)] = c
                any ||= c !== 0
            }
    if (!any) return null
    const origin = [0, 1, 2].map(a => v.origin[a]! + lo[a]! - 16 * d[a]!) as [number, number, number]
    return { ...v, size: size, origin: origin, cells: cells }
}

/** Boxes round what's filled, on a grid of `step` sixteenths (a step's cell counts if anything's in it): greedy, each
 * grown along x, then z, then y, as far as it's all filled and not yet taken. */
function fitted(v: Voxels, step: number): Box16[] {
    const n = [0, 1, 2].map(a => Math.ceil((v.origin[a]! + v.size[a]!) / step) - Math.floor(v.origin[a]! / step))
    const base = [0, 1, 2].map(a => Math.floor(v.origin[a]! / step))
    const at = (x: number, y: number, z: number) => x + n[0]! * (y + n[1]! * z)
    const full = new Array<boolean>(n[0]! * n[1]! * n[2]!).fill(false)
    for (let z = 0; z < v.size[2]; z++)
        for (let y = 0; y < v.size[1]; y++)
            for (let x = 0; x < v.size[0]; x++)
                if (v.cells[x + v.size[0] * (y + v.size[1] * z)])
                    full[at(Math.floor((x + v.origin[0]) / step) - base[0]!, Math.floor((y + v.origin[1]) / step) - base[1]!,
                        Math.floor((z + v.origin[2]) / step) - base[2]!)] = true
    const taken = full.map(f => !f)
    const free = (x0: number, x1: number, y0: number, y1: number, z0: number, z1: number) => {
        for (let z = z0; z < z1; z++) for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) if (taken[at(x, y, z)]) return false
        return true
    }
    const out: Box16[] = []
    for (let y = 0; y < n[1]!; y++)
        for (let z = 0; z < n[2]!; z++)
            for (let x = 0; x < n[0]!; x++) {
                if (taken[at(x, y, z)]) continue
                let x1 = x + 1, z1 = z + 1, y1 = y + 1
                while (x1 < n[0]! && free(x1, x1 + 1, y, y1, z, z1)) x1++
                while (z1 < n[2]! && free(x, x1, y, y1, z1, z1 + 1)) z1++
                while (y1 < n[1]! && free(x, x1, y1, y1 + 1, z, z1)) y1++
                for (let zz = z; zz < z1; zz++) for (let yy = y; yy < y1; yy++) for (let xx = x; xx < x1; xx++) taken[at(xx, yy, zz)] = true
                const s = (i: number, a: number) => Math.min(16, Math.max(0, (i + base[a]!) * step))
                out.push([s(x, 0), s(y, 1), 16 - s(z1, 2), s(x1, 0), s(y1, 1), 16 - s(z, 2)])
            }
    return out
}

/** One box round everything filled. */
function bounds(v: Voxels): Box16 {
    return [v.origin[0], v.origin[1], 16 - v.origin[2] - v.size[2], v.origin[0] + v.size[0], v.origin[1] + v.size[1], 16 - v.origin[2]]
}
