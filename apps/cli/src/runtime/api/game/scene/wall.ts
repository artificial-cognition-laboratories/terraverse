// A Wall: a straight run of blocks, corner to corner, and what's cut into it: doors and windows (openings), and marks
// on its face. A building's side on one storey, a partition inside it, or a wall standing alone (a fence, the edge of
// a map). Places along it count from its low end (west or south); its ends hold it up, so nothing is cut there.
// Rows count up from the floor it stands on (`base`).
import { err } from "../../../../errors"
import { forms, type Form } from "../../shape/forms"
import { dress, type Dressed, type Hole } from "./dress"
import type { BlockMix } from "./mix"
import type { DoorStyle, WindowStyle } from "./style"
import type { Area, Vec3 } from "./types"
import { place as put, type Placed, type ThingDef } from "./thing"
import { OPPOSITE, SIDES, type Flat, type Side } from "./sides"
import { bays, type Bays } from "./bays"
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
    /** What fills it shut: a window's glass or boards, a door's leaf; "air" for a gap left open. */
    readonly fill: BlockMix | "air"
    /** How what fills it is shaped: panes, boards over the outside. None: whole blocks. */
    readonly form?: Form
    /** What a game sorts it by: "horde", "zone:inn". */
    readonly tags: readonly string[]
    /** Cleared: open, whatever filled it. */
    open(): void
    /** Filled with its `fill` again. */
    shut(): void
}

/** Where along a wall a run goes: `at` from its low end (or its middle), or centred in bay `bay` (counted from its low end). */
export type Spot = { at?: Along; bay?: number }
export type DoorDef = Spot & { width: number; height?: number; fill?: BlockMix | "air"; tags?: readonly string[]; style?: DoorStyle }
export type WindowDef = Spot & { width: number; height?: number; sill?: number; fill?: BlockMix | "air"; reach?: number; tags?: readonly string[]; style?: WindowStyle }
export type FaceMarkDef = Spot & { width: number; height: number; sill?: number }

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
    /** What it's built of, and how its openings are dressed (its building's style). */
    walls: BlockMix
    window?: WindowStyle
    door?: DoorStyle
    /** Its bays (bays.ts). Default one, end to end. */
    bays?: Bays
}) {
    const side = SIDES[opts.side]
    const lines = opts.bays?.posts ?? [0, opts.length]
    const spans = opts.bays?.spans ?? lines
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
    function place(name: string, spot: Spot, width: number, bottom: number, height: number): number {
        if (spot.at !== undefined && spot.bay !== undefined) throw err("SCENE_INVALID", { detail: `${name}: it's at a place or in a bay, not both` })
        let from: number
        if (spot.bay !== undefined) {
            const c = bays.centred(spans, spot.bay, width)
            if (c === null) throw err("SCENE_INVALID", { detail: `${name}: ${width} wide doesn't fit in bay ${spot.bay} of ${opts.label}, whose lines are ${spans.join(", ")}` })
            from = c
        } else from = (spot.at ?? "middle") === "middle" ? Math.floor((opts.length - width) / 2) : (spot.at as number)
        if (!Number.isInteger(from) || width < 1 || from < 1 || from + width > opts.length)
            throw err("SCENE_INVALID", { detail: `${name}: ${width} wide at ${from} doesn't fit between the ends of ${opts.label}, ${opts.length} long` })
        if (bottom < 1 || bottom + height - 1 > opts.height)
            throw err("SCENE_INVALID", { detail: `${name}: rows ${bottom} to ${bottom + height - 1} don't fit in ${opts.label}, ${opts.height} high` })
        return from
    }

    function cut(name: string, kind: Opening["kind"], hole: Hole, dressed: Dressed, reach: number, tags: readonly string[]): Opening {
        const { from, width, bottom, height } = hole
        const cells: Vec3[] = []
        for (let up = bottom; up < bottom + height; up++)
            for (let i = 0; i < width; i++) cells.push(at(from + i, up))
        const area = sorted({ min: at(from, bottom), max: at(from + width - 1, bottom + height - 1) })
        const [ox, oz] = flat(from + (width - 1) / 2, reach)
        const shaped = forms.laying(dressed.form)
        const opening: Opening = {
            name: name,
            kind: kind,
            side: opts.side,
            cells: cells,
            area: area,
            outside: world(ox, 1, oz),
            fill: dressed.fill,
            form: dressed.form,
            tags: tags,
            open: () => writes.fill(area, "air"),
            shut: () => writes.fill(area, dressed.fill, shaped),
        }
        names.opening(opening)
        layers.add("openings", into => {
            into.fill(area, "air")
            if (dressed.fill !== "air") into.fill(area, dressed.fill, shaped)
            for (const t of dressed.trims) {
                // round the hole, within the wall: nothing past its ends or over its top
                if (t.out === 0 && (t.along < 0 || t.along > opts.length || t.up < 1 || t.up > opts.height)) continue
                const [x, z] = flat(t.along, t.out)
                into.set(world(x, opts.base + t.up, z), t.block, forms.laying(t.form))
            }
        })
        return opening
    }

    const area = sorted({ min: at(0, 1), max: at(opts.length, opts.height) })

    return {
        side: opts.side,
        length: opts.length,
        /** Its bay lines, 0 to its length: a post on each, what's in a bay centred between two. */
        lines: lines as readonly number[],
        /** How many bays it has. */
        bays: spans.length - 1,
        /** End to end, its full height. */
        area: area,
        /** Laid as `block`, with the scene's structure. A building's sides are laid by the building, whole height. */
        raise(block: BlockMix): void {
            layers.add("structure", into => into.fill(area, block))
        },
        /**
         * A doorway from the floor up, dressed by its style: framed, its door asset (the style's) stood in it facing
         * out, one a column; open, or filled with `fill` (a leaf of steel).
         */
        door(name: string, def: DoorDef): Opening {
            const height = def.height ?? 3
            const hole: Hole = { from: place(name, def, def.width, 1, height), width: def.width, bottom: 1, height: height }
            const style = { ...opts.door, ...def.style }
            const opening = cut(name, "door", hole, dress.door(hole, style, def.fill), 4, def.tags ?? [])
            if (style.thing !== undefined && def.fill === undefined)
                for (let i = 0; i < def.width; i++) {
                    const [x, z] = flat(hole.from + i, 0)
                    put(opts.site, def.width === 1 ? `${name} door` : `${name} door ${i + 1}`, style.thing, [x, opts.base + 1, z], { facing: opts.side, tags: def.tags })
                }
            return opening
        },
        /**
         * A window `sill` rows over the floor, dressed by its style (glass, shutters, boards, bars), framed; `fill`
         * given is boards over its outside, whatever its style (a horde's way in).
         */
        window(name: string, def: WindowDef): Opening {
            const height = def.height ?? 2
            const bottom = 1 + (def.sill ?? 0)
            const hole: Hole = { from: place(name, def, def.width, bottom, height), width: def.width, bottom: bottom, height: height }
            const style = { ...opts.window, ...def.style }
            return cut(name, "window", hole, dress.window(hole, style, opts.walls, opts.side, def.fill), def.reach ?? 4, def.tags ?? [])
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
        /**
         * A prefab (content.prefabs) stood against its outside, facing out: its origin `at` along it, `up` rows over
         * the floor (default 0, on the ground in front), one block out from its face. A porch over a door, a sign.
         */
        prefab(name: string, kind: string, def: { at: Along; up?: number; mirror?: boolean; params?: Readonly<Record<string, unknown>> }): void {
            const along = def.at === "middle" ? Math.floor(opts.length / 2) : def.at
            if (!(along >= 0 && along <= opts.length)) throw err("SCENE_INVALID", { detail: `${name}: at ${along} isn't along ${opts.label}` })
            names.claim(name)
            const [x, z] = flat(along, 1)
            opts.site.prefab(name, kind, { at: [x, opts.base + (def.up ?? 0), z], facing: opts.side, mirror: def.mirror, params: def.params })
        },
        /** A named patch of its face (a wall buy, a sign): nothing's cut, it's only found by its name. */
        mark(name: string, def: FaceMarkDef): Area {
            const bottom = 1 + (def.sill ?? 0)
            const from = place(name, def, def.width, bottom, def.height)
            const patch = sorted({ min: at(from, bottom), max: at(from + def.width - 1, bottom + def.height - 1) })
            names.area(name, patch)
            return patch
        },
    }
}

export type WallT = ReturnType<typeof Wall>


/** An area with its min the least corner and its max the most, whichever way it was given. */
export function sorted(area: Area): Area {
    const [a, b] = [area.min, area.max]
    return {
        min: [Math.min(a[0], b[0]), Math.min(a[1], b[1]), Math.min(a[2], b[2])],
        max: [Math.max(a[0], b[0]), Math.max(a[1], b[1]), Math.max(a[2], b[2])],
    }
}
