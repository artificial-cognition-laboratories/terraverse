import { describe, expect, test } from "bun:test"
import { mkdtempSync } from "node:fs"
import { tmpdir } from "node:os"
import type { ManifestMod } from "../../src/terra"
import { Channel } from "../../src/runtime/channel"
import { Running } from "../../src/runtime/running"
import { MemoryWire } from "../../src/runtime/wire"
import { Content } from "../../src/runtime/api/content"

function setup() {
    const root = mkdtempSync(`${tmpdir()}/terra-machines-`)
    const mod: ManifestMod = { name: "@t/cars", prefix: "cars", version: "1.0.0", root: root, server: null, settings: {}, view: null }
    const channel = Channel({ wire: MemoryWire().wire })
    const running = Running({ channel: channel })
    const content = Content({ running: running, channel: channel, art: { kind: "draw", cache: null }, mods: [], pieces: new Map() })
    const steel = content.art.material({ matter: "steel", base: ["#444", "#888"] })
    const box = (at: number[], size: number[]) => content.shape.box({ at: at, size: size, material: steel })
    return { content: content, box: box, loading: <T>(fn: () => T) => running.load(mod, async () => fn()) }
}

describe("parts and machines", () => {
    test("a part says its matter by colour, and its seat from its grid's corner", async () => {
        const { content, box, loading } = setup()
        await loading(() => content.api.parts.create("cars:seat", { shape: box([0, 1, 0], [4, 2, 4]), mass: 10, seat: [0, 2, 0] }))
        const row = content.seal().items[0]!
        expect(row.voxels!.origin).toEqual([-2, 0, -2])
        expect(row.part!.seat).toEqual([2, 2, 2])
        expect(row.part!.matter.length).toBe(row.voxels!.palette.length)
        expect(new Set(row.part!.matter)).toEqual(new Set(["steel"]))
        expect(row.design).toEqual({ parts: [{ item: "cars:seat", corner: [0, 0, 0] }], joints: [] })
    })

    test("a machine puts each part's corner where its shape is, its joints at the joined part's origin", async () => {
        const { content, box, loading } = setup()
        await loading(() => {
            const a = content.api.parts.create("cars:deck", { shape: box([8, 8, 0], [8, 2, 8]), mass: 50 })
            const w = content.api.parts.create("cars:wheel", { shape: box([0, 0, 0], [4, 4, 2]), mass: 5 })
            content.api.machines.create("cars:cart", { parts: { deck: { part: a }, wheel: { part: w, at: [6, 4, 6] } }, joints: [{ from: "deck", to: "wheel", joint: "steered-driven" }] })
        })
        const design = content.seal().items.find(i => i.name === "cars:cart")!.design!
        expect(design.parts).toEqual([{ item: "cars:deck", corner: [4, 7, -4] }, { item: "cars:wheel", corner: [4, 2, 5] }])
        expect(design.joints[0]).toMatchObject({ from: 0, to: 1, joint: "steers_driven", at: [6, 4, 6], axis: [0, 0, 1] })
    })

    test("what's wrong is said where it is", async () => {
        const { content, box, loading } = setup()
        await loading(() => {
            const p = content.api.parts.create("cars:deck", { shape: box([0, 0, 0], [4, 4, 4]), mass: 5 })
            const plain = content.api.items.create("cars:plain", { shape: box([0, 0, 0], [4, 4, 4]) })
            const machine = (def: unknown) => () => content.api.machines.create("cars:bad", def)
            expect(machine({ parts: { a: { part: plain } } })).toThrow("parts.a.part")
            expect(machine({ parts: { a: { part: p }, b: { part: p } } })).toThrow("nothing joins b to a")
            expect(machine({ parts: { a: { part: p } }, joints: [{ from: "a", to: "c", joint: "fixed" }] })).toThrow("joints[0].to")
            expect(machine({ parts: { a: { part: p, at: [0.5, 0, 0] } } })).toThrow("whole sixteenths")
            expect(() => content.api.parts.create("cars:x", { shape: box([0, 0, 0], [4, 4, 4]), mas: 5 })).toThrow("mas")
        })
    })
})
