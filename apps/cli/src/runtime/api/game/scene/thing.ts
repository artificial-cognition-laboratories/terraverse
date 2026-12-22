// A thing placed: something made of blocks (declared once, by a mod: content.things.create), put whole in a scene and
// turned to face a side. Its cells are offsets from where it's put, as it faces: x to its right, y up, z ahead.
// Placed things are laid after the walls and their openings; the check refuses one put into anything solid. What it
// does (a prompt, a light that goes out) is its mod's, found by the name it's placed as, or by its tags.
import type { Area, BlockName, Vec3 } from "./types"
import { SIDES, type Side } from "./sides"
import type { Site } from "./site"
import { sorted } from "./wall"

/** A thing as declared: its name and its blocks. */
export type ThingT = { readonly name: string; readonly cells: readonly { readonly at: Vec3; readonly block: BlockName }[] }

/** A thing where it stands: its blocks in the world, which way it faces. */
export type Placed = {
    readonly name: string
    /** What it is: the declared thing's name, "props:lamp_post". */
    readonly kind: string
    /** What a game sorts it by: "buy", "zone:inn". */
    readonly tags: readonly string[]
    readonly facing: Side
    /** Where it was put, in the world. */
    readonly at: Vec3
    readonly cells: readonly { at: Vec3; block: BlockName }[]
    /** Every block of it, least corner to most. */
    readonly area: Area
}

/** How it's placed, wherever it is: facing a side (default south), and tagged for the game. */
export type ThingDef = { facing?: Side; tags?: readonly string[] }

/** The thing `kind` put at `origin` (a place in the scene), facing `facing`: named, and laid with the things. */
export function place(site: Site, name: string, kind: string, origin: Vec3, def: ThingDef): Placed {
    const asset = site.thing(kind)
    const facing = def.facing ?? "south"
    const [fx, fz] = SIDES[facing].out
    const [rx, rz] = [fz, -fx] // its right, looking the way it faces
    const cells = asset.cells.map(c => ({
        at: site.world(origin[0] + rx * c.at[0] + fx * c.at[2], origin[1] + c.at[1], origin[2] + rz * c.at[0] + fz * c.at[2]),
        block: c.block,
    }))
    const xs = cells.map(c => c.at)
    const area = sorted({
        min: [Math.min(...xs.map(p => p[0])), Math.min(...xs.map(p => p[1])), Math.min(...xs.map(p => p[2]))],
        max: [Math.max(...xs.map(p => p[0])), Math.max(...xs.map(p => p[1])), Math.max(...xs.map(p => p[2]))],
    })
    const placed: Placed = { name: name, kind: kind, tags: def.tags ?? [], facing: facing, at: site.world(...origin), cells: cells, area: area }
    site.names.thing(placed)
    site.layers.add("things", into => { for (const c of cells) into.set(c.at, c.block) })
    return placed
}
