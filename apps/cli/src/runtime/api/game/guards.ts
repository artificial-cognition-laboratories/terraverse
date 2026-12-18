import { err } from "../../../errors"
import type { ChannelT } from "../../channel"
import { Call } from "../../wire"
import { checks } from "../checks"
import type { Disposer } from "../handlers"

/** Who may: anyone, nobody, or whoever holds a permission. */
type Allow = "anyone" | "nobody" | string

/** What a guard says: who may break and who may place in its area, and why not. */
export type GuardRule = { readonly break?: Allow; readonly place?: Allow; readonly reason: string }

/**
 * Guards — `world.guard`: areas where players may only break or place as a mod says, held by the
 * engine so a dig never waits on a mod. Told to it at the start of each window, since mods guard
 * areas as they load, before there is one.
 */
export function Guards(opts: { channel: ChannelT }) {
    let next = 1
    const wanted = new Map<number, readonly unknown[]>()
    const told = new Set<number>()

    function add(world: string, area: unknown, rule: unknown): Disposer {
        const box = checks.area(area)
        if (typeof rule !== "object" || rule === null) throw err("ARGUMENT_INVALID", { detail: "a guard says { break?, place?, reason }" })
        const reason: unknown = Reflect.get(rule, "reason")
        if (typeof reason !== "string" || reason.trim() === "") throw err("ARGUMENT_INVALID", { detail: "a guard says why, for the player it stops" })
        const id = next++
        wanted.set(id, [id, world, ...box, allow(Reflect.get(rule, "break")), allow(Reflect.get(rule, "place")), reason])
        return () => { wanted.delete(id) }
    }

    /** Inside a window: what was added or taken away since. */
    function flush(): void {
        for (const [id, args] of wanted) {
            if (told.has(id)) continue
            opts.channel.tell(Call["world.guard"], ...args)
            told.add(id)
        }
        for (const id of told) {
            if (wanted.has(id)) continue
            opts.channel.tell(Call["world.unguard"], id)
            told.delete(id)
        }
    }

    return { add: add, flush: flush }
}

export type GuardsT = ReturnType<typeof Guards>

/** As the wire says it: "" anyone, "-" nobody, else a permission. Unsaid is nobody: a guard guards. */
function allow(a: unknown): string {
    if (a === undefined || a === "nobody") return "-"
    if (a === "anyone") return ""
    return checks.permission(a)
}
