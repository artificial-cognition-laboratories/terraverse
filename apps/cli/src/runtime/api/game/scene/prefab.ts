// Prefabs: a piece of a scene built once in its own frame and placed any number of times (sprint 197): a porch, a
// chimney, a market stall, a stretch of fence. Its frame is x to its right, y up, z ahead; placed, it's turned to
// face a side and may be mirrored, and everything in it turns with it: its blocks, their shapes (a stair still
// climbs the way it did), the things in it and the prefabs it places. Furniture and doors aren't prefabs: they're
// assets (content.things), which a prefab places like a scene does. Declared with content.prefabs.
import { err } from "../../../../errors"
import { forms, type Axis, type Form } from "../../shape/forms"
import { lay } from "../../shape/lay"
import { quarters, type Quarters } from "../../shape/quarters"
import type { Node } from "../../shape"
import type { BlockMix } from "./mix"
import { OPPOSITE, SIDES, type Side } from "./sides"
import type { Site } from "./site"
import { place } from "./thing"
import type { Vec3 } from "./types"
import type { WritesT } from "./writes"

/** What a prefab's built with, in its own frame: x to its right, y up, z ahead. A side is as it faces: north ahead. */
export type PrefabBuilder = {
    block(at: Vec3, block: BlockMix | "air", form?: Form): void
    fill(from: Vec3, to: Vec3, block: BlockMix | "air", form?: Form): void
    /** A shape (the `shape` global's, in sixteenths) laid with its origin at `at`. */
    lay(shape: unknown, at: Vec3, e?: { block?: string }): void
    thing(name: string, kind: string, e: { at: Vec3; facing?: Side; tags?: readonly string[] }): void
    prefab(name: string, kind: string, e: { at: Vec3; facing?: Side; mirror?: boolean; params?: Record<string, unknown> }): void
}

export type PrefabDecl = {
    readonly name: string
    build(p: PrefabBuilder, params: Readonly<Record<string, unknown>>): void
}

/** Where a prefab goes: its origin in the scene, the side it faces (default south), mirrored or not. */
export type Placing = { at: Vec3; facing: Side; mirror: boolean; params: Readonly<Record<string, unknown>> }

const TURNS: Readonly<Record<Side, number>> = { north: 0, east: 1, south: 2, west: 3 }
const ORDER: readonly Side[] = ["north", "east", "south", "west"]

/**
 * The prefab `decl` placed as `name` (its things are named "<name>/<theirs>"). `shape`: the node behind a shape handle.
 * `prefabs`: another prefab by kind, for the ones it places.
 */
export function placePrefab(o: { site: Site; name: string; decl: PrefabDecl; placing: Placing; shape: (v: unknown, at: string) => Node; prefabs: (kind: string) => PrefabDecl; depth?: number }) {
    const { site, placing } = o
    if ((o.depth ?? 0) > 8) throw err("SCENE_INVALID", { detail: `${o.name}: prefabs placed in prefabs more than 8 deep (one places itself?)` })
    const [fx, fz] = SIDES[placing.facing].out
    const [rx, rz] = [fz, -fx] // its right, looking the way it faces
    const flip = placing.mirror ? -1 : 1
    // a place in its frame → in the scene
    const at = (p: Vec3): Vec3 => [placing.at[0] + rx * p[0] * flip + fx * p[2], placing.at[1] + p[1], placing.at[2] + rz * p[0] * flip + fz * p[2]]
    // a side in its frame → in the scene: mirrored, east and west swap; then north is the way it faces
    const side = (s: Side): Side => {
        const m = placing.mirror && (s === "east" || s === "west") ? OPPOSITE[s] : s
        return ORDER[(TURNS[m] + TURNS[placing.facing]) % 4]!
    }
    // quarters made in its frame, as they stand in the scene
    const turned = (q: Quarters): Quarters => quarters.facing(placing.mirror ? quarters.mirror(q) : q, placing.facing)
    const writes: ((into: WritesT) => void)[] = []
    // a grain along x or z, as it lies in the scene: turned a quarter, the two swap
    const across = placing.facing === "east" || placing.facing === "west"
    const axis = (a: Axis | undefined): Axis | undefined => (a === undefined || a === "y" || !across ? a : a === "x" ? "z" : "x")
    const set = (p: Vec3, block: BlockMix | "air", q: Quarters, a?: Axis) => {
        const turnedAxis = axis(a)
        writes.push(into => into.set(site.world(...at(p)), block, turnedAxis === undefined ? { quarters: turned(q) } : { quarters: turned(q), axis: turnedAxis }))
    }

    const builder: PrefabBuilder = {
        block: (p, block, form) => set(p, block, forms.quarters(form), form?.axis),
        fill(from, to, block, form) {
            const q = forms.quarters(form)
            for (let x = Math.min(from[0], to[0]); x <= Math.max(from[0], to[0]); x++)
                for (let y = Math.min(from[1], to[1]); y <= Math.max(from[1], to[1]); y++)
                    for (let z = Math.min(from[2], to[2]); z <= Math.max(from[2], to[2]); z++) set([x, y, z], block, q, form?.axis)
        },
        lay(shape, origin, e) {
            const n = o.shape(shape, `${o.name}: lay's shape`)
            for (const l of lay.nodes(n, e?.block ?? null)) set([origin[0] + l.at[0], origin[1] + l.at[1], origin[2] + l.at[2]], l.block, l.quarters)
        },
        thing(name, kind, e) {
            place(site, `${o.name}/${name}`, kind, at(e.at), { facing: side(e.facing ?? "north"), tags: e.tags })
        },
        prefab(name, kind, e) {
            placePrefab({
                ...o, name: `${o.name}/${name}`, decl: o.prefabs(kind), depth: (o.depth ?? 0) + 1,
                placing: { at: at(e.at), facing: side(e.facing ?? "north"), mirror: placing.mirror !== (e.mirror ?? false), params: e.params ?? {} },
            })
        },
    }
    try {
        o.decl.build(builder, placing.params)
    } catch (error) {
        throw err("SCENE_INVALID", { detail: `${o.name} (${o.decl.name}): ${error instanceof Error ? error.message : String(error)}`, cause: error })
    }
    site.layers.add("prefabs", into => { for (const w of writes) w(into) })
}
