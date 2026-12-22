// A Storey: one floor of a building, its four sides (for what's cut in them: the building raises them whole), the
// partitions that make its rooms, the stairs up from it, and marks on it. Places in it are [x, z] from the building's
// south-west corner; rows count up from its floor (`base`). An upper storey's floor is a slab between the walls.
import { err } from "../../../../errors"
import type { Area, BlockName, Vec3 } from "./types"
import { place, type Placed } from "./thing"
import { SIDES, type Flat, type Side } from "./sides"
import type { Site } from "./site"
import { Wall, sorted, type WallT } from "./wall"

/** Where on a storey: "middle", or [x, z] from the building's south-west corner. */
export type Inside = "middle" | Flat

export type PartitionDef = {
    /** The way it runs: "x" east to west, at z `at`; "z" south to north, at x `at`. */
    along: "x" | "z"
    at: number
    /** Default the building's walls. */
    block?: BlockName
}
export type StairsDef = {
    /** Its foot: [x, z] from the building's corner, the first step. */
    at: Flat
    /** The way it climbs. */
    toward: Side
    /** Default 1; widened toward the building's east or north. */
    width?: number
}

export function Storey(opts: {
    site: Site
    building: string
    index: number
    corner: Flat
    size: Flat
    base: number
    height: number
    walls: BlockName
    /** The slab it stands on; null on the ground, whose top is its floor. */
    floor: BlockName | null
    /** From its floor to the next storey's: what stairs climb. Null on the top storey. */
    rise: number | null
}) {
    const { world, names, layers } = opts.site
    const [x0, z0] = opts.corner
    const [sx, sz] = opts.size
    const label = `${opts.building} storey ${opts.index}`
    const interior = sorted({ min: world(x0 + 1, opts.base, z0 + 1), max: world(x0 + sx - 1, opts.base, z0 + sz - 1) })
    const inside = (x: number, z: number) => x > 0 && x < sx && z > 0 && z < sz

    const side = (s: Side, start: Flat, length: number): WallT => Wall({
        site: opts.site, label: `${label} ${s}`, side: s, start: start, length: length, base: opts.base, height: opts.height,
    })
    const north = side("north", [x0, z0 + sz], sx)
    const south = side("south", [x0, z0], sx)
    const east = side("east", [x0 + sx, z0], sz)
    const west = side("west", [x0, z0], sz)

    if (opts.floor) {
        const slab = opts.floor
        layers.add("floors", into => into.fill(interior, slab))
    }
    // a player's feet anywhere on it
    names.place(label, { min: [interior.min[0], interior.min[1] + 1, interior.min[2]], max: [interior.max[0], interior.max[1] + 1, interior.max[2]] })

    return {
        index: opts.index,
        base: opts.base,
        height: opts.height,
        north: north,
        south: south,
        east: east,
        west: west,
        /** A named place on its floor (where players start): `height` over it, default 1. */
        mark(name: string, def: { at: Inside; height?: number }): Vec3 {
            const [x, z] = def.at === "middle" ? [Math.floor(sx / 2), Math.floor(sz / 2)] : def.at
            if (!inside(x, z)) throw err("SCENE_INVALID", { detail: `${name}: [${x}, ${z}] isn't inside ${label} (${sx} by ${sz})` })
            const at = world(x0 + x, opts.base + (def.height ?? 1), z0 + z)
            names.point(name, at)
            return at
        },
        /** A thing inside it: on its floor, or `up` rows over it (`up: storey.height` hangs it from the ceiling). */
        thing(name: string, kind: string, def: { at: Inside; facing?: Side; up?: number; tags?: readonly string[] }): Placed {
            const [x, z] = def.at === "middle" ? [Math.floor(sx / 2), Math.floor(sz / 2)] : def.at
            if (!inside(x, z)) throw err("SCENE_INVALID", { detail: `${name}: [${x}, ${z}] isn't inside ${label} (${sx} by ${sz})` })
            return place(opts.site, name, kind, [x0 + x, opts.base + (def.up ?? 0), z0 + z], { facing: def.facing, tags: def.tags })
        },
        /** An inner wall, side wall to side wall, floor to ceiling: cut doors in it to join the rooms it makes. */
        partition(name: string, def: PartitionDef): WallT {
            const across = def.along === "x" ? sz : sx
            if (!(def.at > 0 && def.at < across)) throw err("SCENE_INVALID", { detail: `${name}: a partition at ${def.at} isn't inside ${label}` })
            names.claim(name)
            const wall = def.along === "x"
                ? Wall({ site: opts.site, label: name, side: "north", start: [x0, z0 + def.at], length: sx, base: opts.base, height: opts.height })
                : Wall({ site: opts.site, label: name, side: "east", start: [x0 + def.at, z0], length: sz, base: opts.base, height: opts.height })
            wall.raise(def.block ?? opts.walls)
            return wall
        },
        /**
         * A straight flight from this floor to the next, a step up each block, the floor above cut away over it so
         * there's room to climb. Its top step is level with the floor above; the block past it must be floor.
         */
        stairs(name: string, def: StairsDef): Area {
            if (opts.rise === null) throw err("SCENE_INVALID", { detail: `${name}: ${label} is the top storey: there's nothing to climb to` })
            const rise = opts.rise
            const [dx, dz] = SIDES[def.toward].out
            const [wx, wz] = SIDES[def.toward].along === 0 ? [1, 0] : [0, 1] // its width, across the way it climbs
            const width = def.width ?? 1
            const steps: [number, number, number][] = [] // [x, z, height over the floor]
            for (let i = 1; i <= rise + 1; i++)
                for (let w = 0; w < width; w++) {
                    const x = def.at[0] + dx * (i - 1) + wx * w, z = def.at[1] + dz * (i - 1) + wz * w
                    if (!inside(x, z)) throw err("SCENE_INVALID", { detail: `${name}: a flight ${rise} high from [${def.at.join(", ")}] toward ${def.toward} leaves ${label}` })
                    if (i <= rise) steps.push([x, z, i])
                }
            const flight = sorted({ min: world(x0 + steps[0]![0], opts.base + 1, z0 + steps[0]![1]), max: world(x0 + steps.at(-1)![0], opts.base + rise, z0 + steps.at(-1)![1]) })
            names.area(name, flight)
            layers.add("stairs", into => {
                for (const [x, z, h] of steps) {
                    into.fill({ min: world(x0 + x, opts.base + h + 1, z0 + z), max: world(x0 + x, opts.base + rise + 2, z0 + z) }, "air")
                    into.fill({ min: world(x0 + x, opts.base + 1, z0 + z), max: world(x0 + x, opts.base + h, z0 + z) }, opts.walls)
                }
            })
            return flight
        },
    }
}

export type StoreyT = ReturnType<typeof Storey>
