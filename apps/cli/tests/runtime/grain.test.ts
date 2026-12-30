import { describe, expect, test } from "bun:test"
import { mkdtempSync } from "node:fs"
import { tmpdir } from "node:os"
import type { ManifestMod } from "../../src/terra"
import { Channel } from "../../src/runtime/channel"
import { Running } from "../../src/runtime/running"
import { MemoryWire } from "../../src/runtime/wire"
import { Content } from "../../src/runtime/api/content"

// a steel bar 4 × 2 × 2 sixteenths, held at `grain`
async function bar(grain?: unknown, hold?: unknown) {
    const mod: ManifestMod = { name: "@t/arms", prefix: "arms", version: "1.0.0", root: mkdtempSync(`${tmpdir()}/terra-grain-`), server: null, settings: {}, view: null }
    const channel = Channel({ wire: MemoryWire().wire })
    const running = Running({ channel: channel })
    const content = Content({ running: running, channel: channel, art: { kind: "draw", cache: null }, mods: [], pieces: new Map() })
    await running.load(mod, async () => {
        const steel = content.art.material({ matter: "steel", base: ["#2b2d31", "#4d5056"] })
        content.api.items.create("arms:bar", { shape: content.shape.box({ at: [8, 8], size: [4, 2, 2], material: steel }), ...(grain === undefined ? {} : { grain: grain }), ...(hold === undefined ? {} : { hold: hold }) })
    })
    return content.seal().items[0]!.voxels!
}

describe("grain", () => {
    test("a held thing is sixteenths unless it's drawn finer", async () => {
        const v = await bar()
        expect(v.grain).toBe(16)
        expect(v.size).toEqual([4, 2, 2])
    })

    test("at 32 a metre it's twice the cells on a side, the same size and place", async () => {
        const coarse = await bar(), fine = await bar(32)
        expect(fine.grain).toBe(32)
        expect(fine.size).toEqual([8, 4, 4])
        expect(fine.origin).toEqual(coarse.origin)
    })

    test("another grain is refused", async () => {
        await expect(bar(24)).rejects.toMatchObject({ code: "ARGUMENT_INVALID" })
    })

    test("where it's held is in its cells: a grip given in sixteenths, through the middle of its depth", async () => {
        const v = await bar(32, { carry: "pistol", grip: [7, 8], support: [9.5, 8.5] })
        // the bar spans x 6..10, y 7..9 in sixteenths, 2 deep: two cells a sixteenth
        expect(v.hold).toEqual({ carry: "pistol", grip: [2, 2, 2], support: [7, 3, 2], sight: null })
        await expect(bar(32, { carry: "pistol", grip: [20, 8] })).rejects.toMatchObject({ code: "ARGUMENT_INVALID" })
        await expect(bar(32, { carry: "sling", grip: [7, 8] })).rejects.toMatchObject({ code: "ARGUMENT_INVALID" })
    })
})
