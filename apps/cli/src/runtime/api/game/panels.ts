import { err } from "../../../errors"
import type { ChannelT, Happening } from "../../channel"
import type { RunningT } from "../../running"
import { Call, Event } from "../../wire"
import { checks } from "../checks"
import type { Disposer } from "../handlers"
import { Refused } from "../refused"
import type { WantsT } from "../wants"
import type { Pieces } from "./ui"

type Listener = (...args: unknown[]) => unknown
type Open = { mod: string; player: string; listeners: Map<string, Set<Listener>>; open: boolean }
type Toast = (player: string, text: string) => void

/**
 * Panels — mods' own panels (sprint 187), as players have them open: `player.ui.open` returns one, the
 * mod changes its props or closes it, and hears what it asks for (its `defineEmits`) and its closing.
 * What a panel asks is only asked: a listener that throws Refused tells the player why, as a toast.
 */
export function Panels(opts: { channel: ChannelT; running: RunningT; wants: WantsT; pieces: Pieces }) {
    const live = new Map<string, Open>()
    let next = 1
    let release: Disposer[] = []
    const key = (player: string, mod: string, id: string) => `${player}\u0000${mod}\u0000${id}`

    function open(player: string, here: () => void, piece: unknown, props: unknown, e?: { title?: unknown; frame?: unknown }) {
        here()
        if (typeof piece !== "string") throw err("ARGUMENT_INVALID", { detail: "a panel is named: \"<prefix>:<name>\", its view/<name>.vue" })
        const kind = opts.pieces.get(piece)
        if (kind === undefined) throw err("ARGUMENT_INVALID", { detail: `no mod has the panel ${piece}: a panel is view/<name>.vue, opened as "<prefix>:<name>"` })
        if (kind !== "panel") throw err("ARGUMENT_INVALID", { detail: `${piece} is a HUD piece (view/hud/), not a panel: player.ui.hud shows it` })
        const title = e?.title ?? ""
        if (typeof title !== "string") throw err("ARGUMENT_INVALID", { detail: "a panel's title is a string" })
        const frame = e?.frame ?? "game"
        if (frame !== "game" && frame !== "bare") throw err("ARGUMENT_INVALID", { detail: "a panel's frame is \"game\" (its title and close) or \"bare\" (the view draws its own)" })
        const mod = opts.running.current()
        const id = String(next++)
        const state: Open = { mod: mod, player: player, listeners: new Map(), open: true }
        live.set(key(player, mod, id), state)
        if (release.length === 0) release = [opts.wants.want(Event.panelEvent), opts.wants.want(Event.panelClosed)]
        const send = (value: unknown) => opts.channel.ask(Call["ui.panel"], player, mod, id, piece, title, checks.data(value, `${piece}'s props`), frame)
        send(props)

        return Object.freeze({
            /** Its props, all of them anew: the panel draws what it's sent. */
            update(value: unknown): void {
                if (!state.open) return
                send(value)
            },
            /** Closed by its mod: its `close` listeners are told too. */
            close(): void {
                if (!state.open) return
                opts.channel.tell(Call["ui.panel.close"], player, mod, id)
                closed(key(player, mod, id))
            },
            /** What it asks for, by its event's name, or "close": when it's closed, by either side. */
            on(event: unknown, fn: Listener): Disposer {
                if (typeof event !== "string") throw err("ARGUMENT_INVALID", { detail: "a panel's event is named, as its defineEmits names it" })
                // (typed for the mod; a function, whatever it's handed at runtime)
                const given: unknown = fn
                if (!isListener(given)) throw err("ARGUMENT_INVALID", { detail: "the panel's listener must be a function" })
                const set = state.listeners.get(event) ?? new Set<Listener>()
                const listener = fn
                set.add(listener)
                state.listeners.set(event, set)
                return () => { set.delete(listener) }
            },
        })
    }

    /** A window: what panels asked, and which the players closed, each to its mod. */
    function step(happened: readonly Happening[], toast: Toast): void {
        for (const h of happened) {
            if (h.kind === "panelEvent") {
                const state = live.get(key(h.player, h.mod, h.id))
                if (!state) continue
                const args: unknown = JSON.parse(h.args)
                heard(state, h.name, Array.isArray(args) ? args : [], toast)
            } else if (h.kind === "panelClosed") {
                closed(key(h.player, h.mod, h.id), toast)
            } else if (h.kind === "leave") {
                for (const [k, state] of live) if (state.player === h.player) closed(k, toast)
            }
        }
    }

    function closed(k: string, toast?: Toast): void {
        const state = live.get(k)
        if (!state) return
        state.open = false
        live.delete(k)
        heard(state, "close", [], toast ?? (() => {}))
        if (live.size === 0) {
            for (const r of release) r()
            release = []
        }
    }

    function heard(state: Open, name: string, args: unknown[], toast: Toast): void {
        for (const fn of state.listeners.get(name) ?? []) {
            opts.running.run(state.mod, async () => {
                try {
                    await fn(...args)
                } catch (error) {
                    if (!(error instanceof Refused)) throw error
                    toast(state.player, error.message)
                }
            })
        }
    }

    return { open: open, step: step }
}

export type PanelsT = ReturnType<typeof Panels>

function isListener(fn: unknown): fn is Listener {
    return typeof fn === "function"
}
