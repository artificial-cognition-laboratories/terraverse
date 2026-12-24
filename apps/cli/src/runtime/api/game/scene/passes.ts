// Passes: work over the whole scene once it's laid (sprint 197), as a modifier works over a mesh. A pass sees what's
// laid before the passes (`select` finds blocks by what they are, which faces are open to the air, where and how
// high) and changes it: `decay` crumbles exposed edges and drops rubble below, `overgrow` creeps moss up from the
// ground; `pass` is any other, a function of the scene as laid. Each is seeded by its own name. They see what's laid
// before the passes, not each other's work.
import { err } from "../../../../errors"
import { forms, type Form } from "../../shape/forms"
import type { Quarters } from "../../shape/quarters"
import type { GridT } from "./grid"
import type { BlockMix } from "./mix"
import type { Area, BlockName, Vec3 } from "./types"
import type { WritesT } from "./writes"

/** Which blocks: of these blocks, with a face open to the air (a side, "up", or "any"), in an area, rows over the ground. */
export type Query = {
    blocks?: readonly BlockName[]
    open?: "any" | "up" | "side"
    in?: Area
    /** Rows over the ground's top, inclusive: [lowest, highest]. */
    rows?: readonly [number, number]
}

/** What a pass works with: the scene as laid, where to look, how to change it, and its own random numbers. */
export type PassView = {
    select(q: Query): Vec3[]
    get(at: Vec3): BlockName | "air"
    /** The quarters the block there fills. */
    shape(at: Vec3): Quarters
    set(at: Vec3, block: BlockMix | "air", form?: Form): void
    random(): number
}

export type DecayDef = { amount: number; where?: Query; rubble?: BlockMix; seed?: string }
export type OvergrowDef = { amount: number; with: BlockMix; where?: Query; /** Rows up from the ground it climbs (default 3). */ height?: number; seed?: string }

const SIDES4: readonly Vec3[] = [[1, 0, 0], [-1, 0, 0], [0, 0, 1], [0, 0, -1]]

/** A pass's view of `grid` (laid to before the passes), writing into `into`; `ground` the ground's top's y. */
export function view(o: { grid: GridT; into: WritesT; ground: number; random: () => number }): PassView {
    const g = o.grid
    const air = (x: number, y: number, z: number) => !g.solid(x, y, z)
    return {
        select(q: Query): Vec3[] {
            const out: Vec3[] = []
            for (const [p, block] of g.each()) {
                const [x, y, z] = p
                if (y <= o.ground) continue // the ground's own
                if (q.blocks && !q.blocks.includes(block)) continue
                if (q.in && !(x >= q.in.min[0] && x <= q.in.max[0] && y >= q.in.min[1] && y <= q.in.max[1] && z >= q.in.min[2] && z <= q.in.max[2])) continue
                if (q.rows && (y - o.ground < q.rows[0] || y - o.ground > q.rows[1])) continue
                const up = air(x, y + 1, z), side = SIDES4.some(([dx, , dz]) => air(x + dx, y, z + dz))
                if (q.open === "up" && !up) continue
                if (q.open === "side" && !side) continue
                if (q.open === "any" && !up && !side) continue
                out.push(p)
            }
            return out.sort((a, b) => a[1] - b[1] || a[0] - b[0] || a[2] - b[2]) // one order, whatever the grid's
        },
        get: (at: Vec3) => g.get(at),
        shape: (at: Vec3) => g.quarters(...at),
        set: (at, block, form) => o.into.set(at, block, forms.laying(form)),
        random: o.random,
    }
}

export const passes = {
    /** Exposed tops crumbled, more the higher they are: a block gone, or worn to a slab; rubble at the foot below. */
    decay(v: PassView, def: DecayDef, ground: number): void {
        check(def.amount, "decay")
        const tops = v.select({ open: "up", ...def.where })
        const top = Math.max(ground + 1, ...tops.map(p => p[1]))
        for (const [x, y, z] of tops) {
            const high = (y - ground) / Math.max(1, top - ground)
            const r = v.random()
            if (r > def.amount * (0.3 + 0.7 * high)) continue
            // half worn away, the rest gone
            if (r < def.amount * 0.4 * high) v.set([x, y, z], "air")
            else v.set([x, y, z], v.get([x, y, z]), { shape: "slab" })
            if (def.rubble === undefined) continue
            // a slab of rubble at the foot, on the first open ground out from it
            for (const [dx, , dz] of SIDES4) {
                const foot: Vec3 = [x + dx, ground + 1, z + dz]
                if (v.get(foot) === "air" && v.get([foot[0], ground, foot[2]]) !== "air") {
                    v.set(foot, def.rubble, { shape: v.random() < 0.5 ? "plate" : "slab" })
                    break
                }
            }
        }
    },
    /** Moss on walls open to the air near the ground, thickest at the foot, thinning upward. */
    overgrow(v: PassView, def: OvergrowDef, ground: number): void {
        check(def.amount, "overgrow")
        const height = def.height ?? 3
        for (const p of v.select({ open: "side", rows: [1, height], ...def.where })) {
            const low = 1 - (p[1] - ground - 1) / height
            if (v.random() < def.amount * low) v.set(p, def.with, { quarters: v.shape(p) })
        }
    },
}

function check(amount: number, what: string): void {
    if (!(amount >= 0 && amount <= 1)) throw err("SCENE_INVALID", { detail: `${what}: amount is 0 to 1, not ${amount}` })
}
