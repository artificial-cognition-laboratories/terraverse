// Laying: a shape put into the world's blocks (sprint 197). A shape is in sixteenths from its origin; laid, the
// origin is a node's least corner, and each node it reaches is sampled at its 4³ quarters' centres, the grain
// structures are built at. A quarter inside the shape takes its part's block (art.block), else the one it's laid as.
// A node is one block, so it becomes the block most of its quarters are, cut to those: where blocks meet inside a
// node the larger wins. Pure.
import { err } from "../../../errors"
import type { Node } from "./node"
import { quarters, STEPS, type Quarters } from "./quarters"
import type { V3 } from "./vec"

/** One node of a laid shape: where it is from the origin (nodes), its block, and its quarters (WHOLE: all of it). */
export type Laid = { readonly at: V3; readonly block: string; readonly quarters: Quarters }

const SIXTEENTHS = 16
const Q = SIXTEENTHS / STEPS
// how far a node's centre is from its corners, in sixteenths: further than this from the surface, it's all one side
const REACH = Math.sqrt(3) * SIXTEENTHS / 2 + 0.01

export const lay = {
    /** Every node the shape fills some of. `block`: what a quarter is where its part names none. */
    nodes(n: Node, block: string | null): Laid[] {
        const out: Laid[] = []
        const [x0, y0, z0] = n.bounds.lo, [x1, y1, z1] = n.bounds.hi
        const low = (c: number) => Math.floor(c / SIXTEENTHS), high = (c: number) => Math.ceil(c / SIXTEENTHS) - 1
        for (let i = low(x0); i <= high(x1); i++)
            for (let j = low(y0); j <= high(y1); j++)
                for (let k = low(z0); k <= high(z1); k++) {
                    const laid = node(n, [i, j, k], block)
                    if (laid) out.push(laid)
                }
        return out
    },
}

/** The node at `at`, sampled; null where the shape fills none of it. */
function node(n: Node, at: V3, fallback: string | null): Laid | null {
    const [bx, by, bz] = [at[0] * SIXTEENTHS, at[1] * SIXTEENTHS, at[2] * SIXTEENTHS]
    // far enough from the surface, the whole node's one side of it
    const middle = n.sdf([bx + SIXTEENTHS / 2, by + SIXTEENTHS / 2, bz + SIXTEENTHS / 2])
    if (middle.d > REACH) return null
    if (middle.d < -REACH) return { at: at, block: blockOf(middle.mat.block, fallback), quarters: quarters.WHOLE }
    const by_block = new Map<string, Quarters>()
    for (let y = 0; y < STEPS; y++)
        for (let z = 0; z < STEPS; z++)
            for (let x = 0; x < STEPS; x++) {
                const hit = n.sdf([bx + (x + 0.5) * Q, by + (y + 0.5) * Q, bz + (z + 0.5) * Q])
                if (hit.d > 0) continue
                const block = blockOf(hit.mat.block, fallback)
                by_block.set(block, (by_block.get(block) ?? 0n) | quarters.box(x, y, z, x + 1, y + 1, z + 1))
            }
    let best: { block: string; q: Quarters; count: number } | null = null
    for (const [block, q] of by_block) {
        const count = quarters.count(q)
        if (best === null || count > best.count) best = { block: block, q: q, count: count }
    }
    return best && { at: at, block: best.block, quarters: best.q }
}

function blockOf(block: string | null, fallback: string | null): string {
    const b = block ?? fallback
    if (b === null) throw err("ARGUMENT_INVALID", { detail: "a shape laid in the world is of blocks: make its parts of art.block(…), or lay it as one block" })
    return b
}
