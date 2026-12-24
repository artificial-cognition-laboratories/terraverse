// The scene check (sprint 190 step 4): each question failing for what it's there to catch, and a sound scene passing.
import { describe, expect, test } from "bun:test"
import { lib } from "./lib"
import { Check } from "../../../src/runtime/api/game/scene/check"
import { Grid } from "../../../src/runtime/api/game/scene/grid"
import { none } from "./none"
import { Scene, type SceneDef } from "../../../src/runtime/api/game/scene/scene"

const WALL = "test:wall"
const scene = (walk?: SceneDef["walk"]) => Scene({
    ...lib({ things: none }),
    world: Grid(),
    origin: [0, 10, 0],
    ground: { block: "test:ground", depth: 2, margin: 6 },
    clear: { up: 8, margin: 1 },
    walk: walk,
})

describe("check", () => {
    test("two rooms, a door between them and a boarded window each: sound", () => {
        const s = scene({ from: "start", sealed: true })
        const a = s.building("a", { at: [0, 0], size: [8, 8], walls: WALL })
        const b = s.building("b", { beside: [a, "east"], size: [8, 8], walls: WALL })
        b.west.door("door", { width: 2, fill: WALL })
        a.south.window("wa", { width: 2, fill: "test:boards" })
        b.north.window("wb", { width: 2, fill: "test:boards" })
        a.mark("start", { at: "middle" })
        expect(s.check()).toEqual([])
    })

    test("reached: a room with no way in", () => {
        const s = scene({ from: "start" })
        const a = s.building("a", { at: [0, 0], size: [8, 8], walls: WALL })
        s.building("vault", { beside: [a, "east"], size: [8, 8], walls: WALL })
        a.mark("start", { at: "middle" })
        expect(s.check()).toEqual(["reached: vault storey 0 can't be walked to from start, every door open"])
    })

    test("sealed: a doorway left open to the outside", () => {
        const s = scene({ from: "start", sealed: true })
        const a = s.building("a", { at: [0, 0], size: [8, 8], walls: WALL })
        a.south.door("gap", { width: 2 })
        a.mark("start", { at: "middle" })
        const [problem, ...rest] = s.check()
        expect(rest).toEqual([])
        expect(problem).toStartWith("sealed: start walks to the edge at [")
    })

    test("windows: one whose outside is off the ground", () => {
        const s = scene()
        const a = s.building("a", { at: [0, 0], size: [8, 8], walls: WALL })
        a.east.window("far", { width: 2, reach: 9 })
        expect(s.check()).toEqual(["windows: far's outside [17, 11, 3.5] isn't open ground outside every building"])
    })

    test("reached: a start that isn't a place to stand", () => {
        const s = scene({ from: "start" })
        const a = s.building("a", { at: [0, 0], size: [8, 8], walls: WALL })
        a.mark("start", { at: "middle", height: 3 })
        expect(s.check()).toEqual(["reached: start at [4, 13, 4] isn't a place to stand"])
    })

    test("build refuses a scene that fails, and writes nothing", async () => {
        const world = Grid()
        const s = Scene({ ...lib({ things: none }), world: world, origin: [0, 10, 0],
            ground: { block: "test:ground", depth: 2, margin: 6 }, clear: { up: 8, margin: 1 }, walk: { from: "start" } })
        const a = s.building("a", { at: [0, 0], size: [8, 8], walls: WALL })
        s.building("vault", { beside: [a, "east"], size: [8, 8], walls: WALL })
        a.mark("start", { at: "middle" })
        await expect(s.build()).rejects.toThrow("vault storey 0 can't be walked to")
        expect(world.size).toBe(0)
    })

    test("standing: a block held by nothing (floors and props will be able to make one)", () => {
        const grid = Grid()
        grid.fill({ min: [0, 0, 0], max: [4, 0, 4] }, "test:ground")
        grid.set([2, 1, 2], WALL)
        grid.set([2, 5, 2], "test:lamp")
        const problems = Check({ grid: grid, places: [], footprints: [], openings: [], ground: { min: [0, 0, 0], max: [4, 0, 4] }, from: null, sealed: false }).run()
        expect(problems).toEqual(["standing: 1 block holds to nothing, the first test:lamp at [2, 5, 2]"])
    })
})
