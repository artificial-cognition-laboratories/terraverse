import { describe, expect, test } from "bun:test"
import { mkdirSync, mkdtempSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import type { ManifestMod } from "../../src/terra"
import { Channel } from "../../src/runtime/channel"
import { Running } from "../../src/runtime/running"
import { MemoryWire } from "../../src/runtime/wire"
import { Content } from "../../src/runtime/api/content"

function setup() {
    const root = mkdtempSync(`${tmpdir()}/terra-blocks-`)
    mkdirSync(`${root}/assets/textures/stone`, { recursive: true })
    writeFileSync(`${root}/assets/textures/brick.png`, "")
    writeFileSync(`${root}/assets/textures/stone/top.png`, "")
    const mod: ManifestMod = { name: "@t/kilns", prefix: "kilns", version: "1.0.0", root: root, server: null, settings: {}, view: null }
    const channel = Channel({ wire: MemoryWire().wire })
    const running = Running({ channel: channel })
    const content = Content({ running: running, channel: channel, art: { kind: "draw", cache: null }, mods: [], pieces: new Map() })
    const loading = <T>(fn: () => T) => running.load(mod, async () => fn())
    return { content: content, loading: loading }
}

describe("blocks", () => {
    test("a block, its faces, and its textures as the mod's media", async () => {
        const { content, loading } = setup()
        await loading(() => content.api.blocks.create("kilns:brick", { matter: "granite", texture: { top: "stone/top.png", sides: "brick.png" } }))
        const table = content.seal()
        expect(table.blocks).toEqual([{
            name: "kilns:brick",
            description: "Brick",
            tiles: ["kilns--stone--top.png", "kilns--brick.png", "kilns--brick.png", "kilns--brick.png", "kilns--brick.png", "kilns--brick.png"],
            matter: "granite",
            share: 1,
            charge: null,
            light: 0,
            box: null,
            solid: true,
            icon: null,
            aura: null, grain: false, swings: false, upper: null, mesh: null, station: null, toggles: null, high: null, away: false, twinOf: null, storage: 0, pieces: [], piece: null, mount: null, connects: null, climbable: false, seat: 0, bed: false, tags: [],
        }])
        expect(table.media.map(m => m.name).sort()).toEqual(["kilns--brick.png", "kilns--stone--top.png"])
    })

    test("a torch: its light, its shape on a floor and a wall, and hung upside down from a ceiling", async () => {
        const { content, loading } = setup()
        await loading(() => content.api.blocks.create("kilns:torch", {
            matter: "wood", texture: "brick.png", icon: "brick.png", light: 13, solid: false,
            box: { floor: [7, 0, 7, 9, 10, 9], wall: [0, 3, 7, 2, 13, 9] },
        }))
        const [torch] = content.seal().blocks
        expect(torch).toMatchObject({
            light: 13, solid: false, icon: "kilns--brick.png",
            box: { floor: [7, 0, 7, 9, 10, 9], wall: [0, 3, 7, 2, 13, 9], ceiling: [7, 6, 7, 9, 16, 9] },
        })
    })

    test("boxes standing as placed, one or a list", async () => {
        const { content, loading } = setup()
        await loading(() => content.api.blocks.create("kilns:slab", { matter: "granite", texture: "brick.png", box: [0, 0, 0, 16, 8, 16] }))
        await loading(() => content.api.blocks.create("kilns:step", { matter: "granite", texture: "brick.png", box: [[0, 0, 0, 16, 8, 16], [0, 8, 8, 16, 16, 16]] }))
        const [slab, step] = content.seal().blocks
        expect(slab?.box).toEqual({ fixed: [[0, 0, 0, 16, 8, 16]] })
        expect(step?.box).toEqual({ fixed: [[0, 0, 0, 16, 8, 16], [0, 8, 8, 16, 16, 16]] })
    })

    test("a door: it swings, two tall, a texture for each half", async () => {
        const { content, loading } = setup()
        await loading(() => content.api.blocks.create("kilns:door", {
            matter: "wood", box: [0, 0, 0, 16, 16, 3], swings: true, height: 2,
            texture: { lower: "brick.png", upper: { top: "stone/top.png", sides: "brick.png" } },
        }))
        const [door] = content.seal().blocks
        expect(door).toMatchObject({
            swings: true, box: { fixed: [[0, 0, 0, 16, 16, 3]] },
            tiles: Array(6).fill("kilns--brick.png"),
            upper: ["kilns--stone--top.png", "kilns--brick.png", "kilns--brick.png", "kilns--brick.png", "kilns--brick.png", "kilns--brick.png"],
        })
    })

    test("doors that can't be", async () => {
        const { content, loading } = setup()
        const bad = (def: object) => loading(() => content.api.blocks.create("kilns:x", { matter: "wood", texture: "brick.png", ...def }))
        await expect(bad({ swings: true })).rejects.toMatchObject({ code: "ARGUMENT_INVALID" })                                     // no box
        await expect(bad({ swings: true, box: { floor: [7, 0, 7, 9, 10, 9], wall: [0, 3, 7, 2, 13, 9] } })).rejects.toMatchObject({ code: "ARGUMENT_INVALID" })
        await expect(bad({ swings: true, grain: true, box: [0, 0, 0, 16, 16, 3] })).rejects.toMatchObject({ code: "ARGUMENT_INVALID" })
        await expect(bad({ height: 2 })).rejects.toMatchObject({ code: "ARGUMENT_INVALID" })                                        // one texture
        await expect(bad({ height: 3, texture: { lower: "brick.png", upper: "brick.png" } })).rejects.toMatchObject({ code: "ARGUMENT_INVALID" })
    })

    test("light and boxes that can't be", async () => {
        const { content, loading } = setup()
        const bad = (def: object) => loading(() => content.api.blocks.create("kilns:x", { matter: "granite", texture: "brick.png", ...def }))
        await expect(bad({ light: 15 })).rejects.toMatchObject({ code: "ARGUMENT_INVALID" })
        await expect(bad({ light: 2.5 })).rejects.toMatchObject({ code: "ARGUMENT_INVALID" })
        await expect(bad({ box: [0, 0, 0, 16, 17, 16] })).rejects.toMatchObject({ code: "ARGUMENT_INVALID" })
        await expect(bad({ box: [8, 0, 0, 4, 16, 16] })).rejects.toMatchObject({ code: "ARGUMENT_INVALID" })
        await expect(bad({ box: { floor: [7, 0, 7, 9, 10, 9] } })).rejects.toMatchObject({ code: "ARGUMENT_INVALID" })
    })

    test("only under the mod's own prefix", async () => {
        const { content, loading } = setup()
        await expect(loading(() => content.api.blocks.create("craft:bench", { matter: "oak", texture: "brick.png" })))
            .rejects.toMatchObject({ code: "NAME_NOT_YOURS" })
    })

    test("a name once", async () => {
        const { content, loading } = setup()
        await loading(() => content.api.blocks.create("kilns:brick", { matter: "granite", texture: "brick.png" }))
        await expect(loading(() => content.api.blocks.create("kilns:brick", { matter: "granite", texture: "brick.png" })))
            .rejects.toMatchObject({ code: "NAME_TAKEN" })
    })

    test("textures that are there", async () => {
        const { content, loading } = setup()
        await expect(loading(() => content.api.blocks.create("kilns:x", { matter: "granite", texture: "nope.png" })))
            .rejects.toMatchObject({ code: "ASSET_MISSING" })
        await expect(loading(() => content.api.blocks.create("kilns:y", { matter: "granite", texture: "../../../etc/passwd" })))
            .rejects.toMatchObject({ code: "ASSET_MISSING" })
    })

    test("only while mods load", async () => {
        const { content, loading } = setup()
        expect(() => content.api.blocks.create("kilns:brick", { matter: "granite", texture: "brick.png" }))
            .toThrow(expect.objectContaining({ code: "CONTENT_SEALED" }))
        content.seal()
        await expect(loading(() => content.api.blocks.create("kilns:late", { matter: "granite", texture: "brick.png" })))
            .rejects.toMatchObject({ code: "CONTENT_SEALED" })
    })
})
