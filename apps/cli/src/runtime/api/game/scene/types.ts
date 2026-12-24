// The scene module's own words for places, areas and blocks: the runtime doesn't see the mods' globals.
import type { Laying } from "../../shape/forms"

/** A block's place: x east, y up, z north. */
export type Vec3 = readonly [x: number, y: number, z: number]
/** From its least corner to its most, inclusive. */
export type Area = { readonly min: Vec3; readonly max: Vec3 }
/** A block's name: "core:stone", "props:lantern". */
export type BlockName = string
/** What a scene writes to: a world, or a grid in memory (to check it, or draw it). `q`: the quarters it fills. */
export type Target = {
    load(area: Area): Promise<void>
    fill(area: Area, block: BlockName | "air", e?: Laying): void
    set(at: Vec3, block: BlockName | "air", e?: Laying): void
}
