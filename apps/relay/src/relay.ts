import { Budget } from "./budget.ts"
import { Door } from "./door.ts"
import { Sessions } from "./sessions.ts"
import { Tokens } from "./token.ts"

export type RelayOpts = {
    secret: string
    hostname: string
    port: number
    ports: { first: number; count: number }
    bytesPerDay: number
    bytesPerSecond: number
    idleMs: number
    now: () => number
    log: (line: string) => void
    failed: (error: unknown) => void
}

/** Relay — passes the game's packets between two players whose networks won't connect directly. */
export async function Relay(opts: RelayOpts) {
    const tokens = Tokens({ secret: opts.secret })
    const budget = Budget({ perDay: opts.bytesPerDay, now: opts.now })
    const sessions = Sessions({
        hostname: opts.hostname,
        tokens: tokens,
        budget: budget,
        bytesPerSecond: opts.bytesPerSecond,
        ports: opts.ports,
        idleMs: opts.idleMs,
        now: opts.now,
        log: opts.log,
    })
    const door = await Door({ hostname: opts.hostname, port: opts.port, tokens: tokens, sessions: sessions, failed: opts.failed })
    return { door: door, sessions: sessions }
}
