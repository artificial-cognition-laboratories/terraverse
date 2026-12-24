// Forms: the stock shapes a block is laid as, by name (sprint 197): a slab, stairs, a pane, a post, a beam. Each is a
// row of the table, made facing north (stairs climb toward north; a pane runs east-west, seen from north), then
// turned to face its side, flipped upside down, mirrored. Any block is any form: a stone stair is stone laid as
// stairs. Raw quarters (quarters.ts) say anything else. Pure.
import { err } from "../../../errors"
import { quarters, type Facing, type Quarters } from "./quarters"

/** A stair's corner, as it meets another turned a quarter: inside (a filled top corner) or outside (a lone one), to its left or right. */
export type Corner = "inner-left" | "inner-right" | "outer-left" | "outer-right"
/** Which sides a pane, a post or a rail reaches out to, besides its own line. */
export type Joins = readonly Facing[]

export type FormName = keyof typeof FORMS

/** The way a block with a grain runs (a log, a beam): its ends toward x, y (standing, the default) or z. */
export type Axis = "x" | "y" | "z"

/** How a block's laid: the quarters it fills and the way its grain runs. */
export type Laying = { readonly quarters?: Quarters; readonly axis?: Axis }

/** How a block's shaped: a stock form, or quarters of its own; and, for a block with a grain, the way it runs. */
export type Form = {
    readonly shape?: FormName
    readonly quarters?: Quarters
    /** The side it faces (default north). */
    readonly facing?: Facing
    /** Upside down: a stair under a ceiling, a slab against it. */
    readonly upside?: boolean
    /** East and west swapped, before it's turned. */
    readonly mirror?: boolean
    /** Stairs only. */
    readonly corner?: Corner
    /** Panes and posts: the sides it reaches out to, as the world's sides (whichever way it faces). */
    readonly joins?: Joins
    /** A block with a grain (a log): the way it runs, x, y or z (default y, standing). A block without one ignores it. */
    readonly axis?: Axis
}

const box = quarters.box
const BOTTOM = box(0, 0, 0, 4, 2, 4)

// each made facing north; `o` its corner or joins
const FORMS = {
    /** The lower half. */
    slab: (_o: Form) => BOTTOM,
    /** A quarter thick, on the floor: a sill, a step's nosing, a plate. */
    plate: (_o: Form) => box(0, 0, 0, 4, 1, 4),
    /** The north half, floor to top: half a wall's thickness. */
    half: (_o: Form) => box(0, 0, 2, 4, 4, 4),
    /** A quarter thick against its north face: cladding, a frame's face, a shutter. */
    panel: (_o: Form) => box(0, 0, 3, 4, 4, 4),
    /** The lower half, and the north half's top: climbed toward north. */
    stairs: (o: Form) => BOTTOM | stairTop(o.corner),
    /** Glass a quarter thick, running east-west (with joins, only to the sides it joins). */
    pane: (_o: Form) => box(0, 0, 1, 4, 4, 2),
    /** A post half a block square (with joins, a rail at its top toward each). */
    post: (_o: Form) => box(1, 0, 1, 3, 4, 3),
    /** A beam half a block square, running east-west at the top. */
    beam: (_o: Form) => box(0, 2, 1, 4, 4, 3),
} as const satisfies Record<string, (o: Form) => Quarters>

export const forms = {
    names: Object.keys(FORMS) as readonly FormName[],
    /** How a block laid as `form` is laid: its quarters, and its grain's way if it says one. */
    laying(form: Form | undefined): Laying {
        const axis = form?.axis
        if (axis !== undefined && axis !== "x" && axis !== "y" && axis !== "z") throw err("SCENE_INVALID", { detail: `a block's axis is x, y or z, not ${JSON.stringify(axis)}` })
        return axis === undefined ? { quarters: forms.quarters(form) } : { quarters: forms.quarters(form), axis: axis }
    },
    /** The quarters a block laid as `form` fills: all of it with none. */
    quarters(form: Form | undefined): Quarters {
        if (!form) return quarters.WHOLE
        if (form.shape !== undefined && form.quarters !== undefined) throw err("SCENE_INVALID", { detail: "a block's shaped by a stock form or by its quarters, not both" })
        let q = form.quarters ?? (form.shape === undefined ? quarters.WHOLE : stock(form.shape)(form))
        if (form.mirror) q = quarters.mirror(q)
        if (form.upside) q = quarters.flip(q)
        q = quarters.facing(q, form.facing ?? "north")
        // what it joins is the world's sides, added once it's turned: a joined pane is only its middle and its arms
        if (form.shape === "pane" && form.joins) return arms(box(1, 0, 1, 2, 4, 2), form.joins, 1)
        if (form.shape === "post") q |= rails(form.joins ?? [])
        return q
    },
}

function stock(name: string): (o: Form) => Quarters {
    const f = (FORMS as Record<string, (o: Form) => Quarters>)[name]
    if (!f) throw err("SCENE_INVALID", { detail: `there's no form ${JSON.stringify(name)}: ${Object.keys(FORMS).join(", ")}` })
    return f
}

// a stair's top half: its north half, and at a corner a quarter more (inner) or only that quarter (outer)
function stairTop(corner: Corner | undefined): Quarters {
    const north = box(0, 2, 2, 4, 4, 4)
    if (!corner) return north
    const right = corner.endsWith("right") // the east, facing north
    const side = right ? box(2, 2, 0, 4, 4, 4) : box(0, 2, 0, 2, 4, 4)
    return corner.startsWith("inner") ? north | side : north & side
}

// a column at the middle (a quarter across, its corner at [at, at]), and an arm from it to each side joined
function arms(middle: Quarters, joins: Joins, at: number): Quarters {
    const ARM: Readonly<Record<Facing, Quarters>> = {
        north: box(at, 0, at, at + 1, 4, 4), south: box(at, 0, 0, at + 1, 4, at + 1),
        east: box(at, 0, at, 4, 4, at + 1), west: box(0, 0, at, at + 1, 4, at + 1),
    }
    return joins.reduce((q, side) => q | ARM[side], middle)
}

// a post's rails: a quarter-square bar at its top toward each side joined
function rails(joins: Joins): Quarters {
    const RAIL: Readonly<Record<Facing, Quarters>> = {
        north: box(1, 3, 3, 3, 4, 4), south: box(1, 3, 0, 3, 4, 1), east: box(3, 3, 1, 4, 4, 3), west: box(0, 3, 1, 1, 4, 3),
    }
    return joins.reduce((q, side) => q | RAIL[side], 0n)
}
