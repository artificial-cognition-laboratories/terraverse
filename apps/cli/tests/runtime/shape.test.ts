import { describe, expect, test } from "bun:test"
import { mkdtempSync, readFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { png, raster } from "../../src/image"
import type { ManifestMod } from "../../src/terra"
import { Channel } from "../../src/runtime/channel"
import { Running } from "../../src/runtime/running"
import { MemoryWire } from "../../src/runtime/wire"
import { Content } from "../../src/runtime/api/content"
import { Materials } from "../../src/runtime/api/art/material"
import { Shapes } from "../../src/runtime/api/shape"

function setup() {
    const root = mkdtempSync(`${tmpdir()}/terra-shape-`)
    const mod: ManifestMod = { name: "@t/tools", prefix: "tools", version: "1.0.0", root: root, server: null, settings: {}, view: null }
    const channel = Channel({ wire: MemoryWire().wire })
    const running = Running({ channel: channel })
    const content = Content({ running: running, channel: channel, art: { kind: "draw", cache: null }, mods: [], pieces: new Map() })
    const loading = <T>(fn: () => T) => running.load(mod, async () => fn())
    return { content: content, loading: loading }
}

/** The tools mod's pickaxe, as a mod writes it. */
function pickaxe(art: ReturnType<typeof setup>["content"]["art"], shape: ReturnType<typeof setup>["content"]["shape"]) {
    const oak = art.material({ matter: "wood", base: ["#5a3a20", "#8a5d34", "#a8743f", "#c0905a", "#d0a46c"], pattern: { grain: { along: "y", scale: 2.5, wobble: 0.4 } } })
    const bronze = art.material({ matter: "bronze", base: ["#4a2a14", "#7a4c22", "#a86e34", "#cf9a52", "#ecc887"], metal: 0.9, rough: 0.35, pattern: { blotch: 0.3 } })
    return shape.union(
        shape.capsule({ from: [3.5, 1], to: [10.6, 10.8], r: 0.85, material: oak }),
        shape.arc({ at: [5.7, 4.4], radius: 8, r: 1.35, from: 108, to: -10, taper: 0.75, depth: 0.8, material: bronze }),
    )
}

describe("shape", () => {
    const materials = Materials({})
    const shapes = Shapes({ materials: materials })
    const stone = materials.create({ matter: "silica", base: ["#555", "#999"] })

    test("a box is inside where it is, outside where it isn't, and bounded", () => {
        const n = shapes.of(shapes.api.box({ at: [8, 8], size: [4, 2, 2], material: stone }), "test")
        expect(n.sdf([8, 8, 0]).d).toBeCloseTo(-1)
        expect(n.sdf([12, 8, 0]).d).toBeCloseTo(2)
        expect(n.bounds).toEqual({ lo: [6, 7, -1], hi: [10, 9, 1] })
    })

    test("a union of many says what asking each in turn would, the first given where two are as near", () => {
        let seed = 7
        const random = () => (seed = (seed * 16807) % 2147483647) / 2147483647
        // (on a half-sixteenth grid, so plenty lie against each other)
        const snap = (lo: number, hi: number) => Math.round((lo + random() * (hi - lo)) * 2) / 2
        const boxes = Array.from({ length: 60 }, (_, i) => shapes.of(shapes.api.box({
            at: [snap(0, 12), snap(0, 12), snap(-4, 4)], size: [snap(1, 4), snap(1, 4), snap(1, 4)],
            material: materials.create({ matter: "silica", base: ["#555", "#999"], fleck: i / 60 }),
        }), "test"))
        const all = shapes.of(shapes.api.union(...boxes.map(b => shapes.handle(b))), "test")
        for (let i = 0; i < 2000; i++) {
            const p = [snap(-3, 15), snap(-3, 15), snap(-7, 7)] as const
            const each = boxes.map(b => b.sdf(p)).reduce((best, h) => (h.d < best.d ? h : best))
            const h = all.sdf(p)
            expect(h.d).toBe(each.d)
            expect(h.mat).toBe(each.mat)
        }
    })

    test("turned as a whole, its bounds turn with it", () => {
        const n = shapes.of(shapes.api.box({ at: [8, 8], size: [8, 2, 2], material: stone }).turn(90), "test")
        expect(n.sdf([8, 11, 0]).d).toBeLessThan(0)       // its length now runs up and down
        expect(n.sdf([11, 8, 0]).d).toBeGreaterThan(0)
        expect(n.bounds.lo[1]).toBeCloseTo(4)
        expect(n.bounds.hi[1]).toBeCloseTo(12)
    })

    test("a prism is solid inside its outline, either way round", () => {
        const square: [number, number][] = [[0, 0], [4, 0], [4, 4], [0, 4]]
        for (const points of [square, [...square].reverse()]) {
            const n = shapes.of(shapes.api.prism({ points: points, depth: 2, material: stone }), "test")
            expect(n.sdf([2, 2, 0]).d).toBeLessThan(0)
            expect(n.sdf([6, 2, 0]).d).toBeCloseTo(2)
        }
    })

    test("a cut takes away, an and keeps only the overlap", () => {
        const a = shapes.api.box({ at: [8, 8], size: [8, 8, 8], material: stone })
        const hole = shapes.api.sphere({ at: [8, 8], r: 2, material: stone })
        expect(shapes.of(a.cut(hole), "t").sdf([8, 8, 0]).d).toBeGreaterThan(0)
        expect(shapes.of(a.and(hole), "t").sdf([11, 8, 0]).d).toBeGreaterThan(0)
    })

    test("a bad shape says which and where", () => {
        expect(() => shapes.api.box({ at: [0, 0], size: [0, 1, 1], material: stone })).toThrow(expect.objectContaining({ code: "SHAPE_INVALID", message: expect.stringContaining("box.size") }))
        expect(() => shapes.api.box({ at: [0, 0], size: [1, 1, 1] })).toThrow(expect.objectContaining({ code: "SHAPE_INVALID", message: expect.stringContaining("material") }))
        expect(() => shapes.api.capsule({ from: [1, 1], to: [1, 1], r: 1, material: stone })).toThrow(expect.objectContaining({ code: "SHAPE_INVALID" }))
        expect(() => shapes.api.prism({ points: [[0, 0], [1, 1]], depth: 1, material: stone })).toThrow(expect.objectContaining({ message: expect.stringContaining("3 or more") }))
        expect(() => shapes.api.sphere({ at: [0, 0], r: 1, material: stone, colour: "red" })).toThrow(expect.objectContaining({ message: expect.stringContaining("has no colour") }))
        expect(() => shapes.api.union(Object.freeze({}))).toThrow(expect.objectContaining({ code: "SHAPE_INVALID" }))
    })

    test("a bad material says where", () => {
        expect(() => materials.create({ matter: "wood", base: [] })).toThrow(expect.objectContaining({ code: "ART_INVALID", message: expect.stringContaining("base") }))
        expect(() => materials.create({ matter: "wood", base: ["#123"], pattern: { grain: { along: "w" } } })).toThrow(expect.objectContaining({ message: expect.stringContaining("pattern.grain.along") }))
        expect(() => materials.create({ base: ["#123"] })).toThrow(expect.objectContaining({ message: expect.stringContaining("matter") }))
    })
})

describe("an item from its shape", () => {
    test("a form makes it a tool of that form, and only forms there are", async () => {
        const { content, loading } = setup()
        await loading(() => {
            content.api.items.create("tools:iron_pickaxe", { shape: pickaxe(content.art, content.shape), form: "pickaxe" })
            expect(() => content.api.items.create("tools:spoon", { shape: pickaxe(content.art, content.shape), form: "spoon" })).toThrow(expect.objectContaining({ code: "ARGUMENT_INVALID", message: expect.stringContaining("form") }))
            expect(() => content.api.items.create("tools:held", { shape: pickaxe(content.art, content.shape), form: "axe", tool: false })).toThrow(expect.objectContaining({ code: "ARGUMENT_INVALID" }))
        })
        expect(content.seal().items).toMatchObject([{ name: "tools:iron_pickaxe", tool: true, form: "pickaxe" }])
    })

    test("a form's of a material it could be made of, and none other", async () => {
        const { content, loading } = setup()
        const refused = (def: object, why: string) =>
            expect(() => content.api.items.create("tools:odd", { shape: pickaxe(content.art, content.shape), ...def })).toThrow(expect.objectContaining({ code: "ARGUMENT_INVALID", message: expect.stringContaining(why) }))
        await loading(() => {
            content.api.items.create("tools:bronze_pickaxe", { shape: pickaxe(content.art, content.shape), form: "pickaxe", of: "bronze" })
            refused({ form: "pickaxe", of: "obsidian" }, "can't be made of obsidian")
            refused({ form: "pickaxe", of: "cheese" }, "no material")
            refused({ of: "bronze" }, "it's neither")
            refused({ armour: "mail", of: "iron" }, "which slot")
            refused({ armour: "mail", wear: "head" }, "say what it's of")
            refused({ armour: "mail", wear: "head", of: "linen" }, "can't be made of linen")
            refused({ armour: "barrel", wear: "head", of: "iron" }, "armour is how it's made")
        })
        expect(content.seal().items).toMatchObject([{ name: "tools:bronze_pickaxe", form: "pickaxe", of: "bronze" }])
    })

    test("content.materials says what there is and what a form takes, and art.of how it looks", () => {
        const { content } = setup()
        const ids = (form: string) => content.api.materials.for(form).map(m => m.id)
        expect(content.api.materials.get("bronze")).toMatchObject({ name: "Bronze", group: "metal" })
        expect(ids("axe")).toContain("obsidian")
        expect(ids("saw")).toContain("flint")
        expect(ids("saw")).not.toContain("stone")
        expect(ids("plate")).toContain("gold")
        expect(ids("plate")).not.toContain("diamond")
        expect(ids("scale")).toContain("diamond")
        expect(() => content.api.materials.for("spoon")).toThrow(expect.objectContaining({ code: "ARGUMENT_INVALID" }))
        for (const m of content.api.materials.list()) expect(content.art.of(m.id)).toBeDefined()
        expect(() => content.art.of("iron", { base: [] })).toThrow(expect.objectContaining({ code: "ART_INVALID" }))
        expect(() => content.art.of("cheese")).toThrow(expect.objectContaining({ code: "ARGUMENT_INVALID" }))
    })

    test("arms: a gun is a tool with its numbers checked, a grenade isn't, and an item is one kind of arms", async () => {
        const { content, loading } = setup()
        const shot = { speed: 360, grams: 8, mm: 9 }
        await loading(() => {
            content.api.items.create("tools:pistol", { shape: pickaxe(content.art, content.shape), gun: { round: "tools:round", ...shot, rate: 4, magazine: 15, reload: 1.8, kg: 0.9 } })
            content.api.items.create("tools:grenade", { shape: pickaxe(content.art, content.shape), grenade: { fuse: 4, joules: 7.5e5, throw: 14, fragments: 300, fragment: { speed: 1200, grams: 0.4, mm: 4 } } })
            expect(() => content.api.items.create("tools:bad", { shape: pickaxe(content.art, content.shape), gun: { round: "tools:round", ...shot, rate: 0, magazine: 15, reload: 1, kg: 0.9 } })).toThrow(expect.objectContaining({ code: "ARGUMENT_INVALID", message: expect.stringContaining("gun.rate") }))
            expect(() => content.api.items.create("tools:both", { shape: pickaxe(content.art, content.shape), gun: { round: "tools:round", ...shot, rate: 1, magazine: 1, reload: 1, kg: 0.9 }, detonator: { range: 50 } })).toThrow(expect.objectContaining({ code: "ARGUMENT_INVALID" }))
        })
        expect(content.seal().items).toMatchObject([
            { name: "tools:pistol", tool: true, gun: { round: "tools:round", shot: shot, rate: 4, action: 5, kg: 0.9, zoom: 1.33, pellets: 1, spread: 0, magazine: 15, reload: 1.8 }, grenade: null },
            { name: "tools:grenade", tool: false, gun: null, grenade: { fuse: 4, burst: { fragments: 300 } } },
        ])
    })

    test("arms: a spout pours a substance, a tool, its tank holding a drop at least, and it's one kind of arms", async () => {
        const { content, loading } = setup()
        const spout = { matter: "water", rate: 15, litres: 0.08, speed: 13, tank: 6 }
        await loading(() => {
            content.api.items.create("tools:water_gun", { shape: pickaxe(content.art, content.shape), spout: spout })
            expect(() => content.api.items.create("tools:tiny", { shape: pickaxe(content.art, content.shape), spout: { ...spout, tank: 0.01 } }))
                .toThrow(expect.objectContaining({ code: "ARGUMENT_INVALID", message: expect.stringContaining("tank") }))
            expect(() => content.api.items.create("tools:nothing", { shape: pickaxe(content.art, content.shape), spout: { ...spout, matter: "" } }))
                .toThrow(expect.objectContaining({ code: "ARGUMENT_INVALID", message: expect.stringContaining("spout.matter") }))
            expect(() => content.api.items.create("tools:both", { shape: pickaxe(content.art, content.shape), spout: spout, detonator: { range: 50 } }))
                .toThrow(expect.objectContaining({ code: "ARGUMENT_INVALID" }))
        })
        expect(content.seal().items).toMatchObject([
            { name: "tools:water_gun", tool: true, gun: null, spout: { matter: "water", kelvin: 293, rate: 15, litres: 0.08, speed: 13, spread: 0, tank: 6, effect: null } },
        ])
    })

    test("arms: a gun's sound is a sound's name, and one no mod has is refused when content seals", async () => {
        const { content, loading } = setup()
        const gun = { round: "tools:round", speed: 360, grams: 8, mm: 9, rate: 4, magazine: 15, reload: 1.8, kg: 0.9 }
        await loading(() => {
            expect(() => content.api.items.create("tools:bad", { shape: pickaxe(content.art, content.shape), gun: { ...gun, sound: "bang.ogg" } })).toThrow(expect.objectContaining({ code: "ARGUMENT_INVALID", message: expect.stringContaining("gun.sound") }))
            content.api.items.create("tools:pistol", { shape: pickaxe(content.art, content.shape), gun: { ...gun, sound: "tools:bang" } })
        })
        expect(() => content.seal()).toThrow(expect.objectContaining({ code: "ASSET_MISSING", message: expect.stringContaining("tools:bang") }))
    })

    test("its icon is drawn from the shape: framed, outlined, clear round the edge", async () => {
        const { content, loading } = setup()
        await loading(() => content.api.items.create("tools:bronze_pickaxe", { shape: pickaxe(content.art, content.shape) }))
        const table = content.seal()
        const file = table.media[0]!
        expect(table.items[0]).toMatchObject({ name: "tools:bronze_pickaxe", description: "Bronze pickaxe", icon: file.name })
        const r = png.decode(new Uint8Array(readFileSync(file.path)), file.name)
        expect([r.width, r.height]).toEqual([32, 32])
        expect(raster.get(r, 0, 0)[3]).toBe(0)                 // a corner is clear
        let solid = 0, top = 32, bottom = 0
        for (let y = 0; y < 32; y++) for (let x = 0; x < 32; x++) if (raster.get(r, x, y)[3] > 0) { solid++; top = Math.min(top, y); bottom = Math.max(bottom, y) }
        expect(solid).toBeGreaterThan(150)
        expect(bottom - top).toBeGreaterThan(26)                 // framed to fill the picture
    })

    test("the same shape draws the same picture, pixel for pixel (golden: a change to the style stage changes this)", async () => {
        const hashes: string[] = []
        for (let run = 0; run < 2; run++) {
            const { content, loading } = setup()
            await loading(() => content.api.items.create("tools:pick", { shape: pickaxe(content.art, content.shape) }))
            hashes.push(content.seal().media[0]!.name)
        }
        expect(hashes[0]).toBe(hashes[1]!)
        expect(hashes[0]).toBe(GOLDEN)
    })

    test("an icon of its own wins over the shape's; neither is refused", async () => {
        const { content, loading } = setup()
        await loading(() => {
            const icon = content.art.icon(pickaxe(content.art, content.shape), { view: "iso", size: 16 })
            content.api.items.create("tools:a", { shape: pickaxe(content.art, content.shape), icon: icon })
        })
        await expect(loading(() => content.api.items.create("tools:b", {}))).rejects.toMatchObject({ code: "ASSET_MISSING" })
        expect(content.seal().media.length).toBe(1)          // only the icon given: the shape's was never drawn
    })

    test("a material's face tiles: its left edge continues its right", async () => {
        const { content, loading } = setup()
        await loading(() => {
            const stone = content.art.material({ matter: "silica", base: ["#86876b", "#939173", "#9c9b85", "#a9a790"], pattern: { blotch: 1 } })
            content.api.blocks.create("tools:stone", { matter: "silica", texture: content.art.surface(stone) })
        })
        const file = content.seal().media[0]!
        const r = png.decode(new Uint8Array(readFileSync(file.path)), file.name)
        let same = 0
        for (let y = 0; y < 16; y++) if (raster.get(r, 0, y).join() === raster.get(r, 15, y).join() || raster.get(r, 0, y).join() === raster.get(r, 1, y).join()) same++
        expect(same).toBeGreaterThan(8)
    })
})

describe("an item's voxels", () => {
    async function held() {
        const { content, loading } = setup()
        await loading(() => content.api.items.create("tools:pick", { shape: pickaxe(content.art, content.shape) }))
        return content.seal().items[0]!.voxels!
    }

    test("a shape is held as sixteenth-metre cells, coloured from its materials", async () => {
        const v = await held()
        const [x, y, z] = v.size
        expect(x).toBeGreaterThanOrEqual(14)          // the pick spans most of a metre
        expect(y).toBeGreaterThanOrEqual(14)
        expect(z).toBeLessThanOrEqual(4)              // and is a few sixteenths thick
        expect(v.cells.length).toBe(x * y * z)
        expect(v.palette.length).toBeGreaterThan(2)   // oak and bronze, varied
        expect(Math.max(...v.cells)).toBe(v.palette.length)
        const filled = v.cells.filter(c => c > 0).length
        expect(filled).toBeGreaterThan(40)
    })

    test("it's one piece: no cell of the haft or head floats free", async () => {
        const v = await held()
        const [sx, sy, sz] = v.size
        const at = (x: number, y: number, z: number) => x >= 0 && y >= 0 && z >= 0 && x < sx && y < sy && z < sz && v.cells[(z * sy + y) * sx + x]! > 0
        const filled: [number, number, number][] = []
        for (let z = 0; z < sz; z++) for (let y = 0; y < sy; y++) for (let x = 0; x < sx; x++) if (at(x, y, z)) filled.push([x, y, z])
        // reached from the first cell through faces only: what the mesh joins
        const seen = new Set([filled[0]!.join()]), todo = [filled[0]!]
        while (todo.length) {
            const [x, y, z] = todo.pop()!
            for (const [dx, dy, dz] of [[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]] as const) {
                const n: [number, number, number] = [x + dx, y + dy, z + dz]
                if (at(...n) && !seen.has(n.join())) { seen.add(n.join()); todo.push(n) }
            }
        }
        expect(seen.size).toBe(filled.length)
    })

    test("its form shades it: a hollow darker than a face, an edge lighter, and worn where the material says", async () => {
        const { content, loading } = setup()
        await loading(() => {
            const base = ["#000000", "#202020", "#404040", "#606060", "#808080", "#a0a0a0", "#c0c0c0", "#e0e0e0"]
            const m = (worn?: string) => content.art.material({ matter: "steel", base: base, pattern: { blotch: 0 }, ...(worn ? { worn: worn } : {}) })
            const box = (material: object) => content.shape.box({ at: [12, 12, 12], size: [24, 24, 24], material: material })
            const pit = content.shape.box({ at: [12, 22, 12], size: [6, 10, 6], material: m() })
            content.api.items.create("tools:block", { shape: box(m()).cut(pit) })
            content.api.items.create("tools:painted", { shape: box(m("#ff0000")) })
        })
        const [block, painted] = content.seal().items.map(i => i.voxels!)
        const mean = (cells: readonly [number, number, number][]) =>
            cells.reduce((n, [x, y, z]) => n + (block!.palette[block!.cells[(z * 24 + y) * 24 + x]! - 1]! & 255), 0) / cells.length
        const row = [...Array(12).keys()].map(i => i + 6)
        const face = mean(row.flatMap(i => [4, 5, 18, 19].map(z => [i, 23, z] as [number, number, number])))
        const edge = mean(row.map(i => [i, 23, 0]))
        const hollow = mean([[9, 16, 9], [14, 16, 9], [9, 16, 14], [14, 16, 14], [10, 16, 9], [11, 16, 9]])
        expect(edge).toBeGreaterThan(face)
        expect(hollow).toBeLessThan(face)
        const red = painted!.palette.indexOf(0xff0000) + 1
        expect(red).toBeGreaterThan(0)
        expect(painted!.cells[(12 * 24 + 23) * 24 + 12]).not.toBe(red)   // a face's middle isn't rubbed
    })

    test("a thing too big to hold says so", async () => {
        const { content, loading } = setup()
        await expect(loading(() => {
            const m = content.art.material({ matter: "wood", base: ["#555"] })
            content.api.items.create("tools:beam", { shape: content.shape.box({ at: [0, 0], size: [250, 1, 1], material: m }) })
        })).rejects.toMatchObject({ code: "SHAPE_INVALID", message: expect.stringContaining("at most 240") })
    })
})

const GOLDEN = "tools--art-1bc1e54009bdd816.png"

describe("keys", () => {
    // each test its own materials and shapes, as each process has: a key mustn't depend on what else was made
    const make = () => {
        const materials = Materials({})
        const shapes = Shapes({ materials: materials })
        const stone = (base = ["#555", "#999"]) => materials.create({ matter: "silica", base: base })
        const box = (m: object, at = [8, 8, 0]) => shapes.api.box({ at: at, size: [4, 2, 2], bevel: 0.5, material: m })
        return { shapes: shapes, stone: stone, box: box, key: (h: unknown) => shapes.of(h, "test").key }
    }

    test("the same source makes the same key, however many times and wherever", () => {
        const a = make(), b = make()
        const build = (m: ReturnType<typeof make>) => {
            const s = m.stone()
            return m.shapes.api.union(m.box(s), m.box(s, [2, 2, 2]).turn(45).move([1, 0, 0])).cut(m.box(s, [9, 9, 0]))
        }
        expect(a.key(build(a))).toBe(b.key(build(b)))
        expect(a.key(build(a))).toBe(a.key(build(a)))
        expect(a.key(build(a))).toMatch(/^[0-9a-f]{32}$/)
    })

    test("any value, material or part changed is another key", () => {
        const m = make()
        const s = m.stone()
        const base = m.key(m.box(s))
        const differ = [
            m.key(m.box(s, [8, 8, 1])),                          // a value
            m.key(m.box(m.stone(["#555", "#99a"]))),             // its material's colours
            m.key(m.box(s).turn(90)),                            // turned
            m.key(m.box(s).move([0, 0, 1])),                     // moved
            m.key(m.shapes.api.union(m.box(s), m.box(s, [1, 1, 1]))),
            m.key(m.shapes.fitted(m.box(s), 2)),                 // a model of it, scaled
        ]
        for (const k of differ) expect(k).not.toBe(base)
        expect(new Set(differ).size).toBe(differ.length)
        // and a union's parts in another order are another shape (the nearer of two equal is the first's)
        expect(m.key(m.shapes.api.union(m.box(s), m.box(s, [1, 1, 1])))).not.toBe(m.key(m.shapes.api.union(m.box(s, [1, 1, 1]), m.box(s))))
    })
})
