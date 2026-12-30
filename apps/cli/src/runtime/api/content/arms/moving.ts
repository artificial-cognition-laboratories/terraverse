import type { ArtT } from "../../art"
import type { Grain, Voxels } from "../../art/light"
import { node, type Node, type ShapesT } from "../../shape"
import { checks } from "./checks"

/** A gun's parts that move, as the engine knows them (arms::works::Part): the body, which doesn't, is 0. */
export const MOVING = ["slide", "bolt", "pump", "lever", "hammer", "cylinder", "magazine", "barrel", "spinner", "string", "round"] as const

/** One part as the engine is sent it: which, its cells and where they are in the whole's grid, and how far it goes (cells, degrees). */
export type PieceRow = {
    readonly part: number
    readonly at: P3
    readonly by: P3
    readonly about: P3
    readonly turn: P3
    readonly voxels: Voxels & { readonly hold: null }
}
type P3 = readonly [number, number, number]

/** A thing with moving parts: all of it, as its icon's drawn and it's dropped; and its pieces, once all of it's been drawn as cells. */
export type Moving = { readonly whole: unknown; pieces(whole: Voxels): readonly PieceRow[] }

/**
 * An item's `moving` ({ slide: { shape, by, about, turn } }) with its `shape`, what of it doesn't move; null when it
 * gives none. Only for a gun.
 */
export function movingOf(name: string, def: object, grain: Grain, opts: { art: ArtT; shapes: ShapesT }): Moving | null {
    const v: unknown = Reflect.get(def, "moving")
    if (v === undefined) return null
    if (Reflect.get(def, "gun") === undefined) throw checks.invalid(name, "moving is a gun's parts: it needs one")
    const body: unknown = Reflect.get(def, "shape")
    if (body === undefined) throw checks.invalid(name, "moving goes with shape: what of it doesn't move")
    const parts = Object.entries(checks.object(name, "moving", v)).map(([id, part]) => {
        const role = checks.oneOf(name, "moving's part", id, MOVING), at = `moving.${id}`
        const p = checks.object(name, at, part)
        return {
            role: MOVING.indexOf(role) + 1, name: `${name}'s ${id}`, shape: Reflect.get(p, "shape") as unknown,
            by: point(name, `${at}.by`, Reflect.get(p, "by")), about: point(name, `${at}.about`, Reflect.get(p, "about")), turn: turned(name, `${at}.turn`, Reflect.get(p, "turn")),
        }
    })
    const nodes: Node[] = [opts.shapes.of(body, `${name}'s shape`), ...parts.map(p => opts.shapes.of(p.shape, p.name))]
    return {
        whole: opts.shapes.handle(node.union(nodes)),
        pieces(whole) {
            const k = grain / 16
            const cells = (p: P3): P3 => [(p[0] - whole.origin[0]) * k, (p[1] - whole.origin[1]) * k, (p[2] - whole.origin[2]) * k]
            const drawn = (shape: unknown, what: string) => {
                const voxels = opts.art.held(shape, what, grain)
                return { at: cells(voxels.origin), voxels: { ...voxels, hold: null } }
            }
            return [
                { part: 0, by: [0, 0, 0], about: [0, 0, 0], turn: [0, 0, 0], ...drawn(body, name) },
                ...parts.map(p => ({ part: p.role, by: [p.by[0] * k, p.by[1] * k, p.by[2] * k] as const, about: cells(p.about), turn: p.turn, ...drawn(p.shape, p.name) })),
            ]
        },
    }
}

/** [x, y] or [x, y, z], in sixteenths: z 0, its middle, when it isn't given. */
function point(name: string, field: string, v: unknown): P3 {
    if (v === undefined) return [0, 0, 0]
    if (!Array.isArray(v) || (v.length !== 2 && v.length !== 3) || !v.every(n => typeof n === "number" && Number.isFinite(n)))
        throw checks.invalid(name, `${field} is [x, y] or [x, y, z], in sixteenths as its shape is`)
    return [v[0], v[1], v[2] ?? 0]
}

/** Degrees: a number, flat in its picture (about z, anticlockwise), or about each of x, y and z. */
function turned(name: string, field: string, v: unknown): P3 {
    if (typeof v === "number" && Number.isFinite(v)) return [0, 0, v]
    if (Array.isArray(v) && v.length !== 3) throw checks.invalid(name, `${field} is degrees, or [about x, about y, about z]`)
    return point(name, field, v)
}
