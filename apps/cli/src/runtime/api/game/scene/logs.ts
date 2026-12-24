// Log walls (sprint 197): a cabin's walls are logs, each course laid along its wall, its grain running with it; at
// each corner a log stands upright, and where a floor's beams meet it (once a storey, at its top) both walls' logs run
// on out of the corner, their ends standing out side by side. Pure: where each goes.
import type { Axis } from "../../shape/forms"
import { SIDES, type Side } from "./sides"

/** A log at a corner: its place on the ground, and the way it runs. */
export type CornerLog = { x: number; z: number; axis: Axis }

export const logs = {
    /** The way a wall's logs run: along it. */
    axis(side: Side): Axis {
        return SIDES[side].along === 0 ? "x" : "z"
    },
    /**
     * A corner's logs on a row: the upright in the corner, and on a `beam` row both walls' logs `ends` out past it.
     * `out` is the way out of the building at the corner ([-1 or 1, -1 or 1]).
     */
    corner(x: number, z: number, out: readonly [number, number], ends: number, beam: boolean): CornerLog[] {
        const cells: CornerLog[] = [{ x: x, z: z, axis: "y" }]
        if (beam) for (let e = 1; e <= ends; e++) cells.push({ x: x + out[0] * e, z: z, axis: "x" }, { x: x, z: z + out[1] * e, axis: "z" })
        return cells
    },
}
