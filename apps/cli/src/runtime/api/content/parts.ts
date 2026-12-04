import { reader } from "../read"
import type { ItemsT } from "./items"

/** What an item is as a machine's part, as the engine is sent it. Points are sixteenths from its grid's corner, in the shape's axes. */
export type PartRow = {
    readonly mass: number
    /** The substance of each of its voxels' colours, in the palette's order. */
    readonly matter: readonly string[]
    /** Gears: km/h each reaches at the most revs, none if they're to suit the machine's weight. Slip: a driven wheel's, over the ground's pace, before it eases off. */
    readonly engine: { readonly kW: number; readonly rpm: number; readonly gears: readonly number[]; readonly slip: number } | null
    readonly seat: readonly [number, number, number] | null
    /** Its machine's engines turn it, pulling the machine ahead. */
    readonly propeller: boolean
    /** A jet: it pushes the machine ahead by itself, kN at full throttle in sea level's air. */
    readonly jet: { readonly kN: number } | null
}

const read = reader("PART_INVALID")
const REACH = 256   // sixteenths, as a shape's

/** Parts — things made whole and joined into machines: a wheel, an engine, a seat, a frame, a propeller, a jet. Each is an item too. */
export function Parts(opts: { items: ItemsT }) {
    function create(name: unknown, def: unknown): { readonly name: string } {
        const d = read.only(def, `${String(name)}: a part`, ["description", "shape", "icon", "mass", "engine", "seat", "propeller", "jet"])
        if (d.shape === undefined) throw read.invalid(`${String(name)}: a part is a shape`)
        const mass = read.number(d.mass, `${String(name)}: mass (kg)`, 0.1, 100_000)
        const e = d.engine === undefined ? null : read.only(d.engine, `${String(name)}: engine`, ["kW", "rpm", "gears", "slip"])
        const engine = e && {
            kW: read.number(e.kW, "engine.kW", 0.1, 10_000),
            rpm: read.number(e.rpm, "engine.rpm", 1000, 30_000),
            gears: e.gears === undefined ? [] : gearsOf(e.gears),
            slip: e.slip === undefined ? 0.1 : read.number(e.slip, "engine.slip", 0.02, 10),
        }
        const seat = d.seat === undefined ? null : read.vec(d.seat, "seat", REACH)
        if (d.propeller !== undefined && d.propeller !== true) throw read.invalid(`${String(name)}: propeller is true, or left out`)
        const propeller = d.propeller === true
        const j = d.jet === undefined ? null : read.only(d.jet, `${String(name)}: jet`, ["kN"])
        const jet = j && { kN: read.number(j.kN, "jet.kN", 0.01, 2_000) }
        if (jet && propeller) throw read.invalid(`${String(name)}: a part is a propeller or a jet, not both`)
        return opts.items.declare(name, { description: d.description, shape: d.shape, icon: d.icon }, (voxels) => {
            if (!voxels) throw read.invalid(`${String(name)}: a part is a shape`)
            const o = voxels.origin
            return {
                part: { mass: mass, matter: voxels.matter, engine: engine, seat: seat && [seat[0] - o[0], seat[1] - o[1], seat[2] - o[2]], propeller: propeller, jet: jet },
                // placed, it's a machine of one part, to be joined to others
                design: { parts: [{ item: String(name), corner: [0, 0, 0] }], joints: [] },
            }
        })
    }

    return { create: create }
}

function gearsOf(v: unknown): number[] {
    if (!Array.isArray(v) || v.length === 0 || v.length > 12) throw read.invalid("engine.gears: 1 to 12 speeds (km/h), the lowest gear first")
    const gears = v.map((g: unknown, i) => read.number(g, `engine.gears[${i}]`, 1, 2000))
    if (gears.some((g, i) => i > 0 && g <= gears[i - 1]!)) throw read.invalid("engine.gears: each gear's faster than the one before")
    return gears
}

export type PartsT = ReturnType<typeof Parts>
