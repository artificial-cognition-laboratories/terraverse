import { raster, type Raster } from "../../../../image"
import type { Node } from "../../shape"
import { camera, type View } from "./camera"
import { tone } from "./tone"
import { trace, type Px } from "./trace"

const OUTLINE = 0.45                          // how much darker than a part's darkest colour its outline is
const SIDES = [[-1, 0], [0, -1], [1, 0], [0, 1]] as const

/**
 * icon — a thing as the inventory shows it: framed to fill the picture, lit from the
 * top-left, every pixel a colour of its material's ramp, an inner edge where one part stands
 * in front of another, and a line round it all.
 */
export function icon(n: Node, opts: { size: number; view: View }): Raster {
    const size = opts.size
    const cam = camera(opts.view, n.bounds, size)
    const px: Px[] = []
    for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) px.push(trace.pixel(n, cam, x, y))
    const at = (x: number, y: number): Px | null => (x < 0 || y < 0 || x >= size || y >= size ? null : px[y * size + x]!)
    const out = raster.blank(size, size)
    for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) {
        const p = px[y * size + x]!
        if (p.mat) {
            // a neighbour well in front of this pixel: this one sits in its shadow
            const behind = SIDES.some(([dx, dy]) => {
                const q = at(x + dx, y + dy)
                return q !== null && q.mat !== null && q.depth < p.depth - 1.5 * cam.unit
            })
            raster.set(out, x, y, tone.of(p.mat, p.shade, behind ? 1 : 0))
            continue
        }
        const edge = SIDES.map(([dx, dy]) => at(x + dx, y + dy)).find(q => q?.mat)
        if (edge?.mat) raster.set(out, x, y, tone.darken(edge.mat.ramp[0]!, OUTLINE))
    }
    return out
}
