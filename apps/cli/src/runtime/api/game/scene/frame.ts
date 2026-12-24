// A timber frame (sprint 197): posts up a wall on its bay lines (bays.ts) and a beam along it at each floor and under its top,
// standing a quarter proud of the wall's face (panels against it, outside), or flush in it, its infill the walls.
// Pure: it says where each piece goes on one storey's side; the building lays them, round what's cut there.
import type { Form } from "../../shape/forms"
import type { BlockMix } from "./mix"
import type { Side } from "./sides"

export type FrameDef = {
    block: BlockMix
    /** About how many blocks between posts (default 4): the building's bay width, when it doesn't say its own. */
    every?: number
    /** The lowest storey it's on (default 0): a stone ground floor under a framed one is `from: 1`. */
    from?: number
    /** A quarter out of the wall's face (default), or in its line. */
    proud?: boolean
}

/** A piece of frame on a side: `along` it from its low end, `up` rows over its storey's floor. */
export type Piece = { along: number; up: number; out: number; form?: Form }

export const frame = {
    /** Where the frame goes on one side `height` high: a post on each of its bay `lines`, its beams at the floor and top. */
    pieces(def: FrameDef, side: Side, lines: readonly number[], height: number, beamAtFloor: boolean): Piece[] {
        const length = lines.at(-1)!
        const proud = def.proud ?? true
        const out = proud ? 1 : 0
        const form: Form | undefined = proud ? { shape: "panel", facing: OPPOSITE[side] } : undefined
        const pieces: Piece[] = []
        const posts = new Set<number>(lines)
        // proud, its corner posts are the ends' own, one out: the corner block's two faces
        for (const a of posts) for (let up = 1; up <= height; up++) pieces.push({ along: a, up: up, out: out, form: form })
        const beams = beamAtFloor ? [0, height] : [height]
        for (const up of beams) for (let a = 0; a <= length; a++) if (!posts.has(a) || up === 0) pieces.push({ along: a, up: up, out: out, form: form })
        return pieces
    },
}

const OPPOSITE: Readonly<Record<Side, Side>> = { north: "south", south: "north", east: "west", west: "east" }
