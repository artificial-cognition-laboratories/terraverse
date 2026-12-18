import { err } from "../../errors"
import type { ChannelT } from "../channel"
import { Call } from "../wire"
import { checks } from "./checks"

/** What a mod keeps: `mod.store` (the universe's) and `world.store` (one world's). */
export type Store = {
    get(key: string): Promise<unknown>
    set(key: string, value: unknown): Promise<void>
    delete(key: string): Promise<void>
    update(key: string, fn: (old: unknown) => unknown): Promise<unknown>
}

/**
 * Store — one scope of a mod's keeping, saved by the engine as it's written (the world's
 * mods/<mod>.json). Async so it can wait for a window when called while mods load, and so a
 * universe spread over machines could keep one store without a mod changing.
 */
export function Store(opts: { channel: ChannelT; scope: string; owner: () => string }) {
    function key(k: unknown): string {
        if (typeof k !== "string" || k === "") throw err("ARGUMENT_INVALID", { detail: "a store's key is a name" })
        return k
    }

    function read(owner: string, k: string): unknown {
        const json = opts.channel.ask(Call["store.get"], owner, opts.scope, k)
        if (json === null || json === undefined) return undefined
        if (typeof json !== "string") throw err("PROTOCOL", { detail: "store.get didn't answer JSON" })
        return JSON.parse(json)
    }

    function write(owner: string, k: string, value: unknown): void {
        const json = value === undefined ? null : checks.data(value, k)
        opts.channel.ask(Call["store.set"], owner, opts.scope, k, json)
    }

    // the owner is read when called, so a world's store is the calling mod's
    const store: Store = Object.freeze({
        async get(k: string) {
            const owner = opts.owner()
            await opts.channel.ready()
            return read(owner, key(k))
        },
        async set(k: string, value: unknown) {
            const owner = opts.owner()
            if (value === undefined) throw err("NOT_DATA", { detail: `${k} is undefined: delete it instead` })
            checks.data(value, k)
            await opts.channel.ready()
            write(owner, key(k), value)
        },
        async delete(k: string) {
            const owner = opts.owner()
            await opts.channel.ready()
            write(owner, key(k), undefined)
        },
        // nothing else runs between the read and the write: both are in this window, without an await
        async update(k: string, fn: (old: unknown) => unknown) {
            const owner = opts.owner()
            checks.function(fn, "update's function")
            await opts.channel.ready()
            const next = fn(read(owner, key(k)))
            if (next === undefined) throw err("NOT_DATA", { detail: `update's function gave nothing for ${k}` })
            write(owner, k, next)
            return next
        },
    })

    return store
}
