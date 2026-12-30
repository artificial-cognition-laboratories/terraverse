import figureTable from "../../../../../game/assets/misc/figure.json"
import { err } from "../../../errors"
import type { ArtT } from "../art"
import type { Voxels } from "../art/light"
import { node, type Node, type ShapesT } from "../shape"

const GRAIN = 32 // cells a metre: an arm is three and a half sixteenths across, too few for a rim or a rivet

/** One bone of the figure at rest: where its joint is, and its box about it, in sixteenths (figure.json). */
export type FigureBone = {
    readonly id: string
    readonly at: readonly [number, number, number]
    readonly size: readonly [number, number, number]
    readonly centre: readonly [number, number, number]
    readonly dye: "skin" | "shirt" | "trousers"
}

/** The figure's bones, in the order the engine knows them by (worn::BONES); those from FIRST_PAIR on are two. */
export const FIGURE = figureTable.bones as unknown as readonly FigureBone[]
export const FIRST_PAIR = 3
const BESIDE = 0.5 // from the middle to each of a pair lying side by side
const IDS = FIGURE.map(b => b.id)

/** A piece worn, as the engine is sent it: its bone's place in FIGURE, its grid's corner in the bone's frame, its cells,
 * and the colour the body is under it (its lining; null leaves it as it is). */
export type FittedRow = { readonly bone: number; readonly at: Voxels["origin"]; readonly voxels: Voxels & { readonly hold: null }; readonly under: number | null }

/** What an item's worn as: its pieces, and all of them as on a body at rest (what its icon's drawn from). */
export type Fitted = { readonly rows: readonly FittedRow[]; readonly whole: unknown }

/**
 * An item's `fitted` ({ chest: shape, upperArm: shape }): each piece drawn round its bone; null when it gives none.
 * A pair's is drawn for the viewer's right, and mirrored for the other side.
 */
export function fittedOf(name: string, def: object, opts: { art: ArtT; shapes: ShapesT }): Fitted | null {
    const v: unknown = Reflect.get(def, "fitted")
    if (v === undefined) {
        if (Reflect.get(def, "under") !== undefined) throw err("ARGUMENT_INVALID", { detail: `${name}: under is the lining of what's fitted: give it that too` })
        return null
    }
    const bad = (detail: string) => err("ARGUMENT_INVALID", { detail: `${name}: fitted ${detail}` })
    if (Reflect.get(def, "wear") === undefined) throw bad("is how it's worn: say which slot too (wear)")
    if (typeof v !== "object" || v === null || Object.keys(v).length === 0) throw bad(`is a shape for each bone it's on: ${IDS.join(", ")}`)
    const under: unknown = Reflect.get(def, "under")
    const lining = under === undefined ? null : opts.art.flat(under, `${name}: under`)
    const rows: FittedRow[] = [], single: Node[] = [], pairs: Node[] = []
    for (const [id, shape] of Object.entries(v)) {
        const bone = IDS.indexOf(id)
        if (bone < 0) throw bad(`has no bone ${id}: it takes ${IDS.join(", ")}`)
        const at = `${name}'s ${id} piece`
        const voxels = opts.art.held(shape, at, GRAIN)
        rows.push({ bone: bone, at: voxels.origin, voxels: { ...voxels, hold: null }, under: id === "head" ? null : lining }) // (a face stays a face)
        const there = node.move(opts.shapes.of(shape, at), [...FIGURE[bone]!.at])
        ;(bone < FIRST_PAIR ? single : pairs).push(there)
    }
    // a pair with no body between them (gloves) lies side by side, not an arm's width apart
    const apart = single.length > 0 || pairs.length === 0 ? 0 : Math.max(0, Math.min(...pairs.map(p => p.bounds.lo[0])) - BESIDE)
    const near = pairs.map(p => apart > 0 ? node.move(p, [-apart, 0, 0]) : p)
    return { rows: rows, whole: opts.shapes.handle(node.union([...single, ...near, ...near.map(node.mirror)])) }
}
