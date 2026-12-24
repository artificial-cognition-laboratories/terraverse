// A Scene: a map described rather than placed. Buildings (storeys, rooms, stairs, roofs) in styles, walls standing
// alone, the ground and what's painted on it, regions and marks, prefabs and things placed, shapes laid, loose blocks,
// and passes over the whole; every part laid in one order (layers.ts) whatever order it was described in. Everything
// a game needs is found by its name (`point`, `area`, `opening`), so its rules hold no coordinates. Laid into the
// world (`build`), or into a grid in memory (`model`) to be checked (`check`) or seen (terra view); `build` checks
// first, and builds nothing that fails. A scene's random choices (mixes, scatter, passes) are seeded, so it's laid
// the same every time.
//
// Places in a scene are blocks from its origin: x east, z north, y up from the ground, whose top is y 0.
import { err } from "../../../../errors"
import { forms, type Form } from "../../shape/forms"
import { lay } from "../../shape/lay"
import type { Node } from "../../shape"
import type { Area, BlockName, Target, Vec3 } from "./types"
import { place, type Placed, type ThingT } from "./thing"
import { Building, type BuildingDef, type BuildingT } from "./building"
import { Check, type Walk } from "./check"
import { Grid, type GridT } from "./grid"
import { Layers } from "./layers"
import type { BlockMix } from "./mix"
import { Names } from "./names"
import { Roofs } from "./roofs"
import { passes, view, type DecayDef, type OvergrowDef, type PassView } from "./passes"
import { placePrefab, type PrefabDecl } from "./prefab"
import { OPPOSITE, SIDES, type Flat, type Side } from "./sides"
import type { Rect, Site } from "./site"
import { Spread, text, type RepeatDef, type ScatterDef } from "./spread"
import type { StyleDef } from "./style"
import { Views, type ViewDef } from "./views"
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
    ground: { block: BlockMix; depth: number } & ({ margin: number } | { extent: { from: Flat; to: Flat } })
    /** Air cleared over it, `up` blocks high and `margin` round the ground, so nothing grows through a wall. */
    clear: { up: number; margin: number }
    /** Where the check walks from (a point), and whether, every opening shut, its edge must be out of reach. */
    walk?: Walk
    /** What its random choices start from: the same seed, the same scene. Default its name's. */
    seed?: number | string
    /** The things it may place, by name (content.things). */
    things: (name: string) => ThingT
    /** Its styles and prefabs by name (content.styles, content.prefabs), and the node behind a shape handle. */
    styles: (name: string) => StyleDef
    prefabs: (name: string) => PrefabDecl
    shape: (v: unknown, at: string) => Node
}

/**
 * Where a building goes: at [x, z] in the scene, or beside another, sharing the wall between them, `along` it from
 * its low corner (default 0, corners lined up). Beside one and `joined`, it's a wing of it: no wall of its own on
 * that side, and its roof running on into the other's, meeting it in valleys.
 */
export type Placing = { at: Flat } | { beside: readonly [BuildingT, Side]; along?: number; joined?: boolean }
/** A building as a scene's given it: its style by name, or whole. */
export type SceneBuildingDef = Omit<BuildingDef, "style"> & { style?: string | StyleDef } & Placing

export function Scene(opts: SceneDef) {
    const [ox, oy, oz] = opts.origin
    const world = (x: number, y: number, z: number): Vec3 => [ox + x, oy + y, oz + z]
    const seed = typeof opts.seed === "number" ? opts.seed : text(opts.seed ?? "scene")
    const writes = Writes({ world: opts.world, seed: seed })
    const names = Names()
    const layers = Layers()
    const buildings = new Map<string, BuildingT>()
    // everything on the ground, for where it ends when it's given no extent
    const spread: Rect[] = []
    const spreading = Spread({ seed: seed, footprints: () => [...buildings.values()].map(b => b.footprint) })
    const views = Views({ world: world })
    const roofs = Roofs({ layers: layers, world: world })
    const site: Site = {
        world: world, writes: writes, names: names, layers: layers, roofs: roofs, thing: opts.things, random: spreading.random,
        prefab: (name, kind, p) => placePrefab({
            site: site, name: name, decl: opts.prefabs(kind), shape: opts.shape, prefabs: opts.prefabs,
            placing: { at: p.at, facing: p.facing, mirror: p.mirror ?? false, params: p.params ?? {} },
        }),
    }

    // beside another: flush against the side named, sharing its wall, their corners lined up along it
    function cornerOf(placing: Placing, size: Flat): Flat {
        if ("at" in placing) return placing.at
        const [other, side] = placing.beside
        const s = SIDES[side]
        const corner: [number, number] = [other.corner[0], other.corner[1]]
        corner[s.along] += placing.along ?? 0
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
    const inScene = (a: Area): Area => sorted({ min: world(...a.min), max: world(...a.max) })
    layers.add("clear", into => into.fill(sky(), "air"))
    layers.add("ground", into => into.fill(ground(), opts.ground.block))

    function model(until?: Parameters<typeof layers.lay>[1]): GridT {
        const grid = Grid()
        layers.lay(Writes({ world: grid, seed: seed }), until)
        return grid
    }

    // a pass: laid after everything else, seeing the scene as it stands before the passes
    function pass(name: string, fn: (v: PassView) => void): void {
        names.claim(name)
        layers.add("passes", into => fn(view({ grid: model("passes"), into: into, ground: oy, random: spreading.random(`pass ${name}`) })))
    }
    const where = <T extends { where?: { in?: Area } }>(def: T): T => def.where?.in ? { ...def, where: { ...def.where, in: inScene(def.where.in) } } : def

    // a thing put where something solid already stands: laid to before the things, what's under each of their blocks
    function crowded(): string[] {
        const before = model("things")
        return names.things.flatMap(t => {
            const hit = t.cells.find(c => before.solid(...c.at))
            return hit ? [`things: ${t.name} is put into ${before.get(hit.at)} at [${hit.at.join(", ")}]`] : []
        })
    }

    function check(): string[] {
        const walk = opts.walk
        const grid = model()
        // an eye inside something sees nothing: the block it's in (a node's centre at its whole number, its top half up)
        const blind = views.list.flatMap(v => {
            const cell: Vec3 = [Math.round(v.from[0]), Math.round(v.from[1] - 0.5), Math.round(v.from[2])]
            return grid.solid(...cell) ? [`views: ${v.name}'s eye is inside ${grid.get(cell)} at [${cell.join(", ")}]`] : []
        })
        return [...crowded(), ...blind, ...Check({
            grid: grid,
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
        /** A building, wall to wall `def.size`, placed at [x, z] or beside another, in its style. */
        building(name: string, def: SceneBuildingDef): BuildingT {
            if (buildings.has(name)) throw err("SCENE_INVALID", { detail: `the scene has two buildings "${name}"` })
            const style = typeof def.style === "string" ? opts.styles(def.style) : def.style
            const joins = "beside" in def && def.joined ? { side: OPPOSITE[def.beside[1]], into: def.beside[0] } : undefined
            const b = Building({ site: site, name: name, def: { ...def, style: style }, corner: cornerOf(def, def.size), joins: joins })
            const f = b.ground
            // sharing a wall is beside; any more is two buildings in one place (on the ground: an upper storey may jetty over)
            const into = [...buildings.values()].find(o => f.x0 < o.ground.x1 && o.ground.x0 < f.x1 && f.z0 < o.ground.z1 && o.ground.z0 < f.z1)
            if (into) throw err("SCENE_INVALID", { detail: `${name}: [${f.x0}, ${f.z0}] to [${f.x1}, ${f.z1}] runs into ${into.name}` })
            buildings.set(name, b)
            spread.push(b.footprint)
            return b
        },
        /** A wall standing alone, end to end in a straight line (a fence, a map's edge): cut gates in it. */
        wall(name: string, def: { from: Flat; to: Flat; height: number; block: BlockMix; facing?: Side }): WallT {
            const r = rect(def.from, def.to)
            const runs = r.x1 - r.x0 >= r.z1 - r.z0 ? 0 : 1
            if ((runs === 0 ? r.z1 - r.z0 : r.x1 - r.x0) !== 0) throw err("SCENE_INVALID", { detail: `${name}: a wall runs straight east-west or north-south` })
            names.claim(name)
            const facing = def.facing ?? (runs === 0 ? "south" : "west")
            if (SIDES[facing].along !== runs) throw err("SCENE_INVALID", { detail: `${name}: a wall running ${runs === 0 ? "east-west" : "north-south"} can't face ${facing}` })
            const wall = Wall({ site: site, label: name, side: facing, start: [r.x0, r.z0], length: runs === 0 ? r.x1 - r.x0 : r.z1 - r.z0, base: 0, height: def.height, walls: def.block })
            wall.raise(def.block)
            spread.push(r)
            return wall
        },
        /** The ground's top `depth` blocks (default 1) made `block`, corner to corner: a street, a square, a pool. */
        paint(def: { from: Flat; to: Flat; block: BlockMix | "air"; depth?: number }): void {
            const r = rect(def.from, def.to)
            const area = span(r, 1 - (def.depth ?? 1), 0)
            layers.add("surface", into => into.fill(area, def.block))
            spread.push(r)
        },
        /** Blocks put after all else, corner to corner in the scene (y from its ground), shaped as `form`: rubble, a breach ("air"). */
        blocks(def: { from: Vec3; to: Vec3; block: BlockMix | "air"; form?: Form }): void {
            const area = inScene({ min: def.from, max: def.to })
            const q = forms.laying(def.form)
            layers.add("detail", into => into.fill(area, def.block, q))
            spread.push(rect([def.from[0], def.from[2]], [def.to[0], def.to[2]]))
        },
        /** One block, put after all else, shaped as `form`: a step, a sill, a stair where it's wanted. */
        block(at: Vec3, block: BlockMix | "air", form?: Form): void {
            const q = forms.laying(form)
            layers.add("detail", into => into.set(world(...at), block, q))
            spread.push(rect([at[0], at[2]], [at[0], at[2]]))
        },
        /** A shape (the `shape` global's, in sixteenths) laid with its origin at `at`, at quarters: an arch, a column. */
        lay(shape: unknown, at: Vec3, e?: { block?: BlockName }): void {
            const laid = lay.nodes(opts.shape(shape, "scene.lay's shape"), e?.block ?? null)
            layers.add("prefabs", into => { for (const l of laid) into.set(world(at[0] + l.at[0], at[1] + l.at[1], at[2] + l.at[2]), l.block, { quarters: l.quarters }) })
            spread.push(rect([at[0], at[2]], [at[0], at[2]]))
        },
        /** A prefab (content.prefabs) placed as `name`: its origin at [x, z] on the ground (or [x, y, z]), facing a side (default south), mirrored or not. */
        prefab(name: string, kind: string, def: { at: Flat | Vec3; facing?: Side; mirror?: boolean; params?: Readonly<Record<string, unknown>> }): void {
            names.claim(name)
            const at: Vec3 = def.at.length === 3 ? def.at : [def.at[0], 0, def.at[1]]
            site.prefab(name, kind, { at: at, facing: def.facing ?? "south", mirror: def.mirror, params: def.params })
            spread.push(rect([at[0], at[2]], [at[0], at[2]]))
        },
        /** A thing on the ground outside (a lamp post, a barrel): at [x, z], `up` over the ground (default 0), facing a side. */
        thing(name: string, kind: string, def: { at: Flat; facing?: Side; up?: number; tags?: readonly string[] }): Placed {
            spread.push(rect(def.at, def.at))
            return place(site, name, kind, [def.at[0], def.up ?? 0, def.at[1]], { facing: def.facing, tags: def.tags })
        },
        /** Each place along a line, `every` apart: lamp posts down a street. */
        repeat: (def: RepeatDef, fn: (at: Flat, i: number) => void): void => spreading.repeat(def, fn),
        /** Places at random in an area, kept apart and off the buildings: crates in a yard. */
        scatter: (def: ScatterDef, fn: (at: Flat, i: number, random: () => number) => void): void => spreading.scatter(def, fn),
        /** A stream of numbers 0 to 1 of its own, by name: a layout's own choices, the same every time. */
        random: spreading.random,
        /** Exposed tops crumbled and rubble dropped below them, more the higher they are. */
        decay: (name: string, def: DecayDef): void => pass(name, v => passes.decay(v, where(def), oy)),
        /** Moss (or any block) creeping up walls from the ground. */
        overgrow: (name: string, def: OvergrowDef): void => pass(name, v => passes.overgrow(v, where(def), oy)),
        /** Any work over the scene as it's laid: select what to change, and change it (places in the world's coordinates). */
        pass: pass,
        /** Where to look at it from, named: what `terra view --render` draws. */
        view: (name: string, def: ViewDef): void => views.add(name, def),
        get views() { return views.list },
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
        model: () => model(),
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
