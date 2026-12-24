// Things (sprint 190 step 6): assets placed in a scene, turned to face their side, refused when put into the solid.
import { describe, expect, test } from "bun:test"
import { lib } from "./lib"
import type { ThingT } from "../../../src/runtime/api/game/scene/thing"
import { Grid } from "../../../src/runtime/api/game/scene/grid"
import { Scene } from "../../../src/runtime/api/game/scene/scene"

const B = (n: string) => `test:${n}`
// the things these scenes may place, by name
const THINGS = new Map<string, ThingT>()
const thing = (t: ThingT): string => {
    THINGS.set(t.name, t)
    return t.name
}
const scene = () => Scene({
    ...lib({ things: name => {
        const t = THINGS.get(name)
        if (!t) throw new Error(`there's no thing ${name}`)
        return t
    } }),
    world: Grid(),
    origin: [0, 0, 0],
    ground: { block: B("ground"), depth: 1, margin: 6 },
    clear: { up: 16, margin: 1 },
})
// a post with an arm out ahead of it, and a lamp hung from the arm
const LAMP = thing({ name: "test:lamp", cells: [
    { at: [0, 1, 0], block: B("post") }, { at: [0, 2, 0], block: B("post") }, { at: [0, 3, 0], block: B("post") },
    { at: [0, 3, 1], block: B("arm") }, { at: [0, 2, 1], block: B("light") },
] })

describe("things", () => {
    test("on the ground: its cells from where it's put, ahead the way it faces", () => {
        for (const [facing, ahead] of [["north", [5, 5, 6]], ["south", [5, 5, 4]], ["east", [6, 5, 5]], ["west", [4, 5, 5]]] as const) {
            const s = scene()
            s.building("b", { at: [20, 20], size: [4, 4], walls: B("wall") })
            const t = s.thing("lamp", LAMP, { at: [5, 5], facing: facing })
            const g = s.model()
            expect(g.get([5, 3, 5])).toBe(B("post"))
            expect(g.get([ahead[0], 3, ahead[2]])).toBe(B("arm"))
            expect(g.get([ahead[0], 2, ahead[2]])).toBe(B("light"))
            expect(s.placed("lamp")).toBe(t)
            expect(s.check()).toEqual([])
        }
    })

    test("its right is to its right: facing north, x grows east; facing east, it grows south", () => {
        const wide = thing({ name: "test:bench", cells: [{ at: [0, 1, 0], block: B("a") }, { at: [1, 1, 0], block: B("b") }] })
        const s = scene()
        s.thing("n", wide, { at: [0, 0], facing: "north" })
        s.thing("e", wide, { at: [4, 4], facing: "east" })
        const g = s.model()
        expect(g.get([1, 1, 0])).toBe(B("b"))
        expect(g.get([4, 1, 3])).toBe(B("b"))
    })

    test("on a wall's face, outside or in, facing away from it; under a storey's ceiling", () => {
        const s = scene()
        const b = s.building("b", { at: [0, 0], size: [8, 8], height: 4, walls: B("wall"), roof: { kind: "flat", block: B("roof") } })
        const lantern = thing({ name: "test:lantern", cells: [{ at: [0, 0, 0], block: B("light") }] })
        const out = b.south.thing("porch", lantern, { at: 2 })
        const inn = b.south.thing("hall", lantern, { at: 5, inside: true })
        const hung = b.thing("ceiling", lantern, { at: "middle", up: 4 })
        expect(out.at).toEqual([2, 2, -1])
        expect(out.facing).toBe("south")
        expect(inn.at).toEqual([5, 2, 1])
        expect(inn.facing).toBe("north")
        expect(hung.at).toEqual([4, 4, 4])
        expect(s.check()).toEqual([])
    })

    test("put into something solid, it's refused by name; floating, it fails standing", () => {
        const s = scene()
        const b = s.building("b", { at: [0, 0], size: [8, 8], walls: B("wall") })
        s.thing("in the wall", LAMP, { at: [0, 4] })
        expect(s.check()).toEqual(["things: in the wall is put into test:wall at [0, 1, 4]"])
        const t = scene()
        t.building("b", { at: [0, 0], size: [8, 8], walls: B("wall") })
        t.thing("adrift", thing({ name: "test:spark", cells: [{ at: [0, 0, 0], block: B("light") }] }), { at: [4, 4], up: 3 })
        expect(t.check()[0]).toStartWith("standing: 1 block holds to nothing, the first test:light")
        expect(() => b.south.thing("x", LAMP, { at: 0 })).toThrow("isn't between the ends")
    })
})
