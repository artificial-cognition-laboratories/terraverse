import { describe, expect, test } from "bun:test"
import { mkdtempSync } from "node:fs"
import { tmpdir } from "node:os"
import type { ManifestMod } from "../../src/terra"
import { outfits, wardrobe } from "../../src/terra/art/dressed"
import { Channel } from "../../src/runtime/channel"
import { Running } from "../../src/runtime/running"
import { MemoryWire } from "../../src/runtime/wire"
import { Content } from "../../src/runtime/api/content"
import { FIGURE } from "../../src/runtime/api/content/fitted"

function setup() {
    const mod: ManifestMod = { name: "@t/bench", prefix: "bench", version: "1.0.0", root: mkdtempSync(`${tmpdir()}/terra-fitted-`), server: null, settings: {}, view: null }
    const channel = Channel({ wire: MemoryWire().wire })
    const running = Running({ channel: channel })
    const content = Content({ running: running, channel: channel, art: { kind: "draw", cache: null }, mods: [], pieces: new Map() })
    const steel = content.art.material({ matter: "steel", base: ["#444", "#888"] })
    const box = (x: number, y: number, z: number) => content.shape.box({ at: [x, y, z], size: [1, 1, 1], material: steel })
    return { content: content, box: box, load: <T>(fn: () => T) => running.load(mod, async () => fn()) }
}

describe("what's worn", () => {
    test("each piece is sent in its bone's frame, at 32 cells a metre, and the item is all of them on a body", async () => {
        const { content, box, load } = setup()
        await load(() => content.api.items.create("bench:boots", { wear: "feet", fitted: { shin: box(1, -5, 0) } }))
        const boots = content.seal().items[0]!
        expect(boots.wear).toBe(4)
        expect(boots.fitted).toHaveLength(1)
        expect(FIGURE[boots.fitted[0]!.bone]!.id).toBe("shin")
        expect(boots.fitted[0]!.at).toEqual([0.5, -5.5, -0.5])
        expect(boots.fitted[0]!.voxels).toMatchObject({ grain: 32, size: [2, 2, 2] })
        // both boots, side by side: a cell, a gap of one, a cell
        expect(boots.voxels!.grain).toBe(32)
        expect(boots.voxels!.origin[0]).toBeCloseTo(-boots.voxels!.size[0] * 16 / boots.voxels!.grain / 2)
        expect(boots.voxels!.size[0] * 16 / boots.voxels!.grain).toBeLessThanOrEqual(4)
    })

    test("its lining is the body's colour under it, but never a face's", async () => {
        const { content, box, load } = setup()
        const linen = content.art.material({ matter: "wool", base: ["#111111", "#203040", "#ffffff"] })
        await load(() => {
            content.api.items.create("bench:hood", { wear: "head", under: linen, fitted: { head: box(0, 9, 0), chest: box(0, 9, 0) } })
            content.api.items.create("bench:bare", { wear: "feet", fitted: { shin: box(0, 0, 0) } })
        })
        const [hood, bare] = content.seal().items
        expect(hood!.fitted.map(p => p.under)).toEqual([null, 0x203040])
        expect(bare!.fitted[0]!.under).toBeNull()
        await expect(setup().load(() => content.api.items.create("bench:x", { under: linen }))).rejects.toBeDefined()
    })

    test("a bone there isn't, no slot, and no pieces are refused, each saying why", async () => {
        const { content, box, load } = setup()
        const refused = (def: object, why: string) => expect(load(() => content.api.items.create("bench:x", def))).rejects.toMatchObject({ code: "ARGUMENT_INVALID", message: expect.stringContaining(why) })
        await refused({ wear: "legs", fitted: { knee: box(0, 0, 0) } }, "no bone knee")
        await refused({ fitted: { shin: box(0, 0, 0) } }, "which slot")
        await refused({ wear: "legs", fitted: {} }, "a shape for each bone")
        await refused({ wear: "neck", fitted: { chest: box(0, 0, 0) } }, "wear is one of")
    })

    test("pictured on a figure each, one item to a slot", async () => {
        const { content, box, load } = setup()
        await load(() => {
            content.api.items.create("bench:a", { wear: "head", fitted: { head: box(0, 9, 0) } })
            content.api.items.create("bench:b", { wear: "head", fitted: { head: box(0, 9, 0) } })
            content.api.items.create("bench:ring", { wear: "hands", shape: box(8, 8, 0) })
        })
        const suits = outfits(content.seal().items)
        expect(suits.map(s => s.length)).toEqual([1, 1])
        expect(wardrobe(suits).width).toBeGreaterThan(0)
    })
})
