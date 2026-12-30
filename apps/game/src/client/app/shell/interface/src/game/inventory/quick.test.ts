import { describe, expect, test } from "bun:test"
import { quick, sweeps, type Around } from "./quick"

const dirt = { item: "core:dirt", count: 5, wear: 0, form: null }
const at = (index: number, list = "main") => ({ list: list, index: index })
// a hotbar of 3 and 3 more: the hotbar's middle empty, the rest's first full
const around = (more: Partial<Around> = {}): Around => ({ main: [dirt, null, dirt, dirt, null, null], hotbar: 3, store: false, binning: false, worn: [null, null], slotOf: item => item === "armour:helm" ? 0 : null, ...more })
const to = (q: ReturnType<typeof quick>) => q.kind === "send" && q.intent.kind === "inventory.move" ? q.intent.request.to : null

describe("a shift-click", () => {
    test("from the hotbar goes to the rest's first empty slot, and from the rest to the hotbar's", () => {
        expect(to(quick(at(0), dirt, around()))).toEqual({ list: "main", index: 4 })
        expect(to(quick(at(3), dirt, around()))).toEqual({ list: "main", index: 1 })
    })
    test("goes nowhere with nowhere empty, and does nothing on an empty slot", () => {
        expect(quick(at(3), dirt, around({ main: [dirt, dirt, dirt, dirt, null, null] })).kind).toBe("none")
        expect(quick(at(1), null, around()).kind).toBe("none")
    })
    test("with the catalogue showing bins it; with a store open puts it in the store", () => {
        expect(quick(at(0), dirt, around({ binning: true }))).toEqual({ kind: "bin", slot: 0 })
        expect(to(quick(at(0), dirt, around({ store: true })))).toEqual({ list: "store" })
    })
    test("puts on what's worn, unless something's there", () => {
        const helm = { item: "armour:helm", count: 1, wear: 0, form: null }
        expect(to(quick(at(0), helm, around()))).toEqual({ list: "worn", index: 0 })
        expect(to(quick(at(0), helm, around({ worn: [helm, null] })))).toEqual({ list: "main", index: 4 })
        expect(to(quick(at(0), helm, around({ store: true })))).toEqual({ list: "store" })
    })
    test("from the crafting grid goes into main", () => {
        expect(to(quick(at(4, "craft"), dirt, around()))).toEqual({ list: "main" })
    })
})

describe("a shift sweep", () => {
    test("takes moves and bins, never a craft or a pick-up", () => {
        expect(sweeps(quick(at(0), dirt, around()), at(0))).toBe(true)
        expect(sweeps(quick(at(0), dirt, around({ binning: true })), at(0))).toBe(true)
        expect(sweeps(quick(at(0, "craftpreview"), dirt, around()), at(0, "craftpreview"))).toBe(false)
        expect(sweeps(quick(at(0, "worn"), dirt, around()), at(0, "worn"))).toBe(false)
        expect(sweeps(quick(at(1), null, around()), at(1))).toBe(false)
    })
})
