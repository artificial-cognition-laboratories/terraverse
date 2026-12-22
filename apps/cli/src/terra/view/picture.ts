import { raster, type Raster } from "../../image"

export type Rgb = readonly [r: number, g: number, b: number]

/** Picture — a raster to draw a scene on: filled rectangles and convex polygons, over a ground colour. */
export function Picture(width: number, height: number, ground: Rgb) {
    const r: Raster = raster.blank(Math.max(1, Math.ceil(width)), Math.max(1, Math.ceil(height)))
    for (let y = 0; y < r.height; y++) for (let x = 0; x < r.width; x++) raster.set(r, x, y, [ground[0], ground[1], ground[2], 255])

    function dot(x: number, y: number, c: Rgb): void {
        const ix = Math.floor(x), iy = Math.floor(y)
        if (ix < 0 || iy < 0 || ix >= r.width || iy >= r.height) return
        raster.set(r, ix, iy, [Math.round(c[0]), Math.round(c[1]), Math.round(c[2]), 255])
    }

    return {
        raster: r,
        rect(x: number, y: number, w: number, h: number, c: Rgb): void {
            for (let j = Math.floor(y); j < Math.ceil(y + h); j++)
                for (let i = Math.floor(x); i < Math.ceil(x + w); i++) dot(i, j, c)
        },
        /** A convex polygon filled: each row between its edges. */
        polygon(points: readonly (readonly [number, number])[], c: Rgb): void {
            const ys = points.map(p => p[1])
            for (let y = Math.floor(Math.min(...ys)); y <= Math.ceil(Math.max(...ys)); y++) {
                const row = y + 0.5
                const xs: number[] = []
                for (let i = 0; i < points.length; i++) {
                    const [ax, ay] = points[i]!, [bx, by] = points[(i + 1) % points.length]!
                    if ((ay <= row && by > row) || (by <= row && ay > row)) xs.push(ax + (row - ay) / (by - ay) * (bx - ax))
                }
                if (xs.length < 2) continue
                for (let x = Math.round(Math.min(...xs)); x < Math.round(Math.max(...xs)); x++) dot(x, y, c)
            }
        },
    }
}

export type PictureT = ReturnType<typeof Picture>
