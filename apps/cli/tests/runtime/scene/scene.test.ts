// Scenes (the runtime's world.scenes) against a world that keeps every block it's given (sprint 190).
import { describe, expect, test } from "bun:test"
import { lib } from "./lib"
import { none } from "./none"
import { Scene } from "../../../src/runtime/api/game/scene/scene"
import type { Area, Target, Vec3 } from "../../../src/runtime/api/game/scene/types"

/** A world of blocks in memory, refusing what the real one refuses: an area over 64 on a side. */
function Blocks() {
    const cells = new Map<string, string>()
    const key = (p: readonly number[]) => p.join(",")
    const fits = (a: Area) => {
        for (let i = 0; i < 3; i++) if (a.max[i]! - a.min[i]! >= 64) throw new Error("AREA_TOO_LARGE")
    }
    const world = {
        load: async (a: Area) => fits(a),
        fill: (a: Area, block: string) => {
            fits(a)
            for (let x = a.min[0]; x <= a.max[0]; x++)
                for (let y = a.min[1]; y <= a.max[1]; y++)
                    for (let z = a.min[2]; z <= a.max[2]; z++) cells.set(key([x, y, z]), block)
        },
        set: (p: Vec3, block: string) => { cells.set(key(p), block) },
        get: (p: Vec3) => cells.get(key(p)) ?? "air",
    }
    return { world: world, get: world.get }
}

const WALL = "test:wall"
const scene = (world: Target) => Scene({
    ...lib({ things: none }),
    world: world,
    origin: [0, 10, 0],
    ground: { block: "test:ground", depth: 2, margin: 4 },
    clear: { up: 8, margin: 1 },
})

describe("Scene", () => {
    test("a building beside another shares its wall, and a door cut in it stays a doorway", async () => {
        const b = Blocks()
        const s = scene(b.world)
        const left = s.building("left", { at: [0, 0], size: [6, 8], walls: WALL })
        const right = s.building("right", { beside: [left, "east"], size: [6, 8], walls: WALL })
        expect(right.corner).toEqual([6, 0])
        const door = right.west.door("door", { width: 2 })
        await s.build()
        // the shared wall at x 6, the doorway in it from z 3 (the middle of 8), ground up, 3 high
        expect(door.cells).toHaveLength(6)
        for (const c of door.cells) expect(b.get(c)).toBe("air")
        expect(b.get([6, 11, 2])).toBe(WALL)
        expect(b.get([6, 14, 3])).toBe(WALL) // over the doorway, its top row the wall's
        expect(b.get([12, 11, 4])).toBe(WALL) // the far wall
        expect(b.get([3, 10, 3])).toBe("test:ground")
    })

    test("a window is filled shut, opens and shuts again; its outside is its reach out from its middle", async () => {
        const b = Blocks()
        const s = scene(b.world)
        const room = s.building("room", { at: [0, 0], size: [10, 10], walls: WALL })
        const w = room.south.window("w", { width: 2, sill: 1, fill: "test:boards", reach: 3 })
        await s.build()
        expect(w.area).toEqual({ min: [4, 12, 0], max: [5, 13, 0] })
        expect(w.outside).toEqual([4.5, 11, -3])
        for (const c of w.cells) expect(b.get(c)).toBe("test:boards")
        w.open()
        for (const c of w.cells) expect(b.get(c)).toBe("air")
        w.shut()
        expect(b.get(w.cells[0]!)).toBe("test:boards")
    })

    test("marks are found by name, and only by a name it has", () => {
        const s = scene(Blocks().world)
        const room = s.building("room", { at: [2, 3], size: [10, 8], walls: WALL })
        room.mark("start", { at: "middle" })
        room.north.mark("sign", { at: 1, width: 3, height: 1 })
        expect(s.point("start")).toEqual([7, 11, 7])
        expect(s.area("sign")).toEqual({ min: [3, 11, 11], max: [5, 11, 11] })
        expect(() => s.point("sign")).toThrow('no point "sign"')
        expect(() => s.opening("door")).toThrow('no opening "door"')
    })

    test("what doesn't fit is refused by name: over a corner, over the top, outside, a name twice", () => {
        const s = scene(Blocks().world)
        const room = s.building("room", { at: [0, 0], size: [6, 6], height: 3, walls: WALL })
        expect(() => room.south.door("d", { width: 2, at: 0 })).toThrow("d: 2 wide at 0")
        expect(() => room.south.door("d", { width: 2, at: 5 })).toThrow("d: 2 wide at 5")
        expect(() => room.south.door("d", { width: 2, height: 4 })).toThrow("d: rows 1 to 4")
        expect(() => room.mark("m", { at: [0, 3] })).toThrow("isn't inside room")
        room.south.window("w", { width: 1 })
        expect(() => room.north.window("w", { width: 1 })).toThrow('names "w" twice')
        expect(() => s.building("room", { at: [9, 9], size: [4, 4], walls: WALL })).toThrow("two buildings")
    })

    test("a scene wider than an area may be is built in pieces", async () => {
        const b = Blocks()
        const s = scene(b.world)
        s.building("hall", { at: [0, 0], size: [100, 6], walls: WALL })
        await s.build()
        expect(b.get([0, 11, 0])).toBe(WALL)
        expect(b.get([100, 11, 6])).toBe(WALL)
        expect(b.get([70, 11, 6])).toBe(WALL)
    })
})
