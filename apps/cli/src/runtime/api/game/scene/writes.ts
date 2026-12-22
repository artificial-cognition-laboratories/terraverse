// Writes: every block a scene puts in its world (or a Grid, to be checked or seen), and the land it asks to be made
// first. The world takes an area at most 64 on a side (AREA_TOO_LARGE), so a larger one is cut into pieces that are.
import type { Area, BlockName, Target, Vec3 } from "./types"

const MOST = 64

export function Writes(opts: { world: Target }) {
    return {
        /** Has every piece of the area made, so it can be written. */
        async load(area: Area): Promise<void> {
            for (const piece of pieces(area)) await opts.world.load(piece)
        },
        fill(area: Area, block: BlockName | "air"): void {
            for (const piece of pieces(area)) opts.world.fill(piece, block)
        },
        set(at: Vec3, block: BlockName | "air"): void {
            opts.world.set(at, block)
        },
    }
}

export type WritesT = ReturnType<typeof Writes>

/** An area cut into pieces at most MOST on a side, together covering it exactly. */
function pieces(area: Area): Area[] {
    const out: Area[] = []
    const [x0, y0, z0] = area.min, [x1, y1, z1] = area.max
    for (let x = x0; x <= x1; x += MOST)
        for (let y = y0; y <= y1; y += MOST)
            for (let z = z0; z <= z1; z += MOST)
                out.push({ min: [x, y, z], max: [Math.min(x + MOST - 1, x1), Math.min(y + MOST - 1, y1), Math.min(z + MOST - 1, z1)] })
    return out
}
