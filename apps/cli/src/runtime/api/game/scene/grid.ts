// Grid: blocks in memory, what a scene is built into to be checked or seen without a world (scene.model()). It
// takes the writes a world does (load, fill, set) and answers `get`, as the world would; what's never written is air.
import type { Area, BlockName, Target, Vec3 } from "./types"

export function Grid() {
    const cells = new Map<string, BlockName>()
    const key = (x: number, y: number, z: number) => `${x},${y},${z}`
    // the least and most corners of everything solid written
    const lo: [number, number, number] = [Infinity, Infinity, Infinity]
    const hi: [number, number, number] = [-Infinity, -Infinity, -Infinity]

    function set(at: Vec3, block: BlockName | "air"): void {
        const [x, y, z] = at
        if (block === "air") {
            cells.delete(key(x, y, z))
            return
        }
        cells.set(key(x, y, z), block)
        for (let i = 0; i < 3; i++) {
            lo[i] = Math.min(lo[i]!, at[i]!)
            hi[i] = Math.max(hi[i]!, at[i]!)
        }
    }

    return {
        load: async (_area: Area): Promise<void> => {},
        fill(area: Area, block: BlockName | "air"): void {
            for (let x = area.min[0]; x <= area.max[0]; x++)
                for (let y = area.min[1]; y <= area.max[1]; y++)
                    for (let z = area.min[2]; z <= area.max[2]; z++) set([x, y, z], block)
        },
        set: set,
        get: (at: Vec3): BlockName | "air" => cells.get(key(at[0], at[1], at[2])) ?? "air",
        solid: (x: number, y: number, z: number): boolean => cells.has(key(x, y, z)),
        /** Everything solid written, least corner to most; null when nothing is. */
        get bounds(): Area | null {
            return cells.size ? { min: [lo[0], lo[1], lo[2]], max: [hi[0], hi[1], hi[2]] } : null
        },
        /** Each solid cell and its block. */
        *each(): Generator<[Vec3, BlockName]> {
            for (const [k, block] of cells) {
                const [x, y, z] = k.split(",").map(Number) as [number, number, number]
                yield [[x, y, z], block]
            }
        },
        get size(): number { return cells.size },
    }
}

export type GridT = ReturnType<typeof Grid>
