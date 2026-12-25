import { describe, expect, test } from "bun:test"
import { joins, laid, share, type Spread } from "./hand"

const dirt = { item: "core:dirt", count: 10, wear: 0, form: null }
const held = { from: { list: "main", index: 0 }, count: null }
const at = (index: number, list = "main") => ({ list: list, index: index })

describe("a drag across slots", () => {
    test("the left button shares evenly, what doesn't divide stays held", () => {
        const spread: Spread = { button: "left", slots: [at(1), at(2), at(3)] }
        expect(share(spread, 10)).toEqual({ each: 3, left: 1 })
    })
    test("the right button lays one in each", () => {
        expect(share({ button: "right", slots: [at(1), at(2)] }, 10)).toEqual({ each: 1, left: 8 })
    })
    test("a slot joins if it's empty or the same thing, once, and never the stack's own", () => {
        const spread: Spread = { button: "left", slots: [at(1)] }
        expect(joins(spread, held, dirt, at(2), null, 10)).toBe(true)
        expect(joins(spread, held, dirt, at(2), { ...dirt, count: 4 }, 10)).toBe(true)
        expect(joins(spread, held, dirt, at(2), { ...dirt, item: "core:sand" }, 10)).toBe(false)
        expect(joins(spread, held, dirt, at(2), { ...dirt, form: "slab" }, 10)).toBe(false)
        expect(joins(spread, held, dirt, at(1), null, 10)).toBe(false)
        expect(joins(spread, held, dirt, at(0), null, 10)).toBe(false)
        expect(joins(spread, held, dirt, at(0, "craftpreview"), null, 10)).toBe(false)
        expect(joins(spread, held, dirt, at(4, "craft"), null, 10)).toBe(true)
    })
    test("no more slots than there are things to lay", () => {
        expect(joins({ button: "left", slots: [at(1), at(2)] }, held, dirt, at(3), null, 2)).toBe(false)
    })
})

describe("a spread shown before it's let go", () => {
    test("each slot crossed shows what it'll hold; the rest are untouched", () => {
        const now = { main: { width: 9, stacks: [dirt, null, { ...dirt, count: 2 }, null] } }
        const shown = laid(now, [at(1), at(2)], dirt, 3)
        expect(shown.main!.stacks.map((s) => s?.count ?? 0)).toEqual([10, 3, 5, 0])
        expect(now.main.stacks[1]).toBeNull()
    })
})
