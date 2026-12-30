import { err, isErrorCode } from "../errors"
import { WEAR_SLOTS } from "./api/content/worn"
import { Call, Event, Level, Op, PROTOCOL, type WireT } from "./wire"

export type CallCode = (typeof Call)[keyof typeof Call]
export type LevelCode = (typeof Level)[keyof typeof Level]

type EventCode = (typeof Event)[keyof typeof Event]

/** What happened in the universe since the last window, each read from the wire by its kind (events below). */
export type Happening = ReturnType<(typeof events)[keyof typeof events]>
/** A window the engine opened: game time, and what happened. */
export type Step = { readonly now: number; readonly dt: number; readonly happened: readonly Happening[] }

/**
 * Channel — the sidecar's side of the protocol: windows, calls, logs.
 *
 * Mod code only runs inside a window (or while loading, before the first). Between
 * windows the sidecar is blocked reading the wire, so a call is always answered at once,
 * in order with every write before it.
 */
export function Channel(opts: { wire: WireT }) {
    const wire = opts.wire
    let open = false
    let nextId = 1
    // waiting for a window: what was asked for while mods load, before there is one
    let waiting: (() => void)[] = []

    /** The next window to run, or "stop". Only between windows. */
    function next(): Step | "stop" {
        const frame = wire.read()
        if (frame.op === Op.stop) return "stop"
        if (frame.op !== Op.step) throw err("PROTOCOL", { detail: `op ${frame.op} between windows` })
        return parse.step(frame.payload)
    }

    /** Run a window: fn, then what it started, until it waits on the universe again. */
    async function window(fn: () => void): Promise<void> {
        open = true
        try {
            const ready = waiting
            waiting = []
            for (const resolve of ready) resolve()
            fn()
            // two event loop turns: awaits on timers that came due, and on answers, run on
            await new Promise<void>(resolve => setImmediate(resolve))
            await new Promise<void>(resolve => setImmediate(resolve))
        } finally {
            open = false
        }
        wire.write(Op.idle, 0, null)
    }

    /** Ask the engine something, and wait for the answer. */
    function ask(call: CallCode, ...args: unknown[]): unknown {
        if (!open) throw err("NOT_RUNNING")
        const id = nextId++
        wire.write(Op.call, id, [call, ...args])
        const answer = wire.read()
        if (answer.op !== Op.reply || answer.id !== id)
            throw err("PROTOCOL", { detail: `call ${id} answered by op ${answer.op}, id ${answer.id}` })
        return parse.reply(id, answer.payload)
    }

    /** Now, inside a window; else when the next one opens. What an async verb awaits before asking. */
    function ready(): Promise<void> {
        if (open) return Promise.resolve()
        return new Promise<void>(resolve => { waiting.push(resolve) })
    }

    /** Tell the engine to do something. No answer, but in order with everything else. */
    function tell(call: CallCode, ...args: unknown[]): void {
        if (!open) throw err("NOT_RUNNING")
        wire.write(Op.call, 0, [call, ...args])
    }

    /** A line for the server's log, under a mod's name. Any time a mod runs, loading too. */
    function log(level: LevelCode, mod: string, text: string): void {
        wire.write(Op.log, 0, [level, mod, text])
    }

    /** Once, after every mod has loaded: what they declared. */
    function content(table: object): void {
        wire.write(Op.content, 0, { protocol: PROTOCOL, ...table })
    }

    /** Whether a window is open now: calls may be made. */
    function inWindow(): boolean {
        return open
    }

    return { next: next, window: window, ready: ready, inWindow: inWindow, ask: ask, tell: tell, log: log, content: content }
}

export type ChannelT = ReturnType<typeof Channel>

const parse = {
    step(payload: unknown): Step {
        if (typeof payload !== "object" || payload === null) throw err("PROTOCOL", { detail: "a step without a payload" })
        const now: unknown = Reflect.get(payload, "now")
        const dt: unknown = Reflect.get(payload, "dt")
        const events: unknown = Reflect.get(payload, "events")
        if (typeof now !== "number" || typeof dt !== "number" || !Array.isArray(events))
            throw err("PROTOCOL", { detail: "a step is { now, dt, events }" })
        return { now: now, dt: dt, happened: events.map(parse.event) }
    },

    event(event: unknown): Happening {
        if (!Array.isArray(event) || event.length === 0) throw err("PROTOCOL", { detail: "an event is [kind, …]" })
        const read = byCode.get(event[0])
        if (!read) throw err("PROTOCOL", { detail: `an event of kind ${event[0]}` })
        return read(event.slice(1))
    },

    /** [true, value], or [false, [code, detail]]: the engine's no, thrown as that code for the mod to catch. */
    reply(id: number, payload: unknown): unknown {
        if (!Array.isArray(payload) || payload.length !== 2 || typeof payload[0] !== "boolean")
            throw err("PROTOCOL", { detail: `the reply to call ${id} isn't [ok, value]` })
        if (payload[0]) return payload[1]
        const [code, detail] = Array.isArray(payload[1]) ? payload[1] : []
        if (!isErrorCode(code) || typeof detail !== "string")
            throw err("PROTOCOL", { detail: `the engine refused call ${id} without a code: ${JSON.stringify(payload[1])}` })
        throw err(code, { detail: detail })
    },
}

/** A value of an event, checked. */
const field = {
    string(values: readonly unknown[], i: number, event: string): string {
        const v = values[i]
        if (typeof v !== "string") throw err("PROTOCOL", { detail: `${event}'s value ${i} isn't a string` })
        return v
    },
    number(values: readonly unknown[], i: number, event: string): number {
        const v = values[i]
        if (typeof v !== "number") throw err("PROTOCOL", { detail: `${event}'s value ${i} isn't a number` })
        return v
    },
    /** Where a shot struck, or null for "": it wasn't a shot. */
    part(values: readonly unknown[], i: number, event: string): "head" | "body" | "legs" | null {
        const v = field.string(values, i, event)
        if (v === "") return null
        if (v !== "head" && v !== "body" && v !== "legs") throw err("PROTOCOL", { detail: `${event}'s part ${JSON.stringify(v)} isn't one` })
        return v
    },
    /** A player's name, or null for "": nobody did it. */
    who(values: readonly unknown[], i: number, event: string): string | null {
        const v = field.string(values, i, event)
        return v === "" ? null : v
    },
}

/** A block event's values: world, x, y, z, block, player ("" for none). */
function block(v: readonly unknown[], event: string) {
    const [x, y, z] = [v[1], v[2], v[3]]
    if (typeof x !== "number" || typeof y !== "number" || typeof z !== "number") throw err("PROTOCOL", { detail: `${event}'s position isn't numbers` })
    const player = field.string(v, 5, event)
    return {
        world: field.string(v, 0, event), pos: [x, y, z] as const, block: field.string(v, 4, event), player: player === "" ? null : player,
    }
}

/** Each event as the wire carries it ([kind, …values], ops.ts), read into what the runtime hands round. */
const events = {
    join: (v: readonly unknown[]) => ({ kind: "join", player: field.string(v, 0, "join") }) as const,
    leave: (v: readonly unknown[]) => ({ kind: "leave", player: field.string(v, 0, "leave") }) as const,
    /** Someone typed a command: its first word, and the rest of the line. player is "" from the console. */
    command: (v: readonly unknown[]) => ({
        kind: "command", player: field.string(v, 0, "command"), command: field.string(v, 1, "command"), text: field.string(v, 2, "command"),
    }) as const,
    placed: (v: readonly unknown[]) => ({ kind: "placed", ...block(v, "placed") }) as const,
    broken: (v: readonly unknown[]) => ({ kind: "broken", ...block(v, "broken") }) as const,
    bodyHurt: (v: readonly unknown[]) => ({
        kind: "bodyHurt", id: field.number(v, 0, "bodyHurt"), hp: field.number(v, 1, "bodyHurt"), damage: field.number(v, 2, "bodyHurt"), player: field.who(v, 3, "bodyHurt"), part: field.part(v, 4, "bodyHurt"),
    }) as const,
    playerHurt: (v: readonly unknown[]) => ({
        kind: "playerHurt", player: field.string(v, 0, "playerHurt"), hp: field.number(v, 1, "playerHurt"), damage: field.number(v, 2, "playerHurt"),
        by: field.who(v, 3, "playerHurt"), body: field.number(v, 4, "playerHurt"), part: field.part(v, 5, "playerHurt"),
    }) as const,
    panelEvent: (v: readonly unknown[]) => ({
        kind: "panelEvent", player: field.string(v, 0, "panelEvent"), mod: field.string(v, 1, "panelEvent"), id: field.string(v, 2, "panelEvent"),
        name: field.string(v, 3, "panelEvent"), args: field.string(v, 4, "panelEvent"),
    }) as const,
    panelClosed: (v: readonly unknown[]) => ({
        kind: "panelClosed", player: field.string(v, 0, "panelClosed"), mod: field.string(v, 1, "panelClosed"), id: field.string(v, 2, "panelClosed"),
    }) as const,
    playerWore: (v: readonly unknown[]) => ({ kind: "playerWore", player: field.string(v, 0, "playerWore"), worn: WEAR_SLOTS.map((_, i) => i + 1).map(i => field.string(v, i, "playerWore")) }) as const,
    playerDrank: (v: readonly unknown[]) => ({ kind: "playerDrank", player: field.string(v, 0, "playerDrank"), item: field.string(v, 1, "playerDrank") }) as const,
    spellCast: (v: readonly unknown[]) => ({ kind: "spellCast", player: field.string(v, 0, "spellCast"), item: field.string(v, 1, "spellCast") }) as const,
    cameraRolling: (v: readonly unknown[]) => ({ kind: "cameraRolling", player: field.string(v, 0, "cameraRolling"), shot: field.string(v, 1, "cameraRolling") }) as const,
    cameraDone: (v: readonly unknown[]) => ({ kind: "cameraDone", player: field.string(v, 0, "cameraDone"), shot: field.string(v, 1, "cameraDone"), report: field.string(v, 2, "cameraDone") }) as const,
    keyPressed: (v: readonly unknown[]) => ({ kind: "keyPressed", player: field.string(v, 0, "keyPressed"), key: field.string(v, 1, "keyPressed") }) as const,
    promptUsed: (v: readonly unknown[]) => ({ kind: "promptUsed", id: field.number(v, 0, "promptUsed"), player: field.string(v, 1, "promptUsed") }) as const,
    playerDied: (v: readonly unknown[]) => ({
        kind: "playerDied", player: field.string(v, 0, "playerDied"), by: field.who(v, 1, "playerDied"), body: field.number(v, 2, "playerDied"),
    }) as const,
    bodyDied: (v: readonly unknown[]) => ({ kind: "bodyDied", id: field.number(v, 0, "bodyDied"), player: field.who(v, 1, "bodyDied") }) as const,
    bodyBroke: (v: readonly unknown[]) => ({ kind: "bodyBroke", id: field.number(v, 0, "bodyBroke"), ...block([...v.slice(1), ""], "bodyBroke") }) as const,
} satisfies Record<keyof typeof Event, (values: readonly unknown[]) => { kind: keyof typeof Event }>

const byCode = new Map<unknown, (values: readonly unknown[]) => Happening>(
    (Object.keys(Event) as (keyof typeof Event)[]).map(name => [Event[name] satisfies EventCode, events[name]]),
)
