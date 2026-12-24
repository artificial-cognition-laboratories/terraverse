// Roofs, by kind, as data (sprint 190; a shell since sprint 197). A pitched roof is one stair thick, as a carpenter
// builds one: its surface stairs climbing from each eave toward the ridge, and under each the same stair upside down
// in the roof's `under` block, so its underside is a smooth slope too (a slate roof over timber, seen from inside);
// past the walls only the surface, open air under its stairs, so the eaves read as a roof hanging over the walls.
// Each column's height is its distance in from the nearest eave (a gable's rows, a hip's rings, a shed's one slope),
// so the roof is worked out a column at a time, never as solid courses. It overhangs the walls by `overhang`: eaves
// that hang at and below the walls' top, their underside showing, and on a gable a verge past its end walls, its
// outermost column of `verge` (a dark trim). Every wall under it is closed up to its underside in `gable`: the
// triangles over a gable's end walls, a shed's high wall.
import type { Form } from "../../shape/forms"
import type { BlockMix } from "./mix"
import type { Side } from "./sides"
import type { Rect } from "./site"

export type RoofKind = "flat" | "gable" | "hip" | "shed"
export type RoofDef = {
    kind: RoofKind
    /** Its surface. */
    block: BlockMix
    /** Its underside, seen from inside and under the eaves. Default its surface. */
    under?: BlockMix
    /** A gable's outermost columns, past its end walls when it overhangs: the trim along its edge. Default its surface. */
    verge?: BlockMix
    /** Along its top: a gable's ridge, a hip's. Default its surface. */
    ridge?: BlockMix
    /** Past the walls all round, in blocks. Default 0. */
    overhang?: number
    /** A shed's: the side it climbs toward, its high wall. Default north. */
    toward?: Side
    /** A gable's: the way its ridge runs. Default along its longer side (a wing's: away from what it joins). */
    runs?: "x" | "z"
}

/** One block of a roof: [x, z] on the ground, `dy` over the walls' top, its block, how it's shaped, and which part it is. */
export type RoofCell = { x: number; z: number; dy: number; block: BlockMix; form?: Form; part: RoofPart; /** Over its own walls, not its eaves. */ inside?: boolean }
/** Its surface (the stairs you see), its underside (inside), or the walls closed up to it (a gable's triangle). */
export type RoofPart = "surface" | "under" | "closing"

/** Where a roof goes: over `walls` (the footprint, wall to wall), closing them in `gable`; `open` on a side it joins. */
export type RoofAt = {
    walls: Rect
    gable: BlockMix
    /**
     * A wing's side against the building it joins: its roof runs on through that side to `to` (the other's ridge
     * line), over no wall of its own and with no overhang, to meet the other's roof (roofs.ts lays the higher).
     */
    open?: { side: Side; to: number }
}

/** The roof's cells: surface, underside and closing. */
export function roof(def: RoofDef, at: RoofAt): RoofCell[] {
    const o = def.overhang ?? 0
    const w = at.walls
    // its walls, run on through an open side; its eaves, those grown by the overhang but on that side
    const walls: Rect = { ...w }
    const f: Rect = { x0: w.x0 - o, z0: w.z0 - o, x1: w.x1 + o, z1: w.z1 + o }
    if (at.open) {
        const k = OPEN[at.open.side]
        walls[k] = at.open.to
        f[k] = at.open.to
    }
    if (def.kind === "flat") {
        const out: RoofCell[] = []
        for (let x = f.x0; x <= f.x1; x++) for (let z = f.z0; z <= f.z1; z++) out.push({ x: x, z: z, dy: 1, block: def.block, part: "surface" })
        return out
    }
    const shape = SHAPES[def.kind]
    const under = def.under ?? def.block
    // a gable's ridge runs as it says, else along its longer side; a wing's away from what it joins
    const runs = def.runs ?? (at.open ? (SIDE_AXIS[at.open.side] === "x" ? "z" : "x") : f.x1 - f.x0 >= f.z1 - f.z0 ? "x" : "z")
    const surface: RoofCell[] = [], below: RoofCell[] = []
    const inWalls = (x: number, z: number) => x >= walls.x0 && x <= walls.x1 && z >= walls.z0 && z <= walls.z1
    const heights = new Map<string, number>()
    const toward = def.toward ?? "north"
    const cap = def.kind !== "shed" ? Infinity : { north: walls.z1 - f.z0, south: f.z1 - walls.z0, east: walls.x1 - f.x0, west: f.x1 - walls.x0 }[toward]
    for (let x = f.x0; x <= f.x1; x++)
        for (let z = f.z0; z <= f.z1; z++) {
            const c = shape(f, x, z, toward, runs)
            // the wall line's stair sits on the walls' top; the overhang's hang lower, and a shed's over its high wall
            // runs on level, so its eave is held by the column beside it
            const dy = Math.min(c.k, cap) - o + 1
            heights.set(`${x},${z}`, dy)
            const end = runs === "x" ? x === f.x0 || x === f.x1 : z === f.z0 || z === f.z1
            const openEnd = at.open !== undefined && (runs === "x" ? x : z) === at.open.to
            const edge = def.kind === "gable" && o > 0 && end && !openEnd
            const top = edge ? def.verge ?? def.block : c.ridge ? def.ridge ?? def.block : def.block
            surface.push({ x: x, z: z, dy: dy, block: top, form: c.form, part: "surface", inside: inWalls(x, z) })
            // under it, inside the walls and over their top, the same shape upside down
            if (dy - 1 >= 1 && inWalls(x, z)) below.push({ x: x, z: z, dy: dy - 1, block: under, form: { ...c.form, upside: !c.form.upside }, part: "under" })
        }
    // its own walls closed up to the roof's underside, whole blocks (none on an open side: the other's wall is there)
    const closing: RoofCell[] = []
    const line = at.open ? OPEN[at.open.side] : null
    const shut = (x: number, z: number) => line === null || (line[0] === "x" ? x : z) !== w[line]
    for (let x = w.x0; x <= w.x1; x++)
        for (let z = w.z0; z <= w.z1; z++) {
            if (x !== w.x0 && x !== w.x1 && z !== w.z0 && z !== w.z1) continue
            if (!shut(x, z)) continue
            const dy = heights.get(`${x},${z}`)!
            for (let y = 1; y <= dy - 1; y++) closing.push({ x: x, z: z, dy: y, block: at.gable, part: "closing" })
        }
    return [...below, ...closing, ...surface]
}

/** How high a roof stands over its walls' top: its highest cell. */
export function rise(cells: readonly RoofCell[]): number {
    return cells.reduce((n, c) => Math.max(n, c.dy), 0)
}

// a column of a pitched roof over `f` (its eaves): how far in from the eave it is, whether it's on the ridge, and its
// surface's shape
type Column = { k: number; ridge: boolean; form: Form }
const SHAPES: Readonly<Record<Exclude<RoofKind, "flat">, (f: Rect, x: number, z: number, toward: Side, runs: "x" | "z") => Column>> = {
    // rows in from the two eaves either side of its ridge
    gable(f, x, z, _toward, runs) {
        const alongX = runs === "x"
        const [lo, hi] = alongX ? [z - f.z0, f.z1 - z] : [x - f.x0, f.x1 - x]
        const k = Math.min(lo, hi)
        if (lo === hi) return { k: k, ridge: true, form: { shape: "slab" } }
        const up: Side = alongX ? (lo < hi ? "north" : "south") : (lo < hi ? "east" : "west")
        return { k: k, ridge: false, form: { shape: "stairs", facing: up } }
    },
    // rings in from all four eaves, outside-corner stairs at each ring's corners; a ring one wide its ridge
    hip(f, x, z) {
        const d = { west: x - f.x0, east: f.x1 - x, south: z - f.z0, north: f.z1 - z }
        const k = Math.min(d.west, d.east, d.south, d.north)
        const wide = f.x1 - f.x0 - 2 * k, deep = f.z1 - f.z0 - 2 * k
        if (wide === 0 || deep === 0) return { k: k, ridge: true, form: { shape: "slab" } }
        const w = d.west === k, e = d.east === k, s = d.south === k, n = d.north === k
        // a corner's top toward the middle (as forms.ts names a stair's corners: right is east, facing north)
        if (s && w) return { k: k, ridge: false, form: { shape: "stairs", facing: "north", corner: "outer-right" } }
        if (s && e) return { k: k, ridge: false, form: { shape: "stairs", facing: "north", corner: "outer-left" } }
        if (n && w) return { k: k, ridge: false, form: { shape: "stairs", facing: "south", corner: "outer-left" } }
        if (n && e) return { k: k, ridge: false, form: { shape: "stairs", facing: "south", corner: "outer-right" } }
        const up: Side = s ? "north" : n ? "south" : w ? "east" : "west"
        return { k: k, ridge: false, form: { shape: "stairs", facing: up } }
    },
    // one slope, from its low eave up to its high one
    shed(f, x, z, toward) {
        const k = { north: z - f.z0, south: f.z1 - z, east: x - f.x0, west: f.x1 - x }[toward]
        return { k: k, ridge: false, form: { shape: "stairs", facing: toward } }
    },
}

// the edge of a rect on each side, and the axis a side's wall runs across
const OPEN: Readonly<Record<Side, keyof Rect>> = { north: "z1", south: "z0", east: "x1", west: "x0" }
const SIDE_AXIS: Readonly<Record<Side, "x" | "z">> = { north: "x", south: "x", east: "z", west: "z" }
