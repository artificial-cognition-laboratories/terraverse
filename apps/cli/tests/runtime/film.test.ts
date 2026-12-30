import { describe, expect, test } from "bun:test"
import { camera, Films, Stage, type FilmDef } from "../../src/runtime/api/film"
import type { Player } from "../../src/runtime/api/game/players"
import { Running } from "../../src/runtime/running"
import { Call } from "../../src/runtime/wire"
import type { ManifestMod } from "../../src/terra/project/types"

const still = camera.hold({ at: [0, 2, 0], look: [10, 2, 0] })

/** A film declared by the mod "tour", as a mod's load does. */
async function declared(def: unknown, name = "tour:one"): Promise<FilmDef> {
    const running = Running({} as never)
    const films = Films({ running: running, pieces: new Map([["tour:chapter", "film"], ["tour:shop", "panel"]]) })
    await running.load({ name: "@tour/tour", prefix: "tour", needs: [] } as unknown as ManifestMod, async () => { films.create(name, def) })
    return films.get(name)
}
const refused = (def: unknown) => declared(def).then(() => "", (e: Error) => e.message)

describe("content.films", () => {
    test("what's left out has its default", async () => {
        const f = await declared({ shots: { a: { seconds: 2, camera: still }, b: { seconds: 3, camera: still, hour: 7 } } })
        expect(f.cut).toEqual([{ shot: "a", dissolve: 0 }, { shot: "b", dissolve: 0 }])
        expect(f.set).toEqual({ code: null, world: null, near: null, at: null, scene: null, hour: null, wild: false })
        expect(f.shots.b!.hour).toEqual([7, 7])
    })

    test.each([
        ["no shots", { shots: {} }, "no shots"],
        ["a shot too long", { shots: { a: { seconds: 500, camera: still } } }, "120"],
        ["a camera that isn't one", { shots: { a: { seconds: 2, camera: {} } } }, "camera"],
        ["a cut to no shot", { shots: { a: { seconds: 2, camera: still } }, cut: ["b"] }, "b"],
        ["a dissolve longer than its shot", { shots: { a: { seconds: 2, camera: still }, b: { seconds: 1, camera: still } }, cut: ["a", { shot: "b", dissolve: 3 }] }, "dissolve"],
        ["a stock piece without its text", { shots: { a: { seconds: 2, camera: still, over: [{ piece: "ui:title", props: {} }] } } }, "text"],
        ["a panel over a picture", { shots: { a: { seconds: 2, camera: still, over: [{ piece: "tour:shop", props: {} }] } } }, "tour:shop"],
        ["what comes on after its shot", { shots: { a: { seconds: 2, camera: still, over: [{ piece: "tour:chapter", props: {}, at: 3 }] } } }, "after its shot"],
        ["a field it doesn't have", { shots: { a: { seconds: 2, camera: still, sky: 3 } } }, "sky"],
        ["two places for its set", { set: { near: [0, 0], at: [0, 0] }, shots: { a: { seconds: 2, camera: still } } }, "not both"],
    ])("%s is refused, and said", async (_, def, says) => {
        expect(await refused(def)).toContain(says)
    })
})

/** A stage whose client is this test: what it was told, and what it says back. */
function staged() {
    const told: [number, ...unknown[]][] = []
    const channel = { ask: (c: number, ...a: unknown[]) => { told.push([c, ...a]); return c === Call["camera.day"] ? [2.25, 1 / 24] : undefined }, tell: (c: number, ...a: unknown[]) => { told.push([c, ...a]) }, ready: async () => {} }
    const stage = Stage({ channel: channel as never, after: (_, fn) => { fn(); return () => {} } })
    const sent = () => {
        const play = told.find(t => t[0] === Call["camera.play"])
        return play ? JSON.parse(play[2] as string) : null
    }
    const until = async () => { while (!sent()) await Bun.sleep(1); return sent() }
    return { stage: stage, told: told, until: until }
}
const player = { name: "ann" } as unknown as Player
const world = { ground: () => 40 } as never

describe("a shot played", () => {
    test("its places are worked out in its set, and its report's what the client said", async () => {
        const film = await declared({ set: { hour: 6 }, shots: { a: { seconds: 2, camera: camera.dolly({ from: [0, 2, 0], to: [4, 2, 0], look: [10, 0, 0], ground: true }), over: [{ piece: "tour:chapter", props: {}, at: "found" }] } } })
        const s = staged()
        const shot = s.stage.shoot({ player: player, film: film, shot: "a", set: { world: world, origin: [100, 9, 200], scene: null } })
        const order = await s.until()
        expect(order.track.places).toEqual([[100, 42, 200], [104, 42, 200]])
        expect(order.days).toEqual([2.25, 2.25])
        s.stage.step([{ kind: "cameraDone", player: "ann", shot: order.id, report: `{"skipped":false,"late":1,"buried":[]}` }] as never)
        expect(await shot).toEqual({ skipped: false, late: 1, buried: [], uncued: ["found"] })
    })

    test("an action that fails gives the camera back and says so", async () => {
        const film = await declared({ shots: { a: { seconds: 2, camera: still, action: () => { throw new Error("no deer") } } } })
        const s = staged()
        const shot = s.stage.shoot({ player: player, film: film, shot: "a", set: { world: world, origin: [0, 0, 0], scene: null } }).catch((e: Error) => e.message)
        const order = await s.until()
        while (!s.told.some(t => t[0] === Call["camera.stop"])) await Bun.sleep(1)
        s.stage.step([{ kind: "cameraDone", player: "ann", shot: order.id, report: `{"skipped":true,"late":0,"buried":[]}` }] as never)
        expect(await shot).toContain("no deer")
    })

    test("a place that's no one's is refused by name", async () => {
        const film = await declared({ shots: { a: { seconds: 2, camera: camera.hold({ at: "tower", look: [0, 0, 0] }) } } })
        const s = staged()
        expect(await s.stage.shoot({ player: player, film: film, shot: "a", set: { world: world, origin: [0, 0, 0], scene: null } }).catch((e: Error) => e.message)).toContain("tower")
    })
})
