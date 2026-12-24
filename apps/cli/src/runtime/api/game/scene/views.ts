// Views: where a scene is looked at from, named (sprint 197): the street from the gate, the square at night. `terra
// view --render` draws each through the game's own renderer, so whoever builds a scene can look at it as a player
// will, and fix what they see. A view is nothing in the world.
import { err } from "../../../../errors"
import type { Vec3 } from "./types"

export type ViewDef = {
    /** Where the eye is, in the scene: y over the ground's top (1.6, a player's eye stood on it). */
    from: Vec3
    /** What it looks at. */
    toward: Vec3
    /** The hour it's seen at (0–24); default the world's. */
    hour?: number
}
/** A view as the world places it: in the world's coordinates. */
export type View = { readonly name: string; readonly from: Vec3; readonly toward: Vec3; readonly hour: number | null }

export function Views(opts: { world: (x: number, y: number, z: number) => Vec3 }) {
    const views: View[] = []
    return {
        add(name: string, def: ViewDef): void {
            if (views.some(v => v.name === name)) throw err("SCENE_INVALID", { detail: `the scene has two views "${name}"` })
            if (def.hour !== undefined && !(def.hour >= 0 && def.hour < 24)) throw err("SCENE_INVALID", { detail: `${name}: hour is 0 to 24` })
            views.push({ name: name, from: opts.world(...def.from), toward: opts.world(...def.toward), hour: def.hour ?? null })
        },
        get list(): readonly View[] { return views },
    }
}
