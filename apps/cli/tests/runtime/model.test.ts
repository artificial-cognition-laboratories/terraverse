import { describe, expect, test } from "bun:test"
import { mkdtempSync } from "node:fs"
import { tmpdir } from "node:os"
import type { ManifestMod } from "../../src/terra"
import { Channel } from "../../src/runtime/channel"
import { Running } from "../../src/runtime/running"
import { MemoryWire } from "../../src/runtime/wire"
import { Content } from "../../src/runtime/api/content"
import { model, turned } from "../../src/runtime/api/art/model"
import type { Voxels } from "../../src/runtime/api/art/light"

// Blocks made from shapes (sprint 200): a shape meshed at the world's sixteenths, within its metre.
const grid = (size: [number, number, number], cells: number[], origin: [number, number, number] = [0, 0, 0]): Voxels =>
    ({ grain: 16, size: size, palette: [0x884422, 0x224488], matter: ["wood", "wood"], origin: origin, cells: cells })

describe("a block's model", () => {
    test("a bar of one colour is six quads, merged; two colours split them", () => {
        const one = model.of(grid([3, 1, 1], [1, 1, 1]), "t:bar")
        expect(one.obj.split("\n").filter(l => l.startsWith("f ")).length).toBe(6)
        const two = model.of(grid([3, 1, 1], [1, 2, 1]), "t:bar")
        // the long sides each split in three; the ends stay one
        expect(two.obj.split("\n").filter(l => l.startsWith("f ")).length).toBe(14)
    })

    test("its box is what's filled, the shape's z turned to the node's", () => {
        // a cell at the shape's front (z 15, toward you) is at the node's z 0: nearest whoever placed it
        const m = model.of(grid([2, 1, 1], [0, 1], [4, 0, 15]), "t:dot")
        expect(m.box).toEqual([5, 0, 0, 6, 1, 1])
    })

    test("turned up, a slab lying flat stands against the back; raised, it's at the top", () => {
        // a slab 2 across, 1 high, 3 deep, its back cell (z 0) coloured apart
        const slab = grid([2, 1, 3], [2, 2, 1, 1, 1, 1])
        const up = turned(slab, "up")
        expect(up.size).toEqual([2, 3, 1])
        expect(up.origin).toEqual([0, 0, 0])
        // its back row (z 0) is now its bottom (y 0), against the back
        expect(up.cells.slice(0, 2)).toEqual([2, 2])
        expect(turned(slab, "high").origin).toEqual([0, 15, 0])
    })

    test("a shape reaching out of its metre is refused", () => {
        expect(() => model.of(grid([2, 1, 1], [1, 1], [15, 0, 0]), "t:out")).toThrow(/within its metre/)
    })
})

describe("a block from a shape", () => {
    function setup() {
        const root = mkdtempSync(`${tmpdir()}/terra-model-`)
        const mod: ManifestMod = { name: "@t/stations", prefix: "stations", version: "1.0.0", root: root, server: null, settings: {}, view: null }
        const channel = Channel({ wire: MemoryWire().wire })
        const running = Running({ channel: channel })
        const content = Content({ running: running, channel: channel, art: { kind: "draw", cache: null }, mods: [], pieces: new Map() })
        const oak = content.art.material({ matter: "wood", base: ["#5a3a20", "#8a5d34", "#a8743f"] })
        const box = (at: number[], size: number[]) => content.shape.box({ at: at, size: size, material: oak })
        return { content: content, box: box, loading: <T>(fn: () => T) => running.load(mod, async () => fn()) }
    }

    test("its mesh and colours among the mod's media, its box round it, its icon drawn", async () => {
        const { content, box, loading } = setup()
        await loading(() => content.api.blocks.create("stations:stool", { matter: "wood", share: 0.2, shape: box([8, 4, 8], [12, 8, 12]) }))
        const { blocks, media } = content.seal()
        const stool = blocks[0]!
        expect(stool.mesh).toMatch(/^stations--model-[0-9a-f]+\.obj$/)
        // the box round it, then what it's bumped into: here the same
        expect(stool.box).toEqual({ fixed: [[2, 0, 2, 14, 8, 14], [2, 0, 2, 14, 8, 14]] })
        expect(new Set(stool.tiles).size).toBe(1)
        expect(stool.icon).not.toBeNull()
        expect(media.map(m => m.name)).toContain(stool.mesh!)
    })

    test("a trapdoor's high and open twins, and a gate's open one, each hidden behind the block", async () => {
        const { content, box, loading } = setup()
        await loading(() => {
            content.api.blocks.create("stations:hatch", { matter: "wood", shape: box([8, 1.5, 8], [16, 3, 16]), swings: "flat" })
            content.api.blocks.create("stations:gate", { matter: "wood", shape: box([8, 8, 8], [16, 10, 2]), opens: box([1, 8, 8], [2, 10, 16]), away: true })
        })
        const rows = content.seal().blocks
        expect(rows.map(r => [r.name, r.toggles, r.high, r.twinOf, r.away])).toEqual([
            ["stations:hatch", "stations:hatch__open", "stations:hatch__high", null, false],
            ["stations:hatch__high", "stations:hatch__open", null, "stations:hatch", false],
            ["stations:hatch__open", "stations:hatch", null, "stations:hatch", false],
            ["stations:gate", "stations:gate__open", null, null, true],
            ["stations:gate__open", "stations:gate", null, "stations:gate", false],
        ])
        expect(rows[1]!.box).toEqual({ fixed: [[0, 13, 0, 16, 16, 16], [0, 13, 0, 16, 16, 16]] })   // high: at the top
        expect(rows[2]!.box).toEqual({ fixed: [[0, 0, 13, 16, 16, 16], [0, 0, 13, 16, 16, 16]] })   // open: stood against the back (the node's +z)
        expect(rows[0]!.share).toBeCloseTo(3 / 16)                         // what it fills
    })

    test("a table's bumped into as its top and legs, walked between", async () => {
        const { content, box, loading } = setup()
        await loading(() => content.api.blocks.create("stations:table", {
            matter: "wood", shape: content.shape.union(box([8, 15, 8], [16, 2, 16]), ...[[1, 1], [15, 1], [1, 15], [15, 15]].map(([x, z]) => box([x!, 7, z!], [2, 14, 2]))),
        }))
        const table = content.seal().blocks[0]!
        if (!table.box || !("fixed" in table.box)) throw new Error("a shape block's box is fixed")
        const fixed = table.box.fixed
        expect(fixed[0]).toEqual([0, 0, 0, 16, 16, 16])
        const hits = (p: number[]) => fixed.slice(1).some(b => [0, 1, 2].every(a => p[a]! >= b[a]! && p[a]! < b[a + 3]!))
        expect(hits([8, 4, 8])).toBe(false)     // under it, between its legs: clear
        expect(hits([1, 4, 1])).toBe(true)      // a leg
        expect(hits([8, 15, 8])).toBe(true)     // its top
        expect(fixed.length - 1).toBeLessThanOrEqual(10)
    })

    test("a bed two blocks long: cut into a block each, the one aimed at nearest whoever places it", async () => {
        const { content, box, loading } = setup()
        await loading(() => content.api.blocks.create("stations:bed", { matter: "wood", size: [1, 1, 2], shape: box([8, 3, 16], [16, 6, 32]) }))
        const rows = content.seal().blocks
        expect(rows.map(r => [r.name, r.twinOf, r.piece])).toEqual([
            ["stations:bed", null, null],
            ["stations:bed__0_0_1", "stations:bed", { of: "stations:bed", offset: [0, 0, 1] }],
        ])
        expect(rows[0]!.pieces).toEqual([{ name: "stations:bed__0_0_1", offset: [0, 0, 1] }])
        expect(rows[0]!.share).toBeCloseTo(6 / 16)
        // a block with nothing in it is refused
        const again = setup()
        await expect(again.loading(() => again.content.api.blocks.create("stations:gap", { matter: "wood", size: [2, 1, 1], shape: again.box([4, 3, 8], [8, 6, 16]) })))
            .rejects.toThrow(/has nothing in it/)
    })

    test("a fence: drawn sixteen ways, its arm turned toward each neighbour it joins", async () => {
        const { content, box, loading } = setup()
        await loading(() => {
            content.api.blocks.create("stations:fence", { matter: "wood", shape: box([8, 8, 8], [4, 16, 4]), connects: { to: "fence", side: box([8, 10, 3], [2, 3, 6]) } })
            content.api.blocks.create("stations:gate", { matter: "wood", shape: box([8, 8, 8], [16, 10, 2]), connects: { to: "fence" } })
        })
        const rows = content.seal().blocks
        const fence = rows.filter(r => r.name.startsWith("stations:fence"))
        expect(fence.length).toBe(16)
        expect(fence[0]!.connects!.ways[5]).toBe("stations:fence__c5")
        expect(fence[5]!.twinOf).toBe("stations:fence")
        // the box round each way: +z (bit 0) reaches the node's +z side, +x (bit 1) its +x side, and so on
        const round = (mask: number) => {
            const b = fence[mask]!.box
            if (!b || !("fixed" in b)) throw new Error("a shape block's box is fixed")
            return b.fixed[0]!
        }
        expect(round(0)).toEqual([6, 0, 6, 10, 16, 10])
        expect(round(1)[5]).toBe(16)
        expect(round(2)[3]).toBe(16)
        expect(round(4)[2]).toBe(0)
        expect(round(8)[0]).toBe(0)
        expect(rows.find(r => r.name === "stations:gate")!.connects).toEqual({ to: "fence", ways: [] })
    })

    test("a shape with a texture or box too is refused", async () => {
        const { content, box, loading } = setup()
        await expect(loading(() => content.api.blocks.create("stations:bad", { matter: "wood", shape: box([8, 8, 8], [4, 4, 4]), box: [0, 0, 0, 16, 8, 16] }))).rejects.toThrow(/leave out box/)
    })
})
