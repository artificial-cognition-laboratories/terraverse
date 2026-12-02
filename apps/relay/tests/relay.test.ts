import { afterEach, expect, test } from "bun:test"
import { Relay, type RelayOpts } from "../src/relay.ts"
import { Tokens, type Role } from "../src/token.ts"
import { wire } from "../src/wire.ts"

const secret = "s".repeat(32)
const tokens = Tokens({ secret: secret })
const closing: (() => unknown)[] = []
afterEach(async () => { for (const close of closing.splice(0)) await close() })

async function start(over: Partial<RelayOpts> = {}) {
    const relay = await Relay({
        secret: secret, hostname: "127.0.0.1", port: 0, ports: { first: 41900, count: 2 },
        bytesPerDay: 1e6, bytesPerSecond: 1e6, idleMs: 1000, now: Date.now,
        log: () => {}, failed: error => { throw error }, ...over,
    })
    closing.push(() => relay.door.close(), () => relay.sessions.close())
    return relay
}

async function player() {
    const got: { text: string; port: number }[] = []
    const socket = await Bun.udpSocket({
        hostname: "127.0.0.1",
        socket: { data(_, data, port) { got.push({ text: data.toString(), port: port }) } },
    })
    closing.push(() => socket.close())
    return {
        send: (data: string | Buffer, port: number) => socket.send(data, port, "127.0.0.1"),
        /** The next datagram, or null after 150 ms of silence. */
        async next() {
            for (let i = 0; i < 30 && got.length === 0; i++) await Bun.sleep(5)
            return got.shift() ?? null
        },
    }
}

const token = (session: string, role: Role, expires = Date.now() + 30_000) =>
    wire.hello(tokens.sign({ session: session, role: role, expires: expires }))

async function enter(door: number, session: string, role: Role) {
    const p = await player()
    p.send(token(session, role), door)
    const port = Number((await p.next())?.text.split(" ")[1])
    p.send(token(session, role), port)
    return { ...p, port: port, said: (await p.next())?.text.split(" ")[0] }
}

test("two players' packets pass both ways, untouched, from the session's port", async () => {
    const relay = await start()
    const host = await enter(relay.door.port, "a", "host")
    const joiner = await enter(relay.door.port, "a", "joiner")
    expect(host.said).toBe("TVRELAY!waiting")
    expect(joiner.said).toBe("TVRELAY!ready")
    joiner.send("hi", joiner.port)
    expect(await host.next()).toEqual({ text: "hi", port: host.port })
    host.send("hello", host.port)
    expect(await joiner.next()).toEqual({ text: "hello", port: host.port })
})

test("sessions have a port each, and a stranger or another session's player gets nowhere", async () => {
    const relay = await start()
    const host = await enter(relay.door.port, "a", "host")
    await enter(relay.door.port, "a", "joiner")
    const other = await enter(relay.door.port, "b", "joiner")
    expect(other.port).not.toBe(host.port)
    other.send("in", host.port)
    other.send(token("b", "joiner"), host.port)
    expect(await host.next()).toBeNull()
    expect(await other.next()).toBeNull()
    const asked = token("c", "joiner").toString()
    other.send(asked, relay.door.port)
    expect((await other.next())?.text).toBe(`TVRELAY!full ${asked.slice(-8)}`)
})

test("a forged or expired token is met with silence", async () => {
    const relay = await start()
    const p = await player()
    const forged = Tokens({ secret: "x".repeat(32) }).sign({ session: "a", role: "host", expires: Date.now() + 1e4 })
    p.send(wire.hello(forged), relay.door.port)
    p.send(token("a", "host", Date.now() - 1), relay.door.port)
    p.send("junk", relay.door.port)
    expect(await p.next()).toBeNull()
})

test("a player whose router changed ports says hello again and carries on", async () => {
    const relay = await start()
    const host = await enter(relay.door.port, "a", "host")
    await enter(relay.door.port, "a", "joiner")
    const moved = await player()
    moved.send(token("a", "joiner", Date.now() - 1), host.port)
    expect((await moved.next())?.text).toStartWith("TVRELAY!ready ")
    host.send("still here", host.port)
    expect((await moved.next())?.text).toBe("still here")
})

test("the day's data and a session's rate are caps", async () => {
    for (const over of [{ bytesPerDay: 10 }, { bytesPerSecond: 10 }]) {
        const relay = await start(over)
        const host = await enter(relay.door.port, "a", "host")
        const joiner = await enter(relay.door.port, "a", "joiner")
        joiner.send("12345678", joiner.port)
        expect((await host.next())?.text).toBe("12345678")
        joiner.send("12345678", joiner.port)
        expect(await host.next()).toBeNull()
        for (const close of closing.splice(0)) await close()
    }
})

test("an idle session gives its port back", async () => {
    let now = Date.now()
    const relay = await start({ now: () => now, ports: { first: 41900, count: 1 } })
    await enter(relay.door.port, "a", "host")
    now += 2000
    await relay.sessions.sweep()
    expect((await enter(relay.door.port, "b", "host")).said).toBe("TVRELAY!waiting")
})

// The same token is in arclabs' apps/backend/tests/terrafirma-relay.test.ts: what's signed there is what's read here.
test("ArcLabs' tokens are read", () => {
    expect(tokens.read("eyJzZXNzaW9uIjoiYWJjIiwicm9sZSI6ImpvaW5lciIsImV4cGlyZXMiOjE4MDAwMDAwMDAwMDB9.eDlnqSm_Zy64ZZ8PyXDc1qf_nTGolJ69MaTV3yDYvVs"))
        .toEqual({ session: "abc", role: "joiner", expires: 1800000000000 })
})
