import { describe, expect, test } from "bun:test"
import { mkdirSync, mkdtempSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import type { ManifestData } from "../../src/terra"
import { Runtime } from "../../src/runtime"
import { Call, Event, Level, MemoryWire, Op } from "../../src/runtime"

/** A mod whose server half is `code`, already bundled. */
function mod(name: string, code: string) {
    const root = mkdtempSync(`${tmpdir()}/terra-runtime-`)
    mkdirSync(`${root}/assets/textures`, { recursive: true })
    writeFileSync(`${root}/assets/textures/brick.png`, "")
    writeFileSync(`${root}/server.js`, code)
    return { name: name, prefix: name.split("/")[1]!, version: "1.0.0", root: root, server: `${root}/server.js`, settings: {}, view: null }
}

describe("Runtime", () => {
    test("loads, declares, then serves windows until stopped", async () => {
        const hello = mod("@t/hello", `
            content.blocks.create("hello:brick", { matter: "granite", texture: "brick.png" })
            game.players.on("join", p => p.tell("Hello, " + p.name))
            console.log("loaded")
        `)
        const manifest: ManifestData = { version: 1, rules: {}, mods: [hello] }
        const memory = MemoryWire({ answer: call => (call === Call["players.list"] ? [] : null) })
        memory.send(Op.step, { now: 10, dt: 0.1, events: [[Event.join, "@ana"]] })
        memory.send(Op.stop, null)

        await Runtime({ manifest: manifest, wire: memory.wire }).run()

        // what the start took (the runtime's, the mod's, sealing) is logged around the mod's own lines
        const timed = (text: unknown) => typeof text === "string" && / in \d+ ms$/.test(text)
        const written = memory.written().filter(f => !(f.op === Op.log && Array.isArray(f.payload) && timed(f.payload[2])))
        expect(memory.written().filter(f => f.op === Op.log).map(f => (f.payload as unknown[])[1])).toEqual(["", "@t/hello", "@t/hello", ""])
        const ops = written.map(f => f.op)
        // the first window says which commands there are, none here: a restarted sidecar's replace its predecessor's
        expect(ops).toEqual([Op.log, Op.content, Op.call, Op.call, Op.call, Op.idle])
        expect(written[0]?.payload).toEqual([Level.info, "@t/hello", "loaded"])
        expect(written[1]?.payload).toMatchObject({ blocks: [{ name: "hello:brick" }] })
        expect(written[3]?.payload).toEqual([Call["player.tell"], "@ana", "Hello, @ana"])
        expect(written[4]?.payload).toEqual([Call["commands.set"], []])
        // and leaves the process as it found it
        expect("content" in globalThis).toBe(false)
    })

    test("a mod that throws while loading stops everything", async () => {
        const broken = mod("@t/broken", `throw new Error("no")`)
        const memory = MemoryWire()
        await expect(Runtime({ manifest: { version: 1, rules: {}, mods: [broken] }, wire: memory.wire }).run())
            .rejects.toMatchObject({ code: "MOD_LOAD_FAILED" })
        expect(memory.written().find(f => f.op === Op.content)).toBeUndefined()
    })
})
