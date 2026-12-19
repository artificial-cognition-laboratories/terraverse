import { err } from "../../../errors"
import type { ChannelT, Happening } from "../../channel"
import type { RunningT } from "../../running"
import { Call, Event } from "../../wire"
import type { Disposer } from "../handlers"
import { Refused } from "../refused"
import type { WantsT } from "../wants"
import type { Player } from "./players"

type Handler = (player: Player) => unknown
type Taken = { mod: string; fn: Handler }
type Toast = (player: string, text: string) => void

/** The game's keys a mod may take (sprint 187): each the key of a screen the game opens, as the player has it bound. */
const KEYS = ["wiki", "library"] as const

/**
 * Keys — the game's keys, taken by mods (sprint 187): `game.keys.take("wiki", { label: "Shop" }, fn)` and the
 * wiki's key (G) is the mod's while it's held, the press its handler's instead of the wiki opening. One mod a
 * key; a handler that throws Refused tells the player why, as a toast.
 */
export function Keys(opts: { channel: ChannelT; running: RunningT; wants: WantsT }) {
    const taken = new Map<string, Taken>()
    let release: Disposer | null = null
    // what's said of keys, told at the next window (a mod takes its keys at load, before there's an engine to tell)
    let untold: [mod: string, key: string, label: string][] = []
    function tell(mod: string, key: string, label: string): void {
        untold.push([mod, key, label])
        if (opts.channel.inWindow()) told()
    }
    function told(): void {
        for (const said of untold) opts.channel.tell(Call["ui.key"], ...said)
        untold = []
    }

    function take(key: unknown, e: unknown, fn: unknown): Disposer {
        if (typeof key !== "string" || !KEYS.some(k => k === key)) throw err("ARGUMENT_INVALID", { detail: `the keys a mod may take are ${KEYS.join(", ")}: each a screen's, as the player has it bound` })
        const label = typeof e === "object" && e !== null ? Reflect.get(e, "label") : undefined
        if (typeof label !== "string" || label === "" || label.length > 32) throw err("ARGUMENT_INVALID", { detail: `${key}: a taken key is labelled (what it does, at most 32 characters)` })
        if (!isHandler(fn)) throw err("ARGUMENT_INVALID", { detail: `${key}: the key's handler must be a function` })
        const mod = opts.running.current()
        const had = taken.get(key)
        if (had && had.mod !== mod) throw err("ARGUMENT_INVALID", { detail: `${key} is taken by ${had.mod}` })
        const mine: Taken = { mod: mod, fn: fn }
        taken.set(key, mine)
        release ??= opts.wants.want(Event.keyPressed)
        tell(mod, key, label)
        return () => {
            if (taken.get(key) !== mine) return
            taken.delete(key)
            tell(mod, key, "")
            if (taken.size === 0) {
                release?.()
                release = null
            }
        }
    }

    /** A window: the taken keys pressed, each to its mod's handler. */
    function step(happened: readonly Happening[], player: (name: string) => Player | undefined, toast: Toast): void {
        told()
        for (const h of happened) {
            if (h.kind !== "keyPressed") continue
            const mine = taken.get(h.key)
            const who = player(h.player)
            if (!mine || !who) continue
            opts.running.run(mine.mod, async () => {
                try {
                    await mine.fn(who)
                } catch (error) {
                    if (!(error instanceof Refused)) throw error
                    toast(h.player, error.message)
                }
            })
        }
    }

    return { api: Object.freeze({ take: take }), step: step }
}

export type KeysT = ReturnType<typeof Keys>

function isHandler(fn: unknown): fn is Handler {
    return typeof fn === "function"
}
