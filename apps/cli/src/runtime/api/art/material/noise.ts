/** A point in a material's own frame, in sixteenths of a metre. */
export type P3 = readonly [number, number, number]

/**
 * noise — value noise for surfaces. With `tile` above 0 it wraps every `tile` units in x and
 * y, so a block's face repeats without a seam. Integer hashing: the same on every machine.
 */
export const noise = {
    /** Smooth noise in [0, 1] at p / scale. */
    value(p: P3, scale: P3, tile: number, seed: number): number {
        const s = fit(scale, tile)
        const x = p[0] / s[0], y = p[1] / s[1], z = p[2] / s[2]
        const px = tile ? Math.round(tile / s[0]) : 0, py = tile ? Math.round(tile / s[1]) : 0
        const ix = Math.floor(x), iy = Math.floor(y), iz = Math.floor(z)
        const fx = ease(x - ix), fy = ease(y - iy), fz = ease(z - iz)
        let out = 0
        for (let c = 0; c < 8; c++) {
            const dx = c & 1, dy = (c >> 1) & 1, dz = c >> 2
            const w = (dx ? fx : 1 - fx) * (dy ? fy : 1 - fy) * (dz ? fz : 1 - fz)
            out += w * hash(wrap(ix + dx, px), wrap(iy + dy, py), iz + dz, seed)
        }
        return out
    },

    /** One flat value per cell `size` across: crystals, specks. */
    cell(p: P3, size: number, tile: number, seed: number): number {
        const s = fit([size, size, size], tile)[0]
        const period = tile ? Math.round(tile / s) : 0
        return hash(wrap(Math.floor(p[0] / s), period), wrap(Math.floor(p[1] / s), period), Math.floor(p[2] / s), seed)
    },

    hash: hash,
}

// a scale that divides the tile, so the lattice repeats exactly
function fit(scale: P3, tile: number): P3 {
    if (!tile) return scale
    return [tile / Math.max(1, Math.round(tile / scale[0])), tile / Math.max(1, Math.round(tile / scale[1])), scale[2]]
}

function wrap(i: number, period: number): number {
    return period ? ((i % period) + period) % period : i
}

function ease(t: number): number {
    return t * t * (3 - 2 * t)
}

/** A number in [0, 1] from a lattice point and a seed. */
function hash(x: number, y: number, z: number, seed: number): number {
    let h = Math.imul(x, 374761393) ^ Math.imul(y, 668265263) ^ Math.imul(z, 2147483647) ^ Math.imul(seed + 1, 1274126177)
    h = Math.imul(h ^ (h >>> 13), 1103515245)
    return ((h ^ (h >>> 16)) >>> 0) / 4294967295
}
