import type { Rgba } from "../../../../image"
import type { Material } from "../material"

/**
 * tone — a shade to a colour of the material's own ramp. The ramp is the palette: nothing
 * comes out in a colour the material didn't name, but for its shadow tones and outline,
 * which are its darkest colour, deeper.
 */
export const tone = {
    /** `step` darker than the shade says: an inner edge. */
    of(m: Material, shade: number, step: number): Rgba {
        const n = m.ramp.length
        const i = Math.min(n - 1, Math.round(Math.min(1, shade) * (n - 1)) - step)
        if (i >= 0) return m.ramp[i]!
        return tone.darken(m.ramp[0]!, i === -1 ? 0.7 : 0.45)
    },

    darken(c: Rgba, k: number): Rgba {
        return [Math.round(c[0] * k), Math.round(c[1] * k), Math.round(c[2] * k), c[3]]
    },
}
