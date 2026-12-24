// Styles: how a building's built, as data (sprint 197). One table says what each part of it is made of: its walls,
// a base course along the ground, corner stones, a band at each upper floor, a cornice under the roof, the roof's
// blocks, and how its windows and doors are dressed. A style is declared once (content.styles) and named by every
// building of it, so mending a style mends a town; a building may say any part itself, over its style's.
import { err } from "../../../../errors"
import { picks, type BlockMix } from "./mix"
import type { BlockName } from "./types"
import type { RoofDef } from "./roof"
import type { FrameDef } from "./frame"

/** How a window's dressed: what fills it, and what's round it. */
export type WindowDress = "glass" | "shutters" | "boarded" | "bars" | "empty"

export type WindowStyle = {
    /** What fills it (default "glass"): panes of `glass`, glass with shutters beside it, boards, bars, or nothing. */
    dress?: WindowDress
    glass?: BlockName
    /** What boards a boarded window, shutters a shuttered one, bars a barred one. Default the frame, else the walls. */
    boards?: BlockMix
    /** Round its sides, a sill under it projecting outward, a lintel over it. None: the wall itself. */
    frame?: BlockMix
    sill?: BlockMix
    lintel?: BlockMix
}

export type DoorStyle = {
    /** A door asset (content.things) stood in the doorway's foot, facing out. None: an open doorway. */
    thing?: string
    frame?: BlockMix
    lintel?: BlockMix
}

export type StyleDef = {
    walls: BlockMix
    /** The walls above the ground storey, when they differ: a stone ground floor under plaster. */
    upper?: BlockMix
    /** A timber frame over the walls: posts every few blocks and beams at each floor, a quarter proud. */
    frame?: FrameDef
    /** How far each storey over the ground one stands out past it, in blocks (default 0): an overhanging upper floor. */
    jetty?: number
    /** About how wide a bay is (bays.ts), in blocks: default the frame's `every`, else 4. */
    bay?: number
    /** The walls are logs: laid along each wall, crossing at the corners, their ends `ends` (default 1) past them. */
    logs?: { ends?: number }
    /** The lowest `height` rows of the outside walls (default 1). */
    base?: { block: BlockMix; height?: number }
    /** The four corners' columns, ground to roof. */
    corners?: BlockMix
    /** A course round the outside at each upper floor. */
    band?: BlockMix
    /** Round the top of the walls, one out, stairs upside down facing out: the eaves' moulding. */
    cornice?: BlockMix
    /** Upper floors, and the ground floor when given. */
    floor?: BlockMix
    /** Its roof: its kind (default gable), surface, underside, verge and ridge, how far it overhangs (default 0). */
    roof?: Omit<RoofDef, "kind"> & { kind?: RoofDef["kind"] }
    /** What closes the walls up to the roof's underside: a gable's end triangles. Default the top storey's walls. */
    gable?: BlockMix
    window?: WindowStyle
    door?: DoorStyle
}

/** A style, and what a building said of its own over it: every part the building is built with. */
export type Built = Required<Pick<StyleDef, "walls">> & Omit<StyleDef, "walls">

export const styles = {
    /** A building's parts: its style's (by name, or given whole), each overridden by what the building says itself. */
    resolve(style: StyleDef | null, own: Partial<StyleDef>, at: string): Built {
        const walls = own.walls ?? style?.walls
        if (walls === undefined) throw err("SCENE_INVALID", { detail: `${at}: a building's walls are its own or its style's` })
        const merged = { ...style, ...strip(own), walls: walls }
        return { ...merged, window: { ...style?.window, ...own.window }, door: { ...style?.door, ...own.door } }
    },
    /** A style checked as it's declared: every part a block or a mix. */
    read(def: unknown, at: string): StyleDef {
        const d = def as Partial<StyleDef> | null
        if (!d || typeof d !== "object") throw err("SCENE_INVALID", { detail: `${at}: a style is { walls, upper?, frame?, jetty?, bay?, logs?, base?, corners?, band?, cornice?, floor?, roof?, gable?, window?, door? }` })
        picks.read(d.walls, `${at}: walls`)
        if (d.frame) picks.read(d.frame.block, `${at}: frame.block`)
        if (d.jetty !== undefined && !(Number.isInteger(d.jetty) && d.jetty >= 0 && d.jetty <= 3)) throw err("SCENE_INVALID", { detail: `${at}: jetty is 0 to 3 blocks, not ${d.jetty}` })
        if (d.bay !== undefined && !(Number.isInteger(d.bay) && d.bay >= 2)) throw err("SCENE_INVALID", { detail: `${at}: a bay is 2 blocks or more, not ${d.bay}` })
        const ends = d.logs?.ends
        if (ends !== undefined && !(Number.isInteger(ends) && ends >= 0 && ends <= 2)) throw err("SCENE_INVALID", { detail: `${at}: logs' ends stand 0 to 2 out, not ${ends}` })
        for (const k of ["upper", "corners", "band", "cornice", "floor"] as const) if (d[k] !== undefined) picks.read(d[k], `${at}: ${k}`)
        if (d.base) picks.read(d.base.block, `${at}: base.block`)
        if (d.roof) for (const k of ["block", "under", "verge", "ridge"] as const) if (d.roof[k] !== undefined) picks.read(d.roof[k], `${at}: roof.${k}`)
        if (d.gable !== undefined) picks.read(d.gable, `${at}: gable`)
        return d as StyleDef
    },
}

// what a building left out isn't an override
function strip(own: Partial<StyleDef>): Partial<StyleDef> {
    return Object.fromEntries(Object.entries(own).filter(([, v]) => v !== undefined))
}
