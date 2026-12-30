import { raster, type Raster, type Rgba } from "../../image"
import type { Voxels } from "../../runtime/api/art/light"

/** A cube's three faces as it's seen from above, front-left: the top, the left side, the right. */
export type CubeFaces = { readonly top: Raster; readonly left: Raster; readonly right: Raster }

/** How much light each face gets: one light, top-left. */
const LIGHT = { top: 1, left: 0.82, right: 0.62 }

/**
 * iso — a block drawn as players see it in the inventory: a 2:1 isometric cube, `k` screen
 * pixels to a texel's width. Faces are sampled, so nothing's lost at any size.
 */
export const iso = {
    cube(faces: CubeFaces, k: number): Raster {
        const n = faces.top.width
        const out = raster.blank(2 * n * k, 2 * n * k)
        // screen x = (X - Z)k, y = (X + Z)k/2 - Yk, for the cube [0, n]³, shifted onto the picture
        for (let py = 0; py < out.height; py++)
            for (let px = 0; px < out.width; px++) {
                const sx = (px + 0.5) / k - n, sy = (py + 0.5) / k - n
                const c = sample(faces, n, sx, sy)
                if (c) raster.set(out, px, py, c)
            }
        return out
    },

    voxels: voxels,
}

/** A held thing's voxels the same way: each cell a small cube, `k` screen pixels to a cell's width, drawn far to near. */
function voxels(v: Voxels, k: number): Raster {
    const [sx, sy, sz] = v.size
    // screen x = (X - Z)k, y = (X + Z)k/2 - Yk: the grid's corners say how big the picture is
    const left = -sz * k, top = -sy * k
    const out = raster.blank((sx + sz) * k, Math.ceil(((sx + sz) * k) / 2 + sy * k))
    const cells: [number, number, number, number][] = []
    for (let z = 0; z < sz; z++) for (let y = 0; y < sy; y++) for (let x = 0; x < sx; x++) {
        const c = v.cells[(z * sy + y) * sx + x]!
        // (one with a cell over it, and to its right and left as it's seen, isn't)
        const hidden = x + 1 < sx && y + 1 < sy && z + 1 < sz && v.cells[(z * sy + y) * sx + x + 1] && v.cells[(z * sy + y + 1) * sx + x] && v.cells[((z + 1) * sy + y) * sx + x]
        if (c && !hidden) cells.push([x, y, z, c])
    }
    // far to near: the eye is toward +X, +Y, +Z
    cells.sort((a, b) => a[0] + a[1] + a[2] - (b[0] + b[1] + b[2]))
    for (const [x, y, z, c] of cells) {
        const rgb = v.palette[c - 1]!
        const colour: Rgba = [(rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, 255]
        const ox = (x - z) * k - left, oy = ((x + z) * k) / 2 - y * k - top
        for (let py = Math.floor(oy - k); py < oy + k; py++) for (let px = Math.floor(ox - k); px < ox + k; px++) {
            const face = unit((px + 0.5 - ox) / k, (py + 0.5 - oy) / k)
            if (face && px >= 0 && py >= 0 && px < out.width && py < out.height) raster.set(out, px, py, lit(colour, LIGHT[face])!)
        }
    }
    return out
}

/** Which face of a unit cube at the origin a screen point (in cell widths) falls on. */
function unit(sx: number, sy: number): keyof typeof LIGHT | null {
    const tx = (sx + 2 * (sy + 1)) / 2, tz = (2 * (sy + 1) - sx) / 2
    if (tx >= 0 && tx < 1 && tz >= 0 && tz < 1) return "top"
    const lx = sx + 1, ly = (lx + 1) / 2 - sy
    if (lx >= 0 && lx < 1 && ly > 0 && ly <= 1) return "left"
    const rz = 1 - sx, ry = (1 + rz) / 2 - sy
    if (rz >= 0 && rz < 1 && ry > 0 && ry <= 1) return "right"
    return null
}

/** The colour at screen point (sx, sy) in texel units, or null off the cube. */
function sample(f: CubeFaces, n: number, sx: number, sy: number): Rgba | null {
    // the top, Y = n: X - Z = sx, X + Z = 2(sy + n)
    const tx = (sx + 2 * (sy + n)) / 2, tz = (2 * (sy + n) - sx) / 2
    if (tx >= 0 && tx < n && tz >= 0 && tz < n) return lit(raster.get(f.top, Math.floor(tx), Math.floor(tz)), LIGHT.top)
    // the left side, Z = n: X = sx + n, Y = (X + n)/2 - sy
    const lx = sx + n, ly = (lx + n) / 2 - sy
    if (lx >= 0 && lx < n && ly > 0 && ly <= n) return lit(raster.get(f.left, Math.floor(lx), Math.floor(n - ly)), LIGHT.left)
    // the right side, X = n: Z = n - sx, Y = (n + Z)/2 - sy; u runs left to right, so n - Z
    const rz = n - sx, ry = (n + rz) / 2 - sy
    if (rz >= 0 && rz < n && ry > 0 && ry <= n) return lit(raster.get(f.right, Math.floor(n - rz), Math.floor(n - ry)), LIGHT.right)
    return null
}

function lit(c: Rgba, light: number): Rgba | null {
    if (c[3] === 0) return null
    return [Math.round(c[0] * light), Math.round(c[1] * light), Math.round(c[2] * light), c[3]]
}
