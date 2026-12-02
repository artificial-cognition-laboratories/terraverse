import type { Sessions } from "./sessions.ts"
import type { Tokens } from "./token.ts"
import { wire } from "./wire.ts"

/** Door — the one port everyone knows: a hello here is told its session's port. A stranger hears nothing. */
export async function Door(opts: {
    hostname: string
    port: number
    tokens: Tokens
    sessions: Sessions
    /** What can't be answered: a bug or a port that won't open. */
    failed: (error: unknown) => void
}) {
    async function answer(data: Buffer): Promise<Buffer | null> {
        const token = wire.token(data)
        if (token === null) return null
        const claim = opts.tokens.read(token)
        if (!claim) return null
        const entered = await opts.sessions.enter(claim.session, claim.expires)
        if (entered === "expired") return null
        return wire.answer(entered === "full" ? "full" : `port ${entered}`, token)
    }

    const socket = await Bun.udpSocket({
        hostname: opts.hostname,
        port: opts.port,
        socket: {
            data(socket, data, port, address) {
                answer(data).then(reply => {
                    if (reply) socket.send(reply, port, address)
                }).catch(opts.failed)
            },
        },
    })
    return { port: socket.port, close: () => socket.close() }
}
