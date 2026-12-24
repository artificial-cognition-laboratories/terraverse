// Roofs (sprint 197): every roof in a scene, laid together, so where two meet (a wing's and the house it joins, a
// porch's, a dormer's) each column takes the higher one's surface and underside, and the lower one's give way under
// it: valleys where they cross, as a builder would cut them. Where two stand level in a column (the valley's line)
// the column is both their stairs at once, an inside corner. A lower one under another's eaves (a porch's lean-to
// under the house's) stays: the eave hangs over it. What closes the walls is laid under whatever's over it.
import { forms, type Laying } from "../../shape/forms"
import { quarters, type Quarters } from "../../shape/quarters"
import type { LayersT } from "./layers"
import type { BlockMix } from "./mix"
import type { RoofCell } from "./roof"
import type { Vec3 } from "./types"

/** A roof's cell in the scene: its place (y from the ground), and what's laid. */
export type Placed = Omit<RoofCell, "dy"> & { y: number }

export function Roofs(opts: { layers: LayersT; world: (x: number, y: number, z: number) => Vec3 }) {
    const roofs: (readonly Placed[])[] = []
    opts.layers.add("roofs", into => {
        // each column's highest surface, and whose it is; level ones' shapes joined
        const top = new Map<string, { y: number; owner: number; block: BlockMix; quarters: Quarters; axis?: Laying["axis"]; inside: boolean }>()
        roofs.forEach((cells, owner) => {
            for (const c of cells) {
                if (c.part !== "surface") continue
                const k = `${c.x},${c.z}`, had = top.get(k)
                const l = forms.laying(c.form)
                const q = l.quarters ?? quarters.WHOLE
                if (!had || c.y > had.y) top.set(k, { y: c.y, owner: owner, block: c.block, quarters: q, axis: l.axis, inside: c.inside ?? true })
                else if (c.y === had.y && had.owner !== owner) had.quarters |= q
            }
        })
        // a column's lower roofs that stand clear under its top's eave
        const under = new Set<string>()
        roofs.forEach((cells, owner) => {
            for (const c of cells) {
                const t = top.get(`${c.x},${c.z}`)!
                if (c.part === "surface" && t.owner !== owner && !t.inside && c.y < t.y) {
                    under.add(`${owner}:${c.x},${c.z}`)
                    into.set(opts.world(c.x, c.y, c.z), c.block, forms.laying(c.form))
                }
            }
        })
        roofs.forEach((cells, owner) => {
            for (const c of cells) {
                const t = top.get(`${c.x},${c.z}`)
                const mine = t?.owner === owner || under.has(`${owner}:${c.x},${c.z}`)
                if (c.part === "under" && mine) into.set(opts.world(c.x, c.y, c.z), c.block, forms.laying(c.form))
                if (c.part === "closing" && (!t || c.y < t.y)) into.set(opts.world(c.x, c.y, c.z), c.block)
            }
        })
        for (const [k, t] of top) {
            const [x, z] = k.split(",").map(Number) as [number, number]
            into.set(opts.world(x, t.y, z), t.block, t.axis === undefined ? { quarters: t.quarters } : { quarters: t.quarters, axis: t.axis })
        }
    })
    return {
        /** A roof's cells, placed: laid with every other's, in the scene's roofs phase. */
        add(cells: readonly Placed[]): void {
            roofs.push(cells)
        },
    }
}

export type RoofsT = ReturnType<typeof Roofs>
