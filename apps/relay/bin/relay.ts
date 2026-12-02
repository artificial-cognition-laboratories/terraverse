#!/usr/bin/env bun
import { Relay } from "../src/relay.ts"

const secret = process.env.RELAY_SECRET
if (!secret) throw new Error("relay: RELAY_SECRET isn't set")

// A failure ends the process with its reason in the journal; systemd starts it again.
const failed = (error: unknown) => {
    console.error(error)
    process.exit(1)
}

const relay = await Relay({
    secret: secret,
    hostname: "0.0.0.0",
    port: 3478,
    ports: { first: 40000, count: 200 },
    // At most 186 GiB a month of game data, leaving room for UDP headers under Standard Tier's free 200 GiB.
    bytesPerDay: 6 * 1024 ** 3,
    bytesPerSecond: 2 * 1024 ** 2,
    idleMs: 60_000,
    now: Date.now,
    log: console.log,
    failed: failed,
})
setInterval(() => relay.sessions.sweep().catch(failed), 10_000)
console.log(`relay: listening on udp ${relay.door.port}`)
