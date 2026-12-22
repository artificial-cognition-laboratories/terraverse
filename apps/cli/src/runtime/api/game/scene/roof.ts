// Roofs, by kind, as data: each kind turns a building's footprint into the layers of its roof, lowest first, each a
// rectangle laid one higher than the last. Solid: the space under a pitched roof is the roof.
import type { BlockName } from "./types"
import type { Rect } from "./site"

export type RoofKind = "flat" | "gable" | "hip"
export type RoofDef = { kind: RoofKind; block: BlockName; /** Past the walls all round. Default 0. */ overhang?: number }

export const ROOFS: Readonly<Record<RoofKind, (f: Rect) => Rect[]>> = {
    flat: f => [f],
    // the ridge along its longer side: each layer in by one from the two long eaves
    gable: f => (f.x1 - f.x0 >= f.z1 - f.z0 ? climb(f, 0, 1) : climb(f, 1, 0)),
    // in by one from every eave
    hip: f => climb(f, 1, 1),
}

function climb(f: Rect, dx: number, dz: number): Rect[] {
    const out: Rect[] = []
    for (let r = f; r.x0 <= r.x1 && r.z0 <= r.z1; r = { x0: r.x0 + dx, z0: r.z0 + dz, x1: r.x1 - dx, z1: r.z1 - dz }) out.push(r)
    return out
}
