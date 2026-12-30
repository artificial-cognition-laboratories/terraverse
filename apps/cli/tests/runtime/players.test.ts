import { describe, expect, test } from "bun:test"
import { lib } from "./scene/lib"
import { Panels } from "../../src/runtime/api/game/panels"
import { Wants } from "../../src/runtime/api/wants"
import { Channel } from "../../src/runtime/channel"
import { Running } from "../../src/runtime/running"
import { Call, MemoryWire, Op } from "../../src/runtime/wire"
import { Handlers } from "../../src/runtime/api/handlers"
import { Stage } from "../../src/runtime/api/film"
import { Worlds } from "../../src/runtime/api/game/worlds"
import { Players, type Player } from "../../src/runtime/api/game/players"

/** Scenes and things aren't this test's: one asked for is its mistake. */
const unplaced = (name: string): never => {
    throw new Error(`no scene or thing in this test: ${name}`)
}

const noSound = (name: unknown): string => { throw new Error(`no sound ${String(name)}`) }
const noSubstance = (id: unknown): never => { throw new Error(`no substance ${String(id)}`) }

function setup(here: string[] = [], answer: (call: number, args: readonly unknown[]) => unknown = () => null) {
    const memory = MemoryWire({ answer: (call, args) => (call === Call["players.list"] ? here : answer(call, args)) })
    const channel = Channel({ wire: memory.wire })
    const running = Running({ channel: channel })
    const players = Players({ track: noSound, film: () => { throw new Error("no films") }, stage: Stage({ channel: channel, after: () => () => {} }), channel: channel, handlers: Handlers({ running: running }), worlds: Worlds({ channel: channel, running: running, handlers: Handlers({ running: running }), wants: Wants({ channel: channel }), sound: noSound, substance: noSubstance, lib: lib(), scene: unplaced, shape: () => { throw new Error("no shapes in this test") } }), wants: Wants({ channel: channel }), running: running, pieces: new Map([["horde:points", "hud"], ["horde:shop", "panel"]]), panels: Panels({ channel: channel, running: running, wants: Wants({ channel: channel }), pieces: new Map([["horde:points", "hud"], ["horde:shop", "panel"]]) }) })
    const step = (happened: Parameters<typeof players.step>[0]["happened"]) =>
        channel.window(() => players.step({ now: 0, dt: 0, happened: happened }))
    const within = (fn: () => void) => channel.window(fn)
    return { memory: memory, players: players, step: step, within: within }
}

describe("Players", () => {
    test("whoever was here before the first window is here, without a join", async () => {
        const { players, step } = setup(["@cody"])
        const joined: string[] = []
        players.api.on("join", p => { joined.push(p.name) })
        await step([])
        expect(players.api.list().map(p => p.name)).toEqual(["@cody"])
        expect(joined).toEqual([])
    })

    test("a join reaches every handler, and tell goes to the engine", async () => {
        const { memory, players, step } = setup()
        players.api.on("join", p => p.tell(`Hello, ${p.name}.`))
        await step([{ kind: "join", player: "@ana" }])
        const told = memory.written().find(f => f.op === Op.call && Array.isArray(f.payload) && f.payload[0] === Call["player.tell"])
        expect(told?.payload).toEqual([Call["player.tell"], "@ana", "Hello, @ana."])
    })

    test("a player held after they leave says so", async () => {
        const { players, step } = setup()
        let held: Player | undefined
        players.api.on("join", p => { held = p })
        await step([{ kind: "join", player: "@ana" }])
        await step([{ kind: "leave", player: "@ana" }])
        expect(held?.connected).toBe(false)
        expect(players.api.get("@ana")).toBeUndefined()
        await step([])
        expect(() => held?.tell("still there?")).toThrow(expect.objectContaining({ code: "PLAYER_GONE" }))
    })

    test("a disposed handler isn't called", async () => {
        const { players, step } = setup()
        let calls = 0
        const stop = players.api.on("join", () => { calls++ })
        stop()
        await step([{ kind: "join", player: "@ana" }])
        expect(calls).toBe(0)
    })

    test("nothing can be asked outside a window", () => {
        const { players } = setup()
        expect(() => players.step({ now: 0, dt: 0, happened: [] })).toThrow(expect.objectContaining({ code: "NOT_RUNNING" }))
    })

    test("health and what they carry are the engine's, asked by name", async () => {
        const { memory, players, step, within } = setup(["@cody"], call => {
            if (call === Call["player.health"]) return [14, 20]
            if (call === Call["player.give"]) return 2
            if (call === Call["player.count"]) return 7
            if (call === Call["player.held"]) return ["hello:gun", 1]
            return null
        })
        let read = ""
        await step([])
        await within(() => {
            const p = players.api.get("@cody")!
            p.heal(3)
            read = `${p.hp}/${p.hpMax} over=${p.give("hello:shell", 10)} have=${p.count("hello:shell")} held=${p.held?.item}`
        })
        expect(read).toBe("14/20 over=2 have=7 held=hello:gun")
        const hurt = memory.written().find(f => Array.isArray(f.payload) && f.payload[0] === Call["player.hurt"])
        expect(hurt?.payload).toEqual([Call["player.hurt"], "@cody", -3, ""])
    })

    test("a hurt is heard with who did it and where it struck, and a death after it", async () => {
        const { players, step } = setup(["@cody", "@ana"])
        const heard: string[] = []
        players.api.on("hurt", e => { heard.push(`${e.player.name} -${e.damage} by ${e.by?.name} in the ${e.part}`) })
        players.api.on("died", e => { heard.push(`${e.player.name} died`) })
        await step([])
        await step([
            { kind: "playerHurt", player: "@cody", hp: 0, damage: 9, by: "@ana", body: 0, part: "head" },
            { kind: "playerDied", player: "@cody", by: "@ana", body: 0 },
        ])
        expect(heard).toEqual(["@cody -9 by @ana in the head", "@cody died"])
    })

    test("a HUD piece goes to the engine as data, under its mod; a wrong one is refused", async () => {
        const { memory, players, step, within } = setup(["@cody"])
        let refused = ""
        await step([])
        await within(() => {
            const ui = players.api.get("@cody")!.ui
            ui.hud("ui:counter", { label: "Points", value: 500 }, { at: "top-left" })
            ui.toast("Round 2")
            ui.hud("ui:counter", null)
            try { ui.hud("ui:bar", { value: 0.5 } as never) } catch (e) { refused = String((e as Error).message) }
        })
        const calls = memory.written().filter(f => Array.isArray(f.payload)).map(f => (f.payload as unknown[]).slice(0, 7))
        expect(calls).toContainEqual([Call["ui.hud"], "@cody", "", "ui:counter", "top-left", "ui:counter", "{\"label\":\"Points\",\"value\":500}"])
        expect(calls).toContainEqual([Call["ui.toast"], "@cody", "Round 2", 3])
        expect(calls).toContainEqual([Call["ui.hud.remove"], "@cody", "", "ui:counter"])
        expect(refused).toContain("ui:bar takes")
    })

    test("a mod's own HUD piece goes as the stock ones do; a panel or a piece no mod has is refused", async () => {
        const { memory, players, step, within } = setup(["@cody"])
        const refused: string[] = []
        await step([])
        await within(() => {
            const ui = players.api.get("@cody")!.ui
            ui.hud("horde:points", { points: 50 }, { at: "top-left" })
            for (const piece of ["horde:shop", "horde:nothing"])
                try { ui.hud(piece, {}) } catch (e) { refused.push(String((e as Error).message)) }
        })
        const calls = memory.written().filter(f => Array.isArray(f.payload)).map(f => (f.payload as unknown[]).slice(0, 7))
        expect(calls).toContainEqual([Call["ui.hud"], "@cody", "", "horde:points", "top-left", "horde:points", "{\"points\":50}"])
        expect(refused[0]).toContain("is a panel")
        expect(refused[1]).toContain("no mod has the piece horde:nothing")
    })
})
