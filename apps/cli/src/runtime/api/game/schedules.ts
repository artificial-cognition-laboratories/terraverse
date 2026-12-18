import { err } from "../../../errors"
import type { ChannelT } from "../../channel"
import type { RunningT } from "../../running"
import { Call } from "../../wire"
import { checks } from "../checks"
import type { Disposer } from "../handlers"

type Pending = { readonly name: string; readonly due: number; readonly data: unknown }

const SCOPE = "schedules"
const KEY = "pending"
const NAME = /^[a-z][a-zA-Z0-9_]*$/

/**
 * Schedules — `game.time.schedule` and `game.time.on`: what's to happen later, kept across
 * restarts. Each mod's pending list is saved in its store (scope "schedules") whenever it
 * changes, read back on the first window, and each comes due in the window whose clock reaches
 * it, to the handler the mod registered for its name on this load. Names are each mod's own.
 */
export function Schedules(opts: { channel: ChannelT; running: RunningT; mods: readonly string[] }) {
    const pending = new Map<string, Pending[]>(opts.mods.map(m => [m, []]))
    const handlers = new Map<string, (data: unknown) => unknown>()
    const dirty = new Set<string>()
    const early = new Set<Pending>()
    let loaded = false

    /** `now` null while mods load: it counts from the first window, as timers do. */
    function schedule(name: unknown, when: unknown, data: unknown, now: number | null): void {
        const mod = opts.running.current()
        if (typeof name !== "string" || !NAME.test(name)) throw err("ARGUMENT_INVALID", { detail: `a schedule is named like "cooled", not ${JSON.stringify(name)}` })
        const json = checks.data(data ?? null, `${name}'s data`)
        const list = pending.get(mod)
        if (!list) throw err("PROTOCOL", { detail: `${mod} scheduled ${name}, and isn't a mod this server runs` })
        const entry = { name: name, due: (now ?? 0) + checks.seconds(when), data: JSON.parse(json) }
        list.push(entry)
        if (now === null) early.add(entry)
        dirty.add(mod)
    }

    function on(name: unknown, fn: (data: unknown) => unknown): Disposer {
        const mod = opts.running.current()
        if (typeof name !== "string" || !NAME.test(name)) throw err("ARGUMENT_INVALID", { detail: `a schedule is named like "cooled", not ${JSON.stringify(name)}` })
        checks.function(fn, `${name}'s handler`)
        const id = `${mod}\n${name}`
        if (handlers.has(id)) throw err("ARGUMENT_INVALID", { detail: `${name} already has a handler: one each` })
        handlers.set(id, fn)
        return () => { handlers.delete(id) }
    }

    /** Inside a window, at `now`: read what was kept (once), run what's due, save what changed. */
    function step(now: number): void {
        if (!loaded) {
            loaded = true
            // only a mod that handles or sets schedules can have any kept: the rest aren't asked
            const owners = new Set([...handlers.keys()].map(id => id.split("\n")[0] ?? ""))
            for (const [mod, list] of pending) {
                if (!owners.has(mod) && list.length === 0) continue
                pending.set(mod, [...read(mod), ...list.map(p => (early.has(p) ? { ...p, due: p.due + now } : p))])
            }
            early.clear()
        }
        for (const [mod, list] of pending) {
            const due = list.filter(p => p.due <= now).sort((a, b) => a.due - b.due)
            if (due.length === 0) continue
            pending.set(mod, list.filter(p => p.due > now))
            dirty.add(mod)
            for (const p of due) {
                const fn = handlers.get(`${mod}\n${p.name}`)
                if (!fn) {
                    opts.running.report(mod, err("ARGUMENT_INVALID", { detail: `${p.name} came due, and nothing handles it: register game.time.on("${p.name}", …) as the mod loads` }))
                    continue
                }
                opts.running.run(mod, fn, p.data)
            }
        }
        for (const mod of dirty) opts.channel.ask(Call["store.set"], mod, SCOPE, KEY, JSON.stringify(pending.get(mod) ?? []))
        dirty.clear()
    }

    function read(mod: string): Pending[] {
        const json = opts.channel.ask(Call["store.get"], mod, SCOPE, KEY)
        if (json === null || json === undefined) return []
        const list: unknown = typeof json === "string" ? JSON.parse(json) : null
        if (!Array.isArray(list)) throw err("STORE_UNREADABLE", { detail: `${mod}'s schedules aren't a list` })
        return list.filter((p): p is Pending => typeof p?.name === "string" && typeof p?.due === "number")
    }

    return { schedule: schedule, on: on, step: step }
}

export type SchedulesT = ReturnType<typeof Schedules>
