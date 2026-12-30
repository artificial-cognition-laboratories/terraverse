import { describe, expect, test } from "bun:test"
import { mkdtempSync } from "node:fs"
import { tmpdir } from "node:os"
import type { ManifestMod } from "../../src/terra"
import { Channel } from "../../src/runtime/channel"
import { Running } from "../../src/runtime/running"
import { MemoryWire } from "../../src/runtime/wire"
import { Content } from "../../src/runtime/api/content"

// Recipes (sprint 200): what's made in the crafting grid, as the engine's craft definitions are sent them.
function setup() {
    const mod: ManifestMod = { name: "@t/stations", prefix: "stations", version: "1.0.0", root: mkdtempSync(`${tmpdir()}/terra-recipes-`), server: null, settings: {}, view: null }
    const channel = Channel({ wire: MemoryWire().wire })
    const running = Running({ channel: channel })
    const content = Content({ running: running, channel: channel, art: { kind: "draw", cache: null }, mods: [], pieces: new Map() })
    return { content: content, loading: <T>(fn: () => T) => running.load(mod, async () => fn()) }
}

describe("recipes", () => {
    test("a pattern, row by row with its empty slots, and a shapeless one", async () => {
        const { content, loading } = setup()
        await loading(() => {
            content.api.recipes.create({ makes: "stations:workbench", pattern: ["pp", "pp"], key: { p: "core:oak_planks" } })
            content.api.recipes.create({ makes: { name: "core:torch" }, count: 4, pattern: ["c", "s"], key: { c: "core:coal_lump", s: "core:stick" } })
            content.api.recipes.create({ makes: "core:oak_planks", count: 4, from: ["core:oak_log"] })
            content.api.recipes.create({ makes: "stations:door", pattern: ["pp ", "pp ", "pp "], key: { p: "core:oak_planks" } })
        })
        expect(content.seal().recipes).toEqual([
            { output: "stations:workbench", width: 2, items: ["core:oak_planks", "core:oak_planks", "core:oak_planks", "core:oak_planks"], shapeless: false, tools: [] },
            { output: "core:torch 4", width: 1, items: ["core:coal_lump", "core:stick"], shapeless: false, tools: [] },
            { output: "core:oak_planks 4", width: 0, items: ["core:oak_log"], shapeless: true, tools: [] },
            { output: "stations:door", width: 3, items: ["core:oak_planks", "core:oak_planks", "", "core:oak_planks", "core:oak_planks", "", "core:oak_planks", "core:oak_planks", ""], shapeless: false, tools: [] },
        ])
    })

    test("a tool it's made with goes in the grid, and is said to be kept", async () => {
        const { content, loading } = setup()
        await loading(() => content.api.recipes.create({ makes: "core:gravel", from: ["materials:cobble"], with: ["tag:hammer"] }))
        expect(content.seal().recipes).toEqual([
            { output: "core:gravel", width: 0, items: ["materials:cobble", "group:hammer"], shapeless: true, tools: ["group:hammer"] },
        ])
    })

    test("what isn't a recipe says why", async () => {
        const { content, loading } = setup()
        const refused = (def: unknown) => expect(loading(() => content.api.recipes.create(def as never))).rejects.toThrow()
        await refused({ makes: "stations:x", pattern: ["pp", "p"], key: { p: "core:stone" } })        // rows unequal
        await refused({ makes: "stations:x", pattern: ["pppp"], key: { p: "core:stone" } })           // too wide
        await refused({ makes: "stations:x", pattern: ["pq"], key: { p: "core:stone" } })             // q unsaid
        await refused({ makes: "stations:x", from: ["core:stone"], pattern: ["p"], key: {} })         // both
        await refused({ makes: "stations:x", count: 0, from: ["core:stone"] })
        await refused({ makes: "stations:x", pattern: ["p"], key: { p: "core:stone" }, with: ["tag:saw"] }) // a tool with a pattern
        await refused({ makes: "Stone", from: ["core:stone"] })
    })

    test("a tag stands for any thing with it; kilns and furnaces fire things, burning fuel", async () => {
        const { content, loading } = setup()
        await loading(() => {
            content.api.recipes.create({ makes: "core:stick", count: 4, pattern: ["p", "p"], key: { p: "tag:planks" } })
            content.api.recipes.fire({ from: "stations:clay_pot", makes: "stations:pot", seconds: 20, at: "kiln" })
            content.api.recipes.fire({ from: "tag:iron_ore", makes: "stations:iron_ingot", count: 2, seconds: 30, at: "furnace" })
            content.api.recipes.fuel({ from: "tag:log", seconds: 40 })
        })
        const sealed = content.seal()
        expect(sealed.recipes[0]!.items).toEqual(["group:planks", "group:planks"])
        expect(sealed.firings).toEqual([
            { at: "kiln", from: "stations:clay_pot", output: "stations:pot", seconds: 20 },
            { at: "furnace", from: "group:iron_ore", output: "stations:iron_ingot 2", seconds: 30 },
        ])
        expect(sealed.fuels).toEqual([{ from: "group:log", seconds: 40 }])
    })

    test("what isn't a firing says why", async () => {
        const { content, loading } = setup()
        const refused = (fn: () => void) => expect(loading(fn)).rejects.toThrow()
        await refused(() => content.api.recipes.fire({ from: "core:clay", makes: "tag:pot", seconds: 5, at: "kiln" } as never))  // makes a tag
        await refused(() => content.api.recipes.fire({ from: "core:clay", makes: "core:brick", seconds: 5, at: "oven" } as never)) // no such oven
        await refused(() => content.api.recipes.fire({ from: "core:clay", makes: "core:brick", seconds: 0, at: "kiln" }))
        await refused(() => content.api.recipes.fuel({ from: "core:coal", seconds: -1 }))
    })
})
