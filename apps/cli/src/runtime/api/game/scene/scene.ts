// A Scene: a map described rather than placed. Buildings (storeys, rooms, stairs, roofs), walls standing alone, the
// ground and what's painted on it, regions and marks, and loose blocks; every part laid in one order (layers.ts)
// whatever order it was described in. Everything a game needs is found by its name (`point`, `area`, `opening`), so
// its rules hold no coordinates. Laid into the world (`build`), or into a grid in memory (`model`) to be checked
// (`check`) or seen (tools/view.ts); `build` checks first, and builds nothing that fails.
//
// Places in a scene are blocks from its origin: x east, z north, y up from the ground, whose top is y 0.
import { err } from "../../../../errors"
import type { Area, BlockName, Target, Vec3 } from "./types"
import { place, type Placed, type ThingT } from "./thing"
import { Building, type BuildingDef, type BuildingT } from "./building"
import { Check, type Walk } from "./check"
import { Grid, type GridT } from "./grid"
import { Layers } from "./layers"
import { Names } from "./names"
import { SIDES, type Flat, type Side } from "./sides"
import type { Rect, Site } from "./site"
import type { Opening } from "./wall"
import { Wall, sorted, type WallT } from "./wall"
import { Writes } from "./writes"

export type SceneDef = {
    world: Target
    /** Where the scene's ground is: its top block at the origin. */
    origin: Vec3
    /**
     * Laid under everything, `depth` deep: over `extent` (corner to corner), or `margin` blocks round all that's in it.
     * Its edge is the scene's: a sealed scene can't be walked to it.
     */
    ground: { block: BlockName; depth: number } & ({ margin: number } | { extent: { from: Flat; to: Flat } })
    /** Air cleared over it, `up` blocks high and `margin` round the ground, so nothing grows through a wall. */
    clear: { up: number; margin: number }
    /** Where the check walks from (a point), and whether, every opening shut, its edge must be out of reach. */
    walk?: Walk
    /** The things it may place, by name (content.things). */
    things: (name: string) => ThingT
}

/** Where a building goes: at [x, z] in the scene, or beside another, sharing the wall between them. */
export type Placing = { at: Flat } | { beside: readonly [BuildingT, Side] }

export function Scene(opts: SceneDef) {
    const [ox, oy, oz] = opts.origin
    const world = (x: number, y: number, z: number): Vec3 => [ox + x, oy + y, oz + z]
    const writes = Writes({ world: opts.world })
    const names = Names()
    const layers = Layers()
    const site: Site = { world: world, writes: writes, names: names, layers: layers, thing: opts.things }
    const buildings = new Map<string, BuildingT>()
    // everything on the ground, for where it ends when it's given no extent
    const spread: Rect[] = []

    // beside another: flush against the side named, sharing its wall, their corners lined up along it
    function cornerOf(placing: Placing, size: Flat): Flat {
        if ("at" in placing) return placing.at
        const [other, side] = placing.beside
        const s = SIDES[side]
        const corner: [number, number] = [other.corner[0], other.corner[1]]
        corner[s.across] = s.high ? other.corner[s.across] + other.size[s.across] : other.corner[s.across] - size[s.across]
        return corner
    }

    // the ground, corner to corner on it
    function land(): Rect {
        const g = opts.ground
        if ("extent" in g) return rect(g.extent.from, g.extent.to)
        if (!spread.length) throw err("SCENE_INVALID", { detail: "the scene has nothing in it" })
        return {
            x0: Math.min(...spread.map(r => r.x0)) - g.margin, z0: Math.min(...spread.map(r => r.z0)) - g.margin,
            x1: Math.max(...spread.map(r => r.x1)) + g.margin, z1: Math.max(...spread.map(r => r.z1)) + g.margin,
        }
    }
    const span = (r: Rect, low: number, high: number, by = 0): Area => ({ min: world(r.x0 - by, low, r.z0 - by), max: world(r.x1 + by, high, r.z1 + by) })
    const sky = () => span(land(), 1, opts.clear.up, opts.clear.margin)
    const ground = () => span(land(), 1 - opts.ground.depth, 0)
    const tallest = () => Math.max(0, ...[...buildings.values()].map(b => b.top))
    layers.add("clear", into => into.fill(sky(), "air"))
    layers.add("ground", into => into.fill(ground(), opts.ground.block))

    function model(): GridT {
        const grid = Grid()
        layers.lay(Writes({ world: grid }))
        return grid
    }

    // a thing put where something solid already stands: laid to before the things, what's under each of their blocks
    function crowded(): string[] {
        const before = Grid()
        layers.lay(Writes({ world: before }), "things")
        return names.things.flatMap(t => {
            const hit = t.cells.find(c => before.solid(...c.at))
            return hit ? [`things: ${t.name} is put into ${before.get(hit.at)} at [${hit.at.join(", ")}]`] : []
        })
    }

    function check(): string[] {
        const walk = opts.walk
        return [...crowded(), ...Check({
            grid: model(),
            places: names.places,
            footprints: [...buildings.values()].map(b => span(b.footprint, 0, 0)),
            openings: names.openings,
            ground: ground(),
            from: walk ? { name: walk.from, at: names.find.point(walk.from) } : null,
            sealed: walk?.sealed ?? false,
        }).run()]
    }

    return {
        world: opts.world,
        /** A building, wall to wall `def.size`, placed at [x, z] or beside another. */
        building(name: string, def: BuildingDef & Placing): BuildingT {
            if (buildings.has(name)) throw err("SCENE_INVALID", { detail: `the scene has two buildings "${name}"` })
            const b = Building({ site: site, name: name, def: def, corner: cornerOf(def, def.size) })
            const f = b.footprint
            // sharing a wall is beside; any more is two buildings in one place
            const into = [...buildings.values()].find(o => f.x0 < o.footprint.x1 && o.footprint.x0 < f.x1 && f.z0 < o.footprint.z1 && o.footprint.z0 < f.z1)
            if (into) throw err("SCENE_INVALID", { detail: `${name}: [${f.x0}, ${f.z0}] to [${f.x1}, ${f.z1}] runs into ${into.name}` })
            buildings.set(name, b)
            spread.push(b.footprint)
            return b
        },
        /** A wall standing alone, end to end in a straight line (a fence, a map's edge): cut gates in it. */
        wall(name: string, def: { from: Flat; to: Flat; height: number; block: BlockName; facing?: Side }): WallT {
            const r = rect(def.from, def.to)
            const runs = r.x1 - r.x0 >= r.z1 - r.z0 ? 0 : 1
            if ((runs === 0 ? r.z1 - r.z0 : r.x1 - r.x0) !== 0) throw err("SCENE_INVALID", { detail: `${name}: a wall runs straight east-west or north-south` })
            names.claim(name)
            const facing = def.facing ?? (runs === 0 ? "south" : "west")
            if (SIDES[facing].along !== runs) throw err("SCENE_INVALID", { detail: `${name}: a wall running ${runs === 0 ? "east-west" : "north-south"} can't face ${facing}` })
            const wall = Wall({ site: site, label: name, side: facing, start: [r.x0, r.z0], length: runs === 0 ? r.x1 - r.x0 : r.z1 - r.z0, base: 0, height: def.height })
            wall.raise(def.block)
            spread.push(r)
            return wall
        },
        /** The ground's top `depth` blocks (default 1) made `block`, corner to corner: a street, a square, a pool. */
        paint(def: { from: Flat; to: Flat; block: BlockName | "air"; depth?: number }): void {
            const r = rect(def.from, def.to)
            const area = span(r, 1 - (def.depth ?? 1), 0)
            layers.add("surface", into => into.fill(area, def.block))
            spread.push(r)
        },
        /** Blocks put after all else, corner to corner in the scene (y from its ground): rubble, a breach ("air"). */
        blocks(def: { from: Vec3; to: Vec3; block: BlockName | "air" }): void {
            const area = sorted({ min: world(...def.from), max: world(...def.to) })
            layers.add("detail", into => into.fill(area, def.block))
            spread.push(rect([def.from[0], def.from[2]], [def.to[0], def.to[2]]))
        },
        /** A thing on the ground outside (a lamp post, a barrel): at [x, z], `up` over the ground (default 0), facing a side. */
        thing(name: string, kind: string, def: { at: Flat; facing?: Side; up?: number; tags?: readonly string[] }): Placed {
            spread.push(rect(def.at, def.at))
            return place(site, name, kind, [def.at[0], def.up ?? 0, def.at[1]], { facing: def.facing, tags: def.tags })
        },
        /** A placed thing, by its name. */
        placed: names.find.thing,
        get things(): readonly Placed[] { return names.things },
        /** A named place on the ground outside: `height` over it, default 1. */
        mark(name: string, def: { at: Flat; height?: number }): Vec3 {
            const at = world(def.at[0], def.height ?? 1, def.at[1])
            names.point(name, at)
            return at
        },
        /** A named patch of ground, corner to corner, the check must be able to walk into: a street, a yard, a zone. */
        region(name: string, def: { from: Flat; to: Flat }): Area {
            const r = rect(def.from, def.to)
            const area = span(r, 1, 1)
            names.area(name, area)
            names.place(name, area)
            spread.push(r)
            return area
        },
        /** Everything it holds: its ground and what's built on it, to the tallest roof and four over. */
        get whole(): Area { return span(land(), 0, tallest() + 4) },
        /** A named place: a mark. */
        point: names.find.point,
        /** A named patch: a wall's mark, a region, a flight of stairs. */
        area: names.find.area,
        opening: names.find.opening,
        get openings(): readonly Opening[] { return names.openings },
        get buildings(): readonly BuildingT[] { return [...buildings.values()] },
        get points(): ReadonlyMap<string, Vec3> { return names.points },
        get areas(): ReadonlyMap<string, Area> { return names.areas },
        /** Laid into a grid in memory: what `build` would put in the world, to check or to see. */
        model: model,
        /** What's wrong with it, each naming its place (check.ts); none when it's sound. */
        check: check,
        /** Checked, then made new: every part laid in its phase. */
        async build(): Promise<void> {
            const problems = check()
            if (problems.length) throw err("SCENE_INVALID", { detail: `it fails its check:\n  ${problems.join("\n  ")}` })
            const s = sky(), g = ground()
            await writes.load({ min: [s.min[0], g.min[1], s.min[2]], max: s.max })
            layers.lay(writes)
        },
    }
}

export type SceneT = ReturnType<typeof Scene>

const rect = (a: Flat, b: Flat): Rect => ({ x0: Math.min(a[0], b[0]), z0: Math.min(a[1], b[1]), x1: Math.max(a[0], b[0]), z1: Math.max(a[1], b[1]) })
