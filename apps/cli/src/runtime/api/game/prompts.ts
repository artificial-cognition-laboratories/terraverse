import { err } from "../../../errors"
import type { ChannelT, Happening } from "../../channel"
import type { RunningT } from "../../running"
import { Call, Event } from "../../wire"
import { checks } from "../checks"
import { Refused } from "../refused"
import type { WantsT } from "../wants"

type Used = (player: { readonly name: string; readonly ui: { toast(text: string): void } }) => unknown

/**
 * Prompts — "Hold F: Open the door · 750" (`world.prompt`): something to do at a place. The game shows it to
 * a player in reach looking at its area and times the hold; the mod's function runs once, as the mod that
 * made it. Throwing Refused tells the player why, as a toast.
 */
export function Prompts(opts: { channel: ChannelT; running: RunningT; wants: WantsT }) {
    const live = new Map<number, { mod: string; fn: Used }>()
    let next = 1
    let release: (() => void) | null = null

    function of(world: string) {
        return function prompt(area: unknown, e: { text?: unknown; cost?: unknown; hold?: unknown }, fn: Used) {
            const box = checks.area(area)
            if (typeof e?.text !== "string" || e.text.trim() === "") throw err("ARGUMENT_INVALID", { detail: "a prompt says what it does: { text }" })
            const hold = e.hold ?? 0
            if (typeof hold !== "number" || hold < 0 || hold > 30) throw err("ARGUMENT_INVALID", { detail: "a hold is 0 to 30 seconds" })
            checks.function(fn, "the prompt's function")
            const id = next++
            opts.channel.ask(Call["prompt.set"], id, world, ...box, e.text, e.cost === undefined ? "" : String(e.cost), hold)
            live.set(id, { mod: opts.running.current(), fn: fn })
            release ??= opts.wants.want(Event.promptUsed)
            return Object.freeze({
                remove() {
                    if (!live.delete(id)) return
                    opts.channel.tell(Call["prompt.remove"], id)
                },
            })
        }
    }

    /** A window: prompts held, each to its mod's function. */
    function step(happened: readonly Happening[], playerOf: (name: string) => Parameters<Used>[0] | undefined): void {
        for (const h of happened) {
            if (h.kind !== "promptUsed") continue
            const prompt = live.get(h.id)
            const player = playerOf(h.player)
            if (!prompt || !player) continue
            opts.running.run(prompt.mod, async () => {
                try {
                    await prompt.fn(player)
                } catch (error) {
                    if (!(error instanceof Refused)) throw error
                    player.ui.toast(error.message)
                }
            })
        }
    }

    return { of: of, step: step }
}
