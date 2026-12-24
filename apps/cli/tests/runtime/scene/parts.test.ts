// The parts a scene is made of (sprint 190 step 5): storeys and stairs, roofs, partitions, walls alone, the ground
// painted, regions, loose blocks; each laid where it says, and the check walking through all of it.
import { forms } from "../../../src/runtime/api/shape/forms"
import { describe, expect, test } from "bun:test"
import { lib } from "./lib"
import { Grid } from "../../../src/runtime/api/game/scene/grid"
import { none } from "./none"
import { Scene, type SceneDef } from "../../../src/runtime/api/game/scene/scene"

const B = (n: string) => `test:${n}`
const scene = (walk?: SceneDef["walk"], extent?: { from: [number, number]; to: [number, number] }) => Scene({
    ...lib({ things: none }),
    world: Grid(),
    origin: [0, 0, 0],
    ground: extent ? { block: B("ground"), depth: 1, extent: extent } : { block: B("ground"), depth: 1, margin: 6 },
    clear: { up: 24, margin: 1 },
    walk: walk,
})

describe("parts", () => {
    test("two storeys: a slab between them, stairs up through it, the upper storey reached by them", () => {
        const s = scene({ from: "start" })
        const house = s.building("house", { at: [0, 0], size: [10, 10], storeys: [4, 3], walls: B("wall"), floor: B("floor") })
        house.south.door("door", { width: 1 })
        house.mark("start", { at: [2, 2] })
        expect(house.storey(1).base).toBe(5)
        expect(house.height).toBe(8)
        expect(s.check()).toEqual(["reached: house storey 1 can't be walked to from start, every door open"])
        house.stairs("up", { at: [2, 3], toward: "north", width: 2 })
        expect(s.check()).toEqual([])
        const g = s.model()
        expect(g.get([5, 5, 8])).toBe(B("floor")) // the upper floor
        expect(g.get([5, 0, 5])).toBe(B("floor")) // the ground storey's, over the ground
        expect(g.get([2, 5, 5])).toBe("air") // cut over the flight
        expect(g.get([2, 5, 7])).toBe(B("wall")) // its top step, level with the floor above
        expect(g.get([2, 5, 8])).toBe(B("floor")) // and the floor past it
        expect(() => house.storey(1).stairs("roof", { at: [2, 2], toward: "north" })).toThrow("top storey")
        expect(() => house.stairs("long", { at: [2, 6], toward: "north" })).toThrow("leaves house storey 0")
    })

    test("roofs by kind: flat one layer; gable and hip a shell, a stair thick, hollow under, eaves hanging at the walls' top", () => {
        // 8 by 6, walls 4 high, overhanging 1: eaves from -1 to 9 and -1 to 7; a gable's ridge along x at z 3
        for (const [kind, rise, top] of [["flat", 1, [0, 0]], ["gable", 4, [8, 3]], ["hip", 4, [4, 3]]] as const) {
            const s = scene()
            const b = s.building("b", { at: [0, 0], size: [8, 6], walls: B("wall"), roof: { kind: kind, block: B("roof"), under: B("under"), overhang: 1 } })
            expect(b.top).toBe(4 + rise)
            const g = s.model()
            expect(g.get([top[0], 4 + rise, top[1]])).toBe(B("roof"))
            expect(s.check()).toEqual([])
            if (kind === "flat") {
                expect(g.get([-1, 5, -1])).toBe(B("roof"))
                continue
            }
            // the eave past the corner, at the walls' top, open air under it
            expect(g.get([-1, 4, -1])).toBe(B("roof"))
            expect(g.get([-1, 3, -1])).toBe("air")
            // hollow: the attic under the ridge is air, and the underside is the same stair upside down
            expect(g.get([4, 6, 3])).toBe("air")
            expect(g.get([4, 5, 1])).toBe(B("under"))
            expect(g.quarters(4, 5, 1)).toBe(forms.quarters({ shape: "stairs", facing: "north", upside: true }))
        }
    })

    test("a gable's end walls are closed up to its underside in its gable block; its verge is its trim", () => {
        const s = scene()
        s.building("b", { at: [0, 0], size: [8, 6], walls: B("wall"), gable: B("gable"), roof: { kind: "gable", block: B("roof"), verge: B("verge"), overhang: 1 } })
        const g = s.model()
        // the west end wall at z 3, under the ridge (dy 4): closed from the walls' top up to dy 3
        for (const y of [5, 6, 7]) expect(g.get([0, y, 3])).toBe(B("gable"))
        expect(g.get([-1, 8, 3])).toBe(B("verge")) // the ridge's end, past the wall
        expect(g.get([1, 8, 3])).toBe(B("roof"))
        expect(s.check()).toEqual([])
    })

    test("a partition makes two rooms; a door in it joins them", () => {
        const s = scene({ from: "start" })
        const b = s.building("jail", { at: [0, 0], size: [12, 8], walls: B("wall") })
        b.south.door("door", { width: 1, at: 2 })
        b.mark("start", { at: [2, 2] })
        const bars = b.partition("bars", { along: "z", at: 6, block: B("bars") })
        b.storey(0).mark("cell", { at: [9, 4] })
        expect(s.model().get([6, 2, 4])).toBe(B("bars"))
        expect(() => b.partition("out", { along: "x", at: 8 })).toThrow("isn't inside")
        bars.door("cell door", { width: 1 })
        expect(s.check()).toEqual([])
    })

    test("walls alone seal a ground; a gate in one is a way out; paint, a region and rubble are laid", () => {
        const extent = { from: [0, 0], to: [20, 20] } as { from: [number, number]; to: [number, number] }
        const s = scene({ from: "start", sealed: true }, extent)
        s.wall("s", { from: [0, 0], to: [20, 0], height: 2, block: B("fence") })
        s.wall("n", { from: [0, 20], to: [20, 20], height: 2, block: B("fence"), facing: "north" })
        s.wall("w", { from: [0, 0], to: [0, 20], height: 2, block: B("fence") })
        const east = s.wall("e", { from: [20, 0], to: [20, 20], height: 2, block: B("fence"), facing: "east" })
        s.paint({ from: [2, 9], to: [18, 11], block: B("road") })
        s.region("street", { from: [2, 9], to: [18, 11] })
        s.mark("start", { at: [10, 10] })
        s.blocks({ from: [5, 1, 5], to: [6, 1, 5], block: B("rubble") })
        expect(s.check()).toEqual([])
        const g = s.model()
        expect(g.get([10, 0, 10])).toBe(B("road"))
        expect(g.get([5, 1, 5])).toBe(B("rubble"))
        expect(s.area("street")).toEqual({ min: [2, 1, 9], max: [18, 1, 11] })
        east.door("gate", { width: 2, height: 2 })
        expect(s.check()[0]).toStartWith("sealed: start walks to the edge")
        expect(() => s.wall("bent", { from: [0, 0], to: [3, 3], height: 1, block: B("fence") })).toThrow("runs straight")
    })

    test("a window on an upper storey: rows from its floor, its outside on the ground", () => {
        const s = scene()
        const b = s.building("b", { at: [0, 0], size: [8, 8], storeys: [3, 3], walls: B("wall") })
        const w = b.storey(1).south.window("w", { width: 2, sill: 1 })
        expect(w.area).toEqual({ min: [3, 6, 0], max: [4, 7, 0] })
        expect(w.outside).toEqual([3.5, 1, -4])
        expect(s.check()).toEqual([])
    })

    test("a building may share a wall with another, never more", () => {
        const s = scene()
        const a = s.building("a", { at: [0, 0], size: [8, 8], walls: B("wall") })
        s.building("b", { beside: [a, "north"], size: [8, 8], walls: B("wall") })
        expect(() => s.building("c", { at: [7, 3], size: [6, 6], walls: B("wall") })).toThrow("c: [7, 3] to [13, 9] runs into a")
    })
})
