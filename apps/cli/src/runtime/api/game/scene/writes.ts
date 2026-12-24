// Writes: every block a scene puts in its world (or a Grid, to be checked or seen), and the land it asks to be made
// first. The world takes an area at most 64 on a side (AREA_TOO_LARGE), so a larger one is cut into pieces that are.
// A mix (mix.ts) is picked per block from the scene's seed, and laid as runs along x of one block each.
import type { Laying } from "../../shape/forms"
import { picks, type BlockMix } from "./mix"
import type { Area, BlockName, Target, Vec3 } from "./types"

const MOST = 64


export function Writes(opts: { world: Target; seed: number }) {
    function fill(area: Area, pick: BlockMix | "air", e?: Laying): void {
        const plain = picks.plain(pick)
        if (plain !== null) {
            for (const piece of pieces(area)) opts.world.fill(piece, plain, e)
            return
        }
        const [x0, y0, z0] = area.min, [x1, y1, z1] = area.max
        for (let y = y0; y <= y1; y++)
            for (let z = z0; z <= z1; z++)
                for (let x = x0; x <= x1;) {
                    const block = picks.at(pick, [x, y, z], opts.seed)
                    let end = x
                    while (end + 1 <= x1 && picks.at(pick, [end + 1, y, z], opts.seed) === block) end++
                    for (const piece of pieces({ min: [x, y, z], max: [end, y, z] })) opts.world.fill(piece, block, e)
                    x = end + 1
                }
    }

    return {
        seed: opts.seed,
        /** Has every piece of the area made, so it can be written. */
        async load(area: Area): Promise<void> {
            for (const piece of pieces(area)) await opts.world.load(piece)
        },
        fill: fill,
        set(at: Vec3, pick: BlockMix | "air", e?: Laying): void {
            opts.world.set(at, picks.at(pick, at, opts.seed), e)
        },
        /** The block a pick is at a place, as this scene lays it. */
        pick: (pick: BlockMix | "air", at: Vec3): BlockName | "air" => picks.at(pick, at, opts.seed),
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
