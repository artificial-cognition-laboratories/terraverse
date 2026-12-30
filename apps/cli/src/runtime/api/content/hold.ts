import { err } from "../../../errors"
import type { Voxels } from "../art/light"

/** How a held thing's carried (sprint 191): brought up to the eye as a pistol, or shouldered as a long gun. */
export const CARRIES = ["pistol", "long"] as const

/** Where the hands go on a held thing, in cells from its grid's corner, as the engine is sent it (voxels::Handles). */
export type HoldRow = {
    readonly carry: (typeof CARRIES)[number]
    readonly grip: readonly [number, number, number]
    readonly support: readonly [number, number, number] | null
    /** How high the eye looks along it, down its sights, in cells; null: its top. */
    readonly sight: number | null
}

/** A held thing's voxels as the engine is sent them: its drawing, and where it's held. */
export type HeldVoxels = Voxels & { readonly hold: HoldRow | null }

/**
 * An item's `hold` ({ carry, grip, support?, sight? }, points in the sixteenths its shape is drawn in), as cells of its
 * voxels; null when it gives none (the hand finds a grip from the shape). A point given in x, y is through the
 * middle of its depth.
 */
export function holdOf(name: string, def: unknown, v: Voxels | null): HoldRow | null {
    const hold: unknown = Reflect.get(def as object, "hold")
    if (hold === undefined) return null
    const bad = (detail: string) => err("ARGUMENT_INVALID", { detail: `${name}: hold ${detail}` })
    if (typeof hold !== "object" || hold === null) throw bad("is { carry, grip, support?, sight? }")
    if (!v) throw bad("is where the hands go on its shape: it needs one")
    const carry: unknown = Reflect.get(hold, "carry")
    if (!CARRIES.includes(carry as HoldRow["carry"])) throw bad(`carry is one of ${CARRIES.join(", ")}`)
    const k = v.grain / 16
    const cell = (p: unknown, what: string): [number, number, number] => {
        if (!Array.isArray(p) || (p.length !== 2 && p.length !== 3) || !p.every(n => typeof n === "number" && Number.isFinite(n)))
            throw bad(`${what} is [x, y] or [x, y, z], in sixteenths as its shape is`)
        const out: [number, number, number] = [(p[0] - v.origin[0]) * k, (p[1] - v.origin[1]) * k, p.length === 3 ? (p[2] - v.origin[2]) * k : v.size[2] / 2]
        if (out.some((c, i) => c < 0 || c > v.size[i]!)) throw bad(`${what} [${p.join(", ")}] is off its shape`)
        return out
    }
    const support: unknown = Reflect.get(hold, "support"), sight: unknown = Reflect.get(hold, "sight")
    if (sight !== undefined && !(typeof sight === "number" && Number.isFinite(sight))) throw bad("sight is how high its sights are, in sixteenths as its shape is")
    return { carry: carry as HoldRow["carry"], grip: cell(Reflect.get(hold, "grip"), "grip"), support: support === undefined ? null : cell(support, "support"), sight: sight === undefined ? null : (sight - v.origin[1]) * k }
}
