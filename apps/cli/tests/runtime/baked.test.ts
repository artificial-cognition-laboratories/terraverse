import { describe, expect, test } from "bun:test"
import { existsSync, mkdtempSync, readFileSync, readdirSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import type { ManifestMod } from "../../src/terra"
import { Channel } from "../../src/runtime/channel"
import { Running } from "../../src/runtime/running"
import { MemoryWire } from "../../src/runtime/wire"
import { Content, type ArtSource } from "../../src/runtime/api/content"
import { ART_VERSION } from "../../src/runtime/api/art/store"

/** A mod's load, with art from `art`, into `root` (its built folder). */
async function load(root: string, art: ArtSource, declare: (c: ReturnType<typeof Content>) => void) {
    const mod: ManifestMod = { name: "@t/tools", prefix: "tools", version: "1.0.0", root: root, server: null, settings: {}, view: null }
    const channel = Channel({ wire: MemoryWire().wire })
    const running = Running({ channel: channel })
    const content = Content({ running: running, channel: channel, art: art, mods: [], pieces: new Map() })
    await running.load(mod, async () => declare(content))
    return content.seal()
}

/** The tools mod's pickaxe, as a mod writes it, its head's colour given; and a block of its oak. */
function tools(head = "#a86e34") {
    return (c: ReturnType<typeof Content>) => {
        const oak = c.art.material({ matter: "wood", base: ["#5a3a20", "#8a5d34", "#a8743f", "#c0905a", "#d0a46c"], pattern: { grain: { along: "y", scale: 2.5, wobble: 0.4 } } })
        const bronze = c.art.material({ matter: "bronze", base: ["#4a2a14", "#7a4c22", head, "#cf9a52", "#ecc887"], metal: 0.9, rough: 0.35, pattern: { blotch: 0.3 } })
        const pick = c.shape.union(
            c.shape.capsule({ from: [3.5, 1], to: [10.6, 10.8], r: 0.85, material: oak }),
            c.shape.arc({ at: [5.7, 4.4], radius: 8, r: 1.35, from: 108, to: -10, taper: 0.75, depth: 0.8, material: bronze }),
        )
        c.api.items.create("tools:pickaxe", { shape: pick, form: "pickaxe" })
        c.api.blocks.create("tools:planks", { matter: "wood", texture: c.art.surface(oak) })
    }
}

const bytesOf = (table: Awaited<ReturnType<typeof load>>) => table.media.map(m => [m.name, readFileSync(m.path)] as const)

describe("baked art", () => {
    test("a boot finds what the bake drew, byte for byte, and draws nothing", async () => {
        const root = mkdtempSync(`${tmpdir()}/terra-baked-`)
        const drawn = await load(root, { kind: "draw", cache: null }, tools())
        expect(existsSync(join(root, "art/baked.json"))).toBe(true)
        const started = performance.now()
        const booted = await load(root, { kind: "baked" }, tools())
        expect(booted.items).toEqual(drawn.items)
        expect(booted.blocks).toEqual(drawn.blocks)
        expect(bytesOf(booted)).toEqual(bytesOf(drawn))
        // (looked up: a pickaxe's icon traced is ~100 ms; its lookup is nothing)
        expect(performance.now() - started).toBeLessThan(50)
    })

    test("art the bake didn't draw fails the boot, saying to prepare again", async () => {
        const root = mkdtempSync(`${tmpdir()}/terra-baked-`)
        await load(root, { kind: "draw", cache: null }, tools())
        await expect(load(root, { kind: "baked" }, tools("#b07038"))).rejects.toMatchObject({ code: "ART_NOT_BAKED" })
        const bare = mkdtempSync(`${tmpdir()}/terra-baked-`)
        await expect(load(bare, { kind: "baked" }, tools())).rejects.toMatchObject({ code: "ART_NOT_BAKED" })
    })

    test("a bake takes what an earlier one drew, draws only what changed, and lets go of the rest", async () => {
        const cache = mkdtempSync(`${tmpdir()}/terra-art-cache-`)
        await load(mkdtempSync(`${tmpdir()}/terra-baked-`), { kind: "draw", cache: cache }, tools())
        const first = new Set(readdirSync(cache))
        expect(first.size).toBe(3) // the icon, the held shape, the planks' face
        await load(mkdtempSync(`${tmpdir()}/terra-baked-`), { kind: "draw", cache: cache }, tools("#b07038"))
        const second = new Set(readdirSync(cache))
        // the oak's face is the same art; the pickaxe, its head another colour, is drawn again
        expect([...second].filter(f => first.has(f))).toHaveLength(1)
        expect(second.size).toBe(3)
    })

    test(`what art version ${ART_VERSION} draws is pinned`, async () => {
        const root = mkdtempSync(`${tmpdir()}/terra-baked-`)
        const table = await load(root, { kind: "draw", cache: null }, tools())
        const hash = new Bun.CryptoHasher("sha256")
        for (const [name, bytes] of bytesOf(table)) hash.update(name).update(bytes)
        // (the drawing alone: a sixteenth's grain is as it was before there were grains)
        const { grain, hold, ...drawn } = table.items[0]!.voxels!
        expect(grain).toBe(16)
        expect(hold).toBeNull()
        hash.update(JSON.stringify(drawn))
        // Changed? Art draws differently now: a bake would hand out pictures and held shapes keyed as the old
        // ones. Bump ART_VERSION (runtime/api/art/store.ts), so every bake draws again, then pin this anew.
        expect({ version: ART_VERSION, drawn: hash.digest("hex").slice(0, 16) }).toEqual({ version: 3, drawn: "d1fe6f05f1349766" })
    })
})
