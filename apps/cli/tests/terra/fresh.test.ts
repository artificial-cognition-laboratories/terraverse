import { describe, expect, test } from "bun:test"
import { mkdirSync, mkdtempSync, readFileSync, rmSync, statSync, utimesSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { Terra, type PrepareInput } from "../../src/terra"
import { BakeKey } from "../../src/terra/engine/baked"
import { Digests, Key } from "../../src/terra/inputs"
import { noEngine, serverFixture } from "../fixtures"

/** The fixture with a baker that says what each bake was asked for, and an engine whose drawing can change. */
function watched() {
    const { root } = serverFixture()
    const engine = { drawing: "one" }
    const contents: string[] = []
    const baker = { key: () => engine.drawing, bake: async (folder: string, content: string) => (contents.push(content), noEngine.bake(folder)) }
    // a terra each time, as each run of it is
    const prepare = (e: PrepareInput = {}) => Terra({ exec: process.execPath, baker: baker }).projects.server(root).prepare(e)
    return { root: root, engine: engine, contents: contents, prepare: prepare }
}
const edit = (path: string, change: (text: string) => string) => writeFileSync(path, change(readFileSync(path, "utf8")))

describe("a server prepared before", () => {
    test("is left as it is, whole, when nothing changed", async () => {
        const { root, contents, prepare } = watched()
        const first = await prepare()
        const written = statSync(`${root}/.terra/manifest.json`).mtimeMs
        const again = await prepare()
        expect([first.made, again.made]).toEqual([true, false])
        expect(again.manifest).toEqual(first.manifest)
        expect(again.config).toEqual(first.config)
        expect(statSync(`${root}/.terra/manifest.json`).mtimeMs).toBe(written)
        expect(contents.length).toBe(1)
    })

    test("is left when a file is saved with nothing changed in it", async () => {
        const { root, prepare } = watched()
        await prepare()
        utimesSync(`${root}/mods/greeter/server/main.ts`, new Date(), new Date())
        expect((await prepare()).made).toBe(false)
    })

    test("is made again when a mod's code changes, declaring the same content to the bake", async () => {
        const { root, contents, prepare } = watched()
        await prepare()
        edit(`${root}/mods/greeter/server/main.ts`, t => `${t}\nexport const another = 1\n`)
        expect((await prepare()).made).toBe(true)
        expect(contents.length).toBe(2)
        expect(contents[1]).toBe(contents[0]!)
    })

    test("is made again when a file is added to a mod, the server's config changes, or the engine draws differently", async () => {
        const { root, engine, prepare } = watched()
        await prepare()
        mkdirSync(`${root}/mods/hello/assets/save`, { recursive: true })
        writeFileSync(`${root}/mods/hello/assets/save/new.txt`, "new")
        expect((await prepare()).made).toBe(true)
        edit(`${root}/server.config.ts`, t => `${t}\n// changed\n`)
        expect((await prepare()).made).toBe(true)
        engine.drawing = "two"
        expect((await prepare()).made).toBe(true)
        expect((await prepare()).made).toBe(false)
    })

    test("is made again when something it made is gone, or it's asked for", async () => {
        const { root, prepare } = watched()
        await prepare()
        rmSync(`${root}/.terra/assets`, { recursive: true })
        expect((await prepare()).made).toBe(true)
        expect((await prepare({ again: "bake" })).made).toBe(true)
    })

    test("a prepare that failed, or skipped the assets, isn't taken for a whole one", async () => {
        const { root, prepare } = watched()
        await prepare()
        const main = `${root}/mods/greeter/server/main.ts`
        const good = readFileSync(main, "utf8")
        writeFileSync(main, "this isn't code")
        await expect(prepare()).rejects.toMatchObject({ code: "BUILD_FAILED" })
        writeFileSync(main, good)
        expect((await prepare({ assets: "skip" })).made).toBe(true)
        expect((await prepare()).made).toBe(true)
        expect((await prepare()).made).toBe(false)
    })
})

describe("keys", () => {
    const folder = () => mkdtempSync(join(tmpdir(), "terra-keys-"))

    test("a file is told by its bytes, and read again once it changes", () => {
        const at = join(folder(), "a")
        const digests = Digests({})
        writeFileSync(at, "one")
        const one = digests.file(at)
        expect(digests.file(at)).toBe(one)
        writeFileSync(at, "two")
        expect(digests.file(at)).not.toBe(one)
        rmSync(at)
        expect(digests.file(at)).toBe("missing")
    })

    test("parts beside each other never run together", () => {
        const key = (...parts: [string, string][]) => {
            const k = Key({ digests: Digests({}) })
            for (const [name, text] of parts) k.value(name, text)
            return k.end()
        }
        expect(key(["a", "bc"], ["d", ""])).not.toBe(key(["a", "b"], ["cd", ""]))
    })

    test("an engine is told by what its drawing's built from, when it says; by its whole self when it doesn't", () => {
        const share = folder()
        const engine = join(share, "engine")
        const of = () => BakeKey({ engine: engine, share: share, digests: Digests({}) }).of("content")
        writeFileSync(engine, "linked once")
        const whole = of()
        writeFileSync(engine, "linked twice")
        expect(of()).not.toBe(whole)
        writeFileSync(`${engine}.bake`, "drawing")
        const said = of()
        writeFileSync(engine, "linked again")
        expect(of()).toBe(said)
        writeFileSync(`${engine}.bake`, "drawing otherwise")
        expect(of()).not.toBe(said)
    })
})
