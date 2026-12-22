// A Wall: a straight run of blocks, corner to corner, and what's cut into it: doors and windows (openings), and marks
// on its face. A building's side on one storey, a partition inside it, or a wall standing alone (a fence, the edge of
// a map). Places along it count from its low end (west or south); its ends hold it up, so nothing is cut there.
// Rows count up from the floor it stands on (`base`).
import { err } from "../../../../errors"
import type { Area, BlockName, Vec3 } from "./types"
import { place as put, type Placed, type ThingDef } from "./thing"
import { SIDES, type Flat, type Side } from "./sides"
import type { Site } from "./site"

/** Where along a wall something goes: "middle", or blocks from its low end. */
export type Along = "middle" | number

/** A gap cut in a wall, and what fills it when it's shut. */
export type Opening = {
    readonly name: string
    readonly kind: "door" | "window"
    readonly side: Side
    /** Its blocks, the lowest row first. */
    readonly cells: readonly Vec3[]
    readonly area: Area
    /** A place on the ground outside it (y 1, whatever floor it's on), `reach` blocks out from its middle. */
    readonly outside: Vec3
    /** What fills it shut: a door's leaf, a window's boards; "air" for a gap left open. */
    readonly fill: BlockName | "air"
    /** What a game sorts it by: "horde", "zone:inn". */
    readonly tags: readonly string[]
    /** Cleared: open, whatever filled it. */
    open(): void
    /** Filled with its `fill` again. */
    shut(): void
}

export type DoorDef = { width: number; height?: number; at?: Along; fill?: BlockName | "air"; tags?: readonly string[] }
export type WindowDef = { width: number; height?: number; sill?: number; at?: Along; fill?: BlockName | "air"; reach?: number; tags?: readonly string[] }
export type FaceMarkDef = { width: number; height: number; at: Along; sill?: number }

export function Wall(opts: {
    site: Site
    /** Whose it is, for what's refused: "inn storey 1 north". */
    label: string
    /** The way its face looks out: a building's side, or which way a lone wall's windows see. */
    side: Side
    /** Its low end, on the ground: [x, z]. */
    start: Flat
    /** End to end, in blocks: its last block is `length` from its first. */
    length: number
    /** The floor it stands on: its first row is one over this. */
    base: number
    height: number
}) {
    const side = SIDES[opts.side]
    const { world, names, layers, writes } = opts.site

    // a place: `along` from its low end and `out` from its line, flat on the ground
    function flat(along: number, out: number): [number, number] {
        const f: [number, number] = [0, 0]
        f[side.along] = opts.start[side.along] + along + side.out[side.along] * out
        f[side.across] = opts.start[side.across] + side.out[side.across] * out
        return f
    }
    const at = (along: number, up: number): Vec3 => {
        const [x, z] = flat(along, 0)
        return world(x, opts.base + up, z)
    }

    // where a run of `width` starts, checked to stay off the ends and under the wall's top
    function place(name: string, where: Along, width: number, bottom: number, height: number): number {
        const from = where === "middle" ? Math.floor((opts.length - width) / 2) : where
        if (!Number.isInteger(from) || width < 1 || from < 1 || from + width > opts.length)
            throw err("SCENE_INVALID", { detail: `${name}: ${width} wide at ${from} doesn't fit between the ends of ${opts.label}, ${opts.length} long` })
        if (bottom < 1 || bottom + height - 1 > opts.height)
            throw err("SCENE_INVALID", { detail: `${name}: rows ${bottom} to ${bottom + height - 1} don't fit in ${opts.label}, ${opts.height} high` })
        return from
    }

    function cut(name: string, kind: Opening["kind"], from: number, width: number, bottom: number, height: number, fill: BlockName | "air", reach: number, tags: readonly string[]): Opening {
        const cells: Vec3[] = []
        for (let up = bottom; up < bottom + height; up++)
            for (let i = 0; i < width; i++) cells.push(at(from + i, up))
        const area = sorted({ min: at(from, bottom), max: at(from + width - 1, bottom + height - 1) })
        const [ox, oz] = flat(from + (width - 1) / 2, reach)
        const opening: Opening = {
            name: name,
            kind: kind,
            side: opts.side,
            cells: cells,
            area: area,
            outside: world(ox, 1, oz),
            fill: fill,
            tags: tags,
            open: () => writes.fill(area, "air"),
            shut: () => writes.fill(area, fill),
        }
        names.opening(opening)
        layers.add("openings", into => into.fill(area, fill))
        return opening
    }

    const area = sorted({ min: at(0, 1), max: at(opts.length, opts.height) })

    return {
        side: opts.side,
        length: opts.length,
        /** End to end, its full height. */
        area: area,
        /** Laid as `block`, with the scene's structure. A building's sides are laid by the building, whole height. */
        raise(block: BlockName): void {
            layers.add("structure", into => into.fill(area, block))
        },
        /** A doorway from the floor up: open, or filled with `fill` (a leaf of steel). */
        door(name: string, def: DoorDef): Opening {
            const height = def.height ?? 3
            const from = place(name, def.at ?? "middle", def.width, 1, height)
            return cut(name, "door", from, def.width, 1, height, def.fill ?? "air", 4, def.tags ?? [])
        },
        /** A window `sill` rows over the floor: open, or filled with `fill` (boards). */
        window(name: string, def: WindowDef): Opening {
            const height = def.height ?? 2
            const bottom = 1 + (def.sill ?? 0)
            const from = place(name, def.at ?? "middle", def.width, bottom, height)
            return cut(name, "window", from, def.width, bottom, height, def.fill ?? "air", def.reach ?? 4, def.tags ?? [])
        },
        /**
         * A thing on its face: `at` along it, `up` rows over the floor (default 2), against it on its outside (or its
         * inside: a building's room), facing away from it.
         */
        thing(name: string, kind: string, def: { at: Along; up?: number; inside?: boolean; tags?: readonly string[] }): Placed {
            const along = def.at === "middle" ? Math.floor(opts.length / 2) : def.at
            if (!(along >= 1 && along < opts.length)) throw err("SCENE_INVALID", { detail: `${name}: at ${along} isn't between the ends of ${opts.label}` })
            const out = def.inside ? -1 : 1
            const [x, z] = flat(along, out)
            const facing = def.inside ? OPPOSITE[opts.side] : opts.side
            return put(opts.site, name, kind, [x, opts.base + (def.up ?? 2), z], { facing: facing, tags: def.tags })
        },
        /** A named patch of its face (a wall buy, a sign): nothing's cut, it's only found by its name. */
        mark(name: string, def: FaceMarkDef): Area {
            const bottom = 1 + (def.sill ?? 0)
            const from = place(name, def.at, def.width, bottom, def.height)
            const patch = sorted({ min: at(from, bottom), max: at(from + def.width - 1, bottom + def.height - 1) })
            names.area(name, patch)
            return patch
        },
    }
}

export type WallT = ReturnType<typeof Wall>

const OPPOSITE: Readonly<Record<Side, Side>> = { north: "south", south: "north", east: "west", west: "east" }

/** An area with its min the least corner and its max the most, whichever way it was given. */
export function sorted(area: Area): Area {
    const [a, b] = [area.min, area.max]
    return {
        min: [Math.min(a[0], b[0]), Math.min(a[1], b[1]), Math.min(a[2], b[2])],
        max: [Math.max(a[0], b[0]), Math.max(a[1], b[1]), Math.max(a[2], b[2])],
    }
}
