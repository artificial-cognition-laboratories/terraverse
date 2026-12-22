import { describe, expect, test } from "bun:test"
import { mkdirSync, mkdtempSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import type { ManifestMod } from "../../src/terra"
import { Media } from "../../src/runtime/api/content/media"

function setup(files: string[]) {
    const root = mkdtempSync(`${tmpdir()}/terra-sounds-`)
    mkdirSync(`${root}/assets/sounds`, { recursive: true })
    for (const f of files) writeFileSync(`${root}/assets/sounds/${f}`, "")
    const mod: ManifestMod = { name: "@t/arms", prefix: "arms", version: "1.0.0", root: root, server: null, settings: {}, view: null }
    const media = Media({})
    media.sounds(mod)
    return media
}

describe("sounds", () => {
    test("one file is a sound, by its group", () => {
        expect(setup(["door.ogg"]).sound("arms:door")).toBe("arms--sounds--door")
    })

    test("numbered takes are one sound, the client picking among them", () => {
        expect(setup(["pistol.1.ogg", "pistol.2.ogg"]).sound("arms:pistol")).toBe("arms--sounds--pistol")
    })

    test("a sound that isn't there is refused", () => {
        const media = setup(["pistol.1.ogg"])
        expect(() => media.sound("arms:rifle")).toThrow(expect.objectContaining({ code: "ASSET_MISSING" }))
        expect(() => media.sound("pistol")).toThrow(expect.objectContaining({ code: "ASSET_MISSING" }))
    })
})
