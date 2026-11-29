import { bounds, vec, type Bounds, type V3 } from "../../shape"

/** How the style stage looks at a thing: straight on, or as the inventory shows a block. */
export type View = "front" | "iso"

export type Camera = {
    readonly f: V3            // into the picture
    readonly unit: number     // sixteenths a pixel spans
    readonly light: V3        // toward the light: top-left, a little toward the eye
    readonly far: number      // how far a ray starts back, and how far it may go
    readonly origin: (x: number, y: number) => V3
}

const PAD = 1.5   // pixels kept clear round the thing, for its outline
// the views, in the world's axes (y up): into the picture, right, and down the picture.
// Iso looks down 30° from the front-right
const AXES: Record<View, { f: V3; r: V3; u: V3 }> = {
    front: { f: [0, 0, -1], r: [1, 0, 0], u: [0, -1, 0] },
    iso: { f: vec.norm([-0.612, -0.5, -0.612]), r: [0.7071, 0, -0.7071], u: [0.354, -0.866, 0.354] },
}

/** A camera framing `frame` in a size × size picture: the whole thing, as large as it fits. */
export function camera(view: View, frame: Bounds, size: number): Camera {
    const { f, r, u } = AXES[view]
    const corners = bounds.corners(frame)
    const xs = corners.map(c => vec.dot(c, r)), ys = corners.map(c => vec.dot(c, u))
    const mid: [number, number] = [(Math.min(...xs) + Math.max(...xs)) / 2, (Math.min(...ys) + Math.max(...ys)) / 2]
    const span = Math.max(Math.max(...xs) - Math.min(...xs), Math.max(...ys) - Math.min(...ys))
    const unit = span / (size - 2 * PAD)
    const centre = vec.scale(vec.add(frame.lo, frame.hi), 0.5)
    const depth = vec.dot(centre, f)
    const far = vec.len(vec.sub(frame.hi, frame.lo)) + 4
    const light = vec.norm(vec.add(vec.add(vec.scale(r, -0.55), vec.scale(u, -0.75)), vec.scale(f, -0.5)))
    return {
        f: f,
        unit: unit,
        light: light,
        far: far,
        origin: (x, y) => {
            const sx = mid[0] + (x - size / 2) * unit, sy = mid[1] + (y - size / 2) * unit
            return vec.add(vec.add(vec.scale(r, sx), vec.scale(u, sy)), vec.scale(f, depth - far))
        },
    }
}
