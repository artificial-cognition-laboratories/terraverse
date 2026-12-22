import { describe, expect, test } from "bun:test"
import { vox } from "../../src/runtime/api/art/vox"

describe("vox", () => {
    test("a held shape comes back from its .vox as it went in, Y-up kept", () => {
        const size: [number, number, number] = [3, 4, 2]
        const cells = Array.from({ length: 24 }, (_, i) => (i * 7) % 3)
        const shape = { grain: 16 as const, size: size, palette: [0x876f37, 0x2d2d31], matter: ["wood", "steel"], origin: [1, 6, -1] as [number, number, number], cells: cells }
        const bytes = vox.encode(shape)
        expect(new TextDecoder().decode(bytes.subarray(0, 4))).toBe("VOX ")
        expect(vox.decode(bytes, shape.origin)).toEqual(shape)
    })
})
