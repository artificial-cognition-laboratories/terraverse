import { describe, expect, test } from "bun:test"
import { Channel } from "../../src/runtime/channel"
import { Running } from "../../src/runtime/running"
import { Call, MemoryWire, Op, Refuse } from "../../src/runtime/wire"
import { Store } from "../../src/runtime/api/store"
import { Time } from "../../src/runtime/api/game/time"
import { Wants } from "../../src/runtime/api/wants"

/** The engine's store, in memory: by mod, scope and key, as JSON. */
function engine() {
    const kept = new Map<string, string>()
    const answer = (call: number, args: readonly unknown[]) => {
        const id = args.slice(0, 3).join("|")
        if (call === Call["store.get"]) return kept.get(id) ?? null
        if (call === Call["store.set"]) {
            if (args[3] === null) kept.delete(id)
            else kept.set(id, String(args[3]))
            return null
        }
        if (call === Call["time.step"]) return null
        return new Refuse("WRONG_WORLD", "somewhere else")
    }
    return { kept: kept, answer: answer }
}

function setup(mods: string[] = ["@t/kilns"]) {
    const e = engine()
    const memory = MemoryWire({ answer: e.answer })
    const channel = Channel({ wire: memory.wire })
    const running = Running({ channel: channel })
    return { e: e, memory: memory, channel: channel, running: running, mods: mods }
}

describe("Store", () => {
    test("kept values come back, as data; deleted ones don't", async () => {
        const { e, channel } = setup()
        const store = Store({ channel: channel, scope: "universe", owner: () => "@t/kilns" })
        await channel.window(() => { void store.set("fired", { n: 3, at: [1, 2, 3] }) })
        expect(e.kept.get("@t/kilns|universe|fired")).toBe(JSON.stringify({ n: 3, at: [1, 2, 3] }))
        let got: unknown
        await channel.window(() => { void store.get("fired").then(v => { got = v }) })
        expect(got).toEqual({ n: 3, at: [1, 2, 3] })
        await channel.window(() => { void store.delete("fired") })
        expect(e.kept.has("@t/kilns|universe|fired")).toBe(false)
    })

    test("what's asked while mods load waits for the first window", async () => {
        const { e, channel } = setup()
        const store = Store({ channel: channel, scope: "world:earth", owner: () => "@t/kilns" })
        const set = store.set("fires", 1)
        expect(e.kept.size).toBe(0)
        await channel.window(() => {})
        await set
        expect(e.kept.get("@t/kilns|world:earth|fires")).toBe("1")
    })

    test("only data is kept", async () => {
        const { channel } = setup()
        const store = Store({ channel: channel, scope: "universe", owner: () => "@t/kilns" })
        expect(store.set("f", () => 1)).rejects.toMatchObject({ code: "NOT_DATA" })
        expect(store.set("m", new Map())).rejects.toMatchObject({ code: "NOT_DATA" })
        const loop: Record<string, unknown> = {}
        loop.self = loop
        expect(store.set("l", loop)).rejects.toMatchObject({ code: "NOT_DATA" })
    })

    test("update reads and writes in one window", async () => {
        const { e, channel } = setup()
        const store = Store({ channel: channel, scope: "universe", owner: () => "@t/kilns" })
        e.kept.set("@t/kilns|universe|n", "4")
        await channel.window(() => { void store.update("n", n => Number(n) + 1) })
        expect(e.kept.get("@t/kilns|universe|n")).toBe("5")
    })
})

describe("Refusals", () => {
    test("the engine's no reaches the mod as its code", async () => {
        const { channel } = setup()
        let thrown: unknown
        await channel.window(() => {
            try {
                channel.ask(Call["world.ground"], "moon", 0, 0)
            } catch (error) {
                thrown = error
            }
        })
        expect(thrown).toMatchObject({ code: "WRONG_WORLD" })
    })
})

describe("Schedules", () => {
    test("kept across a restart, and handled by name when due", async () => {
        const first = setup()
        const time = Time({ running: first.running, channel: first.channel, mods: first.mods })
        first.running.run("@t/kilns", () => time.api.schedule("cooled", { seconds: 60 }, { pos: [1, 2, 3] }))
        await first.channel.window(() => time.step(1000, 0.1))
        expect(JSON.parse(first.e.kept.get("@t/kilns|schedules|pending") ?? "[]")).toEqual([{ name: "cooled", due: 1060, data: { pos: [1, 2, 3] } }])

        // a new sidecar, the same engine
        const memory = MemoryWire({ answer: first.e.answer })
        const channel = Channel({ wire: memory.wire })
        const running = Running({ channel: channel })
        const again = Time({ running: running, channel: channel, mods: ["@t/kilns"] })
        const got: unknown[] = []
        await running.load({ name: "@t/kilns" } as never, async () => { again.api.on("cooled", d => { got.push(d) }) })
        await channel.window(() => again.step(1030, 0.1))
        expect(got).toEqual([])
        await channel.window(() => again.step(1061, 0.1))
        expect(got).toEqual([{ pos: [1, 2, 3] }])
        expect(first.e.kept.get("@t/kilns|schedules|pending")).toBe("[]")
    })
})

describe("Pause and step", () => {
    test("a step settles once that many ticks have run", async () => {
        const { channel, running } = setup([])
        const time = Time({ running: running, channel: channel, mods: [] })
        let done: Promise<void> | undefined
        await channel.window(() => {
            time.api.pause()
            done = time.api.step(2)
        })
        let settled = false
        void done!.then(() => { settled = true })
        await channel.window(() => time.step(1, 0.1))
        expect(settled).toBe(false)
        await channel.window(() => time.step(1.1, 0.1))
        expect(settled).toBe(true)
    })

    test("stepping a running game is refused", async () => {
        const { channel, running } = setup([])
        const time = Time({ running: running, channel: channel, mods: [] })
        await channel.window(() => {
            expect(() => time.api.step(1)).toThrow(expect.objectContaining({ code: "NOT_PAUSED" }))
        })
    })
})

describe("Wants", () => {
    test("the engine hears a kind wanted once, and let go when its last handler goes", async () => {
        const { memory, channel } = setup([])
        const wants = Wants({ channel: channel })
        const a = wants.want(7 as never)
        const b = wants.want(7 as never)
        await channel.window(() => wants.flush())
        a()
        await channel.window(() => wants.flush())
        b()
        await channel.window(() => wants.flush())
        const told = memory.written().filter(f => f.op === Op.call && Array.isArray(f.payload) && f.payload[0] === Call["events.want"])
        expect(told.map(f => f.payload)).toEqual([[Call["events.want"], 7, true], [Call["events.want"], 7, false]])
    })
})
