// Sprint 197's scene: buildings in styles, dressed openings, roofs of stairs, prefabs turned, spread and passes.
import { describe, expect, test } from "bun:test"
import { lib } from "./lib"
import { Scene } from "../../../src/runtime/api/game/scene/scene"
import { Grid } from "../../../src/runtime/api/game/scene/grid"
import { bays } from "../../../src/runtime/api/game/scene/bays"
import { forms } from "../../../src/runtime/api/shape/forms"
import { quarters } from "../../../src/runtime/api/shape/quarters"
import type { StyleDef } from "../../../src/runtime/api/game/scene/style"
import type { PrefabDecl } from "../../../src/runtime/api/game/scene/prefab"

const TOWN: StyleDef = {
    walls: "test:brick",
    base: { block: "test:stone" },
    corners: "test:quoin",
    cornice: "test:trim",
    roof: { block: "test:tile", kind: "gable" },
    window: { dress: "shutters", frame: "test:wood", sill: "test:stone", boards: "test:plank" },
    door: { frame: "test:wood" },
}

function scene(o: { prefabs?: Record<string, PrefabDecl["build"]>; seed?: number } = {}) {
    return Scene({
        ...lib({ styles: { "test:town": TOWN }, prefabs: o.prefabs }),
        world: Grid(),
        origin: [0, 0, 0],
        ground: { block: "test:ground", depth: 1, margin: 4 },
        clear: { up: 16, margin: 1 },
        seed: o.seed ?? 1,
    })
}

describe("styled buildings", () => {
    test("a jetty stands the upper storey out over the ground one, its own walls, framed a quarter proud", () => {
        const s = scene()
        s.building("house", {
            at: [0, 0], size: [8, 6], storeys: [3, 3], style: "test:town", walls: "test:stone", upper: "test:plaster", jetty: 1,
            frame: { block: "test:beam", every: 4, from: 1 },
        })
        const g = s.model()
        expect(g.get([4, 2, 0])).toBe("test:stone") // the ground storey's wall
        // the upper storey, one out: its floor row closes the overhang, its walls its own
        expect(g.get([4, 6, -1])).toBe("test:plaster")
        expect(g.get([4, 4, -1])).toBe("test:plaster")
        expect(g.get([4, 5, 0])).toBe("air") // inside it, over the ground storey's wall line
        // the frame: posts on the ground's bay lines (0, 4, 8), carried up: over x 4, one out of the upper south wall
        expect(g.get([4, 6, -2])).toBe("test:beam")
        expect(g.quarters(4, 6, -2)).toBe(forms.quarters({ shape: "panel", facing: "north" }))
        expect(g.get([2, 6, -2])).toBe("air") // between posts
        expect(g.get([2, 4, -2])).toBe("test:beam") // the beam at its floor
        expect(g.get([4, 2, -1])).toBe("air") // none on the ground storey
    })

    test("a style lays the base, corners, cornice and a roof of stairs; the building's own walls win", () => {
        const s = scene()
        s.building("house", { at: [0, 0], size: [6, 4], height: 3, style: "test:town", walls: "test:plaster" })
        const g = s.model()
        expect(g.get([3, 1, 0])).toBe("test:stone") // the base course
        expect(g.get([3, 2, 0])).toBe("test:plaster") // its own walls over the style's
        expect(g.get([0, 2, 0])).toBe("test:quoin") // a corner
        // the cornice: one out of the south wall at its top, a stair upside down
        expect(g.get([3, 3, -1])).toBe("test:trim")
        expect(g.quarters(3, 3, -1)).toBe(forms.quarters({ shape: "stairs", facing: "north", upside: true }))
        // the roof: stairs over the walls' top
        const tiles = [...g.each()].filter(([, b]) => b === "test:tile")
        expect(tiles.length).toBeGreaterThan(0)
        expect(tiles.some(([, , q]) => q !== quarters.WHOLE)).toBe(true)
    })

    test("front is the side it faces, and a window there is dressed: glass panes, shutters out, a sill", () => {
        const s = scene()
        const b = s.building("house", { at: [0, 0], size: [6, 6], height: 4, style: "test:town", facing: "east" })
        expect(b.front.side).toBe("east")
        expect(b.left.side).toBe("north")
        b.front.window("w", { width: 1, sill: 1 })
        const g = s.model()
        const w = s.opening("w")
        const [x, y, z] = w.cells[0]!
        expect(g.get([x, y, z])).toBe("materials:glass")
        expect(g.quarters(x, y, z)).toBe(forms.quarters({ shape: "pane", facing: "east" }))
        expect(g.get([x + 1, y - 1, z])).toBe("test:stone") // the sill, out from the wall under it
        expect(g.get([x + 1, y, z - 1])).toBe("test:plank") // a shutter beside it, outside
        expect(g.get([x, y, z - 1])).toBe("test:wood") // the frame
    })

    test("a flight of stairs tops out in a stair facing its way", () => {
        const s = scene()
        const b = s.building("house", { at: [0, 0], size: [8, 6], storeys: [3, 3], walls: "test:brick" })
        b.storey(0).stairs("up", { at: [2, 2], toward: "east" })
        const g = s.model()
        const stairs = [...g.each()].filter(([, , q]) => q === forms.quarters({ shape: "stairs", facing: "east" }))
        expect(stairs.length).toBeGreaterThan(0)
    })
})

describe("prefabs", () => {
    // a post at its origin and a step one ahead, a stair climbing ahead
    const PORCH: PrefabDecl["build"] = p => {
        p.block([0, 1, 0], "test:post")
        p.block([0, 1, 1], "test:step", { shape: "stairs", facing: "north" })
        p.block([1, 1, 0], "test:right")
    }
    test("placed facing a side, its blocks and their shapes turn with it, and mirrored its right is its left", () => {
        const s = scene({ prefabs: { "test:porch": PORCH } })
        s.region("yard", { from: [-3, -3], to: [3, 3] })
        s.prefab("p", "test:porch", { at: [0, 0], facing: "east" })
        s.prefab("q", "test:porch", { at: [0, 6], facing: "east", mirror: true })
        const g = s.model()
        expect(g.get([0, 1, 0])).toBe("test:post")
        expect(g.get([1, 1, 0])).toBe("test:step")
        expect(g.quarters(1, 1, 0)).toBe(forms.quarters({ shape: "stairs", facing: "east" }))
        expect(g.get([0, 1, -1])).toBe("test:right") // facing east, its right is south
        expect(g.get([0, 1, 7])).toBe("test:right") // mirrored: north
    })
})

describe("spread and passes", () => {
    test("scatter is the same for the same seed, kept apart and off the buildings", () => {
        const places = (seed: number) => {
            const s = scene({ seed: seed })
            s.building("house", { at: [0, 0], size: [4, 4], walls: "test:brick" })
            const out: (readonly [number, number])[] = []
            s.scatter({ from: [-6, -6], to: [10, 10], count: 12, apart: 3 }, at => out.push(at))
            return out
        }
        const a = places(1)
        expect(places(1)).toEqual(a)
        expect(places(2)).not.toEqual(a)
        expect(a.every(([x, z]) => !(x >= 0 && x <= 4 && z >= 0 && z <= 4))).toBe(true)
        for (const p of a) for (const q of a) if (p !== q) expect(Math.hypot(p[0] - q[0], p[1] - q[1])).toBeGreaterThanOrEqual(3)
    })

    test("decay wears tops away and drops rubble; overgrow creeps moss up the walls", () => {
        const s = scene()
        s.wall("ruin", { from: [0, 0], to: [12, 0], height: 4, block: "test:brick" })
        s.decay("wear", { amount: 1, rubble: "test:rubble" })
        s.overgrow("moss", { amount: 1, with: "test:moss" })
        const g = s.model()
        const blocks = [...g.each()].map(([, b]) => b)
        expect(blocks).toContain("test:rubble")
        expect(blocks).toContain("test:moss")
        expect(g.get([5, 4, 0])).not.toBe("test:brick") // every top worn, slab or gone
    })

    test("bays: lines mirrored about the middle, a run centred in a bay mirrored in its mirror, carried up a jetty", () => {
        expect(bays.lines(12, 3)).toEqual([0, 4, 8, 12])
        expect(bays.lines(13, 3)).toEqual([0, 4, 9, 13])
        expect(bays.lines(14, 4)).toEqual([0, 4, 7, 10, 14])
        const l = bays.lines(12, 3)
        expect([bays.centred(l, 0, 2), bays.centred(l, 2, 2)]).toEqual([1, 10]) // 1–2 and 10–11: 1 from each end
        expect(bays.centred(l, 1, 4)).toBeNull()
        expect(bays.carried(l, 1)).toEqual({ posts: [0, 5, 9, 14], spans: [1, 5, 9, 13] })
        // 14 long, its outer bays 4 inside: a jetty's outer bays are 5, yet its windows stand over those under them
        const s = scene()
        const b = s.building("house", { at: [0, 0], size: [14, 8], storeys: [3, 3], walls: "test:stone", jetty: 1, bays: { front: 3 } })
        for (const bay of [0, 2]) {
            const w = b.storey(0).south.window(`down ${bay}`, { width: 2, bay: bay })
            const u = b.storey(1).south.window(`up ${bay}`, { width: 2, bay: bay })
            expect(u.area.min[0]).toBe(w.area.min[0])
        }
    })

    test("log walls: laid along, an upright at each corner, both beams' ends out of it at each storey's top", () => {
        const s = scene()
        s.building("cabin", { at: [0, 0], size: [6, 4], storeys: [3, 3], walls: "test:log", logs: {} })
        const g = s.model()
        expect(g.cell([3, 1, 0])?.axis).toBe("x") // the south wall's logs run east-west
        expect(g.cell([0, 1, 2])?.axis).toBe("z")
        expect(g.cell([0, 2, 0])?.axis).toBe("y") // the corner an upright
        // the south-west corner at the ground storey's top (row 3): both ends out, side by side; none below it
        expect([g.get([-1, 3, 0]), g.cell([-1, 3, 0])?.axis]).toEqual(["test:log", "x"])
        expect([g.get([0, 3, -1]), g.cell([0, 3, -1])?.axis]).toEqual(["test:log", "z"])
        for (const y of [1, 2, 5]) expect([g.get([-1, y, 0]), g.get([0, y, -1])]).toEqual(["air", "air"])
    })

    test("a wing joins: no wall between, its roof running into the other's, the higher laid in each column", () => {
        const s = scene()
        const roof = { kind: "gable", block: "test:roof", overhang: 1 } as const
        const main = s.building("main", { at: [0, 0], size: [12, 6], height: 3, walls: "test:stone", roof: roof })
        main.north.door("through", { width: 2, at: 2 })
        s.building("wing", { beside: [main, "north"], along: 1, joined: true, size: [5, 6], height: 3, walls: "test:stone", roof: roof })
        const g = s.model()
        // the wing's ridge runs north-south at x 3.5, its roof running south over the main's north eave
        expect(g.get([3, 6, 9])).toBe("test:roof")
        expect(g.get([3, 6, 5])).toBe("test:roof") // over the main's north half, short of its ridge (z 3)
        expect(g.get([3, 4, 7])).toBe("air") // nothing of the main's eave left in the wing's attic
        expect(s.check()).toEqual([])
    })
})
