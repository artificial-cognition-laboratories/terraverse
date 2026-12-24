// Grid: blocks in memory, what a scene is built into to be checked or seen without a world (scene.model()). It
// takes the writes a world does (load, fill, set) and answers `get`, as the world would; what's never written is air.
// Each block keeps the quarters it fills (a stair, a slab, a pane): what the check walks on and the pictures draw.
import { quarters, type Quarters } from "../../shape/quarters"
import type { Axis, Laying } from "../../shape/forms"
import type { Area, BlockName, Vec3 } from "./types"

export type Cell = { readonly block: BlockName; readonly quarters: Quarters; readonly axis: Axis }

export function Grid() {
    const cells = new Map<string, Cell>()
    const key = (x: number, y: number, z: number) => `${x},${y},${z}`
    // the least and most corners of everything solid written
    const lo: [number, number, number] = [Infinity, Infinity, Infinity]
    const hi: [number, number, number] = [-Infinity, -Infinity, -Infinity]

    function set(at: Vec3, block: BlockName | "air", e?: Laying): void {
        const [x, y, z] = at
        const q = e?.quarters ?? quarters.WHOLE
        if (block === "air" || q === quarters.NONE) {
            cells.delete(key(x, y, z))
            return
        }
        cells.set(key(x, y, z), { block: block, quarters: q, axis: e?.axis ?? "y" })
        for (let i = 0; i < 3; i++) {
            lo[i] = Math.min(lo[i]!, at[i]!)
            hi[i] = Math.max(hi[i]!, at[i]!)
        }
    }

    return {
        load: async (_area: Area): Promise<void> => {},
        fill(area: Area, block: BlockName | "air", e?: Laying): void {
            for (let x = area.min[0]; x <= area.max[0]; x++)
                for (let y = area.min[1]; y <= area.max[1]; y++)
                    for (let z = area.min[2]; z <= area.max[2]; z++) set([x, y, z], block, e)
        },
        set: set,
        get: (at: Vec3): BlockName | "air" => cells.get(key(at[0], at[1], at[2]))?.block ?? "air",
        /** The block there and the quarters it fills; null for air. */
        cell: (at: Vec3): Cell | null => cells.get(key(at[0], at[1], at[2])) ?? null,
        solid: (x: number, y: number, z: number): boolean => cells.has(key(x, y, z)),
        /** The quarters filled at a place: none for air. */
        quarters: (x: number, y: number, z: number): Quarters => cells.get(key(x, y, z))?.quarters ?? quarters.NONE,
        /** Everything solid written, least corner to most; null when nothing is. */
        get bounds(): Area | null {
            return cells.size ? { min: [lo[0], lo[1], lo[2]], max: [hi[0], hi[1], hi[2]] } : null
        },
        /** Each solid cell and its block. */
        *each(): Generator<[Vec3, BlockName, Quarters]> {
            for (const [k, c] of cells) {
                const [x, y, z] = k.split(",").map(Number) as [number, number, number]
                yield [[x, y, z], c.block, c.quarters]
            }
        },
        get size(): number { return cells.size },
    }
}

export type GridT = ReturnType<typeof Grid>
