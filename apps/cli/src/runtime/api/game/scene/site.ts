// Site: what every part of a scene is built with, handed down from the scene: where its places are in the world, the
// writes that change the world after it's built (an opening opened), its names, and the layers it lays in.
import type { Vec3 } from "./types"
import type { LayersT } from "./layers"
import type { NamesT } from "./names"
import type { ThingT } from "./thing"
import type { WritesT } from "./writes"

export type Site = {
    /** A place in the scene (x east, y up from its ground's top, z north) as a place in the world. */
    world: (x: number, y: number, z: number) => Vec3
    writes: WritesT
    names: NamesT
    layers: LayersT
    /** A declared thing, by name (content.things): throws THING_UNKNOWN. */
    thing: (name: string) => ThingT
}

/** A rectangle on the ground, corner to corner inclusive: [x0, z0] to [x1, z1]. */
export type Rect = { x0: number; z0: number; x1: number; z1: number }
