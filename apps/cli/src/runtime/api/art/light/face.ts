import { raster, type Raster } from "../../../../image"
import { noise, pattern, type Material, type P3 } from "../material"
import { tone } from "./tone"

const TILE = 16   // a block's face is a metre: sixteen sixteenths, and its pattern repeats at the edge

/**
 * face — a material on a block's face: unlit (the world lights it), its pattern wrapping so
 * the face tiles. And a log's end, rings about the middle and bark round the edge.
 */
export const face = {
    of(m: Material, size: number): Raster {
        return paint(size, (p) => ({ mat: m, shade: 0.55 + pattern.at(m.pattern, p, TILE, m.seed) }))
    },

    rings(wood: Material, bark: Material, count: number, size: number): Raster {
        return paint(size, (p) => {
            const dx = p[0] - 8, dy = p[1] - 8
            if (Math.max(Math.abs(dx), Math.abs(dy)) > 7) return { mat: bark, shade: 0.5 + pattern.at(bark.pattern, p, TILE, bark.seed) }
            const wob = (noise.value(p, [4, 4, 4], TILE, wood.seed) - 0.5) * 0.6
            const f = (((Math.hypot(dx, dy) / (7 / count) + wob) % 1) + 1) % 1
            return { mat: wood, shade: (f < 0.28 ? 0.25 : 0.68) + pattern.at(wood.pattern, p, TILE, wood.seed) * 0.4 }
        })
    },
}

function paint(size: number, at: (p: P3) => { mat: Material; shade: number }): Raster {
    const out = raster.blank(size, size)
    for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) {
        const s = at([((x + 0.5) * TILE) / size, TILE - ((y + 0.5) * TILE) / size, 0])   // the picture's rows run down; the world's y up
        raster.set(out, x, y, tone.of(s.mat, s.shade, 0))
    }
    return out
}
