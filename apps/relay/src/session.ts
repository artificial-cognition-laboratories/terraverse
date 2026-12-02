import type { Budget } from "./budget.ts"
import type { Role, Tokens } from "./token.ts"
import { wire } from "./wire.ts"

type Peer = { address: string; port: number }
const OTHER: Record<Role, Role> = { host: "joiner", joiner: "host" }

export type SessionOpts = {
    id: string
    hostname: string
    port: number
    tokens: Tokens
    budget: Budget
    bytesPerSecond: number
    now: () => number
}

/**
 * Session — one joiner and one host, on a port of their own. A port each is
 * what lets the host's server tell its joiners apart, by address, with no
 * header on the game's packets. Each side proves its role with a hello, and
 * a later hello moves it if its router changed its port.
 */
export async function Session(opts: SessionOpts) {
    const peers: Partial<Record<Role, Peer>> = {}
    let heard = opts.now()
    let allowance = opts.bytesPerSecond
    let filled = opts.now()

    /** At most a second's worth in a burst; over it a packet is lost, as on any slow link. */
    function allowed(bytes: number): boolean {
        const now = opts.now()
        allowance = Math.min(opts.bytesPerSecond, allowance + ((now - filled) / 1000) * opts.bytesPerSecond)
        filled = now
        if (bytes > allowance || !opts.budget.spend(bytes)) return false
        allowance -= bytes
        return true
    }

    const is = (peer: Peer | undefined, from: Peer) => peer?.address === from.address && peer.port === from.port

    const socket = await Bun.udpSocket({
        hostname: opts.hostname,
        port: opts.port,
        socket: {
            data(socket, data, port, address) {
                const from: Peer = { address: address, port: port }
                const token = wire.token(data)
                if (token !== null) {
                    const claim = opts.tokens.read(token)
                    if (claim?.session !== opts.id) return
                    peers[claim.role] = from
                    heard = opts.now()
                    socket.send(wire.answer(peers[OTHER[claim.role]] ? "ready" : "waiting", token), port, address)
                    return
                }
                const to = is(peers.host, from) ? peers.joiner : is(peers.joiner, from) ? peers.host : undefined
                if (!to || !allowed(data.length)) return
                heard = opts.now()
                socket.send(data, to.port, to.address)
            },
        },
    })

    return { port: opts.port, heard: () => heard, close: () => socket.close() }
}
export type Session = Awaited<ReturnType<typeof Session>>
