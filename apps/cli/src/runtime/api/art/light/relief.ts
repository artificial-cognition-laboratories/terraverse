import { noise, type P3 } from "../material"

/** The cells round one, by how far they are: near ones count for more. */
const ROUND: readonly (readonly [x: number, y: number, z: number, w: number])[] = (() => {
    const R = 3, out: [number, number, number, number][] = []
    for (let z = -R; z <= R; z++) for (let y = -R; y <= R; y++) for (let x = -R; x <= R; x++) {
        const d = Math.hypot(x, y, z)
        if (d > 0 && d <= R) out.push([x, y, z, 1 / d])
    }
    return out
})()
const ALL = ROUND.reduce((n, o) => n + o[3], 0)
const FLAT = ROUND.reduce((n, o) => n + (o[1] > 0 ? o[3] : 0), 0) / ALL   // how open a flat face's cell is

const DARKEN = 1.5, LIGHTEN = 1.5           // a hollow's shade by how closed it is, an edge's by how much more open than round it
const MOST = { dark: 0.45, light: 0.22 }
const GRAIN = 0.16                          // a cell's own difference from the next
const RUBBED = 0.05                         // how much more open than round it an edge is, to be worn
const PATCH: P3 = [5, 5, 5]                 // wear comes in patches about this long

/**
 * relief — how a thing's form shades its cells, whichever way it's turned: a hollow and
 * where parts meet darker, an edge lighter, and no two cells quite alike. The world's light
 * is on top of it. `filled` says if a cell is.
 */
export const relief = {
    /** How far from a flat face's a cell is: below 0 in a hollow, above on an edge. */
    open(filled: (x: number, y: number, z: number) => boolean, x: number, y: number, z: number): number {
        let n = 0
        for (const [dx, dy, dz, w] of ROUND) if (!filled(x + dx, y + dy, z + dz)) n += w
        return n / ALL - FLAT
    },

    /**
     * How much more open a cell is than the outer cells round it: an edge, against its own
     * thing. A thin bar's open all over, so it's no edge but at its ends and corners.
     */
    edge(open: (x: number, y: number, z: number) => number | null, x: number, y: number, z: number): number {
        let sum = 0, n = 0
        for (const [dx, dy, dz, w] of ROUND) {
            const o = open(x + dx, y + dy, z + dz)
            if (o !== null) { sum += o * w; n += w }
        }
        return n === 0 ? 0 : open(x, y, z)! - sum / n
    },

    /** What they add to its shade. */
    shade(open: number, edge: number, cell: P3, m: { readonly seed: number; readonly fleck: number }): number {
        const form = Math.max(-MOST.dark, Math.min(0, open) * DARKEN) + Math.max(0, Math.min(MOST.light, edge * LIGHTEN))
        return form + (noise.hash(cell[0], cell[1], cell[2], m.seed + 31) - 0.5) * GRAIN * m.fleck
    },

    /** Whether an edge there is rubbed through to what's under: in patches, not all along it. */
    worn(edge: number, cell: P3, seed: number): boolean {
        return edge > RUBBED && noise.value(cell, PATCH, 0, seed + 47) + (noise.hash(cell[0], cell[1], cell[2], seed + 53) - 0.5) * 0.3 > 0.66
    },
}
