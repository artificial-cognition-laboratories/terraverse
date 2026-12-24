import { err } from "../../../errors"
import type { ManifestMod } from "../../../terra"
import type { ArtT } from "../art"
import type { BlockModel } from "../art/art"
import type { Turn } from "../art/model"
import type { BlockRow, Common } from "./blocks"
import type { MediaT } from "./media"
import type { ShapesT } from "../shape"
import { Connected } from "./connected"

/** A block made from a shape: what's left out of its definition (its look, box and weight come from the shape). */
const NOT_WITH_SHAPE = ["texture", "box", "grain", "height"] as const
const MOST_BLOCKS = 8  // a big piece's: a wardrobe's two, a bed's two, a long table's three

/**
 * Shaped — blocks drawn from a shape (sprints 200, 201): each its voxels meshed within its metre (art/model.ts),
 * facing whoever placed it, its box and its share of matter from what's filled. And the twins a shape makes: a
 * trapdoor (`swings: "flat"`) its high and open forms, turned from its own voxels; a block that `opens` (shutters, a
 * gate) its open form, drawn from the shape it gives, turned to open away from whoever opens it if it's `away`. Each twin is a block of its own, hidden and giving the block.
 */
export function Shaped(opts: { media: MediaT; art: ArtT; shapes: ShapesT }) {
    const connected = Connected({ shapes: opts.shapes, drawn: (mod, row, shape) => drawn(mod, row, shape, "none", {}) })

    /** A shape block's rows: the block first, then its twins. */
    function rows(mod: ManifestMod, name: string, def: object, base: Common): BlockRow[] {
        for (const not of NOT_WITH_SHAPE)
            if (Reflect.get(def, not) !== undefined)
                throw err("ARGUMENT_INVALID", { detail: `${name}: a block made from a shape takes its look and box from it; leave out ${not}` })
        const shape: unknown = Reflect.get(def, "shape")
        const swings: unknown = Reflect.get(def, "swings") ?? false
        if (swings !== false && swings !== "flat")
            throw err("ARGUMENT_INVALID", { detail: `${name}: a block made from a shape swings "flat" (a trapdoor), or opens to another shape (opens)` })
        const opens: unknown = Reflect.get(def, "opens")
        if (swings === "flat" && opens !== undefined) throw err("ARGUMENT_INVALID", { detail: `${name}: a trapdoor flips up of itself; leave out opens` })
        const connects: unknown = Reflect.get(def, "connects")
        const joining = typeof connects === "object" && connects !== null && Reflect.get(connects, "side") !== undefined
        const icon = base.icon ?? opts.media.texture(mod, opts.art.api.icon(joining ? connected.shown(name, shape, connects) : shape, { view: "iso" }))
        if (connects !== undefined && !joining) // only joined (a gate): itself as ever, each of its forms in the group
            return rows(mod, name, { ...def, connects: undefined }, base).map(r => ({ ...r, connects: { to: connected.group(name, connects), ways: [] } }))
        if (connects !== undefined) {
            if (swings !== false || opens !== undefined || Reflect.get(def, "size") !== undefined || Reflect.get(def, "mount") !== undefined)
                throw err("ARGUMENT_INVALID", { detail: `${name}: a block that connects stands on its own: no swings, opens, size or mount` })
            const share = Reflect.get(def, "share")
            return connected.rows(mod, { ...base, icon: icon }, shape, connects).map(r => share === undefined ? r : { ...r, share: base.share })
        }
        const size = sizeOf(name, def)
        if (size) {
            if (swings !== false || opens !== undefined) throw err("ARGUMENT_INVALID", { detail: `${name}: a piece bigger than a block doesn't swing or open yet` })
            return big(mod, { ...base, icon: icon }, shape, size, def)
        }
        const block = drawn(mod, { ...base, icon: icon }, shape, "none", def)
        if (swings === "flat") {
            const open = `${name}__open`, high = `${name}__high`
            return [
                { ...block, toggles: open, high: high },
                { ...drawn(mod, block, shape, "high", def), name: high, toggles: open, twinOf: name },
                { ...drawn(mod, block, shape, "up", def), name: open, toggles: name, twinOf: name },
            ]
        }
        const away: unknown = Reflect.get(def, "away") ?? false
        if (typeof away !== "boolean") throw err("ARGUMENT_INVALID", { detail: `${name}: away is true or false` })
        if (away && opens === undefined) throw err("ARGUMENT_INVALID", { detail: `${name}: away is for a block that opens to another shape (opens)` })
        if (opens !== undefined) {
            const open = `${name}__open`
            return [
                { ...block, toggles: open, away: away },
                { ...drawn(mod, block, opens, "none", def), name: open, toggles: name, twinOf: name },
            ]
        }
        return [block]
    }

    /** `row` drawn as `shape`, turned: its mesh, the picture it's coloured from, its box, and (unless told) its share. */
    function drawn(mod: ManifestMod, row: BlockRow, shape: unknown, turn: Turn, def: object): BlockRow {
        return modelled(mod, row, opts.art.model(shape, row.name, turn), def)
    }

    /**
     * A big piece: its shape cut into a block each. The one put where they aim is its front-left-bottom block (the
     * item, and its icon the whole piece); the rest go right, up and away from whoever places it, each hidden, giving
     * the piece when it's dug, and placed, dug and used with it.
     */
    function big(mod: ManifestMod, row: BlockRow, shape: unknown, size: readonly [number, number, number], def: object): BlockRow[] {
        const cut = opts.art.pieces(shape, row.name, size)
        // where each is from the front-left-bottom one, in the node's frame: shape z toward you is node z away
        const offsetOf = (o: readonly [number, number, number]): [number, number, number] => [o[0], o[1], size[2] - 1 - o[2]]
        const first = cut.find(p => offsetOf(p.offset).every(v => v === 0))!
        const rest = cut.filter(p => p !== first).map(p => ({ name: `${row.name}__${offsetOf(p.offset).join("_")}`, offset: offsetOf(p.offset), model: p.model }))
        // a whole piece's share of its blocks' matter, the same in each: what it fills over how many blocks it takes
        const share = Reflect.get(def, "share") === undefined ? Math.max(cut.reduce((n, p) => n + p.model.fill, 0) / cut.length, 0.01) : row.share
        return [
            { ...modelled(mod, row, first.model, def), share: share, pieces: rest.map(p => ({ name: p.name, offset: p.offset })) },
            ...rest.map(p => ({
                ...modelled(mod, { ...row, name: p.name }, p.model, def),
                share: share, twinOf: row.name, piece: { of: row.name, offset: p.offset },
                station: null, storage: 0, // (used, a piece is its first block's: that's what opens)
            })),
        ]
    }

    /** `row` as `m` draws it: the box round it first, then those it's bumped into. */
    function modelled(mod: ManifestMod, row: BlockRow, m: BlockModel, def: object): BlockRow {
        const atlas = opts.media.texture(mod, m.atlas)
        return {
            ...row,
            tiles: Array<string>(6).fill(atlas),
            box: { fixed: [m.box, ...m.boxes] },
            mesh: opts.media.mesh(mod, m.obj),
            share: Reflect.get(def, "share") === undefined ? Math.max(m.fill, 0.01) : row.share,
        }
    }

    /** A big piece's blocks across, high and deep; null for a block of one. */
    function sizeOf(name: string, def: object): readonly [number, number, number] | null {
        const size: unknown = Reflect.get(def, "size")
        if (size === undefined) return null
        if (!Array.isArray(size) || size.length !== 3 || !size.every(n => Number.isInteger(n) && n >= 1 && n <= 4))
            throw err("ARGUMENT_INVALID", { detail: `${name}: size is [across, high, deep] in blocks, each 1–4` })
        const [w, h, d] = size as [number, number, number]
        if (w * h * d > MOST_BLOCKS) throw err("ARGUMENT_INVALID", { detail: `${name}: a piece is at most ${MOST_BLOCKS} blocks (this is ${w * h * d})` })
        return w * h * d === 1 ? null : [w, h, d]
    }

    return { rows: rows }
}
