// Quarters: how much of a block is there, at the grain structures are built at (sprint 197): 0.25 m, four each way.
// A block's 64 quarters are one bigint, bit x + 4z + 16y, so a shape is a value: compared, kept, turned, combined.
// The engine keeps shapes at sixteenths; `wire` widens each quarter to its 4³ sixteenths. Pure.
import { err } from "../../../errors"

export type Quarters = bigint

export const STEPS = 4
const ALL = (1n << 64n) - 1n
const bit = (x: number, y: number, z: number): bigint => 1n << BigInt(x + STEPS * z + STEPS * STEPS * y)

/** The way a shape faces, as a scene names it: what's north of it turns to face that side. */
export type Facing = "north" | "east" | "south" | "west"
const TURNS: Readonly<Record<Facing, number>> = { north: 0, east: 1, south: 2, west: 3 }

export const quarters = {
    NONE: 0n as Quarters,
    WHOLE: ALL as Quarters,

    /** The quarters passing a test of each [x, y, z] (0–3). */
    of(inside: (x: number, y: number, z: number) => boolean): Quarters {
        let q = 0n
        for (let y = 0; y < STEPS; y++)
            for (let z = 0; z < STEPS; z++)
                for (let x = 0; x < STEPS; x++) if (inside(x, y, z)) q |= bit(x, y, z)
        return q
    },
    /** A box of quarters, low corner inclusive to high exclusive, each 0–4. */
    box(x0: number, y0: number, z0: number, x1: number, y1: number, z1: number): Quarters {
        return quarters.of((x, y, z) => x >= x0 && x < x1 && y >= y0 && y < y1 && z >= z0 && z < z1)
    },
    has: (q: Quarters, x: number, y: number, z: number): boolean => (q & bit(x, y, z)) !== 0n,
    count(q: Quarters): number {
        let n = 0
        for (let v = q; v; v &= v - 1n) n++
        return n
    },
    /** Turned a quarter-turn at a time clockwise seen from above (north to east), `times` times. */
    turn(q: Quarters, times: number): Quarters {
        let out = q
        for (let t = ((times % 4) + 4) % 4; t > 0; t--)
            out = quarters.of((x, y, z) => quarters.has(out, STEPS - 1 - z, y, x))
        return out
    },
    /** Made with its north side toward `facing`. */
    facing: (q: Quarters, facing: Facing): Quarters => quarters.turn(q, TURNS[facing]),
    /** Upside down. */
    flip: (q: Quarters): Quarters => quarters.of((x, y, z) => quarters.has(q, x, STEPS - 1 - y, z)),
    /** East and west swapped. */
    mirror: (q: Quarters): Quarters => quarters.of((x, y, z) => quarters.has(q, STEPS - 1 - x, y, z)),
    /** Which of its four layers have anything in them, lowest first: what a body walking over it meets. */
    layers(q: Quarters): readonly boolean[] {
        return [0, 1, 2, 3].map(y => ((q >> BigInt(16 * y)) & 0xFFFFn) !== 0n)
    },
    /** As the wire carries a shape: 256 rows of sixteenths along x (y major, then z), two bytes each, base64. */
    wire(q: Quarters): string {
        if (q === 0n) throw err("ARGUMENT_INVALID", { detail: "a block's shape fills none of it: set air instead" })
        const rows = new Uint16Array(256)
        for (let y = 0; y < 16; y++)
            for (let z = 0; z < 16; z++) {
                let row = 0
                for (let x = 0; x < STEPS; x++) if (quarters.has(q, x, y >> 2, z >> 2)) row |= 0xF << (4 * x)
                rows[y * 16 + z] = row
            }
        return Buffer.from(rows.buffer).toString("base64")
    },
}
