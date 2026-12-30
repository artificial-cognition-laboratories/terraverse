import { readFileSync } from "node:fs"
import { err } from "../../errors"
import { raster, type Raster } from "../../image"
import type { Size } from "./encoder"

/** stills — frames as the game wrote them (RGB, one after another), and the sheet they're looked over on. */
export const stills = {
    read(file: string, size: Size): Raster[] {
        const bytes = readFileSync(file)
        const each = size.w * size.h * 3
        if (!bytes.length || bytes.length % each !== 0) throw err("FILM_FAILED", { detail: `${file} isn't whole ${size.w}×${size.h} frames` })
        return Array.from({ length: bytes.length / each }, (_, n) => {
            const r = raster.blank(size.w, size.h)
            for (let i = 0, from = n * each, to = 0; i < size.w * size.h; i++, from += 3, to += 4) {
                r.data[to] = bytes[from]!
                r.data[to + 1] = bytes[from + 1]!
                r.data[to + 2] = bytes[from + 2]!
                r.data[to + 3] = 255
            }
            return r
        })
    },

    /** Each row a shot, its frames left to right, each a `by`th the size. */
    sheet(rows: readonly (readonly Raster[])[], by: number): Raster {
        const GAP = 6
        const [w, h] = [Math.floor((rows[0]?.[0]?.width ?? 0) / by), Math.floor((rows[0]?.[0]?.height ?? 0) / by)]
        const across = Math.max(...rows.map(r => r.length))
        const out = raster.blank(across * (w + GAP) + GAP, rows.length * (h + GAP) + GAP)
        raster.rect(out, 0, 0, out.width, out.height, [12, 14, 18, 255])
        rows.forEach((row, j) => row.forEach((r, i) => shrunk(r, by, out, GAP + i * (w + GAP), GAP + j * (h + GAP))))
        return out
    },
}

/** A picture drawn into another at a `by`th of its size, each pixel the average of what it covers. */
function shrunk(r: Raster, by: number, into: Raster, x0: number, y0: number): void {
    const [w, h] = [Math.floor(r.width / by), Math.floor(r.height / by)]
    for (let y = 0; y < h; y++)
        for (let x = 0; x < w; x++) {
            const sum = [0, 0, 0]
            for (let j = 0; j < by; j++)
                for (let i = 0; i < by; i++) {
                    const at = ((y * by + j) * r.width + x * by + i) * 4
                    for (let k = 0; k < 3; k++) sum[k]! += r.data[at + k]!
                }
            const n = by * by
            raster.set(into, x0 + x, y0 + y, [sum[0]! / n, sum[1]! / n, sum[2]! / n, 255])
        }
}
