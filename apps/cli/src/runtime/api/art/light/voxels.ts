import type { Rgba } from "../../../../image"
import { pattern } from "../material"
import { err } from "../../../../errors"
import type { Node } from "../../shape"
import { tone } from "./tone"

/** A shape at the world's finest grain, as the engine is sent it (library/geometry/voxels). */
export type Voxels = {
    readonly size: readonly [number, number, number]
    readonly palette: readonly number[]      // 0xRRGGBB
    readonly cells: readonly number[]        // 0 empty, else palette index + 1; x fastest, then y (up), then z
}

const MAX_SIDE = 64          // the engine's: four metres
const MAX_COLOURS = 255
const REACH = 0.2            // a cell is filled if the surface is within this of its middle: a 1.7-thick haft stays whole

/**
 * voxels — a shape as sixteenth-metre cells: what the hand holds. A cell is filled where the
 * shape is at its middle; its colour is its material's, varied by the pattern, unlit (the
 * world lights it).
 */
export function voxels(n: Node, name: string): Voxels {
    const lo = n.bounds.lo.map(Math.floor), hi = n.bounds.hi.map(Math.ceil)
    const size: [number, number, number] = [hi[0]! - lo[0]!, hi[1]! - lo[1]!, hi[2]! - lo[2]!]
    if (size.some(s => s > MAX_SIDE))
        throw err("SHAPE_INVALID", { detail: `${name} is ${size.join(" × ")} sixteenths: a held thing is at most ${MAX_SIDE} on a side` })
    const palette: number[] = []
    const index = new Map<number, number>()
    const cells: number[] = []
    for (let z = 0; z < size[2]; z++) for (let y = 0; y < size[1]; y++) for (let x = 0; x < size[0]; x++) {
        const h = n.sdf([lo[0]! + x + 0.5, lo[1]! + y + 0.5, lo[2]! + z + 0.5])
        if (h.d > REACH) { cells.push(0); continue }
        const rgb = packed(tone.of(h.mat, 0.6 + pattern.at(h.mat.pattern, h.local, 0, h.mat.seed), 0))
        let i = index.get(rgb)
        if (i === undefined) {
            if (palette.length === MAX_COLOURS) throw err("SHAPE_INVALID", { detail: `${name} has more than ${MAX_COLOURS} colours` })
            palette.push(rgb)
            i = palette.length
            index.set(rgb, i)
        }
        cells.push(i)
    }
    if (palette.length === 0) throw err("SHAPE_INVALID", { detail: `${name}'s shape fills no sixteenth: it's too thin to hold` })
    return { size: size, palette: palette, cells: cells }
}

function packed(c: Rgba): number {
    return (c[0] << 16) | (c[1] << 8) | c[2]
}
