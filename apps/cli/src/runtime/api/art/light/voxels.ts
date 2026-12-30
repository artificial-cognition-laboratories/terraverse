import type { Rgba } from "../../../../image"
import { pattern } from "../material"
import { err } from "../../../../errors"
import type { Hit, Node } from "../../shape"
import { relief } from "./relief"
import { tone } from "./tone"

/** Cells a metre: the world's sixteenths, a thirty-second for a thing drawn finer (sprint 191), a sixty-fourth or a hundred and twenty-eighth for one of small parts (208). */
export const GRAINS = [16, 32, 64, 128] as const
export type Grain = (typeof GRAINS)[number]

/** A shape at the world's finest grain, or finer, as the engine is sent it (library/universe/form/voxels). */
export type Voxels = {
    readonly grain: Grain
    readonly size: readonly [number, number, number]
    readonly palette: readonly number[]      // 0xRRGGBB
    readonly matter: readonly string[]       // each colour's substance
    readonly origin: readonly [number, number, number]   // where the grid's corner is, in the shape's own sixteenths
    readonly cells: readonly number[]        // 0 empty, else palette index + 1; x fastest, then y (up), then z
}

const MAX_SIDE = 240         // the engine's: not quite two metres at the finest
const MAX_COLOURS = 255
const SIDES = [[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]] as const
const REACH = 0.2            // a cell is filled if the surface is within this of its middle: a 1.7-thick haft stays whole

/**
 * voxels — a shape as sixteenth-metre cells: what the hand holds. A cell is filled where the
 * shape is at its middle; its colour is its material's, varied by the pattern and by its form
 * (relief), unlit: the world lights it.
 */
export function voxels(n: Node, name: string, grain: Grain = 16): Voxels {
    const k = grain / 16   // cells a sixteenth
    const lo = n.bounds.lo.map(v => Math.floor(v * k)), hi = n.bounds.hi.map(v => Math.ceil(v * k))
    const size: [number, number, number] = [hi[0]! - lo[0]!, hi[1]! - lo[1]!, hi[2]! - lo[2]!]
    if (size.some(s => s > MAX_SIDE))
        throw err("SHAPE_INVALID", { detail: `${name} is ${size.join(" × ")} cells at ${grain} a metre: a held thing is at most ${MAX_SIDE} on a side` })
    const palette: number[] = [], matter: string[] = []
    const index = new Map<string, number>()
    const cells: number[] = []
    const hits: (Hit | null)[] = []
    for (let z = 0; z < size[2]; z++) for (let y = 0; y < size[1]; y++) for (let x = 0; x < size[0]; x++) {
        const h = n.sdf([(lo[0]! + x + 0.5) / k, (lo[1]! + y + 0.5) / k, (lo[2]! + z + 0.5) / k])
        hits.push(h.d > REACH / k ? null : h)
    }
    const at = (x: number, y: number, z: number) =>
        x < 0 || y < 0 || z < 0 || x >= size[0] || y >= size[1] || z >= size[2] ? null : hits[(z * size[1] + y) * size[0] + x]!
    const filled = (x: number, y: number, z: number) => at(x, y, z) !== null
    // each cell's openness; null where there's none, or it's inside and nobody sees it
    const opens = hits.map((h, i) => {
        const x = i % size[0], y = Math.floor(i / size[0]) % size[1], z = Math.floor(i / (size[0] * size[1]))
        const seen = h !== null && SIDES.some(([dx, dy, dz]) => !filled(x + dx, y + dy, z + dz))
        return seen ? relief.open(filled, x, y, z) : null
    })
    const open = (x: number, y: number, z: number) =>
        x < 0 || y < 0 || z < 0 || x >= size[0] || y >= size[1] || z >= size[2] ? null : opens[(z * size[1] + y) * size[0] + x]!
    for (let z = 0; z < size[2]; z++) for (let y = 0; y < size[1]; y++) for (let x = 0; x < size[0]; x++) {
        const h = at(x, y, z)
        if (!h) { cells.push(0); continue }
        const rgb = packed(colour(h, open, [x, y, z]))
        const key = `${rgb} ${h.mat.matter}`   // one colour of two substances is two
        let i = index.get(key)
        if (i === undefined) {
            if (palette.length === MAX_COLOURS) throw err("SHAPE_INVALID", { detail: `${name} has more than ${MAX_COLOURS} colours` })
            palette.push(rgb)
            matter.push(h.mat.matter)
            i = palette.length
            index.set(key, i)
        }
        cells.push(i)
    }
    if (palette.length === 0) throw err("SHAPE_INVALID", { detail: `${name}'s shape fills no sixteenth: it's too thin to hold` })
    return { grain: grain, size: size, palette: palette, matter: matter, origin: [lo[0]! / k, lo[1]! / k, lo[2]! / k], cells: cells }
}

function colour(h: Hit, open: (x: number, y: number, z: number) => number | null, cell: [number, number, number]): Rgba {
    const m = h.mat, surface = 0.6 + pattern.at(m.pattern, h.local, 0, m.seed)
    const here = open(...cell)
    if (m.glow || here === null) return tone.of(m, surface, 0)
    const edge = relief.edge(open, ...cell)
    if (m.worn && relief.worn(edge, cell, m.seed)) return m.worn
    return tone.of(m, surface + relief.shade(here, edge, cell, m), 0)
}

function packed(c: Rgba): number {
    return (c[0] << 16) | (c[1] << 8) | c[2]
}
