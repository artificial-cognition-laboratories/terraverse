// Declared scenes and things (sprint 190): a scene as a mod declares it, placed by name; things looked up by name.
import { describe, expect, test } from "bun:test"
import { lib } from "./lib"
import { Grid, Placed, type SceneDecl, type ThingT } from "../../../src/runtime/api/game/scene"

const LAMP: ThingT = { name: "test:lamp", cells: [{ at: [0, 1, 0], block: "test:post" }, { at: [0, 2, 0], block: "test:light" }] }
const things = (name: string): ThingT => {
    if (name !== LAMP.name) throw new Error(`there's no thing ${name}`)
    return LAMP
}
const decl = (layout: SceneDecl["layout"]): SceneDecl => ({
    name: "test:plaza",
    ground: { block: "test:ground", depth: 1, margin: 4 },
    clear: { up: 8, margin: 1 },
    walk: { from: "start" },
    layout: layout,
})

describe("declared scenes", () => {
    test("placed where it's put: its layout run there, its things by name, found by name", async () => {
        const grid = Grid()
        const scene = Placed({ world: grid, decl: decl(s => {
            s.mark("start", { at: [0, 0] })
            s.thing("lamp", "test:lamp", { at: [3, 3], tags: ["light"] })
        }), at: [100, 20, -50], lib: lib({ things: things }) })
        expect(scene.point("start")).toEqual([100, 21, -50])
        expect(scene.placed("lamp").tags).toEqual(["light"])
        await scene.build()
        expect(grid.get([103, 22, -47])).toBe("test:light")
    })

    test("a thing it hasn't heard of, or a layout that goes wrong, is SCENE_INVALID naming the scene", () => {
        const placing = (layout: SceneDecl["layout"]) => () => Placed({ world: Grid(), decl: decl(layout), at: [0, 0, 0], lib: lib({ things: things }) })
        expect(placing(s => { s.thing("x", "test:nothing", { at: [0, 0] }) })).toThrow("test:plaza: there's no thing test:nothing")
        expect(placing(s => { s.building("b", { at: [0, 0], size: [1, 1], walls: "test:wall" }) })).toThrow("test:plaza: b: a building is at least 2 by 2")
    })

    test("built only once it's sound: SCENE_INVALID with every problem, nothing written", async () => {
        const grid = Grid()
        const scene = Placed({ world: grid, decl: decl(s => {
            s.mark("start", { at: [0, 0] })
            s.building("vault", { at: [4, 4], size: [6, 6], walls: "test:wall" })
        }), at: [0, 0, 0], lib: lib({ things: things }) })
        await expect(scene.build()).rejects.toThrow("reached: vault storey 0 can't be walked to from start")
        expect(grid.size).toBe(0)
    })
})
