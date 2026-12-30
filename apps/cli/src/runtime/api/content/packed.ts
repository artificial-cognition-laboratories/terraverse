import type { Voxels } from "../art/light/voxels"
import type { ItemRow } from "./items"

/** Voxels as the engine's sent them: a byte a cell, in base64. A gun is half a million cells, too many for a number each. */
type Packed<V> = Omit<V, "cells"> & { readonly cells: string }
const packed = <V extends Pick<Voxels, "cells">>(v: V): Packed<V> => ({ ...v, cells: Buffer.from(v.cells).toString("base64") })

/** What a declared item is on the wire (content_held.cpp reads its voxels). */
export const packedItem = (item: ItemRow) => ({
    ...item,
    voxels: item.voxels && packed(item.voxels),
    fitted: item.fitted.map(p => ({ ...p, voxels: packed(p.voxels) })),
    moving: item.moving.map(p => ({ ...p, voxels: packed(p.voxels) })),
})
