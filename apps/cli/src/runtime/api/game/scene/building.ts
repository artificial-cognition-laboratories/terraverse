// A Building: four walls round a footprint, one storey on another, each with floors, rooms and stairs, under a roof.
// Its footprint runs from wall to wall: `size: [12, 16]` puts its west wall at x 0 and its east at x 12. Its sides
// are raised whole, ground to roof; what's cut in them is cut on a storey (`building.storey(1).front.window(…)`), and
// `building.front` and `building.mark` are the ground storey's. How it's built is its style (style.ts): its walls
// (logs, laid along them: logs.ts), a base course, corner stones, a band at each floor, a frame on its bay lines
// (bays.ts), a cornice, its roof (roof.ts, laid with every other: roofs.ts), its windows and doors dressed. A wing
// joins another building: no wall of its own on that side, and its roof runs on into the other's.
import { err } from "../../../../errors"
import { forms } from "../../shape/forms"
import { bays } from "./bays"
import { frame } from "./frame"
import { logs } from "./logs"
import { rise, roof, type RoofDef } from "./roof"
import { relative, SIDES, type Flat, type Relative, type Side } from "./sides"
import type { Rect, Site } from "./site"
import { Storey, type StoreyT } from "./storey"
import { styles, type StyleDef } from "./style"
import type { Area } from "./types"
import { sorted } from "./wall"

export type BuildingDef = Partial<Omit<StyleDef, "roof">> & {
    /** Wall to wall, in blocks: [x, z]. */
    size: Flat
    /** Each storey's height, floor to ceiling, lowest first. Default one storey `height` high. */
    storeys?: readonly number[]
    /** One storey's height, when `storeys` isn't given. Default 4. */
    height?: number
    /** The side it fronts (default south): what its `front`, `back`, `left` and `right` are. */
    facing?: Side
    /** How it's built: a style (content.styles' name, or one given whole); anything it says itself is over it. */
    style?: StyleDef
    /** Its own roof, over its style's: any of kind, block and overhang. */
    roof?: Partial<RoofDef>
    /** How many bays each side has (its front's are its back's, its left's its right's, unless said). Default about the style's `bay` wide. */
    bays?: Partial<Record<Relative, number>>
}

/** A wing's side against the building it joins, and that building. */
export type Joins = { side: Side; into: { footprint: Rect } }

export function Building(opts: { site: Site; name: string; def: BuildingDef; corner: Flat; joins?: Joins }) {
    const { world, layers, names } = opts.site
    const [x0, z0] = opts.corner
    const [sx, sz] = opts.def.size
    const built = styles.resolve(opts.def.style ?? null, { ...opts.def, roof: undefined }, opts.name)
    const facing = opts.def.facing ?? "south"
    const heights = opts.def.storeys ?? [opts.def.height ?? 4]
    if (!(sx >= 2 && sz >= 2 && heights.length >= 1 && heights.every(h => h >= 1)))
        throw err("SCENE_INVALID", { detail: `${opts.name}: a building is at least 2 by 2 with storeys at least 1 high, not ${sx} by ${sz}, [${heights.join(", ")}]` })
    // each storey's floor: the ground's top for the first, then a slab over the one below
    const bases = heights.map((_, i) => heights.slice(0, i).reduce((y, h) => y + h + 1, 0))
    const height = bases.at(-1)! + heights.at(-1)!
    // each storey's footprint: the ground's, and each over it `jetty` out past it all round
    const jetty = built.jetty ?? 0
    const rects = heights.map((_, i): { corner: Flat; size: Flat } => {
        const j = i === 0 ? 0 : jetty
        return { corner: [x0 - j, z0 - j], size: [sx + 2 * j, sz + 2 * j] }
    })
    const wallsOf = (i: number) => (i === 0 ? built.walls : built.upper ?? built.walls)
    // each side's bay lines on the ground, carried up to each storey (a jetty's with its own ends)
    const sides = relative(facing)
    const width = built.bay ?? built.frame?.every ?? 4
    const linesOf = (s: Side) => {
        const rel = (Object.keys(sides) as Relative[]).find(r => sides[r] === s)!
        const length = SIDES[s].along === 0 ? sx : sz
        return bays.lines(length, opts.def.bays?.[rel] ?? opts.def.bays?.[FACING_IT[rel]] ?? bays.count(length, width))
    }
    const ground = { north: linesOf("north"), south: linesOf("south"), east: linesOf("east"), west: linesOf("west") }
    const carried = (j: number) => ({
        north: bays.carried(ground.north, j), south: bays.carried(ground.south, j), east: bays.carried(ground.east, j), west: bays.carried(ground.west, j),
    })
    const storeys: StoreyT[] = heights.map((h, i) => Storey({
        site: opts.site,
        building: opts.name,
        index: i,
        corner: rects[i]!.corner,
        size: rects[i]!.size,
        base: bases[i]!,
        height: h,
        walls: wallsOf(i),
        floor: i === 0 ? built.floor ?? null : built.floor ?? built.walls,
        rise: i + 1 < heights.length ? bases[i + 1]! - bases[i]! : null,
        window: built.window,
        door: built.door,
        facing: facing,
        bays: carried(i === 0 ? 0 : jetty),
    }))
    const first = storeys[0]!
    // a wing has no wall of its own against what it joins: that building's is there
    const joined = opts.joins?.side ?? null
    const own = (w: { side: Side }) => w.side !== joined
    // a place on a rect's joined side
    const onJoined = (x: number, z: number, r: { corner: Flat; size: Flat }) => {
        if (joined === null) return false
        const s = SIDES[joined]
        return (s.across === 0 ? x : z) === r.corner[s.across] + (s.high ? r.size[s.across] : 0)
    }

    // the roof and the cornice sit on the top storey's walls
    const top = rects.at(-1)!
    const [tx0, tz0] = top.corner, [tsx, tsz] = top.size
    const footprint: Rect = { x0: tx0, z0: tz0, x1: tx0 + tsx, z1: tz0 + tsz }
    const rows = (lo: number, hi: number) => (w: { area: Area }) => sorted({ min: [w.area.min[0], world(0, lo, 0)[1], w.area.min[2]], max: [w.area.max[0], world(0, hi, 0)[1], w.area.max[2]] })
    const sidesOf = (s: StoreyT) => [s.north, s.south, s.east, s.west].filter(own)
    // a wing's walls stop short of the line it joins on: the other's wall is there
    const short = (a: Area, r: { corner: Flat; size: Flat }): Area => {
        if (joined === null) return a
        const s = SIDES[joined], k = s.across === 0 ? 0 : 2
        const line = world(r.corner[0] + (s.high ? r.size[0] : 0), 0, r.corner[1] + (s.high ? r.size[1] : 0))[k]
        if (a.min[k] === a.max[k]) return a
        const min = [...a.min] as [number, number, number], max = [...a.max] as [number, number, number]
        if (max[k] === line) max[k] -= 1
        if (min[k] === line) min[k] += 1
        return { min: min, max: max }
    }
    const log = built.logs
    layers.add("structure", into => {
        // each storey's walls from the floor it stands on (the ground's top for the first) to its ceiling; logs along them
        storeys.forEach((s, i) => {
            for (const w of sidesOf(s)) into.fill(short(rows(i === 0 ? 1 : s.base, s.base + s.height)(w), rects[i]!), wallsOf(i), log ? { axis: logs.axis(w.side) } : undefined)
        })
        // the base course, the corners and the bands, over the plain walls
        if (built.base) for (const a of sidesOf(first).map(rows(1, built.base.height ?? 1))) into.fill(short(a, rects[0]!), built.base.block)
        if (built.corners !== undefined || log)
            storeys.forEach((s, i) => {
                const [cx, cz] = rects[i]!.corner, [csx, csz] = rects[i]!.size
                const block = built.corners ?? wallsOf(i)
                for (const [x, z, ox, oz] of [[cx, cz, -1, -1], [cx + csx, cz, 1, -1], [cx, cz + csz, -1, 1], [cx + csx, cz + csz, 1, 1]] as const) {
                    if (onJoined(x, z, rects[i]!)) continue
                    const low = i === 0 ? 1 + (built.base?.height ?? 0) : s.base
                    if (!log) into.fill({ min: world(x, i === 0 ? 1 : s.base, z), max: world(x, s.base + s.height, z) }, block)
                    // an upright from over the base course, the beams' ends out of it at the storey's top
                    else for (let y = low; y <= s.base + s.height; y++)
                        for (const c of logs.corner(x, z, [ox, oz], log.ends ?? 1, y === s.base + s.height)) into.set(world(c.x, y, c.z), block, { axis: c.axis })
                }
            })
        if (built.band !== undefined) storeys.slice(1).forEach(s => { for (const a of sidesOf(s).map(rows(s.base, s.base))) into.fill(a, built.band!) })
    })

    // the frame: on each storey from its `from` up, laid after what's cut, round the openings and their dressing
    const framed = built.frame
    if (framed) layers.add("detail", into => {
        storeys.forEach((s, i) => {
            if (i < (framed.from ?? 0)) return
            for (const w of sidesOf(s)) {
                const sd = SIDES[w.side]
                // the columns an opening on this storey's side takes, with one either side for its dressing
                const held = new Set<string>()
                // (its own columns, and the rows over and under it: a sill, a lintel; posts beside it stand)
                for (const o of names.openings.filter(o => o.side === w.side)) for (const c of o.cells) {
                    const along = c[sd.along === 0 ? 0 : 2] - w.area.min[sd.along === 0 ? 0 : 2]
                    const across = c[sd.across === 0 ? 0 : 2] - w.area.min[sd.across === 0 ? 0 : 2]
                    if (across !== 0) continue
                    for (let u = -1; u <= 1; u++) held.add(`${along},${c[1] + u}`)
                }
                for (const p of frame.pieces(framed, w.side, w.lines, s.height, i > 0)) {
                    const y = world(0, s.base + p.up, 0)[1]
                    if (held.has(`${p.along},${y}`)) continue
                    const at: [number, number, number] = [w.area.min[0], y, w.area.min[2]]
                    at[sd.along === 0 ? 0 : 2] += p.along
                    at[sd.across === 0 ? 0 : 2] += (sd.high ? 1 : -1) * p.out
                    into.set(at, framed.block, p.form ? forms.laying(p.form) : undefined)
                }
            }
        })
    })

    // the cornice: a ring one out round the walls' top, stairs upside down facing out (their slope under the eaves)
    // (none under a roof that overhangs: its eaves are there)
    const cornice = (opts.def.roof?.overhang ?? built.roof?.overhang ?? 0) > 0 ? undefined : built.cornice
    if (cornice !== undefined) layers.add("structure", into => {
        for (const side of (["north", "south", "east", "west"] as const).filter(s => s !== joined)) {
            const s = SIDES[side]
            const [lo, hi] = s.along === 0 ? [tx0 - 1, tx0 + tsx + 1] : [tz0 - 1, tz0 + tsz + 1]
            const across = s.high ? (s.across === 0 ? tx0 + tsx + 1 : tz0 + tsz + 1) : (s.across === 0 ? tx0 - 1 : tz0 - 1)
            const q = forms.quarters({ shape: "stairs", facing: OPPOSITE_OF[side], upside: true })
            for (let a = lo; a <= hi; a++) {
                const [x, z] = s.along === 0 ? [a, across] : [across, a]
                into.set(world(x, height, z), cornice, { quarters: q })
            }
        }
    })

    // its roof: what it says itself, over its style's; none if neither has one
    const mine = opts.def.roof, styled = built.roof
    const said = { ...styled, ...Object.fromEntries(Object.entries(mine ?? {}).filter(([, v]) => v !== undefined)) } as Partial<RoofDef>
    if (mine && said.block === undefined) throw err("SCENE_INVALID", { detail: `${opts.name}: its roof's block is its own or its style's` })
    // a wing's runs on into what it joins, to that one's middle (its ridge, a gable's)
    const open = opts.joins && (() => {
        const into = opts.joins.into.footprint, s = SIDES[opts.joins.side]
        // (a gable's ridge runs on to the other's middle; any other kind stops at the wall: a porch's lean-to)
        const mid = s.across === 0 ? (into.x0 + into.x1) / 2 : (into.z0 + into.z1) / 2
        const wall = footprint[s.across === 0 ? (s.high ? "x1" : "x0") : (s.high ? "z1" : "z0")]
        return { side: opts.joins.side, to: (said.kind ?? "gable") !== "gable" ? wall : s.high ? Math.ceil(mid) : Math.floor(mid) }
    })()
    const cells = (mine || styled) && said.block !== undefined
        ? roof({ ...said, kind: said.kind ?? "gable", block: said.block }, { walls: footprint, gable: built.gable ?? wallsOf(storeys.length - 1), open: open })
        : []
    if (cells.length) opts.site.roofs.add(cells.map(c => ({ ...c, y: height + c.dy })))
    const courses = rise(cells)
    const bySide = { north: first.north, south: first.south, east: first.east, west: first.west }

    return {
        name: opts.name,
        corner: opts.corner,
        size: opts.def.size,
        facing: facing,
        /** The top of its walls over the ground. */
        height: height,
        /** The top of its roof over the ground. */
        top: height + courses,
        /** Its top storey's walls (what its roof stands on), and its ground storey's. */
        footprint: footprint,
        ground: { x0: x0, z0: z0, x1: x0 + sx, z1: z0 + sz } as Rect,
        storeys: storeys as readonly StoreyT[],
        storey(index: number): StoreyT {
            const s = storeys[index]
            if (!s) throw err("SCENE_INVALID", { detail: `${opts.name} has storeys 0 to ${storeys.length - 1}, not ${index}` })
            return s
        },
        north: first.north,
        south: first.south,
        east: first.east,
        west: first.west,
        front: bySide[sides.front],
        back: bySide[sides.back],
        left: bySide[sides.left],
        right: bySide[sides.right],
        mark: first.mark,
        thing: first.thing,
        partition: first.partition,
        stairs: first.stairs,
        /** From its south-west corner to its north-east, ground to the top of its walls. */
        area: sorted({ min: world(x0, 0, z0), max: world(x0 + sx, height, z0 + sz) }),
    }
}

export type BuildingT = ReturnType<typeof Building>

const OPPOSITE_OF: Readonly<Record<Side, Side>> = { north: "south", south: "north", east: "west", west: "east" }
// the side across from each: what its bays default to
const FACING_IT: Readonly<Record<Relative, Relative>> = { front: "back", back: "front", left: "right", right: "left" }
