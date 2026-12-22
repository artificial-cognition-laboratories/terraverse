// A Building: four walls round a footprint, one storey on another, each with floors, rooms and stairs, under a roof.
// Its footprint runs from wall to wall: `size: [12, 16]` puts its west wall at x 0 and its east at x 12. Its sides
// are raised whole, ground to roof; what's cut in them is cut on a storey (`building.storey(1).north.window(…)`), and
// `building.north` and `building.mark` are the ground storey's.
import { err } from "../../../../errors"
import type { BlockName } from "./types"
import { ROOFS, type RoofDef } from "./roof"
import type { Flat } from "./sides"
import type { Rect, Site } from "./site"
import { Storey, type StoreyT } from "./storey"
import { sorted } from "./wall"

export type BuildingDef = {
    /** Wall to wall, in blocks: [x, z]. */
    size: Flat
    /** Each storey's height, floor to ceiling, lowest first. Default one storey `height` high. */
    storeys?: readonly number[]
    /** One storey's height, when `storeys` isn't given. Default 4. */
    height?: number
    walls: BlockName
    /** Upper storeys' floors; and the ground storey's, laid over the ground, when given. Default the walls. */
    floor?: BlockName
    roof?: RoofDef
}

export function Building(opts: { site: Site; name: string; def: BuildingDef; corner: Flat }) {
    const { world, layers } = opts.site
    const [x0, z0] = opts.corner
    const [sx, sz] = opts.def.size
    const heights = opts.def.storeys ?? [opts.def.height ?? 4]
    if (!(sx >= 2 && sz >= 2 && heights.length >= 1 && heights.every(h => h >= 1)))
        throw err("SCENE_INVALID", { detail: `${opts.name}: a building is at least 2 by 2 with storeys at least 1 high, not ${sx} by ${sz}, [${heights.join(", ")}]` })
    // each storey's floor: the ground's top for the first, then a slab over the one below
    const bases = heights.map((_, i) => heights.slice(0, i).reduce((y, h) => y + h + 1, 0))
    const height = bases.at(-1)! + heights.at(-1)!
    const storeys: StoreyT[] = heights.map((h, i) => Storey({
        site: opts.site,
        building: opts.name,
        index: i,
        corner: opts.corner,
        size: opts.def.size,
        base: bases[i]!,
        height: h,
        walls: opts.def.walls,
        floor: i === 0 ? opts.def.floor ?? null : opts.def.floor ?? opts.def.walls,
        rise: i + 1 < heights.length ? bases[i + 1]! - bases[i]! : null,
    }))
    const ground = storeys[0]!

    const footprint: Rect = { x0: x0, z0: z0, x1: x0 + sx, z1: z0 + sz }
    const sides = [ground.north, ground.south, ground.east, ground.west]
        .map(w => sorted({ min: [w.area.min[0], world(0, 1, 0)[1], w.area.min[2]], max: [w.area.max[0], world(0, height, 0)[1], w.area.max[2]] }))
    layers.add("structure", into => { for (const a of sides) into.fill(a, opts.def.walls) })

    const roof = opts.def.roof
    const layersOfRoof = roof ? ROOFS[roof.kind](grow(footprint, roof.overhang ?? 0)) : []
    if (roof) layers.add("structure", into => layersOfRoof.forEach((r, i) =>
        into.fill({ min: world(r.x0, height + 1 + i, r.z0), max: world(r.x1, height + 1 + i, r.z1) }, roof.block)))

    return {
        name: opts.name,
        corner: opts.corner,
        size: opts.def.size,
        /** The top of its walls over the ground. */
        height: height,
        /** The top of its roof over the ground. */
        top: height + layersOfRoof.length,
        footprint: footprint,
        storeys: storeys as readonly StoreyT[],
        storey(index: number): StoreyT {
            const s = storeys[index]
            if (!s) throw err("SCENE_INVALID", { detail: `${opts.name} has storeys 0 to ${storeys.length - 1}, not ${index}` })
            return s
        },
        north: ground.north,
        south: ground.south,
        east: ground.east,
        west: ground.west,
        mark: ground.mark,
        thing: ground.thing,
        partition: ground.partition,
        stairs: ground.stairs,
        /** From its south-west corner to its north-east, ground to the top of its walls. */
        area: sorted({ min: world(x0, 0, z0), max: world(x0 + sx, height, z0 + sz) }),
    }
}

export type BuildingT = ReturnType<typeof Building>

const grow = (r: Rect, by: number): Rect => ({ x0: r.x0 - by, z0: r.z0 - by, x1: r.x1 + by, z1: r.z1 + by })
