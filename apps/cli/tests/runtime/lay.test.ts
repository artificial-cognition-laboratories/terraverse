import { describe, expect, test } from "bun:test"
import { Materials } from "../../src/runtime/api/art/material"
import { Shapes } from "../../src/runtime/api/shape"
import { lay } from "../../src/runtime/api/shape/lay"
import { quarters } from "../../src/runtime/api/shape/quarters"

const materials = Materials({})
const shapes = Shapes({ materials: materials })
const bricks = materials.block("core:stone_bricks")
const glass = materials.block("core:glass")

describe("lay", () => {
    test("a box of two whole nodes is two whole blocks", () => {
        const laid = lay.nodes(shapes.of(shapes.api.box({ at: [16, 8, 8], size: [32, 16, 16], material: bricks }), "test"), null)
        expect(laid.map(l => [l.at, l.block, l.quarters])).toEqual([[[0, 0, 0], "core:stone_bricks", quarters.WHOLE], [[1, 0, 0], "core:stone_bricks", quarters.WHOLE]])
    })

    test("a slab is its node's lower half", () => {
        const [slab] = lay.nodes(shapes.of(shapes.api.box({ at: [8, 4, 8], size: [16, 8, 16], material: bricks }), "test"), null)
        expect(slab?.block).toBe("core:stone_bricks")
        expect(slab?.quarters).toBe(quarters.box(0, 0, 0, 4, 2, 4))
    })

    test("where blocks share a node the larger wins, cut to its own sixteenths", () => {
        const frame = shapes.api.box({ at: [8, 8, 8], size: [16, 16, 16], material: bricks })
        const pane = shapes.api.box({ at: [8, 8, 6], size: [8, 8, 4], material: glass })
        const [node] = lay.nodes(shapes.of(frame.cut(pane), "test"), null)
        expect(node?.block).toBe("core:stone_bricks")
        expect(lay.nodes(shapes.of(pane, "test"), null)[0]?.block).toBe("core:glass")
    })

    test("a part of no block takes the one it's laid as, and with none it's refused", () => {
        const plain = materials.create({ matter: "stone", base: ["#888888"] })
        const box = shapes.of(shapes.api.box({ at: [8, 8, 8], size: [16, 16, 16], material: plain }), "test")
        expect(lay.nodes(box, "core:granite")[0]?.block).toBe("core:granite")
        expect(() => lay.nodes(box, null)).toThrow()
    })
})

describe("quarters", () => {
    test("a quarter-turn takes north to east, four come back", () => {
        const north = quarters.box(0, 0, 2, 4, 4, 4) // the north half
        expect(quarters.turn(north, 1)).toBe(quarters.box(2, 0, 0, 4, 4, 4))
        expect(quarters.facing(north, "south")).toBe(quarters.box(0, 0, 0, 4, 4, 2))
        expect(quarters.turn(north, 4)).toBe(north)
    })

    test("flipped and mirrored", () => {
        expect(quarters.flip(quarters.box(0, 0, 0, 4, 2, 4))).toBe(quarters.box(0, 2, 0, 4, 4, 4))
        expect(quarters.mirror(quarters.box(0, 0, 0, 1, 4, 4))).toBe(quarters.box(3, 0, 0, 4, 4, 4))
    })

    test("on the wire, each quarter is its 4³ sixteenths", () => {
        const rows = new Uint16Array(Buffer.from(quarters.wire(quarters.box(0, 0, 0, 1, 1, 1)), "base64").buffer.slice(0))
        expect(rows[0]).toBe(0xF)
        expect(rows[3]).toBe(0xF)
        expect(rows[4]).toBe(0)
        expect(rows[3 * 16 + 3]).toBe(0xF)
        expect(rows[4 * 16]).toBe(0)
    })
})
