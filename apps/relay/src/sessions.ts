import { Session, type SessionOpts } from "./session.ts"

export type SessionsOpts = Omit<SessionOpts, "id" | "port"> & {
    ports: { first: number; count: number }
    idleMs: number
    log: (line: string) => void
}

/** Sessions — the open ones by id, each on a port from the range, closed once idle. */
export function Sessions(opts: SessionsOpts) {
    // Promises, so both sides' first hellos, arriving together, share one session.
    const open = new Map<string, { port: number; session: Promise<Session> }>()

    function free(): number | null {
        const taken = new Set([...open.values()].map(s => s.port))
        for (let port = opts.ports.first; port < opts.ports.first + opts.ports.count; port++) {
            if (!taken.has(port)) return port
        }
        return null
    }

    /** The session's port, opened if it's new; "full" when there's no port, or no data left today. */
    async function enter(id: string, expires: number): Promise<number | "full" | "expired"> {
        const known = open.get(id)
        if (known) return (await known.session).port
        if (opts.now() > expires) return "expired"
        const port = free()
        if (port === null || opts.budget.left() <= 0) return "full"
        const session = Session({ ...opts, id: id, port: port })
        open.set(id, { port: port, session: session })
        try {
            await session
        } catch (error) {
            open.delete(id)
            throw error
        }
        opts.log(`session ${id.slice(0, 8)} opened on ${port}, ${open.size} open`)
        return port
    }

    async function sweep(): Promise<void> {
        for (const [id, entry] of open) {
            const session = await entry.session
            if (opts.now() - session.heard() < opts.idleMs) continue
            session.close()
            open.delete(id)
            opts.log(`session ${id.slice(0, 8)} closed, idle, ${open.size} open`)
        }
    }

    async function close(): Promise<void> {
        for (const entry of open.values()) (await entry.session).close()
        open.clear()
    }

    return { enter: enter, sweep: sweep, close: close }
}
export type Sessions = ReturnType<typeof Sessions>
