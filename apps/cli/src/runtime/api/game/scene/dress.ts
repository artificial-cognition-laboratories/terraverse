// Dressing: what a door or a window is besides its hole (sprint 197), from its building's style. What fills it shut
// (panes of glass, boards nailed over the outside, bars), and round it a frame, a lintel over it, a sill under a
// window projecting outward, shutters beside a shuttered one; a door asset (content.things) stood in a doorway.
// Each window's dress is a row of the table. Pure: it says what to lay; the wall lays it.
import type { Form } from "../../shape/forms"
import type { BlockMix } from "./mix"
import type { Side } from "./sides"
import type { DoorStyle, WindowDress, WindowStyle } from "./style"

const GLASS = "materials:glass"

/** A block laid round an opening: `along` the wall from its low end, `up` rows over its floor, `out` blocks out of it. */
export type Trim = { along: number; up: number; out: number; block: BlockMix; form?: Form }
/** An opening's place in its wall: its first column, its width, its bottom row and its height. */
export type Hole = { from: number; width: number; bottom: number; height: number }

export type Dressed = {
    /** What fills it shut, and its shape. */
    fill: BlockMix | "air"
    form?: Form
    trims: Trim[]
}

// what each window's dress fills it with, and its shape facing the wall's way out
const WINDOWS: Readonly<Record<WindowDress, (s: WindowStyle, walls: BlockMix, side: Side) => { fill: BlockMix | "air"; form?: Form }>> = {
    glass: (s, _w, side) => ({ fill: s.glass ?? GLASS, form: { shape: "pane", facing: side } }),
    shutters: (s, _w, side) => ({ fill: s.glass ?? GLASS, form: { shape: "pane", facing: side } }),
    boarded: (s, w, side) => ({ fill: s.boards ?? s.frame ?? w, form: { shape: "panel", facing: side } }),
    bars: (s, w, side) => ({ fill: s.boards ?? s.frame ?? w, form: { shape: "pane", facing: side } }),
    empty: () => ({ fill: "air" }),
}

export const dress = {
    /** A window: its fill (a building's own `fill`, given, overrides its style's), and its trims. */
    window(hole: Hole, style: WindowStyle, walls: BlockMix, side: Side, own: BlockMix | "air" | undefined): Dressed {
        const kind = style.dress ?? "glass"
        const filled = WINDOWS[kind](style, walls, side)
        // a fill the scene gives itself (a horde's boards) is boards over the outside, as the boarded dress is
        const fill = own === undefined ? filled : own === "air" ? { fill: "air" as const } : { fill: own, form: { shape: "panel", facing: side } as Form }
        const trims = surround(hole, style.frame, style.lintel)
        if (style.sill !== undefined && hole.bottom > 1)
            for (let i = 0; i < hole.width; i++) trims.push({ along: hole.from + i, up: hole.bottom - 1, out: 1, block: style.sill, form: { shape: "plate", upside: true } })
        if (kind === "shutters") {
            const leaf = style.boards ?? style.frame ?? walls
            for (let up = hole.bottom; up < hole.bottom + hole.height; up++)
                for (const along of [hole.from - 1, hole.from + hole.width])
                    trims.push({ along: along, up: up, out: 1, block: leaf, form: { shape: "panel", facing: OPPOSITE[side] } })
        }
        return { ...fill, trims: trims }
    },
    /** A doorway: open (or filled, as the scene says), framed; its door asset is the wall's to place. */
    door(hole: Hole, style: DoorStyle, own: BlockMix | "air" | undefined): Dressed {
        return { fill: own ?? "air", trims: surround(hole, style.frame, style.lintel) }
    },
}

// a frame up both sides and a lintel over, where the style has them
function surround(hole: Hole, frame: BlockMix | undefined, lintel: BlockMix | undefined): Trim[] {
    const out: Trim[] = []
    if (frame !== undefined)
        for (let up = hole.bottom; up < hole.bottom + hole.height; up++)
            for (const along of [hole.from - 1, hole.from + hole.width]) out.push({ along: along, up: up, out: 0, block: frame })
    const over = lintel ?? frame
    if (over !== undefined)
        for (let along = hole.from - 1; along <= hole.from + hole.width; along++) out.push({ along: along, up: hole.bottom + hole.height, out: 0, block: over })
    return out
}

const OPPOSITE: Readonly<Record<Side, Side>> = { north: "south", south: "north", east: "west", west: "east" }
